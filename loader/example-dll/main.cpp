extern "C" {
    typedef void(__stdcall* dll_render_func)();
    typedef void(__stdcall* dll_settings_func)(const void*);

    // settings struct must match exactly with api.hpp
    struct dll_settings {
        // basic toggles
        bool aimbot_enabled;
        bool esp_enabled;
        bool no_recoil;
        bool speed_hack;
        bool auto_fire;

        // aimbot settings
        float aimbot_fov;
        float aimbot_smoothness;
        int aimbot_target; // 0=head, 1=chest, 2=body
        bool aimbot_visible_only;

        // esp settings
        float esp_distance;
        int esp_mode; // 0=box, 1=skeleton, 2=both
        float esp_box_color[3]; // rgb 0-1
        float esp_skeleton_color[3]; // rgb 0-1
        bool esp_show_names;
        bool esp_show_health;
        bool esp_show_distance;

        // misc settings
        float speed_multiplier;
        int auto_fire_delay; // ms
        bool bhop_enabled;
        float fov_changer;
        bool remove_flash;
    };

    struct api_table {
        void (*print)(const char*);
        dll_render_func* dll_render_callback;
        dll_settings_func* dll_settings_callback;
    };

    // required for floating point operations without crt
    int _fltused = 1;

    static api_table* g_api = 0;
    static dll_settings g_current_settings = { 0 };

    void __stdcall dll_callback() {
        if (!g_api) return;
        // your render logic here
    }

    void print_settings_summary() {
        if (!g_api || !g_api->print) return;

        // main features
        g_api->print("=== main features ===");
        if (g_current_settings.aimbot_enabled) g_api->print("aimbot: enabled");
        if (g_current_settings.esp_enabled) g_api->print("esp: enabled");
        if (g_current_settings.no_recoil) g_api->print("no recoil: enabled");
        if (g_current_settings.speed_hack) g_api->print("speed hack: enabled");
        if (g_current_settings.auto_fire) g_api->print("auto fire: enabled");
        if (g_current_settings.bhop_enabled) g_api->print("bhop: enabled");
        if (g_current_settings.remove_flash) g_api->print("remove flash: enabled");

        // aimbot details
        if (g_current_settings.aimbot_enabled) {
            g_api->print("=== aimbot config ===");
            // cant use printf in no-crt, so just basic info
            if (g_current_settings.aimbot_fov > 100.0f) g_api->print("fov: high");
            else if (g_current_settings.aimbot_fov > 50.0f) g_api->print("fov: medium");
            else g_api->print("fov: low");

            if (g_current_settings.aimbot_target == 0) g_api->print("target: head");
            else if (g_current_settings.aimbot_target == 1) g_api->print("target: chest");
            else g_api->print("target: body");

            if (g_current_settings.aimbot_visible_only) g_api->print("visible only: yes");
        }

        // esp details
        if (g_current_settings.esp_enabled) {
            g_api->print("=== esp config ===");
            if (g_current_settings.esp_mode == 0) g_api->print("mode: box only");
            else if (g_current_settings.esp_mode == 1) g_api->print("mode: skeleton only");
            else g_api->print("mode: both");

            if (g_current_settings.esp_show_names) g_api->print("names: shown");
            if (g_current_settings.esp_show_health) g_api->print("health: shown");
            if (g_current_settings.esp_show_distance) g_api->print("distance: shown");
        }

        // misc details
        g_api->print("=== misc config ===");
        if (g_current_settings.speed_hack) {
            if (g_current_settings.speed_multiplier > 5.0f) g_api->print("speed: very fast");
            else if (g_current_settings.speed_multiplier > 2.0f) g_api->print("speed: fast");
            else g_api->print("speed: normal+");
        }

        if (g_current_settings.fov_changer > 120.0f) g_api->print("fov: wide");
        else if (g_current_settings.fov_changer < 80.0f) g_api->print("fov: narrow");
    }

    void __stdcall dll_settings_received(const void* settings_ptr) {
        if (!settings_ptr || !g_api) return;

        const dll_settings* new_settings = (const dll_settings*)settings_ptr;
        g_current_settings = *new_settings;

        if (g_api->print) {
            g_api->print("settings updated");
            print_settings_summary();
        }
    }

    __declspec(dllexport) void __stdcall dll_entry(api_table* api) {
        if (!api) return;
        g_api = api;

        if (g_api->print) {
            g_api->print("advanced dll loaded successfully");
        }

        if (g_api->dll_render_callback) {
            *(g_api->dll_render_callback) = dll_callback;
            if (g_api->print) {
                g_api->print("dll callback set");
            }
        }

        if (g_api->dll_settings_callback) {
            *(g_api->dll_settings_callback) = dll_settings_received;
            if (g_api->print) {
                g_api->print("dll settings callback set");
                g_api->print("ready for advanced settings");
            }
        }

        // clear any old settings to ensure fresh state
        static bool first_init = true;
        if (!first_init && g_api->print) {
            g_api->print("dll reinitialized after device restore");
        }
        first_init = false;
    }

    void __stdcall dll_entry_stub() {
        return;
    }
}

#pragma comment(linker, "/ENTRY:dll_entry_stub")
#pragma comment(linker, "/NODEFAULTLIB")