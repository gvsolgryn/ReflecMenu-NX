#pragma once

#include <optional>
#include <string>
#include <vector>

constexpr int kNoOrientation = -1;   // leave the display alone

struct GameEntry {
    std::wstring name;                   // INI section name, shown as the title text fallback
    std::wstring launch;                 // absolute path
    std::wstring image;                  // absolute path or empty (title text is drawn instead)
    int          orientation = kNoOrientation;   // display orientation while this game runs (spice2x values 0..3)
};

struct Config {
    std::vector<GameEntry> games;
    bool         auto_start = true;        // first menu only
    int          timeout_seconds = 5;      // auto start delay; 0 also disables
    int          orientation = kNoOrientation;   // menu display orientation (spice2x values 0..3)
    int          touch_rotate = 0;         // 0 / 90 / 180 / 270, clockwise
    std::wstring background;               // absolute path or empty
    std::wstring font;                     // absolute path or empty
    float        font_size = 60.0f;
    std::wstring com_port = L"COM1";
    int          baud_rate = 38400;
    std::wstring desktop_item;             // empty = no "exit to desktop" card
    bool         windowed = false;         // run in a window (PC testing): no cursor hiding, no display rotation
    int          window_width = 1280;      // window client size when windowed
    int          window_height = 720;

    bool AutoStartEnabled() const { return auto_start && timeout_seconds > 0; }
};

constexpr int kMinWindowWidth = 320;
constexpr int kMinWindowHeight = 240;
constexpr int kMaxWindowSide = 8192;

// "1280x720" (x or X). False when malformed or outside the limits above.
bool ParseWindowSize(const std::wstring& text, int& width, int& height);

// Parses INI text. Relative paths are resolved against base_dir.
Config ParseConfig(const std::wstring& text, const std::wstring& base_dir);

// Reads and parses an INI file. Returns nullopt when the file cannot be read.
// When `background` is not set, uses test.bmp next to the INI if it exists.
std::optional<Config> LoadConfig(const std::wstring& ini_path);

// INI text for `config`. Paths inside base_dir are written relative to it.
std::wstring SerializeConfig(const Config& config, const std::wstring& base_dir);

// Empty when `config` can be saved; otherwise a message naming the problem.
std::wstring ValidateConfig(const Config& config);

// Writes the INI as UTF-8 (with BOM, so XP Notepad detects it). The previous file
// is kept as <ini>.bak and the new one replaces it atomically.
bool SaveConfig(const std::wstring& ini_path, const Config& config, std::wstring* error);

// Last played game name, kept in ReflecMenu.state next to the INI.
std::wstring StatePathFor(const std::wstring& ini_path);
std::wstring LoadLastPlayed(const std::wstring& state_path);
bool SaveLastPlayed(const std::wstring& state_path, const std::wstring& name);
