#pragma once

// Unit G05's calls into original functions other units port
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
#include <string>

namespace ma::engine {
class MoeEntity;
class SceneNode;
} // namespace ma::engine

namespace ma::game {
class MAAIBrain;
class MAMech;
} // namespace ma::game

namespace ma::game::g05_pending {

// --- G11: the embedded MAMechAIBrain (+0x5a0) ---------------------------------------------------
// MA 0x00189220 MAMechAIBrain::MAMechAIBrain(owner): the brain the mech
// embeds; null while pending (MAMover's brain() then answers null).
MAAIBrain* MAMechAIBrain_create(MAMech* owner);
// MA 0x001891b0 (unnamed, filed with unit G21): the brain's destructor.
void MAMechAIBrain_destroy(MAAIBrain* brain);
// MAMechAIBrain slot 5 (+0x14) MA 0x001894e0 (vtable 0x0031175c): the brain
// activated with its owner. True while pending (a false answer fails the
// mech's activation).
bool MAAIBrain_activate(MAAIBrain* brain, MAMech* owner);
// MAMechAIBrain slot 6 (+0x18) MA 0x0018bc90 MAAIBrain::Update
void MAAIBrain_update(MAAIBrain* brain);
// MAAIBrain +0x84 (MA 0x0018a230 MAAIBrain::MAAIBrain): the brain runs.
void MAAIBrain_setEnabled(MAAIBrain* brain, bool enabled);

// --- G25: MAModSubObjectState -------------------------------------------------------------------
// MAModSubObjectState +0xe0 (constructor MA 0x0015d530): its flags (bit 0:
// the torso's state).
std::uint32_t MAModSubObjectState_flags(const engine::MoeEntity* modifier);

// --- G33: the profiles ------------------------------------------------------------------------
// 0x0038637d and 0x00384b0d: the Vibration byte of the first and second
// player's profile (local/re/maps/input.md 6); false while pending.
bool Profile_vibrationP1();
bool Profile_vibrationP2();

// --- G21: MAPowerUp --------------------------------------------------------------------------
// MA 0x000cedf0 (unnamed; ECX the power-up): whether the mech can take it;
// false while pending.
bool MAPowerUp_canPickUp(engine::MoeEntity* powerUp, engine::MoeEntity* mech);
// MA 0x000cf3b0 (unnamed; ECX the power-up): the power-up given to the mech.
void MAPowerUp_apply(engine::MoeEntity* powerUp, engine::MoeEntity* mech);
// MAPowerUp +0x1b8 (constructor MA 0x000cfa50): a byte that keeps the host
// of a network game from handing it out here; false while pending.
bool MAPowerUp_field1b8(const engine::MoeEntity* powerUp);

// --- G08: MAWeaponLoadout ---------------------------------------------------------------------
// MA 0x000c66a0 MAWeaponLoadout::SetClassEffects(fireClass, mode, b, scale)
void MAWeaponLoadout_setClassEffects(engine::MoeEntity* loadout, std::int32_t fireClass, std::int32_t mode,
                                     std::int32_t b, float scale);

// --- G09: MAProjectile, the decals --------------------------------------------------------------
// MAProjectile (constructor MA 0x00128ee0): +0x218 its damage, +0x2b4 "Can
// Knockdown"; 0 and false while pending.
std::uint32_t MAProjectile_damage(const engine::MoeEntity* projectile);
bool MAProjectile_canKnockdown(const engine::MoeEntity* projectile);
// MA 0x000cc060 DecalMgr::Get then MA 0x00182be0 DecalMgr::StampManaged(ray,
// surface, material, radius, heading): the footprint. Nothing while pending.
void DecalMgr_stampManaged(const Ray& ray, engine::MoeEntity* surface, void* material, float radius,
                           float heading);

// --- G10: MATank -------------------------------------------------------------------------------
// MATank +0x8a5 (constructor MA 0x001399e0): a byte that keeps a tank from
// being stomped (a boat's, by its use); false while pending.
bool MATank_field8a5(const engine::MoeEntity* tank);

// --- G19: MADirectionalLight -------------------------------------------------------------------
// MADirectionalLight +0xa0 (a Transform; the class of unit G19, its
// activation MA 0x00133300): its direction (MA 0x001f57d0
// Transform::GetPosDir); straight down while pending.
Vec3 MADirectionalLight_direction(engine::MoeEntity* light);

// --- G17: the terrain and its zones -----------------------------------------------------------
// MA 0x0013b9f0 MATerrainInfo::Get: null while pending.
void* MATerrainInfo_get();
// MA 0x0013baa0 MATerrainInfo::IsInZone(layer, channel, x, z): false while
// pending.
bool MATerrainInfo_isInZone(void* info, std::int32_t layer, std::int32_t channel, float x, float z);
// MA 0x0013ba00 (unnamed): the effect path of a zone channel; "" while
// pending.
std::string MATerrainInfo_zoneEffect(void* info, std::int32_t channel);
// MA 0x000de590 MATerrain::GetHeight(position): 0 while pending.
X87 MATerrain_getHeight(const Vec3& position);

// --- G18: MAEnvironment -----------------------------------------------------------------------
// MA 0x000d4ee0 MAEnvironment::Get: null while pending.
void* MAEnvironment_get();
// MAEnvironment's zone tables (constructor MA 0x000d6e60): the float at
// `offset` (Cooling 0x218.., Damage 0x23c.., Jump 0x260.., Speed 0x284.. for
// the channels 3-7; 0 while pending).
float MAEnvironment_field(void* environment, std::uint32_t offset);

} // namespace ma::game::g05_pending
