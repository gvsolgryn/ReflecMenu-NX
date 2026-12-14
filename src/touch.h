#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include <windows.h>

// Reflec Beat IR touch panel, "UTL" serial protocol (see AGENTS.md section 5).
constexpr int kTouchPacketSize = 21;
constexpr int kTouchColumns = 48;   // horizontal sensors
constexpr int kTouchRows = 76;      // vertical sensors

struct TouchState {
    bool  held = false;
    float x = 0.0f;   // 0..1, left to right
    float y = 0.0f;   // 0..1, top to bottom
};

// Parses one 21-byte packet starting at 'U'. Returns false on a bad header or checksum.
bool ParseTouchPacket(const uint8_t* packet, TouchState& out);

// Rotates a touch point clockwise by 0/90/180/270 degrees around the screen center.
TouchState RotateTouch(const TouchState& state, int degrees_clockwise);

// Reassembles packets from an arbitrary byte stream and keeps the latest state.
class TouchStream {
public:
    void Feed(const uint8_t* data, size_t size);
    void Reset();

    const TouchState& state() const { return state_; }
    unsigned packets() const { return packets_; }

private:
    void Process();

    uint8_t    buffer_[1024] = {};
    size_t     length_ = 0;
    TouchState state_{};
    unsigned   packets_ = 0;
};

// Owns the serial port. Opening is exclusive: the game cannot open the port
// while this object holds it, so Close() must run before launching a game.
class TouchPanel {
public:
    TouchPanel() = default;
    ~TouchPanel();
    TouchPanel(const TouchPanel&) = delete;
    TouchPanel& operator=(const TouchPanel&) = delete;

    // On failure returns false and stores GetLastError() in last_error().
    bool Open(const std::wstring& port, int baud_rate);
    void Close();
    bool IsOpen() const { return handle_ != INVALID_HANDLE_VALUE; }

    // Non-blocking: reads everything available and updates the state.
    void Poll();

    const TouchState& state() const { return stream_.state(); }
    unsigned packets_parsed() const { return stream_.packets(); }
    DWORD last_error() const { return last_error_; }

private:
    HANDLE      handle_ = INVALID_HANDLE_VALUE;
    TouchStream stream_;
    DWORD       last_error_ = 0;
};
