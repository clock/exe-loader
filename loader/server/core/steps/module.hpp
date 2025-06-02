#include "server_processor.hpp"

namespace steps {

    bool server_processor::load_dll(const std::string& dll_path) {
        std::ifstream file(dll_path, std::ios::binary | std::ios::ate);
        if (!file.is_open()) {
            pretty::warn("failed to open dll: %s", dll_path.c_str());
            return false;
        }

        auto size = file.tellg();
        file.seekg(0);
        raw_dll_data.resize(size);
        file.read(reinterpret_cast<char*>(raw_dll_data.data()), size);
        file.close();

        dos_header = reinterpret_cast<IMAGE_DOS_HEADER*>(raw_dll_data.data());
        if (dos_header->e_magic != IMAGE_DOS_SIGNATURE) {
            pretty::warn("invalid dos signature");
            return false;
        }

        nt_headers = reinterpret_cast<IMAGE_NT_HEADERS64*>(raw_dll_data.data() + dos_header->e_lfanew);
        if (nt_headers->Signature != IMAGE_NT_SIGNATURE) {
            pretty::warn("invalid nt signature");
            return false;
        }

        pretty::success("loaded dll (%zu bytes)", size);
        return true;
    }

    bool server_processor::process_for_client(uintptr_t client_base_address) {
        target_base_address = client_base_address;
        uint32_t image_size = nt_headers->OptionalHeader.SizeOfImage;
        processed_module.resize(image_size);
        memset(processed_module.data(), 0, image_size);

        pretty::info("processing for base 0x%llx", client_base_address);

        if (!copy_headers() || !copy_sections() || !apply_relocations() ||
            !process_imports() || !sanitize_pe_headers()) {
            return false;
        }

        pretty::success("module processing completed");
        return true;
    }

    bool server_processor::copy_headers() {
        uint32_t headers_size = nt_headers->OptionalHeader.SizeOfHeaders;
        memcpy(processed_module.data(), raw_dll_data.data(), headers_size);
        nt_headers = reinterpret_cast<IMAGE_NT_HEADERS64*>(processed_module.data() + dos_header->e_lfanew);
        return true;
    }

    bool server_processor::copy_sections() {
        IMAGE_SECTION_HEADER* sections = IMAGE_FIRST_SECTION(nt_headers);

        for (int i = 0; i < nt_headers->FileHeader.NumberOfSections; i++) {
            IMAGE_SECTION_HEADER& section = sections[i];

            if (section.SizeOfRawData > 0 && section.PointerToRawData > 0) {
                uint8_t* dest = processed_module.data() + section.VirtualAddress;
                const uint8_t* src = raw_dll_data.data() + section.PointerToRawData;
                uint32_t copy_size = min(section.Misc.VirtualSize, section.SizeOfRawData);
                memcpy(dest, src, copy_size);
            }
        }
        return true;
    }

    bool server_processor::apply_relocations() {
        uint64_t original_base = nt_headers->OptionalHeader.ImageBase;
        int64_t delta = static_cast<int64_t>(target_base_address) - static_cast<int64_t>(original_base);

        if (delta == 0) {
            return true;
        }

        IMAGE_DATA_DIRECTORY& reloc_dir = nt_headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BASERELOC];
        if (reloc_dir.Size == 0) {
            nt_headers->OptionalHeader.ImageBase = target_base_address;
            return true;
        }

        uint8_t* reloc_data = processed_module.data() + reloc_dir.VirtualAddress;
        IMAGE_BASE_RELOCATION* reloc = reinterpret_cast<IMAGE_BASE_RELOCATION*>(reloc_data);
        int relocation_count = 0;

        while (reloc->SizeOfBlock > 0) {
            uint8_t* target_page = processed_module.data() + reloc->VirtualAddress;
            uint16_t* reloc_items = reinterpret_cast<uint16_t*>(reloc + 1);
            int count = (reloc->SizeOfBlock - sizeof(IMAGE_BASE_RELOCATION)) / sizeof(uint16_t);

            for (int i = 0; i < count; i++) {
                uint16_t type = reloc_items[i] >> 12;
                uint16_t offset = reloc_items[i] & 0xFFF;

                if (type == IMAGE_REL_BASED_DIR64) {
                    uint64_t* patch_addr = reinterpret_cast<uint64_t*>(target_page + offset);
                    *patch_addr += delta;
                    relocation_count++;
                }
            }

            reloc = reinterpret_cast<IMAGE_BASE_RELOCATION*>(
                reinterpret_cast<uint8_t*>(reloc) + reloc->SizeOfBlock);
        }

