#pragma once

// Unit G21's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads and writes of other units' objects' fields go through stubs too,
// cited with the owning class's constructor and the offset, so that the
// owner finds them the same way.

#include "core/Math.h"
#include "game/fx/G21Types.h"

#include <cstdint>

namespace ma::engine {
class MoeEntity;
class SceneNode;
} // namespace ma::engine

namespace ma::game {
class MechArmor;
} // namespace ma::game

namespace ma::game::g21_pending {

// --- G05: MAMech's fields ------------------------------------------------------------------------
// MAMech (MA 0x000f3cd0 MAMech::MAMech): +0x1e4 the location armour
// (MechArmor, unit G07; null while pending), +0x8a4/+0x8a5 the destroyed-leg
// bytes MAPowerUp::ApplyArmor clears, +0x4b0 the skeleton node effects attach
// to (null while pending), +0x9a8 the word MAEffect::OnRemove clears.
MechArmor* MAMech_armor(engine::MoeEntity* mech);
void MAMech_clearLegFlags(engine::MoeEntity* mech);
engine::SceneNode* MAMech_skeletonNode(const engine::MoeEntity* mech);
void MAMech_clearField9a8(engine::MoeEntity* mech);

// --- G08: the weapon loadout ---------------------------------------------------------------------
// MAWeaponLoadout (unit G08) answers MAPowerUp::IsUseful asks: MA 0x000c6320
// (no argument), MA 0x000c58f0 MAWeaponLoadout::CountActiveBarrels(group, 0,
// 0), MA 0x000c5030 and 0x000c62e0 (a group). Neutral: true (nothing to
// refill or upgrade), 0 barrels.
bool MAWeaponLoadout_c6320(engine::MoeEntity* loadout);
std::int32_t MAWeaponLoadout_countActiveBarrels(engine::MoeEntity* loadout, std::int32_t group,
                                                std::int32_t a, std::int32_t b);
bool MAWeaponLoadout_c5030(engine::MoeEntity* loadout, std::int32_t group);
bool MAWeaponLoadout_c62e0(engine::MoeEntity* loadout, std::int32_t group);

// --- G09: the blast ------------------------------------------------------------------------------
// MA 0x0018ef00 BlastDamage::Fire(position, source): records them and sends
// a splash damage message to every damageable corporal within the radius.
void BlastDamage_fire(BlastDamage& blast, const Vec3& position, engine::MoeEntity* source);

// --- G17: the terrain entity ---------------------------------------------------------------------
// MA 0x00387d34: the MATerrain MATerrain::Activate (MA 0x000dea40, unit
// G17) stores; the spawned power-ups are its children. Null while pending.
engine::MoeEntity* MATerrain_instance();

// --- G23: the shield modifier --------------------------------------------------------------------
// MA 0x00145de0 (unnamed; OpenMA: MAModSubObjectShield::OnHit(direction)):
// the hit direction, and the shield's strength (MAEffectShield +0x238) less
// its hit cost (+0x23c). MAModSubObjectShield (MA 0x00145b60, the
// constructor) +0xfc and +0x100: the ripple's frequency and amplitude.
void MAModSubObjectShield_onHit(engine::MoeEntity* modifier, const Vec3& direction);
void MAModSubObjectShield_setRipple(engine::MoeEntity* modifier, float frequency, float amplitude);

} // namespace ma::game::g21_pending
