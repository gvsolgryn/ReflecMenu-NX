#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

// Text encoding ---------------------------------------------------------------

bool IsValidUtf8(const uint8_t* data, size_t size);
std::wstring Utf8ToWide(const std::string& text);
std::string WideToUtf8(const std::wstring& text);

// Decodes file bytes to text: UTF-16LE (BOM) or UTF-8 (BOM optional) first,
// falling back to the system ANSI code page when the bytes are not valid UTF-8.
std::wstring DecodeText(const std::vector<uint8_t>& bytes);

// Strings ---------------------------------------------------------------------

std::wstring Trim(const std::wstring& text);
std::wstring ToLowerAscii(const std::wstring& text);
bool EqualsIgnoreCaseAscii(const std::wstring& a, const std::wstring& b);
bool EndsWithIgnoreCaseAscii(const std::wstring& text, const std::wstring& suffix);

// Paths -----------------------------------------------------------------------

// Directory part of a path without the trailing separator ("" if none).
std::wstring DirectoryOf(const std::wstring& path);
// True for drive (C:...), UNC (\\...) and root-relative (\...) paths.
bool IsAbsolutePath(const std::wstring& path);
std::wstring JoinPath(const std::wstring& dir, const std::wstring& name);
// GetFullPathNameW; returns the input unchanged on failure.
std::wstring FullPath(const std::wstring& path);
// Empty stays empty; relative paths are resolved against base_dir.
std::wstring ResolvePath(const std::wstring& base_dir, const std::wstring& path);
bool FileExists(const std::wstring& path);
bool ReadFileBytes(const std::wstring& path, std::vector<uint8_t>& out);
// Creates or truncates `path` and writes all bytes (flushed before closing).
bool WriteFileBytes(const std::wstring& path, const std::vector<uint8_t>& bytes);
// `path` relative to base_dir when it lies inside it (ASCII case-insensitive), else unchanged.
std::wstring RelativeTo(const std::wstring& base_dir, const std::wstring& path);
std::wstring ModuleDirectory();
