#pragma once

#include <string>

#include <windows.h>

struct LaunchResult {
    bool  started = false;
    DWORD exit_code = 0;
    DWORD error = 0;   // GetLastError() when not started
};

// Runs a game entry and waits until it exits. .bat/.cmd go through cmd.exe.
// The working directory is the folder of `path`; console windows are hidden.
LaunchResult LaunchAndWait(const std::wstring& path);

bool IsExplorerRunning();
bool StartExplorer();
