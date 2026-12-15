#pragma once

#include <string>

// Starts a fresh log file, replacing the previous run's. If it can't be created
// (read-only folder, say), LogLine does nothing: logging must never break the game.
void LogOpen(const std::wstring& path);

// printf-style; adds a timestamp and a newline. Only used from the worker thread.
void LogLine(const char* format, ...);

void LogClose();
