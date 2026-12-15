// ReflecMenu: touch-panel game selector for the Reflec Beat cabinet (Windows XP).
// Lifecycle: menu -> game (wait) -> menu ... See AGENTS.md section 4.

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cwchar>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "imgui.h"

#include "carousel.h"
#include "config.h"
#include "display.h"
#include "launcher.h"
#include "layout.h"
#include "log.h"
#include "renderer.h"
#include "settings.h"
#include "touch.h"
#include "util.h"

namespace {

const wchar_t kWindowClass[] = L"ReflecMenuWindow";
const wchar_t kTitle[] = L"ReflecMenu";
constexpr int kTouchReopenAttempts = 10;
constexpr DWORD kTouchReopenDelayMs = 200;
const char kUsage[] = "Usage: ReflecMenu.exe [games.ini] [--windowed] [--size WxH] [--timeout N] [--setup] [--touch-debug]";

// When no font is configured, the first existing file of each group is loaded:
// Korean (also covers Latin) as the primary face, Japanese merged in for kana/kanji.
// Arial is only used when neither group exists.
const wchar_t* const kKoreanFonts[] = {L"malgun.ttf", L"gulim.ttc", L"batang.ttc"};
const wchar_t* const kJapaneseFonts[] = {L"msgothic.ttc", L"meiryo.ttc"};
const wchar_t* const kLatinFonts[] = {L"arial.ttf"};

// Carousel colors.
constexpr float kPi = 3.14159265f;
const ImU32 kTextColor = IM_COL32(240, 240, 240, 255);
const ImU32 kPanelFill = IM_COL32(16, 16, 20, 200);
const ImU32 kPanelBorder = IM_COL32(255, 255, 255, 220);
const ImU32 kStartFill = IM_COL32(230, 80, 40, 255);
const ImU32 kStartFillPressed = IM_COL32(255, 140, 90, 255);
const ImU32 kArrowFill = IM_COL32(0, 0, 0, 150);
const ImU32 kArrowFillPressed = IM_COL32(255, 255, 255, 90);
const ImU32 kDotOff = IM_COL32(255, 255, 255, 90);
const ImU32 kDotOn = IM_COL32(255, 255, 255, 255);

struct Options {
    std::wstring ini;
    bool windowed = false;  // --windowed / --size: forces a window regardless of the INI
    int  width = 0;         // --size; 0 = use the INI window_size
    int  height = 0;
    int  timeout = -1;      // -1 = use the INI value
    bool setup = false;
    bool touch_debug = false;
};

struct FontFile {
    std::wstring          path;
    std::vector<uint8_t>  bytes;   // must outlive every ImGui context using it
};

struct App {
    HINSTANCE             instance = nullptr;
    Options               options;
    std::wstring          ini_path;
    std::wstring          state_path;
    Config                config;            // as stored in the INI (no CLI overrides)
    std::vector<FontFile> fonts;
    double                qpc_frequency = 1.0;
    int                   initial_page = 0;  // last played game
};

enum class Outcome { Launch, Desktop, Quit, Reload };   // Reload: recreate the window (window mode changed)

struct SessionResult {
    Outcome outcome = Outcome::Quit;
    int     index = -1;
};

// State shared with WindowProc.
struct WindowState {
    bool quit = false;
    bool touch_active = false;  // a finger is on the panel: the touch panel owns the pointer, mouse is ignored
    bool mouse_used = false;    // the real mouse moved or clicked since the last touch: show the cursor
    bool hide_cursor = true;    // fullscreen menu: hide the cursor until the mouse is used
    bool has_mouse_pos = false;
    int  mouse_x = 0;
    int  mouse_y = 0;
    int  resize_width = 0;
    int  resize_height = 0;
};
WindowState g_window;

bool ParseArgs(int argc, wchar_t** argv, Options& out, std::wstring& error)
{
    for (int i = 1; i < argc; ++i) {
        const std::wstring arg = argv[i];
        if (arg == L"--windowed") {
            out.windowed = true;
        } else if (arg == L"--touch-debug") {
            out.touch_debug = true;
        } else if (arg == L"--setup") {
            out.setup = true;
        } else if (arg == L"--size") {
            if (i + 1 >= argc || !ParseWindowSize(argv[++i], out.width, out.height)) {
                error = L"--size requires WIDTHxHEIGHT, e.g. --size 1920x1080.";
                return false;
            }
            out.windowed = true;
        } else if (arg == L"--timeout") {
            if (i + 1 >= argc) {
                error = L"--timeout requires a number of seconds.";
                return false;
            }
            wchar_t* end = nullptr;
            const long value = std::wcstol(argv[++i], &end, 10);
            if (end == argv[i] || *end != L'\0' || value < 0) {
                error = L"--timeout requires a number of seconds.";
                return false;
            }
            out.timeout = value > 3600 ? 3600 : static_cast<int>(value);
        } else if (arg.size() > 2 && arg[0] == L'-' && arg[1] == L'-') {
            error = L"Unknown option: " + arg + L"\n" + Utf8ToWide(kUsage);
            return false;
        } else if (out.ini.empty()) {
            out.ini = arg;
        } else {
            error = L"Too many arguments.\n" + Utf8ToWide(kUsage);
            return false;
        }
    }
    return true;
}

ImGuiKey TranslateKey(WPARAM key)
{
    switch (key) {
        case VK_UP: return ImGuiKey_UpArrow;
        case VK_DOWN: return ImGuiKey_DownArrow;
        case VK_LEFT: return ImGuiKey_LeftArrow;
        case VK_RIGHT: return ImGuiKey_RightArrow;
        case VK_RETURN: return ImGuiKey_Enter;
        case VK_SPACE: return ImGuiKey_Space;
        case VK_ESCAPE: return ImGuiKey_Escape;
        case VK_TAB: return ImGuiKey_Tab;
        case VK_BACK: return ImGuiKey_Backspace;
        case VK_DELETE: return ImGuiKey_Delete;
        case VK_HOME: return ImGuiKey_Home;
        case VK_END: return ImGuiKey_End;
        case VK_PRIOR: return ImGuiKey_PageUp;
        case VK_NEXT: return ImGuiKey_PageDown;
        case VK_F2: return ImGuiKey_F2;
        case VK_CONTROL: return ImGuiKey_LeftCtrl;
        case VK_SHIFT: return ImGuiKey_LeftShift;
        default: break;
    }
    if (key >= '0' && key <= '9') {
        return static_cast<ImGuiKey>(ImGuiKey_0 + (key - '0'));
    }
    if (key >= 'A' && key <= 'Z') {
        return static_cast<ImGuiKey>(ImGuiKey_A + (key - 'A'));
    }
    if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) {
        return static_cast<ImGuiKey>(ImGuiKey_0 + (key - VK_NUMPAD0));
    }
    return ImGuiKey_None;
}

LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wparam, LPARAM lparam)
{
    ImGuiIO* io = ImGui::GetCurrentContext() ? &ImGui::GetIO() : nullptr;
    switch (message) {
        case WM_MOUSEMOVE: {
            const int x = GET_X_LPARAM(lparam);
            const int y = GET_Y_LPARAM(lparam);
            // Windows also sends WM_MOUSEMOVE when a window appears under a still
            // cursor; only a real position change counts as using the mouse.
            if (g_window.has_mouse_pos && (x != g_window.mouse_x || y != g_window.mouse_y)) {
                g_window.mouse_used = true;
            }
            g_window.has_mouse_pos = true;
            g_window.mouse_x = x;
            g_window.mouse_y = y;
            if (io && !g_window.touch_active) {
                io->AddMouseSourceEvent(ImGuiMouseSource_Mouse);
                io->AddMousePosEvent(static_cast<float>(x), static_cast<float>(y));
            }
            return 0;
        }
        case WM_LBUTTONDOWN:
        case WM_LBUTTONDBLCLK:
            g_window.mouse_used = true;
            if (io && !g_window.touch_active) {
                SetCapture(hwnd);
                io->AddMouseSourceEvent(ImGuiMouseSource_Mouse);
                io->AddMousePosEvent(static_cast<float>(GET_X_LPARAM(lparam)),
                                     static_cast<float>(GET_Y_LPARAM(lparam)));
                io->AddMouseButtonEvent(0, true);
            }
            return 0;
        case WM_LBUTTONUP:
            if (GetCapture() == hwnd) {
                ReleaseCapture();
            }
            if (io && !g_window.touch_active) {
                io->AddMouseButtonEvent(0, false);
            }
            return 0;
        case WM_MOUSEWHEEL:
            if (io) {
                io->AddMouseWheelEvent(0.0f, static_cast<float>(GET_WHEEL_DELTA_WPARAM(wparam)) / WHEEL_DELTA);
            }
            return 0;
        case WM_KEYDOWN:
        case WM_KEYUP:
        case WM_SYSKEYDOWN:
        case WM_SYSKEYUP: {
            const bool down = message == WM_KEYDOWN || message == WM_SYSKEYDOWN;
            if (io) {
                io->AddKeyEvent(ImGuiMod_Ctrl, (GetKeyState(VK_CONTROL) & 0x8000) != 0);
                io->AddKeyEvent(ImGuiMod_Shift, (GetKeyState(VK_SHIFT) & 0x8000) != 0);
                const ImGuiKey key = TranslateKey(wparam);
                if (key != ImGuiKey_None) {
                    io->AddKeyEvent(key, down);
                }
            }
            if (message == WM_SYSKEYDOWN || message == WM_SYSKEYUP) {
                break;   // keep Alt+F4
            }
            return 0;
        }
        case WM_CHAR:
            if (io && wparam > 0 && wparam < 0x10000) {
                io->AddInputCharacterUTF16(static_cast<ImWchar16>(wparam));
            }
            return 0;
        case WM_SETFOCUS:
        case WM_KILLFOCUS:
            if (io) {
                io->AddFocusEvent(message == WM_SETFOCUS);
            }
            return 0;
        case WM_SETCURSOR:
            if (g_window.hide_cursor && !g_window.mouse_used && LOWORD(lparam) == HTCLIENT) {
                SetCursor(nullptr);
                return TRUE;
            }
            break;
        case WM_SIZE:
            if (wparam != SIZE_MINIMIZED) {
                g_window.resize_width = LOWORD(lparam);
                g_window.resize_height = HIWORD(lparam);
            }
            return 0;
        case WM_CLOSE:
            g_window.quit = true;
            return 0;
        case WM_SYSCOMMAND: {
            const WPARAM command = wparam & 0xFFF0;
            if (command == SC_KEYMENU || command == SC_SCREENSAVE || command == SC_MONITORPOWER) {
                return 0;
            }
            break;
        }
        default:
            break;
    }
    return DefWindowProcW(hwnd, message, wparam, lparam);
}

