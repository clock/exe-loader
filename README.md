# exe-loader

A proof-of-concept for delivering and executing PE modules without ever calling `LoadLibrary`. The server prepares a DLL for a specific memory address and streams it to the client, which manually maps and executes it entirely from heap memory.

---

## Why manual mapping?

`LoadLibrary` registers the module with the OS loader — it appears in `PEB->Ldr`, is visible to `EnumProcessModules`, and its headers sit at a well-known address. Manual mapping avoids all of this. The DLL lives in an anonymous `VirtualAlloc` region with no loader bookkeeping, no module list entry, and no file path on disk at the client.

The other reason is control. The server can rewrite the image before the client ever sees it — applying relocations for the exact address the client allocated, stripping debug directories, zeroing the DOS stub gap, and clearing bound/delay import tables. By the time the client receives bytes, the image is already position-correct.

---

## How the PE gets prepared (server side)

The `server_processor` class does the mapping work before transmission:

1. **Copy headers and sections** into a flat `image_size` buffer, same layout as if `LoadLibrary` had mapped it.

2. **Apply relocations** — compute `delta = client_base - image_base`, walk the `.reloc` section, and patch every `IMAGE_REL_BASED_DIR64` entry. The client's image needs no relocation work at all on arrival.

3. **Extract imports** — instead of leaving a normal IAT, the server reads every import descriptor, records `(module, function, rva_of_iat_slot)` tuples, and **zeros the IAT slots**. These tuples are sent to the client as a separate import list so it can resolve them locally using `GetProcAddress`.

4. **Sanitize PE headers** — the debug data directory and bound-import directory are zeroed out before transmission.

The reason imports are handled this way rather than pre-resolved on the server: the server doesn't know which addresses functions live at on the client machine (ASLR). The client resolves them with its own `GetModuleHandle`/`LoadLibrary`/`GetProcAddress` and writes the result directly into the IAT slot at the given RVA.

---

## The injection handshake

```
Client                          Server
  |--- INJECT (software id) ---->|
  |<-- INJECT (image_size) ------|
  |--- INJECT (base_address) --->|   client VirtualAlloc'd here
  |<-- IMPORT_COUNT (n) ---------|
  |<-- INJECT x n (import info) -|   module, function, rva
  |--- ENTRY_POINT (ack) ------->|   "imports resolved"
  |<-- MAPPED_IMAGE (chunks) ----|   processed image data
```

After receiving all chunks, the client parses the export directory to find `dll_entry` by name, builds an `api_table`, and calls it directly.

---

## CRT-free DLLs

Modules loaded this way never go through `DllMain`. The Windows loader isn't involved at all, so CRT initialisation (`_CRT_INIT`, global constructors, etc.) never runs. A DLL that depends on the CRT will crash.

The example DLL is compiled with `/NODEFAULTLIB` and linked with a stub entry point (`dll_entry_stub`) via:

```cpp
#pragma comment(linker, "/ENTRY:dll_entry_stub")
#pragma comment(linker, "/NODEFAULTLIB")
```

This means:
- No heap (`malloc`/`new`) unless you bring your own allocator or use `HeapAlloc` directly.
- No `printf`, `sprintf`, `std::string`, or anything that touches the CRT.
- No C++ exceptions (SEH still works).
- No static initialisers.
- `int _fltused = 1;` must be defined manually to use floating-point operations, because the CRT normally provides this symbol.

Instead of the loader calling `DllMain`, the host calls `dll_entry(api_table*)` after mapping. The DLL registers its render and settings callbacks through the table and returns. Everything from that point is driven by the host calling those function pointers.

---

## The api_table

The host passes a single struct to `dll_entry`:

```cpp
struct api_table {
    void (*print)(const char*);       // logging back to the host
    dll_render_func* dll_render_callback;    // host writes here on each frame
    dll_settings_func* dll_settings_callback; // host calls this to push settings
};
```

The DLL writes its own function pointers into `dll_render_callback` and `dll_settings_callback`. The host then calls those pointers directly each frame / on settings change. No imports needed — the DLL gets everything it needs through one pointer passed at load time.

`dll_settings` is a plain struct (no vtable, no CRT types) that must be binary-identical between `api.hpp` and the DLL. Because there's no CRT and no dynamic allocation, settings are copied by value into a static `g_current_settings`.

---

## Project structure

```
loader/
  client/         ImGui + DX11 GUI, injection logic, HWID collection
  server/         TLS server, PE processor, per-client handler threads
  example-dll/    Minimal CRT-free DLL template
```
