#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include "client_gui.hpp"
#include "gui.hpp"
#include "api.hpp"
#include "client_setup.hpp"
#include "user.hpp"
#include "packet_builder.hpp"
#include "hwid.hpp"
#include "pretty_print.hpp"
#include "api.hpp"
#include <cstring>
#include <vector>

dll_render_func g_dll_render_func = nullptr;
dll_settings_func g_dll_settings_callback = nullptr;

// forward declaration
bool handle_injection(SSL* ssl, int software_index, std::vector<uint8_t>& available_software, gui* app_gui = nullptr);

namespace client_gui {

    bool init_client() {
        pretty::init_console();
        // don't initialize ssl connection yet - do it on login
        return true;
    }

    auth_result authenticate_user(const std::string& username, const std::string& password) {
        auth_result result;
        result.success = false;

        // initialize client connection if not already done
        if (!client::ssl) {
            pretty::neutral("initializing client connection...");
            if (!client::init()) {
                pretty::warn("client initialization failed");
                return result;
            }
        }

        user current_user = { username.c_str(), password.c_str() };
        packet_builder packet;

        packet.write(current_user.get_username());
        packet.write(current_user.get_password());

        hwid system_hwid = generate_hwid();
        packet.write(system_hwid.cpu);
        packet.write(system_hwid.gpu);
        packet.write(system_hwid.hdd);
        packet.write(system_hwid.mac);
        packet.write(system_hwid.serial);

        pretty::neutral("sending authentication...");

        if (!communication::write_packet(client::ssl, communication::LOGIN, packet.get_data())) {
            pretty::warn("authentication failed - connection error");
            return result;
        }

        // receive login response
        uint8_t buffer[communication::PACKET_SIZE] = { 0 };
        if (SSL_read(client::ssl, buffer, sizeof(buffer)) <= 0) {
            pretty::warn("no response from server");
            return result;
        }

        int offset = 2; // skip packet type and id
        result.role = buffer[offset++];
        uint8_t software_count = buffer[offset++];

        pretty::success("authenticated with role %d", result.role);
        pretty::neutral("available software: %d", software_count);

        for (int i = 0; i < software_count; i++) {
            software_info info;
            info.id = buffer[offset++];

            uint8_t name_size = buffer[offset++];
            info.name = std::string(reinterpret_cast<char*>(buffer + offset), name_size);
            offset += name_size;

            uint8_t timestamp_size = buffer[offset++];
            info.timestamp = std::string(reinterpret_cast<char*>(buffer + offset), timestamp_size);
            offset += timestamp_size;

            result.software_list.push_back(info);
            pretty::tab_info("[%d] %s (%s)", i, info.name.c_str(), info.timestamp.c_str());
        }

        if (result.software_list.empty()) {
            pretty::warn("no software available");
            return result;
        }

        result.success = true;
        return result;
    }

    bool handle_software_injection(int selected_index, const std::vector<software_info>& software_list, gui* app_gui) {
        if (selected_index < 0 || selected_index >= (int)software_list.size()) {
            pretty::warn("invalid software selection");
            return false;
        }

        std::vector<uint8_t> available_software;
        for (const auto& info : software_list)
            available_software.push_back(info.id);

        pretty::neutral("selected: %s", software_list[selected_index].name.c_str());
        bool injection_success = handle_injection(client::ssl, selected_index, available_software, app_gui);

        if (injection_success && app_gui) {
            app_gui->switch_to_software();
        }

        return injection_success;
    }

    void cleanup_client() {
        client::cleanup();
    }

    int run() {
        gui app_gui;

        if (!app_gui.init()) {
            return -1;
        }

        if (!init_client()) {
            app_gui.cleanup();
            return -1;
        }

        app_gui.set_auth_callback([](const std::string& username, const std::string& password) {
            return authenticate_user(username, password);
        });

        app_gui.set_injection_callback([&app_gui](int selected_index, const std::vector<software_info>& software_list) {
            return handle_software_injection(selected_index, software_list, &app_gui);
        });

        MSG msg;

        while (true) {
            while (PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
                TranslateMessage(&msg);
                DispatchMessage(&msg);
                if (msg.message == WM_QUIT) {
                    cleanup_client();
                    app_gui.cleanup();
                    return 0;
                }
            }

            app_gui.render();
            Sleep(1);
        }

        cleanup_client();
        app_gui.cleanup();
        return 0;
    }
} // namespace client_gui

using dll_entry_stub = void(__stdcall*)(api_table*);

bool read_exact(SSL* ssl, uint8_t* buffer, int size) {
    int total_read = 0;
    while (total_read < size) {
        int bytes_read = SSL_read(ssl, buffer + total_read, size - total_read);
        if (bytes_read <= 0) {
            return false;
        }
        total_read += bytes_read;
    }
    return true;
}

