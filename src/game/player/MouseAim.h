#pragma once

// OpenMA: direct mouse aim, the game's side (docs/controls.md, "Direct
// mouse aim"; the input side is input/MouseAim.h). Not in the original,
// which reads the right stick as a rate.
//
// Each game frame the input layer holds the angles the mouse of a port asks
// of the aim (input::AimDelta). The player's controller takes them once per
// game frame (DirectAim::take) and hands them to the state the right stick
// drives, as the stick's own unit: a share of a full deflection, which the
// game turns into degrees per second. The torso's twist (MA 0x00184b60
// MechController::UpdateMovement) turns the aim at the 'Mech's torso speed
// (+0x4b4, "Max Speed (Torso Rotation)") standing or in the air and at its
// body's turn rate (+0x228) on the move; the look pitch (MA 0x00184420
// VehicleController::OnLookPitch) raises the camera's user pitch at its
// pitch rate (MA 0x000e2f80 MACameraThird::AddUserPitch, 65 degrees a
// second), within its limits. So the mouse can ask for any angle, and the
// game delivers it no faster than a full stick would: the rest waits for
// the next game frames, at most kBacklogSeconds of the full rate (a faster
// flick is cut there), and what the game cannot use in its frame (the
// player dead, frozen, in a menu, the 'Mech unable to turn) is dropped.
// Without mouse motion the stick's value passes unchanged.

#include "core/X87.h"

#include <cstdint>

namespace ma::game {

class MAPlayer;

class DirectAim {
public:
    // The most of the asked aim that waits for later game frames: this many
    // seconds at the full rate.
    static constexpr double kBacklogSeconds = 0.25;

    // The game frame's request of the owner's port (the input layer's aim of
    // device port + 1), once per input stamp: what the last frame did not
    // use is dropped first. `stickInvertY` is the controller's invert flag
    // (+0x39c), for a pitch that goes through the game's Invert Y;
    // `slowDown` the HUD's input scale (1 without a HUD), applied when the
    // request asks for the game's aim slow-down.
    void take(const MAPlayer* owner, bool stickInvertY, X87 slowDown);

    // The twist to use where the stick's `stick` twist goes, for an aim that
    // turns at `rate` degrees a second at full deflection over the frame's
    // `dtMs` milliseconds: `stick` plus the share of a full deflection that
    // turns the waiting yaw, at most what keeps the sum within [-1, 1].
    // `stick` exactly when nothing waits.
    float twist(float stick, X87 rate, std::uint32_t dtMs);
    // The same for the look pitch's value (after the game's invert: + raises
    // the camera) at the camera's pitch `rate` over `dt` seconds.
    float pitch(float stick, X87 rate, X87 dt);
    // The camera's user pitch reached a limit: what waits in that direction
    // is dropped (+1 at the maximum, -1 at the minimum).
    void reachedPitchLimit(int direction);

    void clear() { *this = DirectAim{}; }

    // What waits, in degrees: + turns right; + raises the camera (looks
    // down).
    float pendingYaw() const { return m_yaw; }
    float pendingPitch() const { return m_pitch; }

private:
    static float deliver(float& pending, float stick, X87 full, X87 rate);

    std::uint32_t m_stamp = 0;
    bool m_taken = false;
    float m_yaw = 0.0f;
    float m_pitch = 0.0f;
    bool m_yawUsed = false;
    bool m_pitchUsed = false;
};

// Whether the game wants the mouse captured now (input::PointerLock's
// `gameplay`): the App runs a session, the HUD is the current screen with no
// menu, pause or message over it and the start wait is over, input is not
// blocked, and a local player on `port` (0-3) gets its input (not frozen,
// as a cut-scene freezes the players, and with its camera).
bool gameTakesPointer(int port);

// Whether a menu has the screen (input::PointerLock's `menu`): anything but a
// game session with the HUD as the current screen, whatever the HUD shows
// (play, a message, the controller-removed form, a cut-scene). The
// keyboard's Escape presses B there and Start over the HUD, where the
// console's Start pauses and answers the messages.
bool menuHasScreen();

} // namespace ma::game
