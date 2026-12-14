#include "util.h"

#include <windows.h>

bool IsValidUtf8(const uint8_t* data, size_t size)
{
    size_t i = 0;
    while (i < size) {
        const uint8_t c = data[i];
        if (c < 0x80) {
            ++i;
            continue;
        }

        size_t extra;
        uint32_t min_code;
        uint32_t code;
        if ((c & 0xE0) == 0xC0) {
            extra = 1;
            min_code = 0x80;
            code = c & 0x1F;
        } else if ((c & 0xF0) == 0xE0) {
            extra = 2;
            min_code = 0x800;
            code = c & 0x0F;
        } else if ((c & 0xF8) == 0xF0) {
            extra = 3;
            min_code = 0x10000;
            code = c & 0x07;
        } else {
            return false;
        }

        if (size - i <= extra) {
            return false;
        }
        for (size_t k = 1; k <= extra; ++k) {
            const uint8_t cc = data[i + k];
            if ((cc & 0xC0) != 0x80) {
                return false;
            }
            code = (code << 6) | (cc & 0x3F);
        }
        if (code < min_code || code > 0x10FFFF || (code >= 0xD800 && code <= 0xDFFF)) {
            return false;
        }
        i += extra + 1;
    }
    return true;
}

static std::wstring MultiByteToWide(UINT code_page, const char* data, int size)
{
    if (size <= 0) {
        return {};
    }
    const int length = MultiByteToWideChar(code_page, 0, data, size, nullptr, 0);
    if (length <= 0) {
        return {};
    }
    std::wstring result(static_cast<size_t>(length), L'\0');
    MultiByteToWideChar(code_page, 0, data, size, result.data(), length);
    return result;
}

std::wstring Utf8ToWide(const std::string& text)
{
    return MultiByteToWide(CP_UTF8, text.data(), static_cast<int>(text.size()));
}

std::string WideToUtf8(const std::wstring& text)
{
    if (text.empty()) {
        return {};
    }
    const int size = static_cast<int>(text.size());
    const int length = WideCharToMultiByte(CP_UTF8, 0, text.data(), size, nullptr, 0, nullptr, nullptr);
    if (length <= 0) {
        return {};
    }
    std::string result(static_cast<size_t>(length), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), size, result.data(), length, nullptr, nullptr);
    return result;
}

std::wstring DecodeText(const std::vector<uint8_t>& bytes)
{
    const uint8_t* data = bytes.data();
    size_t size = bytes.size();

    if (size >= 2 && data[0] == 0xFF && data[1] == 0xFE) {
        std::wstring result((size - 2) / 2, L'\0');
        for (size_t i = 0; i < result.size(); ++i) {
            result[i] = static_cast<wchar_t>(data[2 + i * 2] | (data[3 + i * 2] << 8));
        }
        return result;
    }

    if (size >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) {
        data += 3;
        size -= 3;
    }

    const UINT code_page = IsValidUtf8(data, size) ? CP_UTF8 : CP_ACP;
    return MultiByteToWide(code_page, reinterpret_cast<const char*>(data), static_cast<int>(size));
}

std::wstring Trim(const std::wstring& text)
{
    size_t begin = 0;
    size_t end = text.size();
    while (begin < end && (text[begin] == L' ' || text[begin] == L'\t')) {
        ++begin;
    }
    while (end > begin && (text[end - 1] == L' ' || text[end - 1] == L'\t')) {
        --end;
    }
    return text.substr(begin, end - begin);
}

std::wstring ToLowerAscii(const std::wstring& text)
{
    std::wstring result = text;
    for (wchar_t& c : result) {
        if (c >= L'A' && c <= L'Z') {
            c = static_cast<wchar_t>(c - L'A' + L'a');
        }
    }
    return result;
}

bool EqualsIgnoreCaseAscii(const std::wstring& a, const std::wstring& b)
{
    return a.size() == b.size() && ToLowerAscii(a) == ToLowerAscii(b);
}