bool RegisterWindowClass(HINSTANCE instance)
{
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = WindowProc;
        wc.hInstance = instance;
        wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
        wc.lpszClassName = kWindowClass;
        registered = RegisterClassExW(&wc) != 0;
    }
    return registered;
}

HWND CreateMenuWindow(HINSTANCE instance, bool windowed, int width, int height)
{
    if (!RegisterWindowClass(instance)) {
        return nullptr;
    }
    HWND hwnd;
    if (windowed) {
        RECT rect = {0, 0, width, height};
        AdjustWindowRect(&rect, WS_OVERLAPPEDWINDOW, FALSE);
        hwnd = CreateWindowExW(0, kWindowClass, kTitle, WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT,
                               rect.right - rect.left, rect.bottom - rect.top, nullptr, nullptr, instance, nullptr);
    } else {
        hwnd = CreateWindowExW(WS_EX_TOPMOST, kWindowClass, kTitle, WS_POPUP, 0, 0, width, height,
                               nullptr, nullptr, instance, nullptr);
    }
    if (hwnd) {
        ShowWindow(hwnd, SW_SHOW);
        UpdateWindow(hwnd);
        SetForegroundWindow(hwnd);
        SetFocus(hwnd);
    }
    return hwnd;
}

void PumpMessages()
{
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

bool ReadFontFile(const std::wstring& path, std::vector<FontFile>& fonts)
{
    FontFile font;
    font.path = path;
    if (!ReadFileBytes(path, font.bytes) || font.bytes.size() <= 1024) {
        return false;
    }
    Log(L"font: %ls (%u bytes)", path.c_str(), static_cast<unsigned>(font.bytes.size()));
    fonts.push_back(std::move(font));
    return true;
}

template <size_t N>
bool ReadFirstFont(const std::wstring& fonts_dir, const wchar_t* const (&names)[N], std::vector<FontFile>& fonts)
{
    for (const wchar_t* name : names) {
        if (ReadFontFile(JoinPath(fonts_dir, name), fonts)) {
            return true;
        }
    }
    return false;
}

std::vector<FontFile> LoadFontFiles(const Config& config)
{
    std::vector<FontFile> fonts;
    if (!config.font.empty()) {
        if (!ReadFontFile(config.font, fonts)) {
            Log(L"font: cannot read %ls, using the built-in font", config.font.c_str());
        }
        return fonts;
    }

    wchar_t windows_dir[MAX_PATH];
    const UINT length = GetWindowsDirectoryW(windows_dir, MAX_PATH);
    const std::wstring fonts_dir = JoinPath(length > 0 && length < MAX_PATH ? windows_dir : L"C:\\WINDOWS", L"Fonts");
    const bool korean = ReadFirstFont(fonts_dir, kKoreanFonts, fonts);
    const bool japanese = ReadFirstFont(fonts_dir, kJapaneseFonts, fonts);
    if (!korean && !japanese) {
        ReadFirstFont(fonts_dir, kLatinFonts, fonts);
    }
    if (fonts.empty()) {
        Log(L"font: no system font found, using the built-in font");
    }
    return fonts;
}

void AddFonts(std::vector<FontFile>& fonts, float size)
{
    ImGuiIO& io = ImGui::GetIO();
    ImFont* primary = nullptr;
    for (FontFile& font : fonts) {
        ImFontConfig font_config;
        font_config.FontDataOwnedByAtlas = false;
        font_config.MergeMode = primary != nullptr;
        ImFont* added = io.Fonts->AddFontFromMemoryTTF(font.bytes.data(), static_cast<int>(font.bytes.size()),
                                                       size, &font_config);
        if (!primary) {
            primary = added;
        }
    }
    if (!primary) {
        primary = io.Fonts->AddFontDefaultVector();
    }
    io.FontDefault = primary;
}

void SetupStyle(float scale)
{
    ImGuiStyle& style = ImGui::GetStyle();
    const float font_size_base = style.FontSizeBase;
    style = ImGuiStyle();
    style.FontSizeBase = font_size_base;
    ImGui::StyleColorsDark(&style);
    style.WindowRounding = 0.0f;
    style.FrameRounding = 6.0f;
    style.ChildRounding = 6.0f;
    style.GrabRounding = 6.0f;
    style.FramePadding = ImVec2(14.0f, 10.0f);
    style.ItemSpacing = ImVec2(14.0f, 12.0f);
    style.WindowPadding = ImVec2(24.0f, 20.0f);
    style.ScrollbarSize = 36.0f;          // wide enough to drag with a finger
    style.GrabMinSize = 40.0f;
    style.ScaleAllSizes(std::max(scale, 0.5f));
}

double SecondsSince(const App& app, LARGE_INTEGER since)
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return static_cast<double>(now.QuadPart - since.QuadPart) / app.qpc_frequency;
}

