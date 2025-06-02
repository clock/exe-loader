/*
    - Runtime Library:                   [Leave blank or use /MT only if needed]
    - Basic Runtime Checks:              Default or None (/RTC-)
    - Buffer Security Check:            No (/GS-)
    
    - /Zl                               (Omit default CRT library startup code)

    - Ignore All Default Libraries:     Yes (/NODEFAULTLIB)
    
    - Entry Point:                      dll_entry_stub   (or your own stub)
    
    #pragma comment(linker, "/NODEFAULTLIB")         // Disable default CRT libs
    #pragma comment(linker, "/ENTRY:dll_entry_stub") // Use your custom entry point
*/

extern "C" {
    struct api_table {
        void (*log_fn)(const char*);
    };

    __declspec(dllexport)
        void dll_entry(api_table* api) {
        if (api && api->log_fn) {
            api->log_fn("hello from memory-loaded dll");
        }
    }

    // once again not needed because we are using the NOENTRY linker option
    void __stdcall dll_entry_stub() {
        return;
    }
}

#pragma comment(linker, "/ENTRY:dll_entry_stub")
#pragma comment(linker, "/NODEFAULTLIB")
#pragma comment(linker, "/NOENTRY") // either use this or dummy stub, doing both cause like why not
#pragma comment(linker, "/MERGE:.rdata=.text")
