#pragma once

// Unit G07's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads and writes of other units' objects' fields go through stubs too,
// cited with the owning class's constructor (or the function the field
// belongs to) and the offset, so that the owner finds them the same way.

#include "core/Math.h"

#include <cstdint>
#include <string_view>

namespace ma::engine {
class MoeEntity;
class MoeMsg;
class SceneNode;
} // namespace ma::engine

namespace ma::game {
class MAAIBrain;
} // namespace ma::game

namespace ma::game::g07_pending {

// --- G03: the profile -----------------------------------------------------------------------
// 0x0038637d and 0x00384b0d: the Vibration byte of the first and second
// player's profile (local/re/maps/input.md 6); false while pending.
bool Profile_vibrationP1();
bool Profile_vibrationP2();

// --- G25: MAModSubObjectState -----------------------------------------------------------------
// MAModSubObjectState +0xe0 (class of unit G25): its flags (0x800..0x8000
// name the armour location it shows).
std::uint32_t MAModSubObjectState_flags(const engine::MoeEntity* modifier);

} // namespace ma::game::g07_pending