void DrawCenteredText(ImDrawList* draw, ImFont* font, float size, const Rect& box, ImU32 color,
                      const char* text)
{
    ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
    const float available = box.Width() * 0.95f;
    if (extent.x > available && extent.x > 0.0f) {
        size *= available / extent.x;
        extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
    }
    const ImVec2 position((box.x0 + box.x1 - extent.x) * 0.5f, (box.y0 + box.y1 - extent.y) * 0.5f);
    draw->AddText(font, size, position, color, text);
}

Rect Offset(const Rect& r, float dx)
{
    return Rect{r.x0 + dx, r.y0, r.x1 + dx, r.y1};
}

// Text used for a page: the game name, or the desktop item.
struct Page {
    std::string  label;
    std::wstring image;   // title image path, may be empty
    bool         desktop = false;
};

std::vector<Page> BuildPages(const Config& config)
{
    std::vector<Page> pages;
    for (const GameEntry& game : config.games) {
        pages.push_back(Page{WideToUtf8(game.name), game.image, false});
    }
    if (!config.desktop_item.empty()) {
        pages.push_back(Page{WideToUtf8(config.desktop_item), std::wstring(), true});
    }
    return pages;
}

// Title area of one page: the image (aspect kept) with the name on a translucent
// bar right below it, or the name drawn large inside a panel when there is no
// usable image.
void DrawPage(ImDrawList* draw, ImFont* font, Renderer& renderer, const CarouselLayout& layout, const Page& page,
              float dx)
{
    const float s = layout.scale;
    const Rect title = Offset(layout.title, dx);
    const Texture texture = renderer.GetImage(page.image);
    if (texture) {
        const TitleWithName placed =
            PlaceTitleWithName(static_cast<float>(texture.width), static_cast<float>(texture.height), layout);
        const Rect image = Offset(placed.image, dx);
        const Rect row = Offset(placed.name, dx);
        draw->AddImage(texture.id, ImVec2(image.x0, image.y0), ImVec2(image.x1, image.y1));
        // Bar as wide as the image or the text (whichever is wider), within the row.
        const float text_size = 56.0f * s;
        const float text_width = font->CalcTextSizeA(text_size, FLT_MAX, 0.0f, page.label.c_str()).x;
        const float half = std::min(std::max(image.Width(), text_width + 80.0f * s), row.Width()) * 0.5f;
        const float cx = (row.x0 + row.x1) * 0.5f;
        const Rect bar{cx - half, row.y0, cx + half, row.y1};
        draw->AddRectFilled(ImVec2(bar.x0, bar.y0), ImVec2(bar.x1, bar.y1), kPanelFill, 12.0f * s);
        DrawCenteredText(draw, font, text_size, bar, kTextColor, page.label.c_str());
        return;
    }
    draw->AddRectFilled(ImVec2(title.x0, title.y0), ImVec2(title.x1, title.y1), kPanelFill, 24.0f * s);
    draw->AddRect(ImVec2(title.x0, title.y0), ImVec2(title.x1, title.y1), kPanelBorder, 24.0f * s, 4.0f * s);
    DrawCenteredText(draw, font, 180.0f * s, title, kTextColor, page.label.c_str());
}

void DrawArrow(ImDrawList* draw, const Rect& r, bool left, bool pressed, float s)
{
    draw->AddRectFilled(ImVec2(r.x0, r.y0), ImVec2(r.x1, r.y1), pressed ? kArrowFillPressed : kArrowFill, 20.0f * s);
    draw->AddRect(ImVec2(r.x0, r.y0), ImVec2(r.x1, r.y1), kPanelBorder, 20.0f * s, 3.0f * s);
    const float cx = (r.x0 + r.x1) * 0.5f;
    const float cy = (r.y0 + r.y1) * 0.5f;
    const float h = std::min(r.Width(), r.Height()) * 0.28f;
    const float d = left ? -h * 0.6f : h * 0.6f;
    draw->AddTriangleFilled(ImVec2(cx + d, cy), ImVec2(cx - d, cy - h), ImVec2(cx - d, cy + h), kTextColor);
}

void DrawSettingsButton(ImDrawList* draw, const Rect& r, float progress, float s)
{
    const ImVec2 c((r.x0 + r.x1) * 0.5f, (r.y0 + r.y1) * 0.5f);
    const float radius = std::min(r.Width(), r.Height()) * 0.42f;
    draw->AddCircleFilled(c, radius, kArrowFill);
    const float bar = radius * 0.5f;
    for (int i = -1; i <= 1; ++i) {
        const float y = c.y + i * radius * 0.32f;
        draw->AddLine(ImVec2(c.x - bar, y), ImVec2(c.x + bar, y), IM_COL32(255, 255, 255, 160), 4.0f * s);
    }
    if (progress > 0.0f) {
        const float start = -kPi * 0.5f;
        draw->PathArcTo(c, radius, start, start + progress * 2.0f * kPi, 48);
        draw->PathStroke(kStartFillPressed, 6.0f * s);
    }
}

