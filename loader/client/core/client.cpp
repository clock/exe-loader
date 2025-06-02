#include "client_setup.hpp"
#include "user.hpp"
#include "packet_builder.hpp"
#include "hwid.hpp"
#include "pretty_print.hpp"
#include <cstring>
#include <vector>
#include <windows.h>

struct api_table {
    void (*print)(const char*);
};

void dll_print(const char* msg) {
    pretty::info("dll: %s", msg);
}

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

bool handle_injection(SSL* ssl, int software_index, std::vector<uint8_t>& available_software) {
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

        api_table api = { &dll_print };
        entry_func(&api);
        pretty::success("module executed successfully");

    }
    catch (...) {
        pretty::warn("exception during execution");
        VirtualFree(module_base, 0, MEM_RELEASE);
        return false;
    }

    return true;
}

int main() {
    pretty::init_console();

    if (!client::init()) {
        pretty::warn("client initialization failed");
        return -1;
    }

    user current_user = { "username", "password123" };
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
        pretty::warn("authentication failed");
        client::cleanup();
        return -1;
    }

    // receive login response
    uint8_t buffer[communication::PACKET_SIZE] = { 0 };
    if (SSL_read(client::ssl, buffer, sizeof(buffer)) <= 0) {
        pretty::warn("no response from server");
        client::cleanup();
        return -1;
    }

    int offset = 2; // skip packet type and id
    uint8_t role = buffer[offset++];
    uint8_t software_count = buffer[offset++];

    pretty::success("authenticated with role %d", role);
    pretty::neutral("available software: %d", software_count);

    std::vector<uint8_t> available_software;
    std::vector<std::string> software_names;

    for (int i = 0; i < software_count; i++) {
        uint8_t software_id = buffer[offset++];
        available_software.push_back(software_id);

        uint8_t name_size = buffer[offset++];
        std::string name(reinterpret_cast<char*>(buffer + offset), name_size);
        offset += name_size;
        software_names.push_back(name);

        uint8_t timestamp_size = buffer[offset++];
        std::string timestamp(reinterpret_cast<char*>(buffer + offset), timestamp_size);
        offset += timestamp_size;

        pretty::tab_info("[%d] %s (%s)", i, name.c_str(), timestamp.c_str());
    }

    if (available_software.empty()) {
        pretty::warn("no software available");
        client::cleanup();
        return -1;
    }

    int selected_index = 0;
    if (software_count > 1) {
        printf("\nselect software (0-%d): ", software_count - 1);
        scanf_s("%d", &selected_index);

        if (selected_index < 0 || selected_index >= software_count) {
            pretty::warn("invalid selection, using first available");
            selected_index = 0;
        }
    }

    pretty::neutral("selected: %s", software_names[selected_index].c_str());

    if (handle_injection(client::ssl, selected_index, available_software)) {
        pretty::success("injection completed successfully");
    }
    else {
        pretty::warn("injection failed");
        client::cleanup();
        return -1;
    }

    system("pause");
    client::cleanup();
    return 0;
}