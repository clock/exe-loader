#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include "gui.hpp"
#include "api.hpp"
#include "imgui/imgui.h"
#include "imgui/backends/imgui_impl_win32.h"
#include "imgui/backends/imgui_impl_dx11.h"
#include <d3d11.h>
#include <tchar.h>
#include <cstring>
#include <excpt.h>
#include "pretty_print.hpp"

// gui.cpp

// global directx variables
static ID3D11Device* g_pd3d_device = nullptr;
static ID3D11DeviceContext* g_pd3d_device_context = nullptr;
static IDXGISwapChain* g_swap_chain = nullptr;
static ID3D11RenderTargetView* g_main_render_target_view = nullptr;
static HWND g_hwnd = nullptr;

// global gui instance for wndproc access
static gui* g_gui_instance = nullptr;

// forward declarations
bool create_device_d3d(HWND hwnd);
void cleanup_device_d3d();
void create_render_target();
void cleanup_render_target();
LRESULT WINAPI wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

gui::gui() : m_initialized(false), m_should_close(false), m_current_state(GUI_STATE_LOGIN),
m_auth_in_progress(false), m_selected_software(-1), m_injection_in_progress(false),
m_dll_module_base(nullptr), m_dll_loaded(false) {
    memset(m_username, 0, sizeof(m_username));
    memset(m_password, 0, sizeof(m_password));

    memset(&m_current_settings, 0, sizeof(m_current_settings));

    // initialize default settings
    m_current_settings.aimbot_fov = 60.0f;
    m_current_settings.aimbot_smoothness = 5.0f;
    m_current_settings.aimbot_target = 0; // head
    m_current_settings.aimbot_visible_only = true;

    m_current_settings.esp_distance = 500.0f;
    m_current_settings.esp_mode = 2; // both
    m_current_settings.esp_box_color[0] = 1.0f; // red
    m_current_settings.esp_box_color[1] = 0.0f; // green  
    m_current_settings.esp_box_color[2] = 0.0f; // blue
    m_current_settings.esp_skeleton_color[0] = 0.0f; // red
    m_current_settings.esp_skeleton_color[1] = 1.0f; // green
    m_current_settings.esp_skeleton_color[2] = 0.0f; // blue
    m_current_settings.esp_show_names = true;
    m_current_settings.esp_show_health = true;
    m_current_settings.esp_show_distance = false;

    m_current_settings.speed_multiplier = 1.5f;
    m_current_settings.auto_fire_delay = 50;
    m_current_settings.fov_changer = 90.0f;
}

gui::~gui() {
    cleanup();
}

