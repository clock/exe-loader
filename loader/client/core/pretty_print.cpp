#include "pretty_print.hpp"
#include <cstdarg>

namespace pretty {
    void init_console() {
        HANDLE console_handle = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD console_mode;
        GetConsoleMode(console_handle, &console_mode);
        SetConsoleMode(console_handle, console_mode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }

    void success(const char* format, ...) {
        printf("%s[%s+%s]%s ", green, green, green, white);
        va_list args;
        va_start(args, format);
        vprintf(format, args);
        va_end(args);
        printf("%s\n", reset);
    }

    void neutral(const char* format, ...) {
        printf("%s[%s-%s]%s ", blue, blue, blue, gray);
        va_list args;
        va_start(args, format);
        vprintf(format, args);
        va_end(args);
        printf("%s\n", reset);
    }

    void info(const char* format, ...) {
        printf("%s[%s>%s]%s ", cyan, cyan, cyan, gray);
        va_list args;
        va_start(args, format);
        vprintf(format, args);
        va_end(args);
        printf("%s\n", reset);
    }

    void warn(const char* format, ...) {
        printf("%s[%s!%s]%s ", yellow, yellow, yellow, gray);
        va_list args;
        va_start(args, format);
        vprintf(format, args);
        va_end(args);
        printf("%s\n", reset);
    }

    void tab_info(const char* format, ...) {
        printf("\t%s[%s>%s]%s ", cyan, cyan, cyan, gray);
        va_list args;
        va_start(args, format);
        vprintf(format, args);
        va_end(args);
        printf("%s\n", reset);
    }

    void tab_success(const char* format, ...) {
        printf("\t%s[%s+%s]%s ", green, green, green, gray);
        va_list args;
        va_start(args, format);
        vprintf(format, args);
        va_end(args);
        printf("%s\n", reset);
    }
}