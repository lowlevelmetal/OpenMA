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

// --- G20/G21: fields of the damage sources and other classes -----------------------------
// MAEffect (constructor MA 0x001309f0): +0x190 splash damage, +0x220 direct
// damage, +0x22c the player index of its source.
std::uint32_t MAEffect_splashDamage(const engine::MoeEntity* e);
std::uint32_t MAEffect_damage(const engine::MoeEntity* e);
std::int32_t MAEffect_playerIndex(const engine::MoeEntity* e);
// MAEffectShield +0x230 (class of unit G21): the shield's radius.
void MAEffectShield_setRadius(engine::MoeEntity* shield, float radius);
// MARubble +0x230 (class of unit G21): the damage its contact does.
std::uint32_t MARubble_damage(const engine::MoeEntity* rubble);
// MABuildingDestroyed (constructor MA 0x00126fd0) +0x194 and
// MACorporalDestroyed (constructor MA 0x0017aca0) +0x190: damage per second.
float MABuildingDestroyed_damageRate(const engine::MoeEntity* e);
float MACorporalDestroyed_damageRate(const engine::MoeEntity* e);


// --- G25: MAModSubObjectState -----------------------------------------------------------------
// MAModSubObjectState +0xe0 (class of unit G25): its flags (0x800..0x8000
// name the armour location it shows).
std::uint32_t MAModSubObjectState_flags(const engine::MoeEntity* modifier);

} // namespace ma::game::g07_pending
