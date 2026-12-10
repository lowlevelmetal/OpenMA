#pragma once

// InputEvent (0x1c bytes; unit G03, local/re/maps/input.md 3.1): one logical
// action's state as the control map produces it and the input message
// carries it: the action id, its value this frame and the previous one, how
// long it has been held or released, and when it last changed between zero
// and non-zero. The player controllers keep one per action and detect presses
// themselves (wasPressed).
//
// The layout is the original's (int, five floats, a time stamp): the weapon
// code reads the value at +4 of an event it is handed (MACorporal's
// SetWeaponTrigger, unit G04).

#include <cstddef>
#include <cstdint>

namespace ma::game {

struct InputEvent {
    // MA 0x00183d50 InputEvent::InputEvent: id -1, everything else 0.
    std::int32_t id = -1;         // +0x00 the action id (0-30; 31 ends the frame)
    float value = 0.0f;           // +0x04
    float heldSeconds = 0.0f;     // +0x08 since the value became non-zero (0 while zero)
    float releasedSeconds = 0.0f; // +0x0c since it became zero (0 while non-zero)
    float previousValue = 0.0f;   // +0x10 the value before the last update
    float delta = 0.0f;           // +0x14 previous value minus the one before it (lags a frame)
    std::uint32_t lastEdgeMs = 0; // +0x18 the game time of the last zero/non-zero change

    // MA 0x00183d70 InputEvent::Update(value, nowMs): a change between zero
    // and non-zero stamps lastEdgeMs; the held (non-zero) or released (zero)
    // time is (now - lastEdgeMs) * 0.001f, the difference taken as a signed
    // int and corrected by 2^32 when negative; then delta = value -
    // previousValue (the old ones), previousValue = value, value = v.
    void update(float v, std::uint32_t nowMs);

    // MA 0x000d2350 InputEvent::WasPressed: non-zero now and zero before.
    bool wasPressed() const;
};

static_assert(offsetof(InputEvent, value) == 4, "the weapon code reads the value at +4");

} // namespace ma::game
