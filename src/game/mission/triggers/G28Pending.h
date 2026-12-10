#pragma once

// Unit G28's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its
// target, logs "pending: <address> <name>" once (core/Pending.h) and returns
// a neutral value its caller copes with. The unit that ports a target
// replaces the stub's callers with the real call and deletes the stub;
// search for "MA_PENDING(0x<address>".
//
// Reads of another unit's fields or globals (MAMech +0x1e4, the mission
// variables 0x388670, ...) are stubbed the same way and cited with the
// constructor of the class that owns the field (or the function that owns
// the global); calls through another unit's vtables are cited with the slot.
//
// What the neutral values leave working: every mission variable reads 1 (the
// value MissionState::Reset gives them), so a trigger gated on a variable
// that must be 1 runs and one that must be 0 waits; the game is not a network
// game; the statistics read 0 and there are no players; until MAAction (G29)
// lands its classes are stand-ins, which Fire does not count as actions. The
// World, the game RNG, the entity base and the scene (units G02, G04, E07,
// E08, E18) are called directly.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {
class MoeEntity;
class MoeEntityLibrary;
} // namespace ma::engine

namespace ma::game {

class MATrigger;
class MechArmor;    // G07
class RenderHelper; // G01

namespace pendingG28 {

// --- G05: MAMech ------------------------------------------------------------------------------
// MAMech +0x8ec (constructor MA 0x000f3cd0): the byte MAGlobalStats counts
// as "alive" (local/re/maps/mech.md calls it the death wait). Neutral: false.
bool MAMech_flag8ec(const engine::MoeEntity& mech);
// MAMech +0x1e4 (constructor MA 0x000f3cd0): the location armour
// (MechArmor). Neutral: none.
MechArmor* MAMech_armor(const engine::MoeEntity& mech);

// --- G01 / E06: the helper drawing ------------------------------------------------------------
// MA 0x0004aea0 (unnamed, unit E06): a wire sphere of `segments` segments in
// the colour (the bytes ff 00 00 40 in memory). Neutral: nothing.
void RenderHelper_drawSphere(RenderHelper* helper, const Vec3& centre, float radius, std::int32_t segments,
                             std::uint32_t colour);

} // namespace pendingG28
} // namespace ma::game
