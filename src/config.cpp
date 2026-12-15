#include "config.h"

#include <windows.h>

Config LoadConfig(const std::wstring& iniPath) {
    Config config;
    // Windows has a built-in ini reader. It needs a full path (a bare file name is
    // looked up in C:\Windows) and the key must be inside a [Section].
    config.enabled = GetPrivateProfileIntW(L"General", L"Enabled", config.enabled ? 1 : 0,
                                           iniPath.c_str()) != 0;
    return config;
}
