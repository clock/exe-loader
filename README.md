# exe-loader

A pattern for building SaaS executables where the product logic never ships with the binary. The exe is a generic shell — it authenticates the user, receives an encrypted logic blob from the server, maps it directly into its own memory, and runs it. The logic itself is a stripped, CRT-free DLL compiled down to a position-independent blob.

---

## The core idea

In a typical SaaS desktop app, you ship your logic inside the exe. Anyone who has the exe has the logic — they can reverse it, redistribute it, or use it without paying.

This flips that model:

- The **exe** is a dumb shell. It handles auth, GUI, and communication. It contains no product logic.
- The **logic** lives on the server as a DLL. It's never written to disk on the client.
- On login, the server authenticates the user (with credentials + hardware fingerprint), then streams the DLL directly into the exe's own memory.
- The exe calls into the loaded blob via a function table. The blob does whatever the product actually does.

The result: the logic only exists in memory, on machines that have authenticated. No file on disk, no module in the OS loader's list, no persistent artifact.

---

## Why the DLL has to be CRT-free

When `LoadLibrary` loads a DLL normally, Windows runs `DllMain` and the CRT init code sets up the heap, initialises static objects, and calls global constructors. None of that happens here — we're manually mapping the DLL into a `VirtualAlloc`'d region and jumping straight to the entry point ourselves. The OS loader is never involved.

If the blob depends on the CRT, it will crash: there's no CRT heap, no static initialisation, no exception unwinding setup.

The solution is to strip the CRT entirely and write the blob like firmware:

```cpp
#pragma comment(linker, "/ENTRY:dll_entry_stub")
#pragma comment(linker, "/NODEFAULTLIB")

// floating point ops require this symbol — CRT normally provides it
int _fltused = 1;
```

Practically, this means:
- No `malloc`/`new` — use `HeapAlloc`/`VirtualAlloc` directly, or avoid allocation
- No `printf`/`sprintf`/`std::string` — anything touching the CRT heap is off-limits
- No global objects with constructors
- No C++ exceptions (SEH still works)
- No standard library

Instead of importing host functions through the IAT (which would require the CRT and a normal load), the blob gets everything it needs through a single pointer passed at entry:

```cpp
struct api_table {
    void (*print)(const char*);
    dll_render_func*    dll_render_callback;
    dll_settings_func*  dll_settings_callback;
};

void __stdcall dll_entry(api_table* api) {
    // register callbacks, store api pointer, done
    *api->dll_render_callback   = my_render_func;
    *api->dll_settings_callback = my_settings_func;
}
```

The host calls `dll_entry` once after mapping. After that, it drives the blob by calling the function pointers the blob registered. No imports, no loader, no runtime.

---

## How the server prepares the blob

The server can't just send the raw DLL — it wouldn't work at an arbitrary address. Before streaming, `server_processor` rewrites the image for the exact memory address the client allocated:

1. **Relocations** — compute `delta = client_base - image_base` and patch every absolute pointer in the `.reloc` section. The blob arrives position-correct.
2. **Import extraction** — instead of leaving a normal IAT, the server zeroes all IAT slots and records `(module, function, rva)` tuples. These are sent to the client first, which resolves them with `GetProcAddress` and patches the slots directly. The server has no way to know what addresses functions live at on the client due to ASLR.
3. **Header sanitisation** — debug directory zeroed, bound imports cleared, DOS stub gap zeroed. Less to look at in memory.

The handshake:

```
Client                           Server
  |--- INJECT (software id) ----->|
  |<-- image size ----------------|
  |--- allocated base address --->|
  |<-- import list (n entries) ---|   module + function + rva to patch
  |--- imports resolved (ack) --->|
  |<-- image chunks --------------|
  [call dll_entry with api_table]
```

---

## What the exe gains

- **Logic updates** are server-side. Redistribute nothing.
- **Per-user delivery** — the server knows who authenticated, can deliver different blobs to different users or roles.
- **Hardware locking** — HWID (CPU, GPU, HDD serial, MAC, BIOS serial) is collected and sent at login. The server decides whether to deliver anything.
- **No artifact on disk** — the blob is `VirtualAlloc`'d, used, and released. It never touches the filesystem.

---

## Project structure

```
loader/
  client/         ImGui + DX11 GUI, injection logic, HWID collection
  server/         TLS server, PE processor, per-client handler threads
  example-dll/    Minimal CRT-free DLL template
```

Communication is TLS (OpenSSL) over port 4443 with fixed 4096-byte packets.
