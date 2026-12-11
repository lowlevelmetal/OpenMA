#pragma once

// OpenMA's virtual Xbox controllers: how the keyboard, the mouse and SDL
// gamepads become XINPUT_GAMEPAD reports. The original has no keyboard or
// mouse path; everything here is OpenMA's and sits below the ported pad
// driver, which applies the original's thresholds and dead zones to these
// reports as it did to a real controller's.

#include "input/Bindings.h"
#include "input/XInputState.h"
#include "platform/Input.h"

#include <array>
#include <bitset>
#include <cstdint>
#include <vector>

namespace ma::input {

// The keyboard and mouse as one frame saw them.
struct KeyboardMouseSample {
    std::bitset<platform::kKeyCount> keys;
    std::uint32_t mouseButtons = 0; // bit n = platform::MouseButton n
    Vec2 mouseDelta;                // window pixels this frame, +y down
    Vec2 mouseCounts;               // the device's counts this frame (relative mode), +y toward the user
    float wheel = 0.0f;             // notches this frame, + away from the user
    Vec2 position;                  // the pointer, window pixels
    bool inside = false;            // the pointer is over the window
};
KeyboardMouseSample sampleKeyboardMouse(const platform::Input& in);

// OpenMA: the mouse as the right stick. The original reads a stick as a
// rate (twist and pitch speed through its response curve and smoothing,
// MA 0x00184970 MechController::ReadSticks, 0x00184420
// VehicleController::OnLookPitch), so the mouse's speed is the deflection:
//
//   target  = clamp(delta / dt x sensitivity x scale / 1000 px/s, -1, 1)  per axis
//   stick  += (target - stick) x (1 - exp(-dt / smoothing))      (smoothing 0: stick = target)
//   stick   = 0 once |stick| < 0.001 with the mouse at rest
//   raw     = sign x ceil((0.3 + 0.7 x |stick|) x 32767), at most 32767
//
// The last line undoes the pad driver's 0.3 dead zone and its rescale, so
// slow movements register and the driver's channel reads `stick`; the
// game's response curve and smoothing then apply as to a real stick.
// Moving the mouse forward (up the screen) pushes the stick up unless
// invertY.
class MouseStick {
public:
    static constexpr float kFullDeflectionSpeed = 1000.0f; // pixels per second at sensitivity 1
    static constexpr float kRestThreshold = 0.001f;

    // `delta`: this frame's motion in pixels (+y down); `dt`: seconds.
    // Returns {RX, RY}.
    std::array<std::int16_t, 2> update(Vec2 delta, double dt, const MouseSettings& settings);
    void reset() { m_x = m_y = 0.0f; }
    float x() const { return m_x; }
    float y() const { return m_y; }

private:
    float m_x = 0.0f;
    float m_y = 0.0f;
};

// The stick value that makes the pad driver's channel read `deflection`
// (-1 .. 1): the inverse of its dead zone and rescale.
std::int16_t stickRawFor(float deflection);

// A report from the keyboard and mouse through the bindings: a bound key or
// button presses its control fully (analog buttons 255, stick directions
// 32767; opposite directions cancel); the mouse moves the right stick
// (when `mouseLook`), the larger of it and the keys per axis. OpenMA: two
// keys moving the left stick diagonally deflect it by kKeyDiagonal on each
// axis (past the dead zone: stickRawFor), a full deflection in all, as a
// stick's round gate allows; one key alone deflects its axis fully.
inline constexpr float kKeyDiagonal = 0.70710677f; // 1 / sqrt(2)
XInputGamepad keyboardMouseReport(const KeyboardMouseSample& sample, const KeyBindings& bindings,
                                  MouseStick& mouse, double dt, const MouseSettings& mouseSettings,
                                  bool mouseLook);

// A report from one SDL gamepad through the bindings: a button gives 255,
// an axis (a trigger) its travel x 255; a digital control is down from 128.
// The sticks map directly, Y negated (SDL's Y grows downward).
XInputGamepad gamepadReport(const platform::GamepadState& pad, const PadBindings& bindings);

// Several devices on one port: digital buttons OR-ed, analog buttons by
// the largest, stick axes by the larger magnitude.
void mergeReport(XInputGamepad& into, const XInputGamepad& from);

// Which port each connected gamepad feeds (0-3, -1 for none), in the order
// of `pads`: an assigned pad its port, the others the free ports in order
// (a port taken by an assigned pad is skipped; the keyboard takes none).
std::vector<int> assignPadPorts(const std::vector<platform::GamepadState>& pads,
                                const ControlSettings& settings);

} // namespace ma::input
