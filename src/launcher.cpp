#include "launcher.h"

#include "util.h"

namespace {

std::wstring SystemPath(const wchar_t* name)
{
    wchar_t dir[MAX_PATH];
    const UINT length = GetSystemDirectoryW(dir, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        return name;
    }
    return JoinPath(dir, name);
}

std::wstring WindowsPath(const wchar_t* name)
{
    wchar_t dir[MAX_PATH];
    const UINT length = GetWindowsDirectoryW(dir, MAX_PATH);
    if (length == 0 || length >= MAX_PATH) {
        return name;
    }
    return JoinPath(dir, name);
}

bool Spawn(const std::wstring& application, std::wstring command_line, const std::wstring& directory,
           DWORD flags, PROCESS_INFORMATION& process)
{
    STARTUPINFOW startup = {};
    startup.cb = sizeof(startup);
    return CreateProcessW(application.empty() ? nullptr : application.c_str(), command_line.data(),
                          nullptr, nullptr, FALSE, flags, nullptr,
                          directory.empty() ? nullptr : directory.c_str(), &startup, &process) != 0;
}

}  // namespace

LaunchResult LaunchAndWait(const std::wstring& path)
{
    LaunchResult result;

    std::wstring application;
    std::wstring command_line;
    if (EndsWithIgnoreCaseAscii(path, L".bat") || EndsWithIgnoreCaseAscii(path, L".cmd")) {
        application = SystemPath(L"cmd.exe");
        // /s strips the outer quotes, leaving "path" intact even with spaces.
        command_line = L"\"" + application + L"\" /s /c \"\"" + path + L"\"\"";
    } else {
        command_line = L"\"" + path + L"\"";
    }

    PROCESS_INFORMATION process = {};
    if (!Spawn(application, command_line, DirectoryOf(path), CREATE_NO_WINDOW, process)) {
        result.error = GetLastError();
        return result;
    }

    result.started = true;
    WaitForSingleObject(process.hProcess, INFINITE);
    GetExitCodeProcess(process.hProcess, &result.exit_code);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return result;
}

bool IsExplorerRunning()
{
    return FindWindowW(L"Shell_TrayWnd", nullptr) != nullptr;
}

bool StartExplorer()
{
    const std::wstring explorer = WindowsPath(L"explorer.exe");
    PROCESS_INFORMATION process = {};
    if (!Spawn(explorer, L"\"" + explorer + L"\"", {}, 0, process)) {
        return false;
    }
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    return true;
}
