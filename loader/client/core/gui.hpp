#pragma once
#include <windows.h>
#include <string>
#include <vector>
#include <functional>
#include "api.hpp"

enum gui_state {
    GUI_STATE_LOGIN,
    GUI_STATE_SOFTWARE_SELECT,
    GUI_SOFTWARE_MENU
};

struct software_info {
    std::string name;
    std::string timestamp;
    int id;
};

struct auth_result {
    bool success;
    std::vector<software_info> software_list;
    std::string token;
    int role;
};

class gui {
public:
    gui();
    ~gui();
    bool init();
    void cleanup();
    void render();

    // callback setters
    void set_auth_callback(std::function<auth_result(const std::string&, const std::string&)> callback);
    void set_injection_callback(std::function<bool(int, const std::vector<software_info>&)> callback);

    // utility functions
    void switch_to_software();
    void set_status_message(const std::string& message);
    void set_dll_module(void* module_base);
    bool is_dll_loaded() const { return m_dll_loaded; }
    gui_state get_current_state() const;

    // directx helpers
    bool is_directx_ready();
    bool recreate_render_target();
    void reinitialize_dll_api();

private:
    // state variables
    bool m_initialized;
    bool m_should_close;
    gui_state m_current_state;

    // auth variables
    char m_username[256];
    char m_password[256];
    bool m_auth_in_progress;
    auth_result m_auth_result;

    // software selection variables
    int m_selected_software;
    bool m_injection_in_progress;

    // settings variables
    dll_settings m_current_settings;

    // status message
    std::string m_status_message;

    // callbacks
    std::function<auth_result(const std::string&, const std::string&)> m_auth_callback;
    std::function<bool(int, const std::vector<software_info>&)> m_injection_callback;

    // dll reinitialization
    void* m_dll_module_base;
    bool m_dll_loaded;

    // render functions
    void render_login();
    void render_software_selection();
    void render_software_menu();
    void render_dll_fallback();

    // settings functions
    void send_settings_to_dll();
};