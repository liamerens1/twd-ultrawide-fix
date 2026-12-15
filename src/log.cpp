#include "log.h"

#include <windows.h>

#include <cstdarg>
#include <cstdio>
#include <share.h>

namespace {
std::FILE* g_file = nullptr;
}

void LogOpen(const std::wstring& path) {
    // _SH_DENYWR: others may read the log while the game runs, but not write to it.
    g_file = _wfsopen(path.c_str(), L"w", _SH_DENYWR);
}

void LogLine(const char* format, ...) {
    if (!g_file) return;

    SYSTEMTIME now;
    GetLocalTime(&now);
    std::fprintf(g_file, "[%02d:%02d:%02d.%03d] ", now.wHour, now.wMinute, now.wSecond,
                 now.wMilliseconds);

    va_list args;
    va_start(args, format);
    std::vfprintf(g_file, format, args);
    va_end(args);

    std::fputc('\n', g_file);
    std::fflush(g_file);  // keep every line even if the game crashes right after
}

void LogClose() {
    if (g_file) std::fclose(g_file);
    g_file = nullptr;
}
