#include "config.h"

#include <cwchar>

#include <windows.h>

#include "util.h"

namespace {

const wchar_t kSettingsSection[] = L"reflecmenu";

bool ParseInt(const std::wstring& text, int& out)
{
    if (text.empty()) {
        return false;
    }
    wchar_t* end = nullptr;
    const long value = std::wcstol(text.c_str(), &end, 10);
    if (end == text.c_str() || *end != L'\0') {
        return false;
    }
    out = static_cast<int>(value);
    return true;
}

int Clamp(int value, int low, int high)
{
    return value < low ? low : (value > high ? high : value);
}

bool ParseBool(const std::wstring& text, bool& out)
{
    const std::wstring value = ToLowerAscii(text);
    if (value == L"1" || value == L"true" || value == L"yes" || value == L"on") {
        out = true;
        return true;
    }
    if (value == L"0" || value == L"false" || value == L"no" || value == L"off") {
        out = false;
        return true;
    }
    return false;
}

// Empty = no orientation; 0..3 = spice2x value. Anything else leaves `out` unchanged.
void ParseOrientation(const std::wstring& value, int& out)
{
    int number = 0;
    if (value.empty()) {
        out = kNoOrientation;
    } else if (ParseInt(value, number) && number >= 0 && number <= 3) {
        out = number;
    }
}

void ApplySetting(Config& config, const std::wstring& key, const std::wstring& value,
                  const std::wstring& base_dir)
{
    int number = 0;
    if (key == L"timeout") {
        if (ParseInt(value, number)) {
            config.timeout_seconds = Clamp(number, 0, 3600);
        }
    } else if (key == L"auto_start") {
        ParseBool(value, config.auto_start);
    } else if (key == L"orientation") {
        ParseOrientation(value, config.orientation);
    } else if (key == L"touch_rotate") {
        if (ParseInt(value, number) && (number == 0 || number == 90 || number == 180 || number == 270)) {
            config.touch_rotate = number;
        }
    } else if (key == L"background") {
        config.background = ResolvePath(base_dir, value);
    } else if (key == L"font") {
        config.font = ResolvePath(base_dir, value);
    } else if (key == L"font_size") {
        if (ParseInt(value, number)) {
            config.font_size = static_cast<float>(Clamp(number, 8, 256));
        }
    } else if (key == L"com_port") {
        if (!value.empty()) {
            config.com_port = value;
        }
    } else if (key == L"baud_rate") {
        if (ParseInt(value, number) && number > 0) {
            config.baud_rate = number;
        }
    } else if (key == L"desktop_item") {
        config.desktop_item = value;
    } else if (key == L"windowed") {
        ParseBool(value, config.windowed);
    } else if (key == L"window_size") {
        ParseWindowSize(value, config.window_width, config.window_height);
    }
}

}  // namespace

bool ParseWindowSize(const std::wstring& text, int& width, int& height)
{
    const size_t x = text.find_first_of(L"xX");
    if (x == std::wstring::npos) {
        return false;
    }
    int w = 0;
    int h = 0;
    if (!ParseInt(Trim(text.substr(0, x)), w) || !ParseInt(Trim(text.substr(x + 1)), h)) {
        return false;
    }
    if (w < kMinWindowWidth || h < kMinWindowHeight || w > kMaxWindowSide || h > kMaxWindowSide) {
        return false;
    }
    width = w;
    height = h;
    return true;
}

