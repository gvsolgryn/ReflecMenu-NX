#include "touch.h"

#include <cstring>

namespace {

constexpr int kDataOffset = 3;
constexpr int kChecksumIndex = 20;
constexpr int kHorizontalFirstBit = 88;

bool IsHeader(const uint8_t* p)
{
    return p[0] == 'U' && p[1] == 'T' && p[2] == 'L';
}

bool Bit(const uint8_t* packet, int index)
{
    return ((packet[kDataOffset + index / 8] >> (index % 8)) & 1) != 0;
}

}  // namespace

bool ParseTouchPacket(const uint8_t* packet, TouchState& out)
{
    if (!IsHeader(packet)) {
        return false;
    }
    unsigned checksum = 0xFF;
    for (int i = kDataOffset; i < kChecksumIndex; ++i) {
        checksum += packet[i];
    }
    if (((checksum + 0xA0) & 0xFF) != packet[kChecksumIndex]) {
        return false;
    }

    // The touched area is every (x, y) where both a column and a row beam are
    // interrupted, so its bounding box is simply min/max over each axis.
    int min_x = -1, max_x = -1;
    for (int x = 0; x < kTouchColumns; ++x) {
        if (Bit(packet, kHorizontalFirstBit + x)) {
            if (min_x < 0) {
                min_x = x;
            }
            max_x = x;
        }
    }
    int min_y = -1, max_y = -1;
    for (int bit = 0; bit < kTouchRows; ++bit) {
        if (Bit(packet, bit)) {
            const int y = kTouchRows - 1 - bit;
            if (min_y < 0 || y < min_y) {
                min_y = y;
            }
            if (y > max_y) {
                max_y = y;
            }
        }
    }

    TouchState state;
    if (min_x >= 0 && min_y >= 0) {
        state.held = true;
        state.x = static_cast<float>((min_x + max_x) / 2.0 / kTouchColumns);
        state.y = static_cast<float>((min_y + max_y) / 2.0 / kTouchRows);
    }
    out = state;
    return true;
}

TouchState RotateTouch(const TouchState& state, int degrees_clockwise)
{
    TouchState result = state;
    switch (degrees_clockwise) {
        case 90:
            result.x = 1.0f - state.y;
            result.y = state.x;
            break;
        case 180:
            result.x = 1.0f - state.x;
            result.y = 1.0f - state.y;
            break;
        case 270:
            result.x = state.y;
            result.y = 1.0f - state.x;
            break;
        default:
            break;
    }
    return result;
}

void TouchStream::Reset()
{
    length_ = 0;
    state_ = TouchState{};
}

void TouchStream::Feed(const uint8_t* data, size_t size)
{
    while (size > 0) {
        const size_t room = sizeof(buffer_) - length_;
        const size_t chunk = size < room ? size : room;
        std::memcpy(buffer_ + length_, data, chunk);
        length_ += chunk;
        data += chunk;
        size -= chunk;
        Process();
    }
}

void TouchStream::Process()
{
    size_t pos = 0;
    for (;;) {
        // Find the next header candidate.
        while (pos + 3 <= length_ && !IsHeader(buffer_ + pos)) {
            ++pos;
        }
        if (pos + 3 > length_) {
            // Keep a trailing "U" or "UT" that may be the start of the next header.
            size_t keep = 0;
            if (length_ >= 2 && buffer_[length_ - 2] == 'U' && buffer_[length_ - 1] == 'T') {
                keep = 2;
            } else if (length_ >= 1 && buffer_[length_ - 1] == 'U') {
                keep = 1;
            }
            if (length_ - keep > pos) {
                pos = length_ - keep;
            }
            break;
        }
        if (length_ - pos < static_cast<size_t>(kTouchPacketSize)) {
            break;   // wait for the rest of the packet
        }

        TouchState parsed;
        if (ParseTouchPacket(buffer_ + pos, parsed)) {
            state_ = parsed;
            ++packets_;
            pos += kTouchPacketSize;   // the trailing 0 byte is skipped by the header scan
        } else {
            ++pos;                     // resynchronize
        }
    }

    if (pos > 0) {
        std::memmove(buffer_, buffer_ + pos, length_ - pos);
        length_ -= pos;
    }
}

TouchPanel::~TouchPanel()
{
    Close();
}

bool TouchPanel::Open(const std::wstring& port, int baud_rate)
{
    Close();
    stream_.Reset();

    std::wstring device = port;
    if (device.compare(0, 4, L"\\\\.\\") != 0) {
        device = L"\\\\.\\" + device;   // required for COM10 and above, valid for all
    }

    HANDLE handle = CreateFileW(device.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                                OPEN_EXISTING, 0, nullptr);
    if (handle == INVALID_HANDLE_VALUE) {
        last_error_ = GetLastError();
        return false;
    }

    DCB dcb = {};
    dcb.DCBlength = sizeof(dcb);
    bool ok = GetCommState(handle, &dcb) != 0;
    if (ok) {
        dcb.BaudRate = static_cast<DWORD>(baud_rate);
        dcb.ByteSize = 8;
        dcb.Parity = NOPARITY;
        dcb.StopBits = ONESTOPBIT;
        dcb.fBinary = TRUE;
        dcb.fParity = FALSE;
        dcb.fOutxCtsFlow = FALSE;
        dcb.fOutxDsrFlow = FALSE;
        dcb.fDtrControl = DTR_CONTROL_DISABLE;
        dcb.fDsrSensitivity = FALSE;
        dcb.fOutX = FALSE;
        dcb.fInX = FALSE;
        dcb.fRtsControl = RTS_CONTROL_DISABLE;
        dcb.fAbortOnError = FALSE;
        ok = SetCommState(handle, &dcb) != 0;
    }
    if (ok) {
        COMMTIMEOUTS timeouts = {};
        timeouts.ReadIntervalTimeout = MAXDWORD;   // return immediately with what is buffered
        ok = SetCommTimeouts(handle, &timeouts) != 0;
    }
    if (!ok) {
        last_error_ = GetLastError();
        CloseHandle(handle);
        return false;
    }

    PurgeComm(handle, PURGE_RXABORT | PURGE_RXCLEAR | PURGE_TXABORT | PURGE_TXCLEAR);
    handle_ = handle;
    last_error_ = 0;
    return true;
}

void TouchPanel::Close()
{
    if (handle_ != INVALID_HANDLE_VALUE) {
        CloseHandle(handle_);
        handle_ = INVALID_HANDLE_VALUE;
    }
    stream_.Reset();
}

void TouchPanel::Poll()
{
    if (!IsOpen()) {
        return;
    }
    uint8_t chunk[512];
    for (int i = 0; i < 16; ++i) {
        DWORD read = 0;
        if (!ReadFile(handle_, chunk, sizeof(chunk), &read, nullptr)) {
            last_error_ = GetLastError();
            return;
        }
        if (read == 0) {
            return;
        }
        stream_.Feed(chunk, read);
        if (read < sizeof(chunk)) {
            return;
        }
    }
}