void DrawDots(ImDrawList* draw, const Rect& r, int count, int active, float s)
{
    if (count <= 1) {
        return;
    }
    const float radius = 9.0f * s;
    const float gap = 36.0f * s;
    const float total = gap * static_cast<float>(count - 1);
    const float cy = (r.y0 + r.y1) * 0.5f;
    const float x0 = (r.x0 + r.x1) * 0.5f - total * 0.5f;
    for (int i = 0; i < count; ++i) {
        draw->AddCircleFilled(ImVec2(x0 + gap * static_cast<float>(i), cy), i == active ? radius * 1.4f : radius,
                              i == active ? kDotOn : kDotOff);
    }
}

void DrawDebugOverlay(ImDrawList* draw, ImFont* font, const Config& config, const TouchPanel& touch,
                      const TouchState& mapped, float width, float height)
{
    const TouchState& raw = touch.state();
    char text[512];
    std::snprintf(text, sizeof(text),
                  "touch %s %s  packets %u  error %lu\n"
                  "raw    held %d  x %.3f  y %.3f\n"
                  "mapped held %d  x %.3f  y %.3f  (touch_rotate %d)\n"
                  "screen %.0f x %.0f  orientation %d deg  (config %d)",
                  WideToUtf8(config.com_port).c_str(), touch.IsOpen() ? "open" : "closed",
                  touch.packets_parsed(), static_cast<unsigned long>(touch.last_error()),
                  raw.held ? 1 : 0, raw.x, raw.y, mapped.held ? 1 : 0, mapped.x, mapped.y, config.touch_rotate,
                  width, height, CurrentOrientationDegrees(), config.orientation);

    const float size = 24.0f;
    const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text);
    const ImVec2 origin(10.0f, height - extent.y - 10.0f);
    draw->AddRectFilled(ImVec2(origin.x - 6, origin.y - 6),
                        ImVec2(origin.x + extent.x + 6, origin.y + extent.y + 6), IM_COL32(0, 0, 0, 200));
    draw->AddText(font, size, origin, IM_COL32(255, 255, 0, 255), text);

    if (mapped.held) {
        const float x = mapped.x * width;
        const float y = mapped.y * height;
        const ImU32 color = IM_COL32(255, 0, 0, 255);
        draw->AddLine(ImVec2(x, 0), ImVec2(x, height), color, 2.0f);
        draw->AddLine(ImVec2(0, y), ImVec2(width, y), color, 2.0f);
        draw->AddCircle(ImVec2(x, y), 30.0f, color, 0, 3.0f);
    }
}

void OpenTouch(TouchPanel& touch, const Config& config, int attempts)
{
    for (int i = 0; i < attempts; ++i) {
        if (touch.Open(config.com_port, config.baud_rate)) {
            Log(L"touch: %ls opened at %d bps", config.com_port.c_str(), config.baud_rate);
            return;
        }
        if (i + 1 < attempts) {
            Sleep(kTouchReopenDelayMs);
        }
    }
    Log(L"touch: cannot open %ls (error %lu), using mouse/keyboard", config.com_port.c_str(),
        static_cast<unsigned long>(touch.last_error()));
}

int AutoStartSeconds(const App& app)
{
    if (app.options.timeout >= 0) {
        return app.options.timeout;
    }
    return app.config.AutoStartEnabled() ? app.config.timeout_seconds : 0;
}

enum class Mode { Carousel, Settings };

struct WindowMode {
    bool windowed = false;
    int  width = 0;
    int  height = 0;

    bool operator==(const WindowMode&) const = default;
};

// Command line (--windowed / --size) wins over the INI (windowed / window_size).
WindowMode EffectiveWindowMode(const Options& options, const Config& config)
{
    WindowMode mode;
    mode.windowed = options.windowed || config.windowed;
    mode.width = options.width > 0 ? options.width : config.window_width;
    mode.height = options.height > 0 ? options.height : config.window_height;
    return mode;
}

