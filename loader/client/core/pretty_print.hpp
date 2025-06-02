#pragma once
#include <cstdio>
#include <windows.h>

namespace pretty {

    constexpr auto reset = "\033[0m";
    constexpr auto gray = "\033[90m";
    constexpr auto cyan = "\033[96m";
    constexpr auto green = "\033[92m";
    constexpr auto red = "\033[91m";
    constexpr auto yellow = "\033[93m";
    constexpr auto blue = "\033[94m";
    constexpr auto magenta = "\033[95m";
    constexpr auto bold = "\033[1m";
    constexpr auto underline = "\033[4m";
    constexpr auto blink = "\033[5m";
    constexpr auto reverse = "\033[7m";
    constexpr auto white = "\033[97m";
    constexpr auto black = "\033[30m";
    constexpr auto bright_black = "\033[90m";
    constexpr auto bright_red = "\033[91m";
    constexpr auto bright_green = "\033[92m";
    constexpr auto bright_yellow = "\033[93m";
    constexpr auto bright_blue = "\033[94m";
    constexpr auto bright_magenta = "\033[95m";
    constexpr auto bright_cyan = "\033[96m";
    constexpr auto bright_white = "\033[97m";
    constexpr auto bold_black = "\033[1;30m";
    constexpr auto bold_red = "\033[1;31m";
    constexpr auto bold_green = "\033[1;32m";
    constexpr auto light_blue = "\033[1;34m";

    void init_console();
    void success(const char* format, ...);
    void neutral(const char* format, ...);
    void info(const char* format, ...);
    void warn(const char* format, ...);
    void tab_info(const char* format, ...);
    void tab_success(const char* format, ...);
}