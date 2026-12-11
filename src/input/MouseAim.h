#pragma once

// OpenMA: direct mouse aim (docs/controls.md, "Direct mouse aim"). The
// original reads only sticks, as rates: the right stick's deflection sets
// how fast the torso twists and the view pitches, through a response curve
// and a smoothing (MA 0x00184970 MechController::ReadSticks, 0x00184420
// VehicleController::OnLookPitch). A mouse is a position device: here its
// motion since the last game frame becomes the angles it asks of the aim in
// that game frame, which the player's controller hands to the same game
// state the stick drives (the torso's twist rate and the camera's user
// pitch), at most at a full deflection's rate (game/player/MouseAim.h).
//
// The angles travel with the input layer as the channels do: latched by
// Input::Update for each port, recorded and played back by the input
// recorder (Recorder.h), so a game frame sees the same aim at every display
// rate and a recording replays it.

#include "core/Math.h"
#include "input/XInputState.h"

#include <array>
#include <cstdint>

namespace ma::input {

struct MouseSettings;

// AimDelta::flags.
// The pitch is the stick's direction (mouse forward = the stick pushed up):
// the game's own Invert Y (the profile's) turns it into up or down, as it
// does the right stick. Without it the pitch is "look up".
inline constexpr std::uint32_t kAimPitchAsStick = 1u;
// The game's aim slow-down over targets (its HUD's input scale, 0.3 while
// it has targets under the reticle) scales the mouse too.
inline constexpr std::uint32_t kAimSlowDown = 2u;

// What the mouse asks of one port's aim in one game frame.
struct AimDelta {
    float yaw = 0.0f;   // degrees, + turns right
    float pitch = 0.0f; // degrees, + looks up (kAimPitchAsStick: + is the stick's up)
    std::uint32_t flags = 0;

    bool empty() const { return yaw == 0.0f && pitch == 0.0f; }
    bool operator==(const AimDelta&) const = default;
};
using AimStates = std::array<AimDelta, kPortCount>;

// Degrees per mouse count at sensitivity 1 and axis scale 1: 360 degrees
// per 7200 counts (4.5 inches at 1600 counts per inch).
inline constexpr float kDegreesPerCount = 0.05f;

// The aim `counts` of mouse motion ask for (+x right, +y toward the user, as
// SDL reports relative motion) under `settings`: degrees = counts x
// kDegreesPerCount x sensitivity x the axis's scale; mouse forward looks up
// (MouseLookY::Normal), down (Inverted) or pushes the stick up (Game, with
// kAimPitchAsStick); kAimSlowDown with the slow-down setting. A non-finite
// motion asks for nothing.
AimDelta aimDeltaFor(Vec2 counts, const MouseSettings& settings);

} // namespace ma::input
