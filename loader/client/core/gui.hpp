#pragma once
#include <string>
#include <vector>
#include <functional>

struct software_info {
    uint8_t id;
    std::string name;
    std::string timestamp;
};

struct auth_result {
    bool success = false;
    uint8_t role = 0;
    std::vector<software_info> software_list;
};

enum gui_state {
    GUI_STATE_LOGIN,
    GUI_STATE_SOFTWARE_SELECT,
    GUI_STATE_DLL_CONTROL
};

class gui {
private:
    bool m_initialized;
    bool m_should_close;
    gui_state m_current_state;

    // login state
    char m_username[256];
    char m_password[256];
    bool m_auth_in_progress;
    std::string m_status_message;

    // software selection state
    auth_result m_auth_result;
    int m_selected_software;
    bool m_injection_in_progress;

    // callbacks
    std::function<auth_result(const std::string&, const std::string&)> m_auth_callback;
    std::function<bool(int, const std::vector<software_info>&)> m_injection_callback;

    void render_login();
    void render_software_selection();

public:
    gui();
    ~gui();

    bool init();
    void cleanup();
    void render();
    bool recreate_render_target();
    bool is_directx_ready();
    void render_dll_fallback();
    bool should_close() const;

    void set_auth_callback(std::function<auth_result(const std::string&, const std::string&)> callback);
    void set_injection_callback(std::function<bool(int, const std::vector<software_info>&)> callback);

    // dll control functions
    void transfer_control_to_dll();
    void set_status_message(const std::string& message);
    gui_state get_current_state() const;
};