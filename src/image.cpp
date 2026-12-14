#include "image.h"

#include <utility>

#include "util.h"

// stb_image: memory decoding only, no thread_local (it would pull Vista-only TLS
// support into the XP build), and only the formats the menu uses.
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_NO_THREAD_LOCALS
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_ONLY_BMP
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wimplicit-fallthrough"
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif
#include "stb_image.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace {

bool Fail(std::wstring* error, const std::wstring& message)
{
    if (error) {
        *error = message;
    }
    return false;
}

uint32_t ReadU32(const uint8_t* p)
{
    return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}

uint16_t ReadU16(const uint8_t* p)
{
    return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

// Uncompressed 24/32-bit BMP, bottom-up or top-down (alpha ignored). stb_image
// v2.30 rejects top-down BMPs ("bad size"), so these never go through it.
// Returns false without touching `out` for any other BMP variant.
bool DecodeTrueColorBmp(const std::vector<uint8_t>& data, Image& out)
{
    if (data.size() < 54 || data[0] != 'B' || data[1] != 'M') {
        return false;
    }
    const uint8_t* p = data.data();
    const uint32_t pixel_offset = ReadU32(p + 10);
    const uint32_t header_size = ReadU32(p + 14);
    const int32_t width = static_cast<int32_t>(ReadU32(p + 18));
    const int32_t raw_height = static_cast<int32_t>(ReadU32(p + 22));
    const uint16_t bits = ReadU16(p + 28);
    const uint32_t compression = ReadU32(p + 30);
    if (header_size < 40 || ReadU16(p + 26) != 1 || (bits != 24 && bits != 32) || compression != 0) {
        return false;
    }
    const bool top_down = raw_height < 0;
    const int64_t height = top_down ? -static_cast<int64_t>(raw_height) : raw_height;
    if (width <= 0 || height <= 0 || width > kMaxImageSide || height > kMaxImageSide) {
        return false;
    }
    const uint64_t stride = ((static_cast<uint64_t>(width) * bits + 31) / 32) * 4;
    if (pixel_offset > data.size() || stride * height > data.size() - pixel_offset) {
        return false;
    }

    Image image;
    image.width = width;
    image.height = static_cast<int>(height);
    image.pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height));
    const size_t bytes_per_pixel = bits / 8;
    for (int64_t row = 0; row < height; ++row) {
        const int64_t source_row = top_down ? row : height - 1 - row;
        const uint8_t* src = p + pixel_offset + source_row * stride;
        uint32_t* dst = image.pixels.data() + row * width;
        for (int32_t x = 0; x < width; ++x) {
            const uint8_t* px = src + x * bytes_per_pixel;
            dst[x] = 0xFF000000u | (static_cast<uint32_t>(px[2]) << 16) | (static_cast<uint32_t>(px[1]) << 8) | px[0];
        }
    }
    out = std::move(image);
    return true;
}

}  // namespace

bool DecodeImage(const std::vector<uint8_t>& data, Image& out, std::wstring* error)
{
    if (data.empty() || data.size() > 0x7FFFFFFF) {
        return Fail(error, L"empty or oversized file");
    }
    if (DecodeTrueColorBmp(data, out)) {
        return true;
    }
    const int size = static_cast<int>(data.size());
    int width = 0;
    int height = 0;
    int channels = 0;
    if (!stbi_info_from_memory(data.data(), size, &width, &height, &channels)) {
        return Fail(error, L"unsupported image format (use BMP, PNG or JPEG)");
    }
    if (width <= 0 || height <= 0 || width > kMaxImageSide || height > kMaxImageSide) {
        return Fail(error, L"image is larger than 8192 pixels");
    }

    stbi_uc* rgba = stbi_load_from_memory(data.data(), size, &width, &height, &channels, 4);
    if (!rgba) {
        const char* reason = stbi_failure_reason();
        return Fail(error, L"cannot decode image: " + Utf8ToWide(reason ? reason : "unknown error"));
    }

    Image image;
    image.width = width;
    image.height = height;
    image.pixels.resize(static_cast<size_t>(width) * static_cast<size_t>(height));
    const stbi_uc* src = rgba;
    for (uint32_t& dst : image.pixels) {
        dst = (static_cast<uint32_t>(src[3]) << 24) | (static_cast<uint32_t>(src[0]) << 16) |
              (static_cast<uint32_t>(src[1]) << 8) | src[2];
        src += 4;
    }
    stbi_image_free(rgba);

    out = std::move(image);
    return true;
}

bool LoadImageFile(const std::wstring& path, Image& out, std::wstring* error)
{
    std::vector<uint8_t> bytes;
    if (!ReadFileBytes(path, bytes)) {
        return Fail(error, L"cannot read file");
    }
    return DecodeImage(bytes, out, error);
}
