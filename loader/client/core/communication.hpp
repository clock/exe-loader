#pragma once
#include <cstdio>
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <thread>
#include <vector>
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")

namespace communication {

    const unsigned int PACKET_SIZE = 4096;

    enum PacketType
    {
        HANDSHAKE = 0x34,
        LOGIN = 0x12,
        INJECT = 0x4a,
        BAN = 0x1a,
        IMPORTS = 0x11,
        MAPPED_IMAGE = 0x44,
        ENTRY_POINT = 0x3f,
        HEARTBEAT = 0x1f,
        IMPORT_INFO = 0x2b,
        IMPORTS_RESOLVED = 0x3a,
        ALLOC_ADDRESS = 0x2c,
        IMPORT_COUNT = 0x08,
    };

    enum PacketHeader
    {
        CLIENT = 0x50,
        SERVER = 0x07,
    };

    bool write_packet(SSL* ssl, PacketType packet_type_id, const uint8_t* data) {
        std::vector<uint8_t> packet(PACKET_SIZE);
        packet[0] = static_cast<uint8_t>(CLIENT);
        packet[1] = static_cast<uint8_t>(packet_type_id);

        std::copy(data, data + (PACKET_SIZE - 2), packet.begin() + 2);

        int result = SSL_write(ssl, packet.data(), PACKET_SIZE);
        if (result >= 0)
            return true;
        else
            return false;
    }

    bool read_packet(SSL* ssl, std::vector<uint8_t>& data) {
        uint8_t buffer[PACKET_SIZE];
        int bytes_read = SSL_read(ssl, buffer, PACKET_SIZE);

        if (bytes_read != PACKET_SIZE) {
            return false;
        }

        if (buffer[0] != SERVER) {
            return false;
        }

        data.assign(buffer + 2, buffer + PACKET_SIZE);

        return true;
    }
}
