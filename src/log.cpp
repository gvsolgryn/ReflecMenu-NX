#include "log.h"

#include <cstdarg>
#include <cstdio>

#include <windows.h>

#include "util.h"

namespace {
HANDLE g_log = INVALID_HANDLE_VALUE;
}

void LogOpen(const std::wstring& path)
{
    LogClose();
    g_log = CreateFileW(path.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                        OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
}

void LogClose()
{
    if (g_log != INVALID_HANDLE_VALUE) {
        CloseHandle(g_log);
        g_log = INVALID_HANDLE_VALUE;
    }
}

void Log(const wchar_t* format, ...)
{
    if (g_log == INVALID_HANDLE_VALUE) {
        return;
    }

    wchar_t message[1024];
    va_list args;
    va_start(args, format);
    const int length = _vsnwprintf(message, 1023, format, args);
    va_end(args);
    message[(length < 0 || length > 1023) ? 1023 : length] = L'\0';

    SYSTEMTIME now;
    GetLocalTime(&now);
    wchar_t stamp[32];
    _snwprintf(stamp, 31, L"%04u-%02u-%02u %02u:%02u:%02u.%03u ", now.wYear, now.wMonth, now.wDay,
               now.wHour, now.wMinute, now.wSecond, now.wMilliseconds);
    stamp[31] = L'\0';

    const std::string line = WideToUtf8(std::wstring(stamp) + message + L"\r\n");
    DWORD written = 0;
    WriteFile(g_log, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
}
