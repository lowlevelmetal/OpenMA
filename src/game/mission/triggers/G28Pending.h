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

// --- G27: the mission state and the statistics --------------------------------------------
// The 30 mission variables (bytes, 0x388670), which MA 0x000fc440
// MissionState::Reset sets to 1 and MAActionMissionVariableSet writes.
// Neutral: 1, the reset value.
std::uint8_t MissionState_variable(std::int32_t index);
// MA 0x00103100 MAGlobalStats::Get(stat). Neutral: 0.
std::int32_t MAGlobalStats_get(std::int32_t stat);
// MA 0x00103200 MANationStats::Get(stat, nation): the sum over the nation's
// players. Neutral: 0.
std::int32_t MANationStats_get(std::int32_t stat, std::int32_t nation);

// --- G03: the game options and the players -------------------------------------------------
// MA 0x000e5620 GameOptions::Get, +0x84: a network game is running.
// Neutral: false.
bool GameOptions_isNetworkGame();
// The player table 0x387cf4 of MA 0x000d2770 PlayerList::GetPlayer: its
// size. Neutral: 0.
std::int32_t PlayerList_count();
// MA 0x000d2770 PlayerList::GetPlayer(index, library). Neutral: none.
engine::MoeEntity* PlayerList_getPlayer(std::int32_t index, engine::MoeEntityLibrary* library);
// MA 0x000d2880 MAPlayer::GetVehicle. Neutral: none.
engine::MoeEntity* MAPlayer_getVehicle(engine::MoeEntity* player);

// --- G05: MAMech ------------------------------------------------------------------------------
// MAMech +0x8ec (constructor MA 0x000f3cd0): the byte MAGlobalStats counts
// as "alive" (local/re/maps/mech.md calls it the death wait). Neutral: false.
bool MAMech_flag8ec(const engine::MoeEntity& mech);
// MAMech +0x1e4 (constructor MA 0x000f3cd0): the location armour
// (MechArmor). Neutral: none.
MechArmor* MAMech_armor(const engine::MoeEntity& mech);

// --- G07: MechArmor ---------------------------------------------------------------------------
// MA 0x00104eb0 MechArmor::GetCurHP(location). Neutral: 0.
std::int32_t MechArmor_getCurHP(MechArmor* armor, std::int32_t location);
// MA 0x00104e70 MechArmor::GetMaxHP(location). Neutral: 0.
std::int32_t MechArmor_getMaxHP(MechArmor* armor, std::int32_t location);

// --- G29: MAAction ----------------------------------------------------------------------------
// MAAction slot 21 (+0x54) Perform(trigger) (the class's constructor MA
// 0x0016f220). Neutral: nothing.
void MAAction_perform(engine::MoeEntity* action, MATrigger* trigger);

// --- G01 / E06: the helper drawing ------------------------------------------------------------
// MA 0x00011900 RenderHelper::Get. Neutral: none.
RenderHelper* RenderHelper_get();
// MA 0x0004aea0 (unnamed, unit E06): a wire sphere of `segments` segments in
// the colour (the bytes ff 00 00 40 in memory). Neutral: nothing.
void RenderHelper_drawSphere(RenderHelper* helper, const Vec3& centre, float radius, std::int32_t segments,
                             std::uint32_t colour);

} // namespace pendingG28
} // namespace ma::game
