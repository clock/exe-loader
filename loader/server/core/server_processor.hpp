#pragma once
#include <cstdio>
#include <openssl/ssl.h>
#include <thread>
#include <vector>
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#include "user.hpp"
#include "communication.hpp"
#include "pretty_print.hpp"
#include <fstream>
#include <algorithm>
#include <cstring>
#include <windows.h>

namespace steps {
    struct import_info {
        std::string module_name;
        std::string function_name;
        uint32_t rva_location;
        bool is_ordinal;
        uint16_t ordinal;
    };

    class server_processor {
    private:
        std::vector<uint8_t> raw_dll_data;
        std::vector<uint8_t> processed_module;
        IMAGE_DOS_HEADER* dos_header;
        IMAGE_NT_HEADERS64* nt_headers;
        uintptr_t target_base_address;
        std::vector<import_info> imports_to_resolve;

        bool copy_headers();
        bool copy_sections();
        bool apply_relocations();
        bool process_imports();
        bool sanitize_pe_headers();

    public:
        bool load_dll(const std::string& dll_path);
        bool process_for_client(uintptr_t client_base_address);

        const std::vector<uint8_t>& get_processed_module() const { return processed_module; }
        uint32_t get_image_size() const { return nt_headers->OptionalHeader.SizeOfImage; }
        uint32_t get_entry_point_rva() const { return nt_headers->OptionalHeader.AddressOfEntryPoint; }
        const std::vector<import_info>& get_imports() const { return imports_to_resolve; }
    };

    bool read_exact(SSL* ssl, uint8_t* buffer, int size);
    bool module(SSL* ssl, uint8_t* buffer, user& current_user);
}