        nt_headers->OptionalHeader.ImageBase = target_base_address;
        pretty::tab_success("applied %d relocations", relocation_count);
        return true;
    }

    bool server_processor::process_imports() {
        IMAGE_DATA_DIRECTORY& import_dir = nt_headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        if (import_dir.Size == 0) {
            return true;
        }

        IMAGE_IMPORT_DESCRIPTOR* import_desc = reinterpret_cast<IMAGE_IMPORT_DESCRIPTOR*>(
            processed_module.data() + import_dir.VirtualAddress);

        while (import_desc->Name != 0) {
            const char* module_name = reinterpret_cast<const char*>(processed_module.data() + import_desc->Name);

            IMAGE_THUNK_DATA64* orig_thunk = reinterpret_cast<IMAGE_THUNK_DATA64*>(
                processed_module.data() + import_desc->OriginalFirstThunk);
            IMAGE_THUNK_DATA64* first_thunk = reinterpret_cast<IMAGE_THUNK_DATA64*>(
                processed_module.data() + import_desc->FirstThunk);

            while (orig_thunk->u1.AddressOfData != 0) {
                import_info import;
                    import.module_name = module_name;
                    import.rva_location = static_cast<uint32_t>(
                reinterpret_cast<uint8_t*>(first_thunk) - processed_module.data());

                if (orig_thunk->u1.Ordinal & IMAGE_ORDINAL_FLAG64) {
                    import.is_ordinal = true;
                    import.ordinal = static_cast<uint16_t>(orig_thunk->u1.Ordinal & 0xFFFF);
                    import.function_name = "#" + std::to_string(import.ordinal);
                }
                else {
                    import.is_ordinal = false;
                    IMAGE_IMPORT_BY_NAME* import_by_name = reinterpret_cast<IMAGE_IMPORT_BY_NAME*>(
                        processed_module.data() + orig_thunk->u1.AddressOfData);
                        import.function_name = reinterpret_cast<const char*>(import_by_name->Name);
                }

                imports_to_resolve.push_back(import);
                first_thunk->u1.Function = 0;

                orig_thunk++;
                first_thunk++;
            }
            import_desc++;
        }

        pretty::tab_success("prepared %zu imports", imports_to_resolve.size());
        return true;
    }

    bool server_processor::sanitize_pe_headers() {
        if (dos_header->e_lfanew > sizeof(IMAGE_DOS_HEADER)) {
            memset(processed_module.data() + sizeof(IMAGE_DOS_HEADER), 0,
                dos_header->e_lfanew - sizeof(IMAGE_DOS_HEADER));
        }

        IMAGE_DATA_DIRECTORY& debug_dir = nt_headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DEBUG];
        if (debug_dir.VirtualAddress && debug_dir.Size) {
            memset(processed_module.data() + debug_dir.VirtualAddress, 0, debug_dir.Size);
            debug_dir.VirtualAddress = 0;
            debug_dir.Size = 0;
        }

        IMAGE_DATA_DIRECTORY& bound_import_dir = nt_headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_BOUND_IMPORT];
        bound_import_dir.VirtualAddress = 0;
        bound_import_dir.Size = 0;

        IMAGE_DATA_DIRECTORY& delay_import_dir = nt_headers->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT];
        delay_import_dir.VirtualAddress = 0;
        delay_import_dir.Size = 0;

        return true;
    }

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

    bool module(SSL* ssl, uint8_t* buffer, user& current_user) {
        if (buffer[0] != communication::CLIENT || buffer[1] != communication::INJECT) {
            pretty::warn("invalid packet header");
            return false;
        }

        uint8_t software_id = buffer[2];
        pretty::info("processing injection request for software id %d", software_id);

        software_info* selected_software = nullptr;
        for (auto& sw : current_user.software) {
            if (sw.id == software_id) {
                selected_software = &sw;
                break;
            }
        }

        if (!selected_software) {
            pretty::warn("invalid software id: %d", software_id);
            return false;
        }

        pretty::neutral("loading %s", selected_software->name.c_str());

        server_processor processor;
        if (!processor.load_dll(selected_software->dll_name)) {
            return false;
        }

        // send image size
        memset(buffer, 0, communication::PACKET_SIZE);
        buffer[0] = communication::SERVER;
        buffer[1] = communication::INJECT;
        uint32_t image_size = processor.get_image_size();
        memcpy(buffer + 2, &image_size, sizeof(uint32_t));

        if (SSL_write(ssl, buffer, communication::PACKET_SIZE) <= 0) {
            pretty::warn("failed to send image size");
            return false;
        }

        // receive client base address
        memset(buffer, 0, communication::PACKET_SIZE);
        if (!read_exact(ssl, buffer, communication::PACKET_SIZE) ||
            buffer[0] != communication::CLIENT || buffer[1] != communication::INJECT) {
            pretty::warn("failed to receive allocation address");
            return false;
        }

        uintptr_t client_base_address;
        memcpy(&client_base_address, buffer + 2, sizeof(uintptr_t));
        pretty::info("client allocated at 0x%llx", client_base_address);

        if (!processor.process_for_client(client_base_address)) {
            pretty::warn("module processing failed");
            return false;
        }

        const auto& imports = processor.get_imports();
        uint32_t import_count = static_cast<uint32_t>(imports.size());

        // send import count
        memset(buffer, 0, communication::PACKET_SIZE);
        buffer[0] = communication::SERVER;
        buffer[1] = communication::IMPORT_COUNT;
        memcpy(buffer + 2, &import_count, sizeof(uint32_t));

        if (SSL_write(ssl, buffer, communication::PACKET_SIZE) <= 0) {
            pretty::warn("failed to send import count");
            return false;
        }

        pretty::info("sending %d imports", import_count);

        // send individual imports
        for (const auto & import : imports) {
            memset(buffer, 0, communication::PACKET_SIZE);
            int offset = 0;

            buffer[offset++] = communication::SERVER;
            buffer[offset++] = communication::INJECT;

            memcpy(buffer + offset, & import.rva_location, sizeof(uint32_t));
            offset += sizeof(uint32_t);

            uint8_t mod_len = static_cast<uint8_t>(import.module_name.length());
            buffer[offset++] = mod_len;
            memcpy(buffer + offset, import.module_name.c_str(), mod_len);
            offset += mod_len;

            uint8_t func_len = static_cast<uint8_t>(import.function_name.length());
            buffer[offset++] = func_len;
            memcpy(buffer + offset, import.function_name.c_str(), func_len);
            offset += func_len;

            buffer[offset++] = import.is_ordinal ? 1 : 0;

            if (SSL_write(ssl, buffer, communication::PACKET_SIZE) <= 0) {
                pretty::warn("failed to send import info");
                return false;
            }
        }

        // wait for import resolution confirmation
        memset(buffer, 0, communication::PACKET_SIZE);
        if (!read_exact(ssl, buffer, communication::PACKET_SIZE) ||
            buffer[0] != communication::CLIENT || buffer[1] != communication::ENTRY_POINT) {
            pretty::warn("invalid import resolution response");
            return false;
        }

        pretty::success("client resolved imports");

        // send processed module data
        const auto& module_data = processor.get_processed_module();
        size_t bytes_to_send = module_data.size();
        size_t bytes_sent = 0;

        pretty::info("sending module data (%zu bytes)", bytes_to_send);

        while (bytes_sent < bytes_to_send) {
            memset(buffer, 0, communication::PACKET_SIZE);
            size_t remaining = bytes_to_send - bytes_sent;
            size_t max_chunk = static_cast<size_t>(communication::PACKET_SIZE - 2);
            size_t chunk_size = (remaining < max_chunk) ? remaining : max_chunk;

            buffer[0] = communication::SERVER;
            buffer[1] = communication::MAPPED_IMAGE;
            memcpy(buffer + 2, &module_data[bytes_sent], chunk_size);

            if (bytes_sent + chunk_size >= bytes_to_send) {
                uint32_t entry_point_rva = processor.get_entry_point_rva();
                memcpy(buffer + 2 + chunk_size, &entry_point_rva, sizeof(uint32_t));
            }

            if (SSL_write(ssl, buffer, communication::PACKET_SIZE) <= 0) {
                pretty::warn("failed to send module chunk");
                return false;
            }

            bytes_sent += chunk_size;
        }

        uint32_t entry_point_rva = processor.get_entry_point_rva();
        pretty::success("module injection completed (entry: 0x%x)", entry_point_rva);
        return true;
    }

}