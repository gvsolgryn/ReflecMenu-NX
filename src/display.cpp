#include "display.h"

#include <cwchar>

#include <windows.h>

namespace {

bool g_changed = false;

DWORD ToDmdo(int orientation)
{
    switch (orientation) {
        case 0: return DMDO_90;
        case 1: return DMDO_270;
        case 3: return DMDO_180;
        default: return DMDO_DEFAULT;
    }
}

bool IsSideways(DWORD dmdo)
{
    return dmdo == DMDO_90 || dmdo == DMDO_270;
}

}  // namespace

bool ApplyOrientation(int orientation, std::wstring* error)
{
    DEVMODEW mode = {};
    mode.dmSize = sizeof(mode);
    if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode)) {
        if (error) {
            *error = L"EnumDisplaySettingsW failed";
        }
        return false;
    }

    const DWORD target = ToDmdo(orientation);
    if (mode.dmDisplayOrientation == target) {
        return true;
    }

    if (IsSideways(mode.dmDisplayOrientation) != IsSideways(target)) {
        const DWORD width = mode.dmPelsWidth;
        mode.dmPelsWidth = mode.dmPelsHeight;
        mode.dmPelsHeight = width;
    }
    mode.dmDisplayOrientation = target;
    mode.dmFields |= DM_DISPLAYORIENTATION | DM_PELSWIDTH | DM_PELSHEIGHT;

    const LONG result = ChangeDisplaySettingsW(&mode, CDS_FULLSCREEN);
    if (result != DISP_CHANGE_SUCCESSFUL) {
        if (error) {
            wchar_t text[96];
            _snwprintf(text, 95, L"ChangeDisplaySettingsW failed (%ld)", static_cast<long>(result));
            text[95] = L'\0';
            *error = text;
        }
        return false;
    }
    g_changed = true;
    return true;
}

void RestoreDisplay()
{
    if (g_changed) {
        ChangeDisplaySettingsW(nullptr, 0);
        g_changed = false;
    }
}

int CurrentOrientationDegrees()
{
    DEVMODEW mode = {};
    mode.dmSize = sizeof(mode);
    if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode)) {
        return -1;
    }
    switch (mode.dmDisplayOrientation) {
        case DMDO_90: return 90;
        case DMDO_180: return 180;
        case DMDO_270: return 270;
        default: return 0;
    }
}