void* allocate_module_memory(uint32_t size) {
    void* base = VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (base) {
        pretty::success("allocated module memory at 0x%llx", (uintptr_t)base);
    }
    return base;
}

bool resolve_imports(SSL* ssl, void* module_base, uint32_t import_count) {
    uint8_t buffer[communication::PACKET_SIZE];

    for (uint32_t i = 0; i < import_count; i++) {
        if (!read_exact(ssl, buffer, communication::PACKET_SIZE)) {
            return false;
        }

        if (buffer[0] != communication::SERVER || buffer[1] != communication::INJECT) {
            return false;
        }

        int offset = 2;
        uint32_t rva_location;
        memcpy(&rva_location, buffer + offset, sizeof(uint32_t));
        offset += sizeof(uint32_t);

        uint8_t mod_len = buffer[offset++];
        std::string module_name(reinterpret_cast<char*>(buffer + offset), mod_len);
        offset += mod_len;

        uint8_t func_len = buffer[offset++];
        std::string function_name(reinterpret_cast<char*>(buffer + offset), func_len);
        offset += func_len;

        bool is_ordinal = buffer[offset++] != 0;

        pretty::tab_info("resolving %s!%s", module_name.c_str(), function_name.c_str());

        HMODULE h_module = GetModuleHandleA(module_name.c_str());
        if (!h_module) {
            h_module = LoadLibraryA(module_name.c_str());
        }

        if (!h_module) {
            pretty::neutral("failed to load %s", module_name.c_str());
            return false;
        }

        FARPROC proc_addr = nullptr;
        if (is_ordinal && function_name[0] == '#') {
            uint16_t ordinal = static_cast<uint16_t>(std::stoi(function_name.substr(1)));
            proc_addr = GetProcAddress(h_module, MAKEINTRESOURCEA(ordinal));
        }
        else {
            proc_addr = GetProcAddress(h_module, function_name.c_str());
        }

        if (!proc_addr) {
            pretty::neutral("failed to resolve %s!%s", module_name.c_str(), function_name.c_str());
            return false;
        }

        uintptr_t resolved_addr = reinterpret_cast<uintptr_t>(proc_addr);
        uint64_t* patch_location = reinterpret_cast<uint64_t*>(
            reinterpret_cast<uint8_t*>(module_base) + rva_location);
        *patch_location = resolved_addr;
    }

    pretty::success("resolved %d imports", import_count);
    return true;
}

bool receive_module_data(SSL* ssl, void* module_base, uint32_t image_size, uint32_t* entry_rva) {
    uint8_t buffer[communication::PACKET_SIZE];
    size_t bytes_received = 0;

    while (bytes_received < image_size) {
        if (!read_exact(ssl, buffer, communication::PACKET_SIZE)) {
            return false;
        }

        if (buffer[0] != communication::SERVER || buffer[1] != communication::MAPPED_IMAGE) {
            return false;
        }

        size_t chunk_size = std::min<size_t>(image_size - bytes_received, communication::PACKET_SIZE - 2);
        memcpy(reinterpret_cast<uint8_t*>(module_base) + bytes_received, buffer + 2, chunk_size);
        bytes_received += chunk_size;

        if (bytes_received >= image_size) {
            memcpy(entry_rva, buffer + 2 + chunk_size, sizeof(uint32_t));
            break;
        }
    }

    pretty::success("received module data (%d bytes)", bytes_received);
    return true;
}

dll_entry_stub find_dll_entry(void* module_base) {
    IMAGE_DOS_HEADER* dos_header = reinterpret_cast<IMAGE_DOS_HEADER*>(module_base);
    IMAGE_NT_HEADERS64* nt_headers = reinterpret_cast<IMAGE_NT_HEADERS64*>(
        reinterpret_cast<uint8_t*>(module_base) + dos_header->e_lfanew);

    IMAGE_DATA_DIRECTORY& export_dir = nt_headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];

    if (export_dir.Size == 0) {
        return nullptr;
    }

    IMAGE_EXPORT_DIRECTORY* export_table = reinterpret_cast<IMAGE_EXPORT_DIRECTORY*>(
        reinterpret_cast<uint8_t*>(module_base) + export_dir.VirtualAddress);

    uint32_t* name_ptrs = reinterpret_cast<uint32_t*>(
        reinterpret_cast<uint8_t*>(module_base) + export_table->AddressOfNames);
    uint32_t* func_ptrs = reinterpret_cast<uint32_t*>(
        reinterpret_cast<uint8_t*>(module_base) + export_table->AddressOfFunctions);
    uint16_t* ordinals = reinterpret_cast<uint16_t*>(
        reinterpret_cast<uint8_t*>(module_base) + export_table->AddressOfNameOrdinals);

    for (uint32_t i = 0; i < export_table->NumberOfNames; i++) {
        const char* func_name = reinterpret_cast<const char*>(
            reinterpret_cast<uint8_t*>(module_base) + name_ptrs[i]);

        if (strcmp(func_name, "dll_entry") == 0) {
            uint32_t func_rva = func_ptrs[ordinals[i]];
            return reinterpret_cast<dll_entry_stub>(
                reinterpret_cast<uint8_t*>(module_base) + func_rva);
        }
    }

    return nullptr;
}