Config ParseConfig(const std::wstring& text, const std::wstring& base_dir)
{
    Config config;

    enum class Section { None, Settings, Game };
    Section section = Section::None;
    GameEntry pending;

    auto flush_game = [&]() {
        if (section == Section::Game && !pending.launch.empty()) {
            config.games.push_back(pending);
        }
        pending = GameEntry{};
    };

    size_t line_start = 0;
    while (line_start <= text.size()) {
        size_t line_end = text.find(L'\n', line_start);
        if (line_end == std::wstring::npos) {
            line_end = text.size();
        }
        std::wstring line = text.substr(line_start, line_end - line_start);
        line_start = line_end + 1;

        if (!line.empty() && line.back() == L'\r') {
            line.pop_back();
        }
        line = Trim(line);
        if (line.empty() || line[0] == L';' || line[0] == L'#') {
            continue;
        }

        if (line.size() >= 3 && line.front() == L'[' && line.back() == L']') {
            flush_game();
            const std::wstring name = Trim(line.substr(1, line.size() - 2));
            if (EqualsIgnoreCaseAscii(name, kSettingsSection)) {
                section = Section::Settings;
            } else {
                section = Section::Game;
                pending.name = name;
            }
            continue;
        }

        const size_t equals = line.find(L'=');
        if (equals == std::wstring::npos) {
            continue;
        }
        const std::wstring key = ToLowerAscii(Trim(line.substr(0, equals)));
        const std::wstring value = Trim(line.substr(equals + 1));

        if (section == Section::Settings) {
            ApplySetting(config, key, value, base_dir);
        } else if (section == Section::Game) {
            if (key == L"launch") {
                pending.launch = ResolvePath(base_dir, value);
            } else if (key == L"image") {
                pending.image = ResolvePath(base_dir, value);
            } else if (key == L"orientation") {
                ParseOrientation(value, pending.orientation);
            }
        }
    }
    flush_game();

    return config;
}

std::optional<Config> LoadConfig(const std::wstring& ini_path)
{
    std::vector<uint8_t> bytes;
    if (!ReadFileBytes(ini_path, bytes)) {
        return std::nullopt;
    }

    const std::wstring base_dir = DirectoryOf(FullPath(ini_path));
    Config config = ParseConfig(DecodeText(bytes), base_dir);

    if (config.background.empty()) {
        const std::wstring fallback = JoinPath(base_dir, L"test.bmp");
        if (FileExists(fallback)) {
            config.background = fallback;
        }
    }
    return config;
}

namespace {

void AppendLine(std::wstring& out, const std::wstring& key, const std::wstring& value)
{
    out += key;
    out += L'=';
    out += value;
    out += L"\r\n";
}

std::wstring OrientationText(int orientation)
{
    return orientation == kNoOrientation ? std::wstring() : std::to_wstring(orientation);
}

bool HasLineBreak(const std::wstring& text)
{
    return text.find_first_of(L"\r\n") != std::wstring::npos;
}

}  // namespace

std::wstring SerializeConfig(const Config& config, const std::wstring& base_dir)
{
    std::wstring out;
    out += L"; ReflecMenu settings. Written by the in-app settings screen (UTF-8).\r\n";
    out += L"[ReflecMenu]\r\n";
    AppendLine(out, L"auto_start", config.auto_start ? L"1" : L"0");
    AppendLine(out, L"timeout", std::to_wstring(config.timeout_seconds));
    AppendLine(out, L"orientation", OrientationText(config.orientation));
    AppendLine(out, L"touch_rotate", std::to_wstring(config.touch_rotate));
    AppendLine(out, L"background", RelativeTo(base_dir, config.background));
    AppendLine(out, L"font", RelativeTo(base_dir, config.font));
    AppendLine(out, L"font_size", std::to_wstring(static_cast<int>(config.font_size)));
    AppendLine(out, L"com_port", config.com_port);
    AppendLine(out, L"baud_rate", std::to_wstring(config.baud_rate));
    AppendLine(out, L"desktop_item", config.desktop_item);
    AppendLine(out, L"windowed", config.windowed ? L"1" : L"0");
    AppendLine(out, L"window_size",
               std::to_wstring(config.window_width) + L"x" + std::to_wstring(config.window_height));

    for (const GameEntry& game : config.games) {
        out += L"\r\n[" + game.name + L"]\r\n";
        AppendLine(out, L"launch", RelativeTo(base_dir, game.launch));
        if (!game.image.empty()) {
            AppendLine(out, L"image", RelativeTo(base_dir, game.image));
        }
        if (game.orientation != kNoOrientation) {
            AppendLine(out, L"orientation", OrientationText(game.orientation));
        }
    }
    return out;
}

