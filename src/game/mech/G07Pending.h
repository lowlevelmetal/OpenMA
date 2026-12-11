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
class Terrain;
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

// --- G08: the weapon loadout ----------------------------------------------------------------
// MA 0x000c6110 (unnamed): the loadout walks its weapon groups again after a
// limb was lost.
void MAWeaponLoadout_c6110(engine::MoeEntity* loadout);

// --- G09/G10/G20/G21: fields of the damage sources and other classes ---------------------
// MAProjectile (constructor MA 0x00128ee0): +0x1f0 splash damage, +0x218
// direct damage, +0x228 (handed to MAAIBrain::NotifyAttacker), +0x258 the
// player index of its shooter.
std::uint32_t MAProjectile_splashDamage(const engine::MoeEntity* p);
std::uint32_t MAProjectile_damage(const engine::MoeEntity* p);
std::uint32_t MAProjectile_field228(const engine::MoeEntity* p);
std::int32_t MAProjectile_playerIndex(const engine::MoeEntity* p);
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
// MATurret +0x890 (constructor MA 0x001381b0): the turret's engagement
// radius.
float MATurret_engageRadius(const engine::MoeEntity* turret);
// MATank +0x8a5 (constructor MA 0x001399e0): a byte that keeps a tank out
// of zone-less ground and from being pushed (a boat's, by its use).
bool MATank_field8a5(const engine::MoeEntity* tank);

// --- G11: the AI brain ---------------------------------------------------------------------------
// MAAIBrain +0x84 (class of unit G11): the brain runs (MAMover's "AI
// Enabled").
void MAAIBrain_setEnabled(MAAIBrain* brain, bool enabled);
// MA 0x0018ac50 MAAIBrain::NotifyAttacker(arg)
void MAAIBrain_notifyAttacker(MAAIBrain* brain, std::uint32_t arg);
// MAAIBrain +0x100: the brain's mode; 0 while pending.
std::int32_t MAAIBrain_mode(const MAAIBrain* brain);

// --- G17/E13: the terrain and its zones -------------------------------------------------------
// MA 0x000de590 MATerrain::GetHeight(position): 0 while pending.
X87 MATerrain_getHeight(const Vec3& position);
// MA 0x000de9d0 MATerrain::GetNormal(out, position): (0, 1, 0) while
// pending.
void MATerrain_getNormal(Vec3& out, const Vec3& position);
// MA 0x0013b9f0 MATerrainInfo::Get: null while pending.
void* MATerrainInfo_get();
// MA 0x0013baa0 MATerrainInfo::IsInZone(a, zone, x, z): false while pending.
bool MATerrainInfo_isInZone(void* info, std::int32_t a, std::int32_t zone, float x, float z);
// MA 0x0013ba70 (unnamed): the zone layer (a, n); null while pending.
const void* MATerrainInfo_layer(void* info, std::int32_t a, std::int32_t n);
// TerrainLayer +0x10 (class of unit G17): the layer's zone bits.
std::uint32_t TerrainLayer_bits(const void* layer);
// MA 0x0013bb00 (unnamed): the zone bits at (x, z); 0 while pending.
std::uint32_t MATerrainInfo_zoneBitsAt(void* info, float x, float z);
// MA 0x00387d38: the terrain (engine::Terrain) MATerrain::Activate (MA
// 0x000dea40, unit G17) makes and stores; Terrain::GetHeight (MA 0x000628a0)
// and GetHeightAndNormal (MA 0x00062ad0) are called on it directly. Null
// while pending.
engine::Terrain* Terrain_instance();

// --- G25: MAModSubObjectState -----------------------------------------------------------------
// MAModSubObjectState +0xe0 (class of unit G25): its flags (0x800..0x8000
// name the armour location it shows).
std::uint32_t MAModSubObjectState_flags(const engine::MoeEntity* modifier);

} // namespace ma::game::g07_pending
