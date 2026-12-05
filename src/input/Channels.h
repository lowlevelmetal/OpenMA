#pragma once

// The original's channel table (mgCore `Input`, 0x1c400-0x1d000;
// docs/parity/input.md): 5 devices x 20 channels, each a value
// with the input stamps at which it last became non-zero and zero. Device 0
// is "any pad" (the clamped sum of the four ports), devices 1-4 are ports
// 0-3. The pad driver writes the live table; Input::Update sums device 0,
// copies the live table into the snapshot every reader uses, and digitises
// the left sticks for the menus.

#include <array>
#include <cstdint>

namespace ma::input {

// The channels, in XboxPad::TranslateToChannels's order: the eight digital
// buttons (wButtons bits 0-7), the eight analog buttons (bAnalogButtons
// 0-7) and the four stick axes.
enum Channel : int {
    kChDpadUp,
    kChDpadDown,
    kChDpadLeft,
    kChDpadRight,
    kChStart,
    kChBack,
    kChLeftThumb,
    kChRightThumb,
    kChA,
    kChB,
    kChX,
    kChY,
    kChBlack,
    kChWhite,
    kChLeftTrigger,
    kChRightTrigger,
    kChLeftX,
    kChLeftY,
    kChRightX,
    kChRightY,
};
inline constexpr int kChannelCount = 20;
// 0 = any pad, 1-4 = ports 0-3.
inline constexpr int kDeviceCount = 5;

// One channel: the original's 12-byte entry {float value; uint32 press
// stamp; uint32 release stamp}.
struct ChannelState {
    float value = 0.0f;
    std::uint32_t pressStamp = 0;
    std::uint32_t releaseStamp = 0;
};
static_assert(sizeof(ChannelState) == 12);

// A left stick digitised for the menus: -1, 0 or +1 per axis (+y is up).
struct StickDirection {
    int x = 0;
    int y = 0;
    bool operator==(const StickDirection&) const = default;
};

class ChannelTable {
public:
    // MA 0x0001cd50 Input::SetButtonValue: writes the live table.
    void setChannel(float value, int channel, int device);

    // The first step of MA 0x0001cf20 Input::Update: the new input stamp,
    // ftol(frameClock x 1000) in milliseconds, kept strictly increasing.
    void advanceStamp(double frameClockSeconds);
    // The last steps of Input::Update: device 0 as the clamped sum of the
    // four ports, the snapshot, then the menu stick directions.
    void finishUpdate();
    // MA 0x0001cac0 Input::UpdateStickDirections.
    void updateStickDirections();

    // MA 0x0001c440 Input::GetButtonState (and InputBinding::Bind
    // 0x0001c460): the snapshot entry every reader holds a pointer to. The
    // table never moves while its owner lives, so the pointer stays valid.
    // Null for a channel or device out of range (OpenMA: the original does
    // not check).
    const ChannelState* get(int channel, int device) const;
    // The live entry (what the driver wrote this frame, before the
    // snapshot), for the recorder.
    const ChannelState* live(int channel, int device) const;
    float value(int channel, int device) const;

    // MA 0x0001ca90 Input::WasPressed: became non-zero this frame.
    bool wasPressed(int channel, int device) const;
    // MA 0x00083180 Input::WasReleased: became zero this frame.
    bool wasReleased(int channel, int device) const;
    // MA 0x0001c480 Input::AnyPressedA / 0x0001c4c0 Input::AnyPressedB: a
    // press (release) this frame on channels 4-15 (Start, Back, the stick
    // clicks and the analog buttons; not the D-pad or the sticks).
    bool anyButtonPressed(int device) const;
    bool anyButtonReleased(int device) const;
    // MA 0x000b8b10 Input::GetChannelStateDuration: seconds since the
    // channel's last press (while non-zero) or between its last press and
    // release (while zero). The x87 result, unrounded.
    double stateDuration(int channel, int device) const;

    // The menu helpers: the D-pad's edge or the digitised left stick.
    bool menuUpPressed(int device) const;    // MA 0x0001cb90 Input::MenuUpPressed
    bool menuUpHeld(int device) const;       // MA 0x0001cbd0 Input::MenuUpHeld
    bool menuDownPressed(int device) const;  // MA 0x0001cc00 Input::MenuDownPressed
    bool menuDownHeld(int device) const;     // MA 0x0001cc40 Input::MenuDownHeld
    bool menuLeftPressed(int device) const;  // MA 0x0001cc70 Input::MenuLeftPressed
    bool menuLeftHeld(int device) const;     // MA 0x0001ccb0 Input::MenuLeftHeld
    bool menuRightPressed(int device) const; // MA 0x0001cce0 Input::MenuRightPressed
    bool menuRightHeld(int device) const;    // MA 0x0001cd20 Input::MenuRightHeld

    StickDirection stickDirection(int device) const;
    StickDirection previousStickDirection(int device) const;

    // g_InputStamp (0x356628) and g_PrevInputStamp (0x35662c), in ms.
    std::uint32_t stamp() const { return m_stamp; }
    std::uint32_t previousStamp() const { return m_prevStamp; }

    // Everything back to zero (the original's tables are zero at boot).
    void reset();

    // The menu stick threshold (0x33d8a8).
    static constexpr float kStickDigitise = 0.5f;

private:
    using Device = std::array<ChannelState, kChannelCount>;
    std::array<Device, kDeviceCount> m_live{};                       // 0x356178
    std::array<Device, kDeviceCount> m_snapshot{};                   // 0x355cc8
    std::array<StickDirection, kDeviceCount> m_directions{};         // 0x355c78
    std::array<StickDirection, kDeviceCount> m_previousDirections{}; // 0x355ca0
    std::uint32_t m_stamp = 0;
    std::uint32_t m_prevStamp = 0;
};

// One direction of the menus' auto-repeat: MA 0x000865a0
// MAGoGui::HandleNavigation, which keeps one of these per direction. A
// press fires at once; while the direction is held the time adds up, and
// the first frame that finds it at 0.25 s or more fires (even if the
// direction was let go in between) and starts again. Letting go does not
// clear the time. (MAComponentSlider::HandleInput 0x000a8d60 and
// MAMenuOnlineStaging::HandlePerPadInput 0x0009ee50 also repeat after
// 0.25 s, with accumulators of their own; they come with the front end.)
struct MenuRepeat {
    static constexpr float kInterval = 0.25f; // 0x34ae50
    float held = 0.0f;
    // `pressed` / `isHeld`: the direction's Input::Menu*Pressed / *Held;
    // `dt`: the frame time in seconds (the timer's frameDt as a float).
    bool step(bool pressed, bool isHeld, float dt);
};

} // namespace ma::input
