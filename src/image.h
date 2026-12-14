#pragma once

#include <cstdint>
#include <string>
#include <vector>

struct Image {
    int width = 0;
    int height = 0;
    // Top-down rows, one uint32 per pixel laid out as D3DFMT_A8R8G8B8 (0xAARRGGBB).
    std::vector<uint32_t> pixels;
};

constexpr int kMaxImageSide = 8192;   // D3D9 texture limit on the cabinet GPU (Radeon E4690)

// Decodes BMP, PNG or JPEG (stb_image). Rejects images larger than kMaxImageSide.
bool DecodeImage(const std::vector<uint8_t>& data, Image& out, std::wstring* error);

// Reads `path` (wide path) and decodes it.
bool LoadImageFile(const std::wstring& path, Image& out, std::wstring* error);