bool handle_injection(SSL* ssl, int software_index, std::vector<uint8_t>& available_software, gui* app_gui) {
    if (software_index >= available_software.size()) {
        pretty::neutral("invalid software selection");
        return false;
    }

    uint8_t selected_id = available_software[software_index];
    uint8_t buffer[communication::PACKET_SIZE] = { 0 };

    buffer[0] = communication::CLIENT;
    buffer[1] = communication::INJECT;
    buffer[2] = selected_id;

    if (SSL_write(ssl, buffer, communication::PACKET_SIZE) <= 0) {
        pretty::neutral("failed to send injection request");
        return false;
    }

    pretty::neutral("requesting injection for software id %d", selected_id);

    // get image size
    memset(buffer, 0, communication::PACKET_SIZE);
    if (!read_exact(ssl, buffer, communication::PACKET_SIZE) ||
        buffer[0] != communication::SERVER || buffer[1] != communication::INJECT) {
        pretty::warn("failed to receive image size");
        return false;
    }

    uint32_t image_size;
    memcpy(&image_size, buffer + 2, sizeof(uint32_t));
    pretty::neutral("image size: %d bytes", image_size);

    void* module_base = allocate_module_memory(image_size);
    if (!module_base) {
        pretty::warn("memory allocation failed");
        return false;
    }

    // send base address
    memset(buffer, 0, communication::PACKET_SIZE);
    buffer[0] = communication::CLIENT;
    buffer[1] = communication::INJECT;
    uintptr_t base_addr = reinterpret_cast<uintptr_t>(module_base);
    memcpy(buffer + 2, &base_addr, sizeof(uintptr_t));

    if (SSL_write(ssl, buffer, communication::PACKET_SIZE) <= 0) {
        pretty::warn("failed to send base address");
        VirtualFree(module_base, 0, MEM_RELEASE);
        return false;
    }

    // get import count
    memset(buffer, 0, communication::PACKET_SIZE);
    if (!read_exact(ssl, buffer, communication::PACKET_SIZE) ||
        buffer[0] != communication::SERVER || buffer[1] != communication::IMPORT_COUNT) {
        pretty::warn("failed to receive import count");
        VirtualFree(module_base, 0, MEM_RELEASE);
        return false;
    }

    uint32_t import_count;
    memcpy(&import_count, buffer + 2, sizeof(uint32_t));
    pretty::neutral("resolving %d imports", import_count);

    if (!resolve_imports(ssl, module_base, import_count)) {
        pretty::warn("import resolution failed");
        VirtualFree(module_base, 0, MEM_RELEASE);
        return false;
    }

    // confirm imports resolved
    memset(buffer, 0, communication::PACKET_SIZE);
    buffer[0] = communication::CLIENT;
    buffer[1] = communication::ENTRY_POINT;

    if (SSL_write(ssl, buffer, communication::PACKET_SIZE) <= 0) {
        pretty::warn("failed to confirm import resolution");
        VirtualFree(module_base, 0, MEM_RELEASE);
        return false;
    }

    // receive module data
    uint32_t entry_rva = 0;
    if (!receive_module_data(ssl, module_base, image_size, &entry_rva)) {
        pretty::warn("failed to receive module data");
        VirtualFree(module_base, 0, MEM_RELEASE);
        return false;
    }

    pretty::neutral("executing module...");

    try {
        dll_entry_stub entry_func = find_dll_entry(module_base);

        if (!entry_func) {
            uintptr_t entry_addr = base_addr + entry_rva;
            entry_func = reinterpret_cast<dll_entry_stub>(entry_addr);
        }

        // create complete api table with all functions and callback pointer
        api_table api = create_dll_api();
        entry_func(&api);

        Sleep(100);

        pretty::success("module executed successfully");

        // track module base for reinitialization immediately after successful execution
        if (app_gui) {
            app_gui->set_dll_module(module_base);
            printf("dll module tracked in gui\n");
        }
        else {
            printf("warning: app_gui is null, cannot track dll module\n");
        }

        // check if dll set the callback
        if (g_dll_render_func) {
            pretty::success("dll callback confirmed - ready for gui transfer");
        }
        else {
            pretty::warn("dll callback not set");
        }

    }
    catch (...) {
        pretty::warn("exception during execution");
        VirtualFree(module_base, 0, MEM_RELEASE);
        return false;
    }

    return true;
}