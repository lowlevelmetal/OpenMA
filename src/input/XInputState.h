#pragma once

// What one Xbox controller port reports: the XDK's XINPUT_GAMEPAD, the
// structure XInputGetState fills and the original's pad driver reads
// (MA 0x00027980 XboxPad::PollDevices). OpenMA's virtual controllers produce
// it from the keyboard, the mouse and SDL gamepads (VirtualPad.h), and the
// ported driver (XboxPad.h) reads it as the original read XInputGetState.

#include <array>
#include <cstdint>

namespace ma::input {

inline constexpr int kPortCount = 4;

// XINPUT_GAMEPAD.wButtons: the digital buttons, in the XDK's bit order.
namespace xbutton {
inline constexpr std::uint16_t kDpadUp = 0x0001;
inline constexpr std::uint16_t kDpadDown = 0x0002;
inline constexpr std::uint16_t kDpadLeft = 0x0004;
inline constexpr std::uint16_t kDpadRight = 0x0008;
inline constexpr std::uint16_t kStart = 0x0010;
inline constexpr std::uint16_t kBack = 0x0020;
inline constexpr std::uint16_t kLeftThumb = 0x0040;
inline constexpr std::uint16_t kRightThumb = 0x0080;
} // namespace xbutton

// XINPUT_GAMEPAD.bAnalogButtons: the eight pressure-sensitive buttons,
// 0 (released) .. 255 (fully pressed), in the XDK's index order.
enum class AnalogButton : std::uint8_t { A, B, X, Y, Black, White, LeftTrigger, RightTrigger };
inline constexpr int kAnalogButtonCount = 8;

struct XInputGamepad {
    std::uint16_t buttons = 0;
    std::array<std::uint8_t, kAnalogButtonCount> analog{};
    // -32768 .. 32767; +X is right and +Y is up (the XDK's convention).
    std::int16_t thumbLX = 0;
    std::int16_t thumbLY = 0;
    std::int16_t thumbRX = 0;
    std::int16_t thumbRY = 0;

    std::uint8_t& at(AnalogButton b) { return analog[static_cast<std::size_t>(b)]; }
    std::uint8_t at(AnalogButton b) const { return analog[static_cast<std::size_t>(b)]; }
    bool operator==(const XInputGamepad&) const = default;
};

// One port as XInput shows it: whether a controller is plugged in, and its
// last report.
struct XInputPort {
    bool connected = false;
    XInputGamepad gamepad;
};
using PortStates = std::array<XInputPort, kPortCount>;

} // namespace ma::input
