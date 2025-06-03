#pragma once

#include <windows.h>
#include "imgui/imgui.h"
#include <cstdio>

typedef void(__stdcall* dll_render_func)();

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

// declare the global dll render function pointer
extern dll_render_func g_dll_render_func;

// wrapper function declarations
void dll_print_wrapper(const char* message);
void* dll_virtual_alloc_wrapper(void* address, unsigned long size, unsigned long alloc_type, unsigned long protect);
int dll_virtual_free_wrapper(void* address, unsigned long size, unsigned long free_type);
unsigned long dll_get_current_process_id_wrapper();
void dll_sleep_wrapper(unsigned long milliseconds);
void* dll_get_module_handle_wrapper(const char* module_name);
void* dll_get_proc_address_wrapper(void* module, const char* proc_name);

// imgui wrapper function declarations
int dll_imgui_begin_wrapper(const char* name, int* p_open, int flags);
void dll_imgui_end_wrapper();
void dll_imgui_text_wrapper(const char* text);
int dll_imgui_button_wrapper(const char* label, float width, float height);
int dll_imgui_checkbox_wrapper(const char* label, int* v);
int dll_imgui_slider_float_wrapper(const char* label, float* v, float v_min, float v_max, const char* format);
int dll_imgui_combo_wrapper(const char* label, int* current_item, const char* items_separated_by_zeros, int popup_max_height_in_items);
void dll_imgui_separator_wrapper();
void dll_imgui_spacing_wrapper();
void dll_imgui_same_line_wrapper(float offset_from_start_x, float spacing);

// api table creation function
api_table create_dll_api();

// wrapper function implementations
inline void dll_print_wrapper(const char* message) {
    printf("%s\n", message);
}

inline void* dll_virtual_alloc_wrapper(void* address, unsigned long size, unsigned long alloc_type, unsigned long protect) {
    return VirtualAlloc(address, (SIZE_T)size, (DWORD)alloc_type, (DWORD)protect);
}

inline int dll_virtual_free_wrapper(void* address, unsigned long size, unsigned long free_type) {
    return (int)VirtualFree(address, (SIZE_T)size, (DWORD)free_type);
}

inline unsigned long dll_get_current_process_id_wrapper() {
    return (unsigned long)GetCurrentProcessId();
}

inline void dll_sleep_wrapper(unsigned long milliseconds) {
    Sleep((DWORD)milliseconds);
}

inline void* dll_get_module_handle_wrapper(const char* module_name) {
    return (void*)GetModuleHandleA(module_name);
}

inline void* dll_get_proc_address_wrapper(void* module, const char* proc_name) {
    return (void*)GetProcAddress((HMODULE)module, proc_name);
}

// imgui wrapper function implementations
inline int dll_imgui_begin_wrapper(const char* name, int* p_open, int flags) {
    bool* bool_open = p_open ? (bool*)p_open : nullptr;
    return (int)ImGui::Begin(name, bool_open, (ImGuiWindowFlags)flags);
}

inline void dll_imgui_end_wrapper() {
    ImGui::End();
}

inline void dll_imgui_text_wrapper(const char* text) {
    ImGui::Text("%s", text);
}

inline int dll_imgui_button_wrapper(const char* label, float width, float height) {
    return (int)ImGui::Button(label, ImVec2(width, height));
}

inline int dll_imgui_checkbox_wrapper(const char* label, int* v) {
    bool bool_val = (*v != 0);
    bool result = ImGui::Checkbox(label, &bool_val);
    *v = bool_val ? 1 : 0;
    return result ? 1 : 0;
}

inline int dll_imgui_slider_float_wrapper(const char* label, float* v, float v_min, float v_max, const char* format) {
    const char* fmt = format ? format : "%.3f";
    return (int)ImGui::SliderFloat(label, v, v_min, v_max, fmt);
}

inline int dll_imgui_combo_wrapper(const char* label, int* current_item, const char* items_separated_by_zeros, int popup_max_height_in_items) {
    return (int)ImGui::Combo(label, current_item, items_separated_by_zeros, popup_max_height_in_items);
}

inline void dll_imgui_separator_wrapper() {
    ImGui::Separator();
}

inline void dll_imgui_spacing_wrapper() {
    ImGui::Spacing();
}

inline void dll_imgui_same_line_wrapper(float offset_from_start_x, float spacing) {
    ImGui::SameLine(offset_from_start_x, spacing);
}

inline api_table create_dll_api() {
    api_table api = { 0 };

    printf("api: creating dll api table with corrected function signatures...\n");

    api.print = dll_print_wrapper;
    api.sleep = dll_sleep_wrapper;
    api.get_current_process_id = dll_get_current_process_id_wrapper;
    api.virtual_alloc = dll_virtual_alloc_wrapper;
    api.virtual_free = dll_virtual_free_wrapper;
    api.get_module_handle = dll_get_module_handle_wrapper;
    api.get_proc_address = dll_get_proc_address_wrapper;

    printf("api: basic windows functions set with wrappers\n");

    api.imgui_begin = dll_imgui_begin_wrapper;
    api.imgui_end = dll_imgui_end_wrapper;
    api.imgui_text = dll_imgui_text_wrapper;
    api.imgui_button = dll_imgui_button_wrapper;
    api.imgui_checkbox = dll_imgui_checkbox_wrapper;
    api.imgui_slider_float = dll_imgui_slider_float_wrapper;
    api.imgui_combo = dll_imgui_combo_wrapper;
    api.imgui_separator = dll_imgui_separator_wrapper;
    api.imgui_spacing = dll_imgui_spacing_wrapper;
    api.imgui_same_line = dll_imgui_same_line_wrapper;

    printf("api: imgui function pointer check:\n");
    printf("api:   imgui_begin: %s\n", api.imgui_begin ? "SET" : "NULL");
    printf("api:   imgui_end: %s\n", api.imgui_end ? "SET" : "NULL");
    printf("api:   imgui_text: %s\n", api.imgui_text ? "SET" : "NULL");
    printf("api:   imgui_button: %s\n", api.imgui_button ? "SET" : "NULL");
    printf("api:   imgui_checkbox: %s\n", api.imgui_checkbox ? "SET" : "NULL");
    printf("api:   imgui_slider_float: %s\n", api.imgui_slider_float ? "SET" : "NULL");
    printf("api:   imgui_combo: %s\n", api.imgui_combo ? "SET" : "NULL");
    printf("api:   imgui_separator: %s\n", api.imgui_separator ? "SET" : "NULL");
    printf("api:   imgui_spacing: %s\n", api.imgui_spacing ? "SET" : "NULL");
    printf("api:   imgui_same_line: %s\n", api.imgui_same_line ? "SET" : "NULL");

    // callback pointer
    api.dll_render_callback = &g_dll_render_func;

    printf("api: dll callback pointer set to: 0x%llx\n", (uintptr_t)api.dll_render_callback);
    printf("api: api table creation complete - all signatures should match now\n");

    return api;
}