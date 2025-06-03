extern "C" {
    typedef void(__stdcall* dll_render_func)();

    // use your existing api_table structure
    struct api_table {
        void (*print)(const char*);
        void (*sleep)(unsigned long milliseconds);
        unsigned long (*get_current_process_id)();
        void* (*virtual_alloc)(void* address, unsigned long size, unsigned long alloc_type, unsigned long protect);
        int (*virtual_free)(void* address, unsigned long size, unsigned long free_type);
        void* (*get_module_handle)(const char* module_name);
        void* (*get_proc_address)(void* module, const char* proc_name);

        // imgui functions
        int (*imgui_begin)(const char* name, int* p_open, int flags);
        void (*imgui_end)();
        void (*imgui_text)(const char* text);
        int (*imgui_button)(const char* label, float width, float height);
        int (*imgui_checkbox)(const char* label, int* v);
        int (*imgui_slider_float)(const char* label, float* v, float v_min, float v_max, const char* format);
        int (*imgui_combo)(const char* label, int* current_item, const char* items_separated_by_zeros, int popup_max_height_in_items);
        void (*imgui_separator)();
        void (*imgui_spacing)();
        void (*imgui_same_line)(float offset_from_start_x, float spacing);

        dll_render_func* dll_render_callback;
    };

    // required for floating point operations without crt
    int _fltused = 1;

    static api_table* g_api = 0;
    static int button_click_count = 0;

    void __stdcall dll_render_function() {
        if (!g_api) return;

        if (g_api->imgui_begin && g_api->imgui_end && g_api->imgui_text) {
            if (g_api->imgui_begin("injected dll interface", 0, 0)) {
                g_api->imgui_text("hello from injected dll!");
                g_api->imgui_text("your injection system is working perfectly");

                if (g_api->imgui_separator) {
                    g_api->imgui_separator();
                }

                if (g_api->imgui_button && g_api->imgui_button("test button", 120, 30)) {
                    button_click_count++;
                    if (g_api->print) {
                        g_api->print("button clicked from dll!");
                    }
                }

                if (button_click_count > 0) {
                    static char click_msg[64];
                    click_msg[0] = 'c'; click_msg[1] = 'l'; click_msg[2] = 'i'; click_msg[3] = 'c';
                    click_msg[4] = 'k'; click_msg[5] = 's'; click_msg[6] = ':'; click_msg[7] = ' ';

                    if (button_click_count < 10) {
                        click_msg[8] = '0' + button_click_count;
                        click_msg[9] = 0;
                    }
                    else {
                        click_msg[8] = '1';
                        click_msg[9] = '0';
                        click_msg[10] = '+';
                        click_msg[11] = 0;
                    }

                    g_api->imgui_text(click_msg);
                }

                g_api->imgui_end();
            }
        }
    }

    __declspec(dllexport) void __stdcall dll_entry(api_table* api) {
        if (!api) return;

        g_api = api;
        button_click_count = 0;

        if (g_api->print) {
            g_api->print("simple dll loaded successfully");
        }

        if (g_api->dll_render_callback) {
            *(g_api->dll_render_callback) = dll_render_function;
            if (g_api->print) {
                g_api->print("dll callback set - ready for gui transfer");
            }
        }
    }

    void __stdcall dll_entry_stub() {
        return;
    }
}

#pragma comment(linker, "/ENTRY:dll_entry_stub")
#pragma comment(linker, "/NODEFAULTLIB")