bool EndsWithIgnoreCaseAscii(const std::wstring& text, const std::wstring& suffix)
{
    return text.size() >= suffix.size() &&
           EqualsIgnoreCaseAscii(text.substr(text.size() - suffix.size()), suffix);
}

std::wstring DirectoryOf(const std::wstring& path)
{
    const size_t slash = path.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        return {};
    }
    // Keep the root separator for "C:\" style paths.
    if (slash == 2 && path.size() >= 3 && path[1] == L':') {
        return path.substr(0, 3);
    }
    return path.substr(0, slash);
}

bool IsAbsolutePath(const std::wstring& path)
{
    if (path.size() >= 2 && path[1] == L':') {
        return true;
    }
    return !path.empty() && (path[0] == L'\\' || path[0] == L'/');
}

std::wstring JoinPath(const std::wstring& dir, const std::wstring& name)
{
    if (dir.empty()) {
        return name;
    }
    const wchar_t last = dir.back();
    if (last == L'\\' || last == L'/') {
        return dir + name;
    }
    return dir + L'\\' + name;
}

std::wstring FullPath(const std::wstring& path)
{
    if (path.empty()) {
        return path;
    }
    const DWORD length = GetFullPathNameW(path.c_str(), 0, nullptr, nullptr);
    if (length == 0) {
        return path;
    }
    std::wstring result(length, L'\0');
    const DWORD written = GetFullPathNameW(path.c_str(), length, result.data(), nullptr);
    if (written == 0 || written >= length) {
        return path;
    }
    result.resize(written);
    return result;
}

std::wstring ResolvePath(const std::wstring& base_dir, const std::wstring& path)
{
    if (path.empty()) {
        return {};
    }
    return FullPath(IsAbsolutePath(path) ? path : JoinPath(base_dir, path));
}

bool FileExists(const std::wstring& path)
{
    const DWORD attributes = GetFileAttributesW(path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0;
}

bool ReadFileBytes(const std::wstring& path, std::vector<uint8_t>& out)
{
    out.clear();
    HANDLE file = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }

    bool ok = false;
    const DWORD size = GetFileSize(file, nullptr);
    if (size != INVALID_FILE_SIZE) {
        out.resize(size);
        DWORD total = 0;
        ok = true;
        while (total < size) {
            DWORD read = 0;
            if (!ReadFile(file, out.data() + total, size - total, &read, nullptr) || read == 0) {
                ok = false;
                break;
            }
            total += read;
        }
    }
    CloseHandle(file);
    if (!ok) {
        out.clear();
    }
    return ok;
}

bool WriteFileBytes(const std::wstring& path, const std::vector<uint8_t>& bytes)
{
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    DWORD total = 0;
    bool ok = true;
    while (total < bytes.size()) {
        DWORD written = 0;
        if (!WriteFile(file, bytes.data() + total, static_cast<DWORD>(bytes.size()) - total, &written, nullptr) ||
            written == 0) {
            ok = false;
            break;
        }
        total += written;
    }
    ok = FlushFileBuffers(file) && ok;
    CloseHandle(file);
    return ok;
}

std::wstring RelativeTo(const std::wstring& base_dir, const std::wstring& path)
{
    if (base_dir.empty()) {
        return path;
    }
    const std::wstring prefix = base_dir.back() == L'\\' ? base_dir : base_dir + L'\\';
    if (path.size() > prefix.size() && EqualsIgnoreCaseAscii(path.substr(0, prefix.size()), prefix)) {
        return path.substr(prefix.size());
    }
    return path;
}

std::wstring ModuleDirectory()
{
    std::wstring path(MAX_PATH, L'\0');
    for (;;) {
        const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
        if (length == 0) {
            return {};
        }
        if (length < path.size()) {
            path.resize(length);
            return DirectoryOf(path);
        }
        path.resize(path.size() * 2);
    }
}
