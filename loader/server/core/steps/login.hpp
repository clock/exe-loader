#pragma once
#include <cstdio>
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <thread>
#include <vector>
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#include "../user.hpp"
#include "../communication.hpp"
#include "../pretty_print.hpp"

namespace steps {
    bool login(SSL* ssl, user& current_user) {
        uint8_t buffer[communication::PACKET_SIZE] = { 0 };
        int read_bytes = SSL_read(ssl, buffer, communication::PACKET_SIZE - 1);

        if (read_bytes <= 0) {
            int ssl_error = SSL_get_error(ssl, read_bytes);
            if (ssl_error == SSL_ERROR_ZERO_RETURN) {
                pretty::warn("client disconnected gracefully");
            }
            else {
                pretty::warn("ssl read error: %d", ssl_error);
                ERR_print_errors_fp(stderr);
            }
            return false;
        }

        int offset = 0;

        if (buffer[offset++] != communication::CLIENT) return false;
        if (buffer[offset++] != communication::LOGIN) return false;

        const int username_size = buffer[offset++];
        if (username_size > MAX_USERNAME_LENGTH - 1) {
            pretty::warn("username size exceeds buffer limit");
            return false;
        }
        std::string username(reinterpret_cast<char*>(buffer + offset), username_size);
        offset += username_size;

        const int password_size = buffer[offset++];
        if (password_size > MAX_PASSWORD_LENGTH - 1) {
            pretty::warn("password size exceeds buffer limit");
            return false;
        }
        std::string password(reinterpret_cast<char*>(buffer + offset), password_size);
        offset += password_size;

        const int cpu_size = buffer[offset++];
        std::string cpu(reinterpret_cast<char*>(buffer + offset), cpu_size);
        offset += cpu_size;

        const int gpu_size = buffer[offset++];
        std::string gpu(reinterpret_cast<char*>(buffer + offset), gpu_size);
        offset += gpu_size;

        const int hdd_size = buffer[offset++];
        std::string hdd(reinterpret_cast<char*>(buffer + offset), hdd_size);
        offset += hdd_size;

        const int mac_size = buffer[offset++];
        std::string mac(reinterpret_cast<char*>(buffer + offset), mac_size);
        offset += mac_size;

        const int serial_size = buffer[offset++];
        std::string serial(reinterpret_cast<char*>(buffer + offset), serial_size);
        offset += serial_size;

        // you can log these values for debugging if needed
        // pretty::info("username: %s", username.c_str());
        // pretty::info("cpu hwid: %s", cpu.c_str());
        // pretty::info("gpu hwid: %s", gpu.c_str());
        // ...

        // TODO: make stellar do database stuff here smile
        // TODO: make stellar get available software from database (check if they are beta and add beta options to the loader)

        current_user.set_role(BETA);
        current_user.software.push_back(software_info{ 0, "example1", "gd.dll", "1758185189" });
        current_user.software.push_back(software_info{ 1, "example2", "example-dll.dll", "1758185189" });

        buffer[0] = communication::SERVER;
        buffer[1] = communication::LOGIN;
        buffer[2] = current_user.get_role();
        buffer[3] = static_cast<uint8_t>(current_user.software.size());

        offset = 4;
        for (const auto& curr : current_user.software) {
            buffer[offset++] = (uint8_t)curr.id;
            buffer[offset++] = static_cast<uint8_t>(curr.name.size());
            std::memcpy(buffer + offset, curr.name.c_str(), curr.name.size());
            offset += curr.name.size();
            buffer[offset++] = static_cast<uint8_t>(curr.time_left.size());
            std::memcpy(buffer + offset, curr.time_left.c_str(), curr.time_left.size());
            offset += curr.time_left.size();
        }

        int result = SSL_write(ssl, buffer, communication::PACKET_SIZE);
        if (result >= 0) {
            pretty::success("user information sent successfully");
            return true;
        }
        else {
            pretty::warn("failed to send user information");
            return false;
        }
    }
}