void gui::render_software_menu() {
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImGui::GetMainViewport()->Size);

    if (ImGui::Begin("software control", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar)) {
        ImVec2 window_size = ImGui::GetWindowSize();

        // create scrollable area for all settings
        ImGui::SetCursorPosX(50);
        ImGui::SetCursorPosY(50);
        ImGui::BeginChild("settings_scroll", ImVec2(window_size.x - 100, window_size.y - 150), true);

        bool settings_changed = false;

        // main features section
        ImGui::Text("main features");
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::Checkbox("aimbot", &m_current_settings.aimbot_enabled)) settings_changed = true;
        if (ImGui::Checkbox("esp", &m_current_settings.esp_enabled)) settings_changed = true;
        if (ImGui::Checkbox("no recoil", &m_current_settings.no_recoil)) settings_changed = true;
        if (ImGui::Checkbox("speed hack", &m_current_settings.speed_hack)) settings_changed = true;
        if (ImGui::Checkbox("auto fire", &m_current_settings.auto_fire)) settings_changed = true;
        if (ImGui::Checkbox("bhop", &m_current_settings.bhop_enabled)) settings_changed = true;
        if (ImGui::Checkbox("remove flash", &m_current_settings.remove_flash)) settings_changed = true;

        ImGui::Spacing();
        ImGui::Spacing();

        // aimbot settings section
        ImGui::Text("aimbot settings");
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::SliderFloat("fov", &m_current_settings.aimbot_fov, 1.0f, 180.0f, "%.1f")) settings_changed = true;
        if (ImGui::SliderFloat("smoothness", &m_current_settings.aimbot_smoothness, 0.1f, 20.0f, "%.1f")) settings_changed = true;

        const char* target_options[] = { "head", "chest", "body" };
        if (ImGui::Combo("target", &m_current_settings.aimbot_target, target_options, 3)) settings_changed = true;

        if (ImGui::Checkbox("visible only", &m_current_settings.aimbot_visible_only)) settings_changed = true;

        ImGui::Spacing();
        ImGui::Spacing();

        // esp settings section  
        ImGui::Text("esp settings");
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::SliderFloat("distance", &m_current_settings.esp_distance, 10.0f, 1000.0f, "%.0f")) settings_changed = true;

        const char* esp_modes[] = { "box only", "skeleton only", "both" };
        if (ImGui::Combo("mode", &m_current_settings.esp_mode, esp_modes, 3)) settings_changed = true;

        if (ImGui::ColorEdit3("box color", m_current_settings.esp_box_color)) settings_changed = true;
        if (ImGui::ColorEdit3("skeleton color", m_current_settings.esp_skeleton_color)) settings_changed = true;

        if (ImGui::Checkbox("show names", &m_current_settings.esp_show_names)) settings_changed = true;
        if (ImGui::Checkbox("show health", &m_current_settings.esp_show_health)) settings_changed = true;
        if (ImGui::Checkbox("show distance", &m_current_settings.esp_show_distance)) settings_changed = true;

        ImGui::Spacing();
        ImGui::Spacing();

        // misc settings section
        ImGui::Text("misc settings");
        ImGui::Separator();
        ImGui::Spacing();

        if (ImGui::SliderFloat("speed multiplier", &m_current_settings.speed_multiplier, 1.0f, 10.0f, "%.1fx")) settings_changed = true;
        if (ImGui::SliderInt("auto fire delay", &m_current_settings.auto_fire_delay, 1, 500, "%d ms")) settings_changed = true;
        if (ImGui::SliderFloat("fov changer", &m_current_settings.fov_changer, 60.0f, 150.0f, "%.0f")) settings_changed = true;

        ImGui::EndChild();

        // send settings to dll if anything changed
        if (settings_changed) send_settings_to_dll();

        // bottom buttons
        ImGui::SetCursorPosX((window_size.x - 200) * 0.5f);
        ImGui::SetCursorPosY(window_size.y - 80);

        if (ImGui::Button("back to selection", ImVec2(200, 30)))
            m_current_state = GUI_STATE_SOFTWARE_SELECT;

        ImGui::Spacing();
        if (!m_status_message.empty()) {
            ImGui::SetCursorPosX((window_size.x - ImGui::CalcTextSize(m_status_message.c_str()).x) * 0.5f);
            ImGui::TextColored(ImVec4(0.8f, 0.8f, 0.8f, 1.0f), "%s", m_status_message.c_str());
        }
    }
    ImGui::End();
}

void gui::send_settings_to_dll() {
    if (!m_dll_loaded) {
        printf("no dll loaded, skipping settings send\n");
        return;
    }

    // validate pointer before calling
    if (g_dll_settings_callback && (uintptr_t)g_dll_settings_callback > 0x10000) {
        try {
            g_dll_settings_callback(&m_current_settings);
            printf("settings sent to dll\n");
        }
        catch (...) {
            printf("exception calling dll, pointer corrupted, reinitializing...\n");
            reinitialize_dll_api();
            // try again after reinitialization
            if (g_dll_settings_callback && (uintptr_t)g_dll_settings_callback > 0x10000) {
                g_dll_settings_callback(&m_current_settings);
                printf("settings sent to dll after reinitialization\n");
            }
        }
    }
    else {
        printf("dll settings callback invalid (0x%llx), reinitializing...\n", (uintptr_t)g_dll_settings_callback);
        reinitialize_dll_api();
        // try again after reinitialization
        if (g_dll_settings_callback && (uintptr_t)g_dll_settings_callback > 0x10000) {
            g_dll_settings_callback(&m_current_settings);
            printf("settings sent to dll after reinitialization\n");
        }
    }
}

