#pragma once
#include <cstdio>
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <thread>
#include <vector>
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#include "communication.hpp"
#include "user.hpp"
#include "steps/login.hpp"
#include "steps/module.hpp"
#include "pretty_print.hpp"

namespace handlers {
    void handle_client(SSL* ssl) {
        if (SSL_accept(ssl) <= 0) {
            pretty::warn("ssl handshake failed");
            ERR_print_errors_fp(stderr);
            SSL_free(ssl);
            return;
        }

        user current_user;
        bool logged_in = false;

        while (true) {
            if (!logged_in) {
                if (!steps::login(ssl, current_user)) {
                    pretty::warn("client failed to log in, disconnecting\n");
                    break;
                }
                logged_in = true;
                pretty::success("client logged in successfully");
                continue;
            }

            uint8_t buffer[communication::PACKET_SIZE] = { 0 };
            int read_bytes = SSL_read(ssl, buffer, communication::PACKET_SIZE);

            if (read_bytes <= 0) {
                pretty::warn("ssl read error: %d", SSL_get_error(ssl, read_bytes));
                break;
            }

            bool has_data = false;
            for (int i = 0; i < read_bytes; i++) {
                if (buffer[i] != 0) {
                    has_data = true;
                    break;
                }
            }

            if (!has_data) {
                pretty::neutral("received empty packet, ignoring");
                continue;
            }

            if (buffer[0] == communication::CLIENT && buffer[1] == communication::INJECT) {
                pretty::neutral("processing injection request");
                if (!steps::module(ssl, buffer, current_user)) {
                    pretty::warn("software injection failed");
                    break;
                }
                pretty::success("injection completed");
            }
            else {
                pretty::warn("unknown packet type: %d, %d", buffer[0], buffer[1]);
            }
        }

        SSL_shutdown(ssl);
        SSL_free(ssl);
        pretty::neutral("client disconnected");
    }
}