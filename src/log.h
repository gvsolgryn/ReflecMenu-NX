#pragma once

#include <string>

// Appends UTF-8 lines to a log file. Logging is a no-op until LogOpen succeeds.
void LogOpen(const std::wstring& path);
void LogClose();

// printf-style with wide format strings. Use %ls for wchar_t* arguments.
void Log(const wchar_t* format, ...);
