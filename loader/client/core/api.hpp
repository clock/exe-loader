#pragma once
#include <windows.h>
#include "imgui/imgui.h"
#include <cstdio>

typedef void(__stdcall* dll_render_func)();
typedef void(__stdcall* dll_settings_func)(const void*);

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

// declare the global dll function pointers
extern dll_render_func g_dll_render_func;
extern dll_settings_func g_dll_settings_callback;

// wrapper function declarations
void dll_print_wrapper(const char* message);

// api table creation function
api_table create_dll_api();

// wrapper function implementations
inline void dll_print_wrapper(const char* message) {
    printf("%s\n", message);
}

inline api_table create_dll_api() {
    api_table api = { 0 };
    printf("api: creating dll api table with corrected function signatures...\n");
    api.print = dll_print_wrapper;

    // callback pointers
    api.dll_render_callback = &g_dll_render_func;
    api.dll_settings_callback = &g_dll_settings_callback;

    printf("api: dll callback pointer set to: 0x%llx\n", (uintptr_t)api.dll_render_callback);
    printf("api: api table creation complete - all signatures should match now\n");
    return api;
}