#pragma once
#include "gui.hpp"
#include <string>

namespace client_gui {
    bool init_client();
    auth_result authenticate_user(const std::string& username, const std::string& password);
    bool handle_software_injection(int selected_index, const std::vector<software_info>& software_list, gui* app_gui);
    void cleanup_client();
    int run();
}