void gui::reinitialize_dll_api() {
    if (!m_dll_loaded || !m_dll_module_base) {
        printf("no dll loaded for reinitialization\n");
        return;
    }

    printf("reinitializing dll api after device restore...\n");
    printf("current pointers before reset: render=0x%llx, settings=0x%llx\n",
        (uintptr_t)g_dll_render_func, (uintptr_t)g_dll_settings_callback);

    // reset global pointers first
    g_dll_render_func = nullptr;
    g_dll_settings_callback = nullptr;

    try {
        // find dll_entry function again
        typedef void(__stdcall* dll_entry_stub)(api_table*);

        IMAGE_DOS_HEADER* dos_header = reinterpret_cast<IMAGE_DOS_HEADER*>(m_dll_module_base);
        if (dos_header->e_magic != IMAGE_DOS_SIGNATURE) {
            printf("invalid DOS header, dll module corrupted\n");
            return;
        }

        IMAGE_NT_HEADERS64* nt_headers = reinterpret_cast<IMAGE_NT_HEADERS64*>(
            reinterpret_cast<uint8_t*>(m_dll_module_base) + dos_header->e_lfanew);

        if (nt_headers->Signature != IMAGE_NT_SIGNATURE) {
            printf("invalid NT header, dll module corrupted\n");
            return;
        }

        IMAGE_DATA_DIRECTORY& export_dir = nt_headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];

        if (export_dir.Size > 0) {
            IMAGE_EXPORT_DIRECTORY* export_table = reinterpret_cast<IMAGE_EXPORT_DIRECTORY*>(
                reinterpret_cast<uint8_t*>(m_dll_module_base) + export_dir.VirtualAddress);

            uint32_t* name_ptrs = reinterpret_cast<uint32_t*>(
                reinterpret_cast<uint8_t*>(m_dll_module_base) + export_table->AddressOfNames);
            uint32_t* func_ptrs = reinterpret_cast<uint32_t*>(
                reinterpret_cast<uint8_t*>(m_dll_module_base) + export_table->AddressOfFunctions);
            uint16_t* ordinals = reinterpret_cast<uint16_t*>(
                reinterpret_cast<uint8_t*>(m_dll_module_base) + export_table->AddressOfNameOrdinals);

            for (uint32_t i = 0; i < export_table->NumberOfNames; i++) {
                const char* func_name = reinterpret_cast<const char*>(
                    reinterpret_cast<uint8_t*>(m_dll_module_base) + name_ptrs[i]);

                if (strcmp(func_name, "dll_entry") == 0) {
                    uint32_t func_rva = func_ptrs[ordinals[i]];
                    dll_entry_stub entry_func = reinterpret_cast<dll_entry_stub>(
                        reinterpret_cast<uint8_t*>(m_dll_module_base) + func_rva);

                    printf("found dll_entry at 0x%llx, calling...\n", (uintptr_t)entry_func);

                    // recreate api table and reinitialize
                    api_table api = create_dll_api();
                    entry_func(&api);

                    printf("dll api reinitialized successfully\n");
                    printf("new pointers after reset: render=0x%llx, settings=0x%llx\n",
                        (uintptr_t)g_dll_render_func, (uintptr_t)g_dll_settings_callback);

                    // resend current settings to dll
                    if (g_dll_settings_callback && (uintptr_t)g_dll_settings_callback > 0x10000) {
                        g_dll_settings_callback(&m_current_settings);
                        printf("current settings resent to dll\n");
                    }

                    return;
                }
            }
        }

        printf("dll_entry function not found during reinitialization\n");
    }
    catch (...) {
        printf("exception during dll reinitialization\n");
        g_dll_render_func = nullptr;
        g_dll_settings_callback = nullptr;
    }
}

bool gui::init() {
    // set global instance for wndproc access
    g_gui_instance = this;

    // create window class
    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, wnd_proc, 0L, 0L, GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr, L"client_loader", nullptr };
    RegisterClassExW(&wc);

    // create window
    g_hwnd = CreateWindowW(wc.lpszClassName, L"Client Loader", WS_OVERLAPPEDWINDOW, 100, 100, 800, 600, nullptr, nullptr, wc.hInstance, nullptr);

    // initialize directx
    if (!create_device_d3d(g_hwnd)) {
        cleanup_device_d3d();
        UnregisterClassW(wc.lpszClassName, wc.hInstance);
        return false;
    }

    // show window
    ShowWindow(g_hwnd, SW_SHOWDEFAULT);
    UpdateWindow(g_hwnd);

    // setup imgui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    ImGui::StyleColorsDark();

    // setup platform/renderer backends
    ImGui_ImplWin32_Init(g_hwnd);
    ImGui_ImplDX11_Init(g_pd3d_device, g_pd3d_device_context);

    m_initialized = true;
    return true;
}

