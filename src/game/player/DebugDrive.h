#pragma once

// The debug drive (unit G03, local/re/maps/input.md 6): MAElemental's
// message handler (MA 0x00137c20, unit G10) hands each input message it gets
// to this, which drives the entity straight from the pad named in the
// message: the left stick's Y gives full throttle forward or back, its X the
// turn, X thrusts upward and the left stick's click allows the full throttle
// range. Nothing in the retail data sends input messages to an MAElemental.

namespace ma::game {

class MACorporal;
class MAInputMsg;

// MA 0x00137a70 (named maybe_DebugDriveController::Update; ECX is the
// MAElemental): the body stops steering to its angles; X held adds
// 15 * frameDt to the free velocity's y, capped at 30; then, unless the body
// steers to its angles, the throttle (+-100 beyond a 0.1 dead zone, clamped
// to +-100 times the entity's +0x1e8 while the click is held or when it is
// negative) and the turn (the left stick's X times 100) go to the body.
void debugDriveUpdate(MACorporal& entity, const MAInputMsg& msg);

} // namespace ma::game
