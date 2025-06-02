#pragma once
#include "communication.hpp"
#include <vector>
#include <string>

class packet_builder {
private:
    unsigned int offset;
    uint8_t data_buffer[communication::PACKET_SIZE];
public:
    packet_builder() {
        std::memset(data_buffer, 0, sizeof(data_buffer));
        offset = 0;
    }

    template<typename T>
    void write(T data) {
        std::memcpy(data_buffer + offset, data, sizeof(T));
        offset += sizeof(T);
    }

    void write(std::string data) {
        auto string_length = static_cast<uint8_t>(data.size());
        data_buffer[offset] = string_length;
        offset += 1;

        std::memcpy(data_buffer + offset, data.c_str(), string_length);
        offset += string_length;
    }

    uint8_t* get_data() {
        return data_buffer;
    }
};