void gui::cleanup() {
    if (!m_initialized) return;

    // clear global instance
    g_gui_instance = nullptr;

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    cleanup_device_d3d();
    DestroyWindow(g_hwnd);
    UnregisterClassW(L"client_loader", GetModuleHandle(nullptr));

    m_initialized = false;
}

bool gui::is_directx_ready() {
    if (!g_pd3d_device || !g_pd3d_device_context || !g_swap_chain || !g_main_render_target_view) {
        printf("DirectX components missing\n");
        return false;
    }

    HRESULT device_state = g_pd3d_device->GetDeviceRemovedReason();
    if (FAILED(device_state)) {
        printf("DirectX device removed, reason: 0x%08X\n", device_state);
        return false;
    }

    return true;
}

bool gui::recreate_render_target() {
    if (!g_swap_chain || !g_pd3d_device) return false;

    // cleanup old render target
    if (g_main_render_target_view) {
        g_main_render_target_view->Release();
        g_main_render_target_view = nullptr;
    }

    // get back buffer and create new render target
    ID3D11Texture2D* back_buffer = nullptr;
    if (SUCCEEDED(g_swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer)))) {
        g_pd3d_device->CreateRenderTargetView(back_buffer, nullptr, &g_main_render_target_view);
        back_buffer->Release();
        return g_main_render_target_view != nullptr;
    }
    return false;
}

void gui::render() {
    if (!m_initialized) return;

    if (!g_pd3d_device || !g_pd3d_device_context || !g_swap_chain) {
        printf("DirectX components missing, skipping frame\n");
        return;
    }

    if (!g_main_render_target_view) {
        printf("render target missing, recreating...\n");
        if (!recreate_render_target()) {
            printf("failed to recreate render target\n");
            return;
        }
    }

    // check device state
    HRESULT device_state = g_pd3d_device->GetDeviceRemovedReason();
    if (FAILED(device_state)) {
        printf("DirectX device lost, trying to recreate render target\n");
        if (recreate_render_target()) {
            printf("render target recreated, reinitializing dll...\n");
            reinitialize_dll_api();
        }
        return;
    }

    // imgui frame setup
    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    // render based on current state
    switch (m_current_state) {
    case GUI_STATE_LOGIN:
        render_login();
        break;
    case GUI_STATE_SOFTWARE_SELECT:
        render_software_selection();
        break;
    case GUI_SOFTWARE_MENU:
        render_software_menu();
        break;
    }

    // imgui rendering
    ImGui::Render();

    // final safety check before DirectX operations
    if (!g_pd3d_device_context || !g_main_render_target_view || !g_swap_chain) {
        return;
    }

    const float clear_color[4] = { 0.1f, 0.1f, 0.1f, 1.0f };
    g_pd3d_device_context->OMSetRenderTargets(1, &g_main_render_target_view, nullptr);
    g_pd3d_device_context->ClearRenderTargetView(g_main_render_target_view, clear_color);

    ImDrawData* draw_data = ImGui::GetDrawData();
    if (draw_data && draw_data->Valid) {
        ImGui_ImplDX11_RenderDrawData(draw_data);
    }

    // present with error handling
    HRESULT hr = g_swap_chain->Present(1, 0);
    if (FAILED(hr)) {
        printf("Present failed, will recreate render target next frame\n");
        if (g_main_render_target_view) {
            g_main_render_target_view->Release();
            g_main_render_target_view = nullptr;
        }
    }
}

// add this fallback function for when dll is not loaded
void gui::render_dll_fallback() {
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImGui::GetMainViewport()->Size);
    if (ImGui::Begin("dll control", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar)) {
        ImVec2 window_size = ImGui::GetWindowSize();
        ImGui::SetCursorPosX((window_size.x - 200) * 0.5f);
        ImGui::SetCursorPosY((window_size.y - 50) * 0.5f);

        ImGui::Text("dll not loaded or failed");
        if (ImGui::Button("back", ImVec2(100, 30)))
            m_current_state = GUI_STATE_SOFTWARE_SELECT;
    }
    ImGui::End();
}

void gui::render_login() {
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImGui::GetMainViewport()->Size);

    if (ImGui::Begin("Login", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar)) {
        // center the login form
        ImVec2 window_size = ImGui::GetWindowSize();
        ImGui::SetCursorPosX((window_size.x - 300) * 0.5f);
        ImGui::SetCursorPosY((window_size.y - 200) * 0.5f);

        ImGui::BeginGroup();

        ImGui::Text("Client Authentication");
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::Text("Username:");
        ImGui::SetNextItemWidth(300);
        ImGui::InputText("##username", m_username, sizeof(m_username));

        ImGui::Text("Password:");
        ImGui::SetNextItemWidth(300);
        ImGui::InputText("##password", m_password, sizeof(m_password), ImGuiInputTextFlags_Password);

        ImGui::Spacing();

        if (ImGui::Button("Login", ImVec2(300, 30))) {
            if (!m_auth_in_progress && m_auth_callback) {
                m_auth_in_progress = true;
                m_status_message = "authenticating...";

                auth_result result = m_auth_callback(std::string(m_username), std::string(m_password));

                if (result.success) {
                    m_auth_result = result;
                    m_current_state = GUI_STATE_SOFTWARE_SELECT;
                    m_status_message = "authentication successful";
                }
                else {
                    m_status_message = "authentication failed";
                }

                m_auth_in_progress = false;
            }
        }

        ImGui::Spacing();
        if (!m_status_message.empty())
            ImGui::TextColored(ImVec4(0.8f, 0.8f, 0.8f, 1.0f), "%s", m_status_message.c_str());

        ImGui::EndGroup();
    }
    ImGui::End();
}

void gui::render_software_selection() {
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImGui::GetMainViewport()->Size);

    if (ImGui::Begin("Software Selection", nullptr, ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar)) {
        ImVec2 window_size = ImGui::GetWindowSize();
        ImGui::SetCursorPosX((window_size.x - 400) * 0.5f);
        ImGui::SetCursorPosY((window_size.y - 300) * 0.5f);

        ImGui::BeginGroup();

        ImGui::Text("Available Software");
        ImGui::Separator();
        ImGui::Spacing();

        // software list
        for (int i = 0; i < (int)m_auth_result.software_list.size(); i++) {
            const auto& software = m_auth_result.software_list[i];

            char label[256];
            sprintf_s(label, "%s (%s)", software.name.c_str(), software.timestamp.c_str());

            if (ImGui::Selectable(label, m_selected_software == i))
                m_selected_software = i;
        }

        ImGui::Spacing();

        if (ImGui::Button("Inject Selected", ImVec2(200, 30))) {
            if (m_selected_software >= 0 && !m_injection_in_progress && m_injection_callback) {
                m_injection_in_progress = true;
                m_status_message = "injecting...";

                bool success = m_injection_callback(m_selected_software, m_auth_result.software_list);
                if (success) {
                    m_status_message = "injection successful";
                    gui::switch_to_software();
                }
                else {
                    m_status_message = "injection failed";
                }

                m_injection_in_progress = false;
            }
        }

        ImGui::Spacing();
        if (!m_status_message.empty())
            ImGui::TextColored(ImVec4(0.8f, 0.8f, 0.8f, 1.0f), "%s", m_status_message.c_str());

        ImGui::EndGroup();
    }
    ImGui::End();
}

void gui::set_auth_callback(std::function<auth_result(const std::string&, const std::string&)> callback) {
    m_auth_callback = callback;
}

void gui::set_injection_callback(std::function<bool(int, const std::vector<software_info>&)> callback) {
    m_injection_callback = callback;
}

void gui::switch_to_software() {
    m_current_state = GUI_SOFTWARE_MENU;
    m_status_message = "software menu";
}

