#include <cstdint>
#include <vector>

#include "check.h"
#include "touch.h"

namespace {

using Packet = std::vector<uint8_t>;

void SetBit(Packet& p, int index)
{
    p[3 + index / 8] = static_cast<uint8_t>(p[3 + index / 8] | (1u << (index % 8)));
}

void Seal(Packet& p)
{
    unsigned sum = 0xFF;
    for (int i = 3; i < 20; ++i) {
        sum += p[i];
    }
    p[20] = static_cast<uint8_t>((sum + 0xA0) & 0xFF);
}

// columns: 0..47 (left to right), rows: 0..75 (top to bottom, as reported to the app).
Packet MakePacket(std::vector<int> columns, std::vector<int> rows)
{
    Packet p(kTouchPacketSize, 0);
    p[0] = 'U';
    p[1] = 'T';
    p[2] = 'L';
    for (int x : columns) {
        SetBit(p, 88 + x);
    }
    for (int y : rows) {
        SetBit(p, 75 - y);
    }
    Seal(p);
    return p;
}

// Original ReflecMenu/Touch.cpp algorithm, kept as the reference.
TouchState Reference(const Packet& packet)
{
    bool vertical[kTouchRows] = {};
    bool horizontal[kTouchColumns] = {};
    for (int y = 0; y < kTouchRows; ++y) {
        vertical[kTouchRows - 1 - y] = ((packet[3 + (y / 8)] >> (y % 8)) & 0x1) != 0;
    }
    for (int x = 0; x < kTouchColumns; ++x) {
        horizontal[x] = ((packet[14 + (x / 8)] >> (x % 8)) & 0x1) != 0;
    }
    int min_x = -1, min_y = -1, max_x = -1, max_y = -1;
    for (int yp = 0; yp < kTouchRows; ++yp) {
        for (int xp = 0; xp < kTouchColumns; ++xp) {
            if (horizontal[xp] && vertical[yp]) {
                max_x = xp;
                max_y = yp;
                if (min_x == -1) min_x = xp;
                if (min_y == -1) min_y = yp;
            }
        }
    }
    TouchState s;
    if (min_x == -1 || min_y == -1) {
        return s;
    }
    // The reference keeps the last (x, y) hit in scan order for max_x, which is
    // the largest column because every row shares the same columns.
    s.held = true;
    s.x = static_cast<float>(((double)max_x + (double)min_x) / 2.0 / kTouchColumns);
    s.y = static_cast<float>(((double)max_y + (double)min_y) / 2.0 / kTouchRows);
    return s;
}

void TestParsesCenterOfTouchedArea()
{
    TouchState s;
    CHECK(ParseTouchPacket(MakePacket({10, 12}, {20, 22}).data(), s));
    CHECK(s.held);
    CHECK_NEAR(s.x, 11.0 / 48.0);
    CHECK_NEAR(s.y, 21.0 / 76.0);
}

void TestNoTouchIsReleased()
{
    TouchState s;
    s.held = true;
    CHECK(ParseTouchPacket(MakePacket({}, {}).data(), s));
    CHECK(!s.held);

    // A column without a row (or the reverse) is not a touch either.
    CHECK(ParseTouchPacket(MakePacket({5}, {}).data(), s));
    CHECK(!s.held);
    CHECK(ParseTouchPacket(MakePacket({}, {5}).data(), s));
    CHECK(!s.held);
}

void TestRejectsBadChecksumAndHeader()
{
    TouchState s;
    Packet p = MakePacket({1}, {1});
    p[20] ^= 0x01;
    CHECK(!ParseTouchPacket(p.data(), s));

    Packet q = MakePacket({1}, {1});
    q[5] ^= 0x10;   // data changed without fixing the checksum
    CHECK(!ParseTouchPacket(q.data(), s));

    Packet r = MakePacket({1}, {1});
    r[1] = 'X';
    CHECK(!ParseTouchPacket(r.data(), s));
}

void TestEdgeSensors()
{
    TouchState s;
    CHECK(ParseTouchPacket(MakePacket({0}, {0}).data(), s));
    CHECK(s.held);
    CHECK_NEAR(s.x, 0.0);
    CHECK_NEAR(s.y, 0.0);

    CHECK(ParseTouchPacket(MakePacket({47}, {75}).data(), s));
    CHECK_NEAR(s.x, 47.0 / 48.0);
    CHECK_NEAR(s.y, 75.0 / 76.0);

    CHECK(ParseTouchPacket(MakePacket({2, 45}, {0, 75}).data(), s));
    CHECK_NEAR(s.x, 47.0 / 2.0 / 48.0);
    CHECK_NEAR(s.y, 75.0 / 2.0 / 76.0);
}

void TestMatchesOriginalAlgorithm()
{
    uint32_t seed = 12345;
    auto next = [&seed]() {
        seed = seed * 1103515245u + 12345u;
        return seed >> 8;
    };
    for (int round = 0; round < 2000; ++round) {
        Packet p(kTouchPacketSize, 0);
        p[0] = 'U';
        p[1] = 'T';
        p[2] = 'L';
        for (int i = 3; i < 20; ++i) {
            p[i] = static_cast<uint8_t>(next() & 0xFF);
            if (next() % 3 == 0) {
                p[i] = 0;   // keep plenty of no-touch / sparse cases
            }
        }
        Seal(p);
        TouchState got;
        CHECK(ParseTouchPacket(p.data(), got));
        const TouchState want = Reference(p);
        CHECK(got.held == want.held);
        if (want.held) {
            CHECK_NEAR(got.x, want.x);
            CHECK_NEAR(got.y, want.y);
        }
    }
}

void Append(std::vector<uint8_t>& stream, const Packet& p, bool trailing_zero)
{
    stream.insert(stream.end(), p.begin(), p.end());
    if (trailing_zero) {
        stream.push_back(0);
    }
}

void TestStreamWithNoiseAndTrailingZero()
{
    std::vector<uint8_t> bytes = {0x00, 0x13, 'U', 'T', 0x7F, 'L'};
    Append(bytes, MakePacket({1}, {1}), true);
    Append(bytes, MakePacket({40}, {70}), true);

    TouchStream stream;
    stream.Feed(bytes.data(), bytes.size());
    CHECK(stream.packets() == 2);
    CHECK(stream.state().held);
    CHECK_NEAR(stream.state().x, 40.0 / 48.0);
    CHECK_NEAR(stream.state().y, 70.0 / 76.0);
}

void TestStreamByteByByte()
{
    std::vector<uint8_t> bytes;
    Append(bytes, MakePacket({3, 4}, {9}), true);
    Append(bytes, MakePacket({}, {}), true);

    TouchStream stream;
    for (uint8_t b : bytes) {
        stream.Feed(&b, 1);
    }
    CHECK(stream.packets() == 2);
    CHECK(!stream.state().held);
}

void TestStreamResyncAfterCorruptPacket()
{
    std::vector<uint8_t> bytes;
    Packet bad = MakePacket({20}, {20});
    bad[20] ^= 0xFF;
    Append(bytes, bad, true);
    Packet truncated = MakePacket({30}, {30});
    truncated.resize(10);   // cut off mid-packet
    Append(bytes, truncated, false);
    Append(bytes, MakePacket({8}, {16}), true);

    TouchStream stream;
    stream.Feed(bytes.data(), bytes.size());
    CHECK(stream.packets() == 1);
    CHECK(stream.state().held);
    CHECK_NEAR(stream.state().x, 8.0 / 48.0);
    CHECK_NEAR(stream.state().y, 16.0 / 76.0);
}

void TestStreamLargerThanBuffer()
{
    std::vector<uint8_t> bytes;
    for (int i = 0; i < 200; ++i) {
        Append(bytes, MakePacket({i % 48}, {i % 76}), true);
    }
    TouchStream stream;
    stream.Feed(bytes.data(), bytes.size());
    CHECK(stream.packets() == 200);
    CHECK_NEAR(stream.state().x, (199 % 48) / 48.0);
    CHECK_NEAR(stream.state().y, (199 % 76) / 76.0);
}

void TestRotation()
{
    TouchState s;
    s.held = true;
    s.x = 0.25f;
    s.y = 0.1f;

    TouchState r0 = RotateTouch(s, 0);
    CHECK_NEAR(r0.x, 0.25);
    CHECK_NEAR(r0.y, 0.1);

    TouchState r90 = RotateTouch(s, 90);
    CHECK_NEAR(r90.x, 0.9);
    CHECK_NEAR(r90.y, 0.25);
    CHECK(r90.held);

    TouchState r180 = RotateTouch(s, 180);
    CHECK_NEAR(r180.x, 0.75);
    CHECK_NEAR(r180.y, 0.9);

    TouchState r270 = RotateTouch(s, 270);
    CHECK_NEAR(r270.x, 0.1);
    CHECK_NEAR(r270.y, 0.75);

    // Four quarter turns return to the start.
    TouchState back = RotateTouch(RotateTouch(RotateTouch(RotateTouch(s, 90), 90), 90), 90);
    CHECK_NEAR(back.x, s.x);
    CHECK_NEAR(back.y, s.y);
}

}  // namespace

int main()
{
    TestParsesCenterOfTouchedArea();
    TestNoTouchIsReleased();
    TestRejectsBadChecksumAndHeader();
    TestEdgeSensors();
    TestMatchesOriginalAlgorithm();
    TestStreamWithNoiseAndTrailingZero();
    TestStreamByteByByte();
    TestStreamResyncAfterCorruptPacket();
    TestStreamLargerThanBuffer();
    TestRotation();
    return Finish("touch_test");
}
