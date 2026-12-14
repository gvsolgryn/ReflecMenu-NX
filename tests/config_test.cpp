#include <string>
#include <vector>

#include <windows.h>

#include "check.h"
#include "config.h"
#include "util.h"

namespace {

std::wstring TempDir()
{
    wchar_t base[MAX_PATH];
    GetTempPathW(MAX_PATH, base);
    std::wstring dir = JoinPath(base, L"reflecmenu_config_test_" + std::to_wstring(GetCurrentProcessId()));
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

void WriteBytes(const std::wstring& path, const std::vector<uint8_t>& bytes)
{
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD written = 0;
    WriteFile(file, bytes.data(), static_cast<DWORD>(bytes.size()), &written, nullptr);
    CloseHandle(file);
}

std::vector<uint8_t> Utf8Bytes(const std::wstring& text, bool bom)
{
    std::vector<uint8_t> bytes;
    if (bom) {
        bytes = {0xEF, 0xBB, 0xBF};
    }
    const std::string utf8 = WideToUtf8(text);
    bytes.insert(bytes.end(), utf8.begin(), utf8.end());
    return bytes;
}

void TestLegacyExample()
{
    const Config c = ParseConfig(L"[Colette]\n"
                                 L"launch=D:\\MBR-colette\\contents\\gamestart.bat\n"
                                 L"\n"
                                 L"[Groovin'!!]\n"
                                 L"launch=D:\\MBR-groovin\\contents\\gamestart.bat\n"
                                 L"\n"
                                 L"[Volzza]\n"
                                 L"launch=D:\\MBR-volzza\\contents\\gamestart.bat\n",
                                 L"C:\\cab");
    CHECK(c.games.size() == 3);
    if (c.games.size() == 3) {
        CHECK(c.games[0].name == L"Colette");
        CHECK(c.games[1].name == L"Groovin'!!");
        CHECK(c.games[2].name == L"Volzza");
        CHECK(c.games[0].launch == L"D:\\MBR-colette\\contents\\gamestart.bat");
        CHECK(c.games[2].launch == L"D:\\MBR-volzza\\contents\\gamestart.bat");
    }
    // Defaults
    CHECK(c.timeout_seconds == 5);
    CHECK(c.orientation == -1);
    CHECK(c.touch_rotate == 0);
    CHECK(c.com_port == L"COM1");
    CHECK(c.baud_rate == 38400);
    CHECK(c.font_size == 60.0f);
    CHECK(c.desktop_item.empty());
}

void TestSettingsSection()
{
    const Config c = ParseConfig(L"[ReflecMenu]\n"
                                 L"timeout = 12\n"
                                 L"orientation=1\n"
                                 L"touch_rotate=270\n"
                                 L"font_size=72\n"
                                 L"com_port=COM3\n"
                                 L"baud_rate=115200\n"
                                 L"desktop_item=Desktop\n"
                                 L"[Game]\n"
                                 L"launch=D:\\g.bat\n",
                                 L"C:\\cab");
    CHECK(c.games.size() == 1);
    CHECK(c.timeout_seconds == 12);
    CHECK(c.orientation == 1);
    CHECK(c.touch_rotate == 270);
    CHECK(c.font_size == 72.0f);
    CHECK(c.com_port == L"COM3");
    CHECK(c.baud_rate == 115200);
    CHECK(c.desktop_item == L"Desktop");
}

void TestSettingsClampAndReject()
{
    const Config c = ParseConfig(L"[reflecmenu]\n"
                                 L"TIMEOUT=99999\n"
                                 L"orientation=7\n"
                                 L"touch_rotate=45\n"
                                 L"font_size=2\n"
                                 L"baud_rate=-5\n"
                                 L"com_port=\n"
                                 L"[G]\nlaunch=x.bat\n",
                                 L"C:\\cab");
    CHECK(c.timeout_seconds == 3600);
    CHECK(c.orientation == -1);
    CHECK(c.touch_rotate == 0);
    CHECK(c.font_size == 8.0f);
    CHECK(c.baud_rate == 38400);
    CHECK(c.com_port == L"COM1");

    const Config d = ParseConfig(L"[ReflecMenu]\ntimeout=abc\nfont_size=999\n[G]\nlaunch=x.bat\n", L"C:\\cab");
    CHECK(d.timeout_seconds == 5);
    CHECK(d.font_size == 256.0f);
}

void TestWhitespaceCommentsAndCrlf()
{
    const Config c = ParseConfig(L"; comment\r\n"
                                 L"# another\r\n"
                                 L"stray=ignored\r\n"
                                 L"   [  Spaced Name  ]   \r\n"
                                 L"\tLaunch\t=\t  D:\\a b\\run.bat  \r\n"
                                 L"[No Launch]\r\n"
                                 L"other=1\r\n"
                                 L"[Last]\r\n"
                                 L"launch=D:\\last.bat",
                                 L"C:\\cab");
    CHECK(c.games.size() == 2);
    if (c.games.size() == 2) {
        CHECK(c.games[0].name == L"Spaced Name");
        CHECK(c.games[0].launch == L"D:\\a b\\run.bat");
        CHECK(c.games[1].name == L"Last");
        CHECK(c.games[1].launch == L"D:\\last.bat");
    }
}

void TestRelativePathsUseIniDirectory()
{
    const Config c = ParseConfig(L"[ReflecMenu]\n"
                                 L"background=..\\art\\bg.bmp\n"
                                 L"font=fonts\\a.ttf\n"
                                 L"[Game]\n"
                                 L"launch=games\\run.bat\n",
                                 L"C:\\cab\\menu");
    CHECK(c.background == L"C:\\cab\\art\\bg.bmp");
    CHECK(c.font == L"C:\\cab\\menu\\fonts\\a.ttf");
    CHECK(c.games.size() == 1 && c.games[0].launch == L"C:\\cab\\menu\\games\\run.bat");
}

void TestLoadUtf8WithAndWithoutBom()
{
    const std::wstring dir = TempDir();
    const std::wstring text = L"[\uB9AC\uD50C\uB809\uBE44\uD2B8 \u30B3\u30EC\u30C3\u30C8]\r\nlaunch=D:\\x.bat\r\n";

    const std::wstring with_bom = JoinPath(dir, L"bom.ini");
    WriteBytes(with_bom, Utf8Bytes(text, true));
    std::optional<Config> a = LoadConfig(with_bom);
    CHECK(a.has_value());
    CHECK(a && a->games.size() == 1 && a->games[0].name == L"\uB9AC\uD50C\uB809\uBE44\uD2B8 \u30B3\u30EC\u30C3\u30C8");

    const std::wstring without_bom = JoinPath(dir, L"nobom.ini");
    WriteBytes(without_bom, Utf8Bytes(text, false));
    std::optional<Config> b = LoadConfig(without_bom);
    CHECK(b && b->games.size() == 1 && b->games[0].name == a->games[0].name);

    // UTF-16LE with BOM (Notepad "Unicode")
    std::vector<uint8_t> utf16 = {0xFF, 0xFE};
    for (wchar_t ch : text) {
        utf16.push_back(static_cast<uint8_t>(ch & 0xFF));
        utf16.push_back(static_cast<uint8_t>(ch >> 8));
    }
    const std::wstring wide = JoinPath(dir, L"utf16.ini");
    WriteBytes(wide, utf16);
    std::optional<Config> u = LoadConfig(wide);
    CHECK(u && u->games.size() == 1 && u->games[0].name == a->games[0].name);

    DeleteFileW(with_bom.c_str());
    DeleteFileW(without_bom.c_str());
    DeleteFileW(wide.c_str());
    RemoveDirectoryW(dir.c_str());
}

void TestInvalidUtf8FallsBackToAnsi()
{
    const std::wstring dir = TempDir();
    const std::wstring path = JoinPath(dir, L"ansi.ini");
    // "\xE9\xE9" is invalid UTF-8 but a valid pair in CP949/CP932/CP1252; the
    // file must still parse through the ANSI fallback.
    WriteBytes(path, {'[', 'C', 'a', 'f', 'e', ']', '\n', 'l', 'a', 'u', 'n', 'c', 'h', '=', 'D', ':', '\\',
                      0xE9, 0xE9, '.', 'b', 'a', 't', '\n'});
    std::optional<Config> c = LoadConfig(path);
    CHECK(c && c->games.size() == 1);
    if (c && c->games.size() == 1) {
        CHECK(c->games[0].name == L"Cafe");
        CHECK(c->games[0].launch.compare(0, 3, L"D:\\") == 0);
        CHECK(EndsWithIgnoreCaseAscii(c->games[0].launch, L".bat"));
    }
    DeleteFileW(path.c_str());
    RemoveDirectoryW(dir.c_str());
}

void TestMissingFileAndBackgroundFallback()
{
    CHECK(!LoadConfig(L"C:\\definitely\\missing\\games.ini").has_value());

    const std::wstring dir = TempDir();
    const std::wstring ini = JoinPath(dir, L"games.ini");
    const std::wstring bmp = JoinPath(dir, L"test.bmp");
    WriteBytes(ini, Utf8Bytes(L"[G]\nlaunch=run.bat\n", false));

    std::optional<Config> without = LoadConfig(ini);
    CHECK(without && without->background.empty());
    CHECK(without && without->games.size() == 1 && without->games[0].launch == JoinPath(dir, L"run.bat"));

    WriteBytes(bmp, {'B', 'M'});
    std::optional<Config> with = LoadConfig(ini);
    CHECK(with && with->background == bmp);

    DeleteFileW(ini.c_str());
    DeleteFileW(bmp.c_str());
    RemoveDirectoryW(dir.c_str());
}

void TestGameKeysAndAutoStart()
{
    const Config c = ParseConfig(L"[ReflecMenu]\n"
                                 L"auto_start=off\n"
                                 L"timeout=7\n"
                                 L"[Volzza]\n"
                                 L"launch=D:\\v.bat\n"
                                 L"image=art\\volzza.png\n"
                                 L"orientation=1\n"
                                 L"[Colette]\n"
                                 L"launch=D:\\c.bat\n"
                                 L"orientation=9\n",
                                 L"C:\\cab");
    CHECK(!c.auto_start);
    CHECK(c.timeout_seconds == 7);
    CHECK(!c.AutoStartEnabled());
    CHECK(c.games.size() == 2);
    if (c.games.size() == 2) {
        CHECK(c.games[0].image == L"C:\\cab\\art\\volzza.png");
        CHECK(c.games[0].orientation == 1);
        CHECK(c.games[1].image.empty());
        CHECK(c.games[1].orientation == kNoOrientation);   // out of range is ignored
    }

    // timeout=0 keeps the old meaning: auto start off.
    const Config zero = ParseConfig(L"[ReflecMenu]\ntimeout=0\n[G]\nlaunch=x.bat\n", L"C:\\cab");
    CHECK(zero.auto_start && !zero.AutoStartEnabled());
    CHECK(ParseConfig(L"[G]\nlaunch=x.bat\n", L"C:\\cab").AutoStartEnabled());
}

void TestWindowSettings()
{
    const Config defaults = ParseConfig(L"[G]\nlaunch=x.bat\n", L"C:\\cab");
    CHECK(!defaults.windowed);
    CHECK(defaults.window_width == 1280 && defaults.window_height == 720);

    const Config c = ParseConfig(L"[ReflecMenu]\nwindowed=yes\nwindow_size = 1080X1920\n[G]\nlaunch=x.bat\n", L"C:\\cab");
    CHECK(c.windowed);
    CHECK(c.window_width == 1080 && c.window_height == 1920);

    // Malformed or out-of-range sizes keep the previous value.
    const wchar_t* const bad[] = {L"1280", L"x720", L"1280x", L"100x100", L"9000x720", L"1280x720px", L"axb"};
    for (const wchar_t* size : bad) {
        const Config b = ParseConfig(std::wstring(L"[ReflecMenu]\nwindow_size=") + size + L"\n", L"C:\\cab");
        CHECK(b.window_width == 1280 && b.window_height == 720);
    }

    int w = 0;
    int h = 0;
    CHECK(ParseWindowSize(L"320x240", w, h) && w == 320 && h == 240);
    CHECK(ParseWindowSize(L"8192x8192", w, h) && w == 8192 && h == 8192);
    CHECK(!ParseWindowSize(L"319x240", w, h));
}

void TestSerializeRoundTrip()
{
    Config c;
    c.auto_start = false;
    c.timeout_seconds = 12;
    c.orientation = 0;
    c.touch_rotate = 270;
    c.background = L"C:\\cab\\menu\\bg.png";
    c.font = L"E:\\fonts\\a.ttf";
    c.font_size = 48;
    c.com_port = L"COM3";
    c.baud_rate = 9600;
    c.desktop_item = L"\uBC14\uD0D5\uD654\uBA74";
    c.windowed = true;
    c.window_width = 1080;
    c.window_height = 1920;
    c.games.push_back(GameEntry{L"\uB9AC\uD50C\uB809 Volzza", L"D:\\MBR\\contents\\gamestart.bat",
                                L"C:\\cab\\menu\\art\\v.png", 1});
    c.games.push_back(GameEntry{L"Colette", L"C:\\cab\\menu\\c.bat", L"", kNoOrientation});

    const std::wstring text = SerializeConfig(c, L"C:\\cab\\menu");
    CHECK(text.find(L"background=bg.png\r\n") != std::wstring::npos);        // relative inside the INI folder
    CHECK(text.find(L"font=E:\\fonts\\a.ttf\r\n") != std::wstring::npos);    // absolute outside it
    CHECK(text.find(L"image=art\\v.png\r\n") != std::wstring::npos);

    const Config r = ParseConfig(text, L"C:\\cab\\menu");
    CHECK(r.auto_start == c.auto_start);
    CHECK(r.timeout_seconds == c.timeout_seconds);
    CHECK(r.orientation == c.orientation);
    CHECK(r.touch_rotate == c.touch_rotate);
    CHECK(r.background == c.background);
    CHECK(r.font == c.font);
    CHECK(r.font_size == c.font_size);
    CHECK(r.com_port == c.com_port);
    CHECK(r.baud_rate == c.baud_rate);
    CHECK(r.desktop_item == c.desktop_item);
    CHECK(r.windowed == c.windowed);
    CHECK(r.window_width == c.window_width && r.window_height == c.window_height);
    CHECK(r.games.size() == 2);
    if (r.games.size() == 2) {
        for (size_t i = 0; i < 2; ++i) {
            CHECK(r.games[i].name == c.games[i].name);
            CHECK(r.games[i].launch == c.games[i].launch);
            CHECK(r.games[i].image == c.games[i].image);
            CHECK(r.games[i].orientation == c.games[i].orientation);
        }
    }

    // A menu without an orientation must stay "leave the display alone".
    Config plain;
    plain.games.push_back(GameEntry{L"G", L"C:\\g.bat", L"", kNoOrientation});
    CHECK(ParseConfig(SerializeConfig(plain, L"C:\\"), L"C:\\").orientation == kNoOrientation);
}

void TestValidate()
{
    Config c;
    CHECK(!ValidateConfig(c).empty());   // no games
    c.games.push_back(GameEntry{L"Volzza", L"D:\\v.bat", L"", kNoOrientation});
    CHECK(ValidateConfig(c).empty());

    const wchar_t* const bad_names[] = {L"", L" Volzza", L"A]B", L"[A", L";A", L"#A", L"reflecmenu", L"A\nB"};
    for (const wchar_t* name : bad_names) {
        Config d = c;
        d.games[0].name = name;
        CHECK(!ValidateConfig(d).empty());
    }
    Config no_launch = c;
    no_launch.games[0].launch.clear();
    CHECK(!ValidateConfig(no_launch).empty());

    Config duplicate = c;
    duplicate.games.push_back(GameEntry{L"VOLZZA", L"D:\\w.bat", L"", kNoOrientation});
    CHECK(!ValidateConfig(duplicate).empty());

    Config newline = c;
    newline.games[0].image = L"a\r\nb.png";
    CHECK(!ValidateConfig(newline).empty());
}

void TestSaveConfigAndLastPlayed()
{
    const std::wstring dir = TempDir();
    const std::wstring ini = JoinPath(dir, L"games.ini");
    WriteBytes(ini, Utf8Bytes(L"[Old]\nlaunch=old.bat\n", false));

    Config c;
    c.games.push_back(GameEntry{L"\uCF5C\uB808\uD2B8", JoinPath(dir, L"c.bat"), JoinPath(dir, L"c.png"), 0});
    std::wstring error;
    CHECK(SaveConfig(ini, c, &error));
    CHECK(error.empty());

    std::vector<uint8_t> bytes;
    CHECK(ReadFileBytes(ini, bytes));
    CHECK(bytes.size() > 3 && bytes[0] == 0xEF && bytes[1] == 0xBB && bytes[2] == 0xBF);
    std::optional<Config> loaded = LoadConfig(ini);
    CHECK(loaded && loaded->games.size() == 1);
    if (loaded && loaded->games.size() == 1) {
        CHECK(loaded->games[0].name == c.games[0].name);
        CHECK(loaded->games[0].launch == c.games[0].launch);
        CHECK(loaded->games[0].image == c.games[0].image);
        CHECK(loaded->games[0].orientation == 0);
    }
    std::optional<Config> backup = LoadConfig(ini + L".bak");
    CHECK(backup && backup->games.size() == 1 && backup->games[0].name == L"Old");
    CHECK(!FileExists(ini + L".tmp"));

    // Invalid configs are not written.
    Config invalid;
    CHECK(!SaveConfig(ini, invalid, &error));
    CHECK(!error.empty());
    std::optional<Config> unchanged = LoadConfig(ini);
    CHECK(unchanged && unchanged->games.size() == 1);

    const std::wstring state = StatePathFor(ini);
    CHECK(state == JoinPath(dir, L"ReflecMenu.state"));
    CHECK(LoadLastPlayed(state).empty());
    CHECK(SaveLastPlayed(state, L"\uCF5C\uB808\uD2B8"));
    CHECK(LoadLastPlayed(state) == L"\uCF5C\uB808\uD2B8");

    DeleteFileW(ini.c_str());
    DeleteFileW((ini + L".bak").c_str());
    DeleteFileW(state.c_str());
    RemoveDirectoryW(dir.c_str());
}

}  // namespace

int main()
{
    TestGameKeysAndAutoStart();
    TestWindowSettings();
    TestSerializeRoundTrip();
    TestValidate();
    TestSaveConfigAndLastPlayed();
    TestLegacyExample();
    TestSettingsSection();
    TestSettingsClampAndReject();
    TestWhitespaceCommentsAndCrlf();
    TestRelativePathsUseIniDirectory();
    TestLoadUtf8WithAndWithoutBom();
    TestInvalidUtf8FallsBackToAnsi();
    TestMissingFileAndBackgroundFallback();
    return Finish("config_test");
}
