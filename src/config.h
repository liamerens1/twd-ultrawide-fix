#pragma once

#include <string>

struct Config {
    bool enabled = true;
};

// A missing file or key falls back to the defaults above.
Config LoadConfig(const std::wstring& iniPath);
