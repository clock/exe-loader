#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>

#include "client_gui.hpp"

#ifdef _DEBUG
#include <io.h>
#include <fcntl.h>
#include <iostream>
#include "pretty_print.hpp"
#endif

int main() {
#ifdef _DEBUG
    if (AllocConsole()) {
        freopen_s((FILE**)stdout, "CONOUT$", "w", stdout);
        freopen_s((FILE**)stdin, "CONIN$", "r", stdin);
        freopen_s((FILE**)stderr, "CONOUT$", "w", stderr);

        std::ios::sync_with_stdio(true);
        std::wcout.clear();
        std::cout.clear();
        std::wcin.clear();
        std::cin.clear();

        SetConsoleTitleA("client debug console");

        pretty::success("debug console initialized");
    }
#endif

    // run gui mode
    return client_gui::run();
}