std::wstring ValidateConfig(const Config& config)
{
    if (config.games.empty()) {
        return L"No games: add at least one game.";
    }
    const std::wstring paths[] = {config.background, config.font, config.desktop_item, config.com_port};
    for (const std::wstring& value : paths) {
        if (HasLineBreak(value)) {
            return L"Settings must not contain line breaks.";
        }
    }
    for (size_t i = 0; i < config.games.size(); ++i) {
        const GameEntry& game = config.games[i];
        const std::wstring label = L"Game " + std::to_wstring(i + 1) + L": ";
        if (game.name.empty()) {
            return label + L"name is empty.";
        }
        if (game.name != Trim(game.name)) {
            return label + L"name must not start or end with spaces.";
        }
        if (game.name.find_first_of(L"[]\r\n") != std::wstring::npos) {
            return label + L"name must not contain [ ] or line breaks.";
        }
        if (game.name[0] == L';' || game.name[0] == L'#') {
            return label + L"name must not start with ; or #.";
        }
        if (EqualsIgnoreCaseAscii(game.name, kSettingsSection)) {
            return label + L"\"ReflecMenu\" is reserved for settings.";
        }
        if (game.launch.empty()) {
            return label + L"launch path is empty.";
        }
        if (HasLineBreak(game.launch) || HasLineBreak(game.image)) {
            return label + L"paths must not contain line breaks.";
        }
        for (size_t j = 0; j < i; ++j) {
            if (EqualsIgnoreCaseAscii(config.games[j].name, game.name)) {
                return label + L"name is used twice.";
            }
        }
    }
    return std::wstring();
}

bool SaveConfig(const std::wstring& ini_path, const Config& config, std::wstring* error)
{
    const std::wstring problem = ValidateConfig(config);
    if (!problem.empty()) {
        if (error) {
            *error = problem;
        }
        return false;
    }

    const std::wstring full = FullPath(ini_path);
    const std::string utf8 = WideToUtf8(SerializeConfig(config, DirectoryOf(full)));
    std::vector<uint8_t> bytes = {0xEF, 0xBB, 0xBF};
    bytes.insert(bytes.end(), utf8.begin(), utf8.end());

    const std::wstring temp = full + L".tmp";
    if (!WriteFileBytes(temp, bytes)) {
        if (error) {
            *error = L"Cannot write " + temp;
        }
        return false;
    }
    if (FileExists(full)) {
        CopyFileW(full.c_str(), (full + L".bak").c_str(), FALSE);
    }
    if (!MoveFileExW(temp.c_str(), full.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        if (error) {
            *error = L"Cannot replace " + full + L" (error " + std::to_wstring(GetLastError()) + L")";
        }
        DeleteFileW(temp.c_str());
        return false;
    }
    return true;
}

std::wstring StatePathFor(const std::wstring& ini_path)
{
    return JoinPath(DirectoryOf(FullPath(ini_path)), L"ReflecMenu.state");
}

std::wstring LoadLastPlayed(const std::wstring& state_path)
{
    std::vector<uint8_t> bytes;
    if (!ReadFileBytes(state_path, bytes)) {
        return std::wstring();
    }
    const std::wstring text = DecodeText(bytes);
    const std::wstring prefix = L"last=";
    size_t start = 0;
    while (start < text.size()) {
        size_t end = text.find(L'\n', start);
        if (end == std::wstring::npos) {
            end = text.size();
        }
        std::wstring line = text.substr(start, end - start);
        if (!line.empty() && line.back() == L'\r') {
            line.pop_back();
        }
        line = Trim(line);
        if (line.compare(0, prefix.size(), prefix) == 0) {
            return Trim(line.substr(prefix.size()));
        }
        start = end + 1;
    }
    return std::wstring();
}

bool SaveLastPlayed(const std::wstring& state_path, const std::wstring& name)
{
    const std::string utf8 = WideToUtf8(L"last=" + name + L"\r\n");
    return WriteFileBytes(state_path, std::vector<uint8_t>(utf8.begin(), utf8.end()));
}