void gui::set_status_message(const std::string& message) {
    m_status_message = message;
}

void gui::set_dll_module(void* module_base) {
    m_dll_module_base = module_base;
    m_dll_loaded = (module_base != nullptr);
    printf("gui: dll module tracked for reinitialization: 0x%llx (loaded=%s)\n",
        (uintptr_t)module_base, m_dll_loaded ? "true" : "false");
}

gui_state gui::get_current_state() const {
    return m_current_state;
}

// directx helper functions
bool create_device_d3d(HWND hwnd) {
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT create_device_flags = 0;
    D3D_FEATURE_LEVEL feature_level;
    const D3D_FEATURE_LEVEL feature_level_array[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, create_device_flags,
        feature_level_array, 2, D3D11_SDK_VERSION, &sd, &g_swap_chain, &g_pd3d_device, &feature_level, &g_pd3d_device_context);

    if (res == DXGI_ERROR_UNSUPPORTED) {
        res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, create_device_flags,
            feature_level_array, 2, D3D11_SDK_VERSION, &sd, &g_swap_chain, &g_pd3d_device, &feature_level, &g_pd3d_device_context);
    }

    if (res != S_OK) return false;

    create_render_target();
    return true;
}

void cleanup_device_d3d() {
    cleanup_render_target();
    if (g_swap_chain) { g_swap_chain->Release(); g_swap_chain = nullptr; }
    if (g_pd3d_device_context) { g_pd3d_device_context->Release(); g_pd3d_device_context = nullptr; }
    if (g_pd3d_device) { g_pd3d_device->Release(); g_pd3d_device = nullptr; }
}

void create_render_target() {
    ID3D11Texture2D* back_buffer;
    g_swap_chain->GetBuffer(0, IID_PPV_ARGS(&back_buffer));
    g_pd3d_device->CreateRenderTargetView(back_buffer, nullptr, &g_main_render_target_view);
    back_buffer->Release();
}

void cleanup_render_target() {
    if (g_main_render_target_view) { g_main_render_target_view->Release(); g_main_render_target_view = nullptr; }
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

LRESULT WINAPI wnd_proc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wparam, lparam))
        return true;

    switch (msg) {
    case WM_ENTERSIZEMOVE:
        printf("window resize/move started\n");
        return 0;

    case WM_EXITSIZEMOVE:
        printf("window resize/move ended, checking device state\n");
        if (g_gui_instance && g_gui_instance->is_dll_loaded()) {
            // check if dll callbacks are still valid
            if (!g_dll_settings_callback || (uintptr_t)g_dll_settings_callback <= 0x10000) {
                printf("dll callback invalid after resize, reinitializing...\n");
                g_gui_instance->reinitialize_dll_api();
            }
        }
        return 0;

    case WM_ACTIVATE:
        if (LOWORD(wparam) != WA_INACTIVE) {
            printf("window activated (alt-tab back)\n");
            if (g_gui_instance && g_gui_instance->is_dll_loaded()) {
                printf("checking dll callbacks after alt-tab...\n");
                // always reinitialize after alt-tab since pointers can become corrupted
                if (!g_dll_settings_callback || (uintptr_t)g_dll_settings_callback <= 0x10000) {
                    printf("dll callback invalid/lost during alt-tab, reinitializing...\n");
                    g_gui_instance->reinitialize_dll_api();
                }
                else {
                    g_gui_instance->reinitialize_dll_api();
                    printf("dll callbacks appear valid (0x%llx)\n", (uintptr_t)g_dll_settings_callback);
                }
            }
        }
        else {
            printf("window deactivated (alt-tab away)\n");
        }
        return 0;

    case WM_SIZE:
        if (wparam != SIZE_MINIMIZED && g_gui_instance && g_gui_instance->is_dll_loaded()) {
            printf("window resized\n");
            // check if we need to reinitialize dll after resize
            if (!g_dll_settings_callback || (uintptr_t)g_dll_settings_callback <= 0x10000) {
                printf("dll callback invalid after size change, reinitializing...\n");
                g_gui_instance->reinitialize_dll_api();
            }
        }
        return 0;
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;

    default:
        return DefWindowProc(hwnd, msg, wparam, lparam);
    }
}