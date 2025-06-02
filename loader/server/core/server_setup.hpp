#pragma once
#include <cstdio>
#include <openssl/ssl.h>
#include <openssl/err.h>
#include <thread>
#include <vector>
#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")
#include "client_handler.hpp"

namespace server {
	const int PORT = 4443;
	const char* CERT_FILE = "server.crt";
	const char* KEY_FILE = "server.key";
    std::vector<std::thread> client_threads;
    SSL_CTX* ctx;
    SOCKET server_fd;

    bool configure_context(SSL_CTX* ctx) {
        if (SSL_CTX_use_certificate_file(ctx, CERT_FILE, SSL_FILETYPE_PEM) <= 0) {
            ERR_print_errors_fp(stderr);
            return false;
        }

        if (SSL_CTX_use_PrivateKey_file(ctx, KEY_FILE, SSL_FILETYPE_PEM) <= 0) {
            ERR_print_errors_fp(stderr);
            return false;
        }

        if (!SSL_CTX_check_private_key(ctx)) {
            pretty::warn("private key does not match the public certificate");
            return false;
        }

        return true;
    }

    SSL_CTX* create_context() {
        const SSL_METHOD* method;
        SSL_CTX* ctx;

        method = SSLv23_server_method();
        ctx = SSL_CTX_new(method);

        if (!ctx) {
            ERR_print_errors_fp(stderr);
        }

        return ctx;
    }

    bool init() {
        WSADATA wsa_data;
        WSAStartup(MAKEWORD(2, 2), &wsa_data);

        SSL_library_init();
        OpenSSL_add_ssl_algorithms();
        SSL_load_error_strings();

        ctx = create_context();

        if (!ctx) {
            pretty::warn("failed to create SSL context");
            return false;
        }

        configure_context(ctx);

        server_fd = socket(AF_INET, SOCK_STREAM, 0);
        if (server_fd == INVALID_SOCKET) {
            pretty::warn("unable to create socket: %d", WSAGetLastError());
            return false;
        }

        struct sockaddr_in addr;
        addr.sin_family = AF_INET;
        addr.sin_port = htons(PORT);
        addr.sin_addr.s_addr = INADDR_ANY;

        if (bind(server_fd, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
            pretty::warn("unable to bind to port %d: %d", PORT, WSAGetLastError());
            closesocket(server_fd);
            return false;
        }

        if (listen(server_fd, 10) < 0) {
            pretty::warn("unable to listen on port %d", WSAGetLastError());
            closesocket(server_fd);
            return false;
        }

        return true;
    }

    void client_setup() {
        struct sockaddr_in client_addr;
        int len = sizeof(client_addr);
        SOCKET client_fd = accept(server_fd, (struct sockaddr*)&client_addr, &len);

        if (client_fd == INVALID_SOCKET) {
            pretty::warn("unable to accept connection: %d", WSAGetLastError());
            return;
        }

        char ip_str[INET_ADDRSTRLEN];
        if (InetNtopA(AF_INET, &client_addr.sin_addr, ip_str, sizeof(ip_str)) == NULL) {
            pretty::warn("failed to convert IP address to string: %d", WSAGetLastError());
            return; // maybe wrong we will see remove if issue
        }
        else {
            pretty::neutral("connection from %s:%d", ip_str, ntohs(client_addr.sin_port));
        }

        SSL* ssl = SSL_new(ctx);
        SSL_set_fd(ssl, client_fd);

        client_threads.emplace_back(std::thread(handlers::handle_client, ssl));

        return;
    }

    void cleanup() {
        SSL_CTX_free(ctx);
        EVP_cleanup();
        closesocket(server_fd);
        WSACleanup();

        for (std::thread& t : server::client_threads) {
            if (t.joinable()) {
                t.join();
            }
        }
    }
}