SessionResult RunMenuSession(App& app, bool first_session)
{
    const WindowMode window_mode = EffectiveWindowMode(app.options, app.config);
    const bool windowed = window_mode.windowed;

    if (!windowed && app.config.orientation >= 0) {
        std::wstring error;
        if (ApplyOrientation(app.config.orientation, &error)) {
            Log(L"display: orientation %d applied", app.config.orientation);
        } else {
            Log(L"display: orientation %d failed: %ls", app.config.orientation, error.c_str());
        }
    }

    int width = windowed ? window_mode.width : GetSystemMetrics(SM_CXSCREEN);
    int height = windowed ? window_mode.height : GetSystemMetrics(SM_CYSCREEN);

    g_window = WindowState{};
    g_window.hide_cursor = !windowed;
    HWND hwnd = CreateMenuWindow(app.instance, windowed, width, height);
    if (!hwnd) {
        Log(L"window: CreateWindowExW failed (%lu)", static_cast<unsigned long>(GetLastError()));
        RestoreDisplay();
        const bool fallback = first_session && !app.config.games.empty();
        return fallback ? SessionResult{Outcome::Launch, app.initial_page} : SessionResult{};
    }
    RECT client;
    if (GetClientRect(hwnd, &client) && client.right > 0 && client.bottom > 0) {
        width = client.right;
        height = client.bottom;
    }
    g_window.resize_width = g_window.resize_height = 0;

    TouchPanel touch;
    OpenTouch(touch, app.config, first_session ? 1 : kTouchReopenAttempts);

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.LogFilename = nullptr;
    io.BackendPlatformName = "reflecmenu_win32";
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    AddFonts(app.fonts, app.config.font_size);
    const bool korean_ui = io.FontDefault->IsGlyphInFont(0xD55C);   // U+D55C HANGUL SYLLABLE HAN

    SessionResult result;
    Renderer renderer;
    std::wstring error;
    if (!renderer.Init(hwnd, width, height, &error)) {
        Log(L"renderer: %ls", error.c_str());
        // Without a menu the best fallback on boot is the default game.
        const bool fallback = first_session && !app.config.games.empty();
        result = fallback ? SessionResult{Outcome::Launch, app.initial_page} : SessionResult{};
    } else {
        std::vector<Page> pages = BuildPages(app.config);
        Carousel carousel;
        carousel.Reset(static_cast<int>(pages.size()), app.initial_page);

        SettingsScreen settings;
        Mode mode = Mode::Carousel;
        float style_scale = -1.0f;
        auto open_settings = [&]() {
            settings.Open(app.config, app.ini_path, korean_ui);
            mode = Mode::Settings;
            g_window.hide_cursor = false;
            Log(L"settings: opened");
        };
        if (pages.empty() || (first_session && app.options.setup)) {
            open_settings();
        }

        const int auto_start = first_session ? AutoStartSeconds(app) : 0;
        bool auto_start_cancelled = mode == Mode::Settings;
        const DWORD start_ticks = GetTickCount();
        LARGE_INTEGER last_frame;
        QueryPerformanceCounter(&last_frame);

        for (bool done = false; !done;) {
            PumpMessages();
            if (g_window.quit) {
                break;
            }
            if (g_window.resize_width > 0 && g_window.resize_height > 0) {
                renderer.Resize(g_window.resize_width, g_window.resize_height);
                g_window.resize_width = g_window.resize_height = 0;
            }

            // Touch and mouse share ImGui's single pointer. While a finger is on the
            // panel the touch owns it and mouse messages are ignored; otherwise the
            // mouse drives it. Touch events are only sent while held and on release,
            // so an idle panel does not overwrite the mouse state.
            touch.Poll();
            TouchState mapped;
            if (touch.IsOpen()) {
                mapped = RotateTouch(touch.state(), app.config.touch_rotate);
                if (mapped.held) {
                    if (!g_window.touch_active) {
                        g_window.touch_active = true;
                        g_window.mouse_used = false;
                        if (g_window.hide_cursor) {
                            SetCursor(nullptr);
                        }
                        io.AddMouseSourceEvent(ImGuiMouseSource_TouchScreen);
                    }
                    io.AddMousePosEvent(mapped.x * renderer.width(), mapped.y * renderer.height());
                    io.AddMouseButtonEvent(0, true);
                } else if (g_window.touch_active) {
                    g_window.touch_active = false;
                    io.AddMouseButtonEvent(0, false);
                    io.AddMousePosEvent(-FLT_MAX, -FLT_MAX);   // no hover left behind by a finger
                }
            }

            const float delta = static_cast<float>(SecondsSince(app, last_frame));
            QueryPerformanceCounter(&last_frame);
            if (!renderer.BeginFrame(delta)) {
                Sleep(50);
                continue;
            }

            const float w = static_cast<float>(renderer.width());
            const float h = static_cast<float>(renderer.height());
            const CarouselLayout layout = ComputeCarouselLayout(w, h);
            if (layout.scale != style_scale) {
                SetupStyle(layout.scale);
                style_scale = layout.scale;
            }
            ImDrawList* draw = ImGui::GetBackgroundDrawList();
            ImFont* font = io.FontDefault;

            const Texture background = renderer.GetImage(app.config.background);
            if (background) {
                const Rect uv = CoverUV(static_cast<float>(background.width), static_cast<float>(background.height), w, h);
                draw->AddImage(background.id, ImVec2(0, 0), ImVec2(w, h), ImVec2(uv.x0, uv.y0), ImVec2(uv.x1, uv.y1));
            }

            if (mode == Mode::Settings) {
                const SettingsResult outcome = settings.Draw(hwnd, renderer, w, h, layout.scale);
                if (outcome != SettingsResult::None) {
                    if (outcome == SettingsResult::Saved) {
                        app.config = settings.saved();
                        pages = BuildPages(app.config);
                    } else {
                        Log(L"settings: cancelled");
                    }
                    if (pages.empty()) {
                        done = true;   // nothing to show or launch
                    } else if (!(EffectiveWindowMode(app.options, app.config) == window_mode)) {
                        // Window <-> fullscreen or a new size: rebuild the window with the new mode.
                        const int page = carousel.current();
                        app.initial_page = page < static_cast<int>(app.config.games.size()) ? page : 0;
                        result = SessionResult{Outcome::Reload, -1};
                        done = true;
                    }
                    carousel.Reset(static_cast<int>(pages.size()), carousel.current());
                    mode = Mode::Carousel;
                    g_window.hide_cursor = !windowed;
                }
            } else {
                const int count = static_cast<int>(pages.size());
                Pointer pointer;
                pointer.down = io.MouseDown[0];
                pointer.x = io.MousePos.x;
                pointer.y = io.MousePos.y;
                const CarouselAction action = carousel.Update(layout, w, pointer, io.DeltaTime);

                int chosen = -1;
                if (ImGui::IsKeyPressed(ImGuiKey_LeftArrow) || ImGui::IsKeyPressed(ImGuiKey_UpArrow)) {
                    carousel.Step(-1);
                    auto_start_cancelled = true;
                }
                if (ImGui::IsKeyPressed(ImGuiKey_RightArrow) || ImGui::IsKeyPressed(ImGuiKey_DownArrow)) {
                    carousel.Step(+1);
                    auto_start_cancelled = true;
                }
                if (ImGui::IsKeyPressed(ImGuiKey_Enter, false) || ImGui::IsKeyPressed(ImGuiKey_Space, false)) {
                    chosen = carousel.current();
                }
                for (int k = 0; k < 9 && k < count; ++k) {
                    if (ImGui::IsKeyPressed(static_cast<ImGuiKey>(ImGuiKey_1 + k), false)) {
                        chosen = k;
                    }
                }
                if (action == CarouselAction::Launch) {
                    chosen = carousel.current();
                }
                if (carousel.interacted()) {
                    auto_start_cancelled = true;
                }

                int remaining_seconds = 0;
                if (auto_start > 0 && !auto_start_cancelled) {
                    const DWORD limit = static_cast<DWORD>(auto_start) * 1000;
                    const DWORD elapsed = GetTickCount() - start_ticks;
                    if (elapsed >= limit) {
                        if (chosen < 0) {
                            chosen = carousel.current();
                            Log(L"auto start");
                        }
                    } else {
                        remaining_seconds = static_cast<int>((limit - elapsed + 999) / 1000);
                    }
                }

                // --- draw -----------------------------------------------------
                const float s = layout.scale;
                if (count > 0) {
                    const int base = carousel.scroll_base();
                    const float fraction = carousel.scroll() - static_cast<float>(base);
                    for (int k = 0; k < 2; ++k) {
                        const float dx = (static_cast<float>(k) - fraction) * w;
                        if (std::fabs(dx) >= w) {
                            continue;
                        }
                        const int index = ((base + k) % count + count) % count;
                        DrawPage(draw, font, renderer, layout, pages[static_cast<size_t>(index)], dx);
                    }
                    const int active = static_cast<int>(std::lround(carousel.scroll()));
                    DrawDots(draw, layout.dots, count, ((active % count) + count) % count, s);

                    const CarouselRegion pressed = carousel.pressed();
                    const Rect& start = layout.start;
                    draw->AddRectFilled(ImVec2(start.x0, start.y0), ImVec2(start.x1, start.y1),
                                        pressed == CarouselRegion::Start ? kStartFillPressed : kStartFill, 28.0f * s);
                    draw->AddRect(ImVec2(start.x0, start.y0), ImVec2(start.x1, start.y1), kPanelBorder, 28.0f * s,
                                  4.0f * s);
                    if (remaining_seconds > 0) {
                        // Auto start progress: the button fills from the left as time runs out.
                        const float left = static_cast<float>(GetTickCount() - start_ticks) /
                                           (static_cast<float>(auto_start) * 1000.0f);
                        const float fill = start.x0 + start.Width() * std::min(1.0f, left);
                        draw->PushClipRect(ImVec2(start.x0, start.y0), ImVec2(fill, start.y1), true);
                        draw->AddRectFilled(ImVec2(start.x0, start.y0), ImVec2(start.x1, start.y1),
                                            IM_COL32(255, 255, 255, 60), 28.0f * s);
                        draw->PopClipRect();
                    }
                    const bool desktop = pages[static_cast<size_t>(carousel.current())].desktop;
                    char label[48];
                    std::snprintf(label, sizeof(label), remaining_seconds > 0 ? "%s  %d" : "%s",
                                  desktop ? "DESKTOP" : "GAME START", remaining_seconds);
                    DrawCenteredText(draw, font, 80.0f * s, start, kTextColor, label);

                    if (count > 1) {
                        DrawArrow(draw, layout.prev, true, pressed == CarouselRegion::Prev, s);
                        DrawArrow(draw, layout.next, false, pressed == CarouselRegion::Next, s);
                    }
                }
                DrawSettingsButton(draw, layout.settings, carousel.settings_progress(), s);
                if (action == CarouselAction::OpenSettings || ImGui::IsKeyPressed(ImGuiKey_F2, false)) {
                    open_settings();
                    auto_start_cancelled = true;
                } else if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
                    result = SessionResult{};
                    done = true;
                } else if (chosen >= 0 && chosen < count) {
                    result = pages[static_cast<size_t>(chosen)].desktop ? SessionResult{Outcome::Desktop, -1}
                                                                         : SessionResult{Outcome::Launch, chosen};
                    done = true;
                }
            }

            if (app.options.touch_debug) {
                DrawDebugOverlay(ImGui::GetForegroundDrawList(), font, app.config, touch, mapped, w, h);
            }

            LARGE_INTEGER frame_start = last_frame;
            renderer.EndFrame();

            // Present normally waits for vsync; avoid spinning if the driver does not.
            if (SecondsSince(app, frame_start) < 0.004) {
                Sleep(8);
            }
        }
    }

    renderer.Shutdown();
    ImGui::DestroyContext();
    DestroyWindow(hwnd);
    PumpMessages();
    touch.Close();
    RestoreDisplay();
    return result;
}

