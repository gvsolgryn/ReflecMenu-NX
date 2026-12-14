#include <cstdint>
#include <vector>

#include "check.h"
#include "image.h"

namespace {

void Put16(std::vector<uint8_t>& b, size_t at, uint16_t v)
{
    b[at] = static_cast<uint8_t>(v);
    b[at + 1] = static_cast<uint8_t>(v >> 8);
}

void Put32(std::vector<uint8_t>& b, size_t at, uint32_t v)
{
    for (int i = 0; i < 4; ++i) {
        b[at + i] = static_cast<uint8_t>(v >> (8 * i));
    }
}

// rows_bgr: top-down rows of B,G,R(,A) bytes without padding.
std::vector<uint8_t> MakeBmp(int width, int height, int bits, bool top_down,
                             const std::vector<std::vector<uint8_t>>& rows_top_down, uint32_t compression = 0)
{
    const size_t stride = ((static_cast<size_t>(width) * bits + 31) / 32) * 4;
    std::vector<uint8_t> b(54 + stride * height, 0);
    b[0] = 'B';
    b[1] = 'M';
    Put32(b, 2, static_cast<uint32_t>(b.size()));
    Put32(b, 10, 54);
    Put32(b, 14, 40);
    Put32(b, 18, static_cast<uint32_t>(width));
    Put32(b, 22, static_cast<uint32_t>(top_down ? -height : height));
    Put16(b, 26, 1);
    Put16(b, 28, static_cast<uint16_t>(bits));
    Put32(b, 30, compression);
    for (int row = 0; row < height; ++row) {
        const int stored = top_down ? row : height - 1 - row;
        const std::vector<uint8_t>& src = rows_top_down[static_cast<size_t>(row)];
        for (size_t i = 0; i < src.size(); ++i) {
            b[54 + stored * stride + i] = src[i];
        }
    }
    return b;
}

void Test24BitBottomUpWithPadding()
{
    // 3x2 image: stride is 9 bytes rounded up to 12.
    const std::vector<std::vector<uint8_t>> rows = {
        {0x00, 0x00, 0xFF, /**/ 0x00, 0xFF, 0x00, /**/ 0xFF, 0x00, 0x00},   // red, green, blue
        {0x10, 0x20, 0x30, /**/ 0xFF, 0xFF, 0xFF, /**/ 0x00, 0x00, 0x00},
    };
    Image image;
    std::wstring error;
    CHECK(DecodeImage(MakeBmp(3, 2, 24, false, rows), image, &error));
    CHECK(image.width == 3 && image.height == 2);
    CHECK(image.pixels.size() == 6);
    if (image.pixels.size() == 6) {
        CHECK(image.pixels[0] == 0xFFFF0000u);
        CHECK(image.pixels[1] == 0xFF00FF00u);
        CHECK(image.pixels[2] == 0xFF0000FFu);
        CHECK(image.pixels[3] == 0xFF302010u);
        CHECK(image.pixels[4] == 0xFFFFFFFFu);
        CHECK(image.pixels[5] == 0xFF000000u);
    }
}

void Test32BitTopDown()
{
    // All-zero alpha in a 32-bit BMP means "no alpha" (common for exported BMPs).
    const std::vector<std::vector<uint8_t>> rows = {
        {0x01, 0x02, 0x03, 0x00},
        {0x04, 0x05, 0x06, 0x00},
    };
    Image image;
    CHECK(DecodeImage(MakeBmp(1, 2, 32, true, rows), image, nullptr));
    CHECK(image.width == 1 && image.height == 2);
    if (image.pixels.size() == 2) {
        CHECK(image.pixels[0] == 0xFF030201u);
        CHECK(image.pixels[1] == 0xFF060504u);
    }
}

void TestPngWithAlpha()
{
    // 2x1 PNG: opaque red, then blue at alpha 128 (written by System.Drawing).
    const std::vector<uint8_t> png = {
        0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00,
        0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0xF4, 0x22, 0x7F, 0x8A, 0x00, 0x00, 0x00,
        0x01, 0x73, 0x52, 0x47, 0x42, 0x00, 0xAE, 0xCE, 0x1C, 0xE9, 0x00, 0x00, 0x00, 0x04, 0x67, 0x41, 0x4D, 0x41,
        0x00, 0x00, 0xB1, 0x8F, 0x0B, 0xFC, 0x61, 0x05, 0x00, 0x00, 0x00, 0x09, 0x70, 0x48, 0x59, 0x73, 0x00, 0x00,
        0x0E, 0xC3, 0x00, 0x00, 0x0E, 0xC3, 0x01, 0xC7, 0x6F, 0xA8, 0x64, 0x00, 0x00, 0x00, 0x0E, 0x49, 0x44, 0x41,
        0x54, 0x18, 0x57, 0x63, 0xF8, 0xCF, 0xC0, 0x00, 0x42, 0x0D, 0x00, 0x0F, 0x7A, 0x03, 0x7E, 0x01, 0x1A, 0xFB,
        0xA1, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82};
    Image image;
    std::wstring error;
    CHECK(DecodeImage(png, image, &error));
    CHECK(image.width == 2 && image.height == 1);
    if (image.pixels.size() == 2) {
        CHECK(image.pixels[0] == 0xFFFF0000u);
        CHECK(image.pixels[1] == 0x800000FFu);
    }

    std::vector<uint8_t> broken = png;
    broken.resize(broken.size() - 20);   // cut into the image data
    CHECK(!DecodeImage(broken, image, &error));
    CHECK(!error.empty());
}

void TestRejectsBadInput()
{
    const std::vector<std::vector<uint8_t>> rows = {{1, 2, 3}};
    Image image;

    std::vector<uint8_t> magic = MakeBmp(1, 1, 24, false, rows);
    magic[0] = 'X';
    CHECK(!DecodeImage(magic, image, nullptr));

    CHECK(!DecodeImage(std::vector<uint8_t>(10, 0), image, nullptr));
    CHECK(!DecodeImage(std::vector<uint8_t>(), image, nullptr));

    // Larger than the texture limit: rejected from the header, before decoding.
    std::vector<uint8_t> huge = MakeBmp(1, 1, 24, false, rows);
    Put32(huge, 18, kMaxImageSide + 1);
    std::wstring error;
    CHECK(!DecodeImage(huge, image, &error));
    CHECK(!error.empty());
}

void TestMissingFile()
{
    Image image;
    std::wstring error;
    CHECK(!LoadImageFile(L"C:\\definitely\\missing\\title.png", image, &error));
    CHECK(!error.empty());
}

}  // namespace

int main()
{
    Test24BitBottomUpWithPadding();
    Test32BitTopDown();
    TestPngWithAlpha();
    TestRejectsBadInput();
    TestMissingFile();
    return Finish("image_test");
}