void ShowError(const std::wstring& message)
{
    Log(L"error: %ls", message.c_str());
    MessageBoxW(nullptr, message.c_str(), L"ReflecMenu", MB_ICONERROR | MB_OK);
}

int FindGame(const Config& config, const std::wstring& name)
{
    for (size_t i = 0; i < config.games.size(); ++i) {
        if (config.games[i].name == name) {
            return static_cast<int>(i);
        }
    }
    return 0;
}

void RunGame(App& app, int index)
{
    const GameEntry& game = app.config.games[static_cast<size_t>(index)];
    Log(L"launch: [%ls] %ls", game.name.c_str(), game.launch.c_str());
    if (!SaveLastPlayed(app.state_path, game.name)) {
        Log(L"state: cannot write %ls", app.state_path.c_str());
    }
    app.initial_page = index;

    const bool rotate = !EffectiveWindowMode(app.options, app.config).windowed && game.orientation >= 0;
    if (rotate) {
        std::wstring error;
        if (ApplyOrientation(game.orientation, &error)) {
            Log(L"display: game orientation %d applied", game.orientation);
        } else {
            Log(L"display: game orientation %d failed: %ls", game.orientation, error.c_str());
        }
    }
    const LaunchResult launched = LaunchAndWait(game.launch);
    if (rotate) {
        RestoreDisplay();
    }
    if (launched.started) {
        Log(L"launch: exited with code %lu", static_cast<unsigned long>(launched.exit_code));
    } else {
        Log(L"launch: failed to start (error %lu)", static_cast<unsigned long>(launched.error));
    }
}

}  // namespace

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, LPSTR, int)
{
    App app;
    app.instance = instance;

    LogOpen(JoinPath(ModuleDirectory(), L"ReflecMenu.log"));

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::wstring error;
    const bool args_ok = argv && ParseArgs(argc, argv, app.options, error);
    if (argv) {
        LocalFree(argv);
    }
    if (!args_ok) {
        ShowError(error.empty() ? L"Cannot read the command line." : error);
        LogClose();
        return 1;
    }

    app.ini_path = app.options.ini.empty() ? JoinPath(ModuleDirectory(), L"games.ini") : FullPath(app.options.ini);
    app.state_path = StatePathFor(app.ini_path);
    Log(L"start: ini %ls%ls", app.ini_path.c_str(), app.options.windowed ? L" (windowed)" : L"");

    std::optional<Config> config = LoadConfig(app.ini_path);
    if (!config) {
        if (FileExists(app.ini_path)) {
            ShowError(L"Cannot read the INI file:\n" + app.ini_path);
            LogClose();
            return 1;
        }
        // First run: no INI yet. The settings screen creates it.
        Log(L"config: %ls does not exist, opening settings", app.ini_path.c_str());
        config = Config{};
    }
    app.config = std::move(*config);
    app.initial_page = FindGame(app.config, LoadLastPlayed(app.state_path));
    Log(L"config: %u games, auto_start %d (%d s), orientation %d, touch_rotate %d, %ls @ %d, windowed %d (%dx%d)",
        static_cast<unsigned>(app.config.games.size()), app.config.auto_start ? 1 : 0, app.config.timeout_seconds,
        app.config.orientation, app.config.touch_rotate, app.config.com_port.c_str(), app.config.baud_rate,
        app.config.windowed ? 1 : 0, app.config.window_width, app.config.window_height);

    app.fonts = LoadFontFiles(app.config);

    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    app.qpc_frequency = static_cast<double>(frequency.QuadPart);

    for (bool first = true;; first = false) {
        const SessionResult session = RunMenuSession(app, first);
        if (session.outcome == Outcome::Launch) {
            RunGame(app, session.index);
            continue;
        }
        if (session.outcome == Outcome::Reload) {
            Log(L"window: mode changed, recreating the window");
            continue;
        }
        if (session.outcome == Outcome::Desktop) {
            if (!IsExplorerRunning()) {
                Log(L"desktop: starting explorer.exe -> %ls", StartExplorer() ? L"ok" : L"failed");
            }
        }
        break;
    }

    RestoreDisplay();
    Log(L"exit");
    LogClose();
    return 0;
}
