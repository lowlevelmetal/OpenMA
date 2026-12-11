#pragma once

// Unit G43's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads of other units' objects' fields go through stubs too, cited with the
// owning class's constructor and the offset, so that the owner finds them the
// same way.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {
class MoeEntity;
class SceneNode;
} // namespace ma::engine

namespace ma::game {
struct TargetRec;
} // namespace ma::game

namespace ma::game::g43_pending {

// --- G08: MABarrel (MA 0x0010bde0 MABarrel::MABarrel) --------------------------------------
// MA 0x0010b510 MABarrel::Fire(projectileTemplate, bayNode, overheated,
// trigger, rec, target, lead, value, locked, a10, a11, a12); false while
// pending.
bool MABarrel_fire(engine::MoeEntity* barrel, std::uint32_t projectileTemplate, engine::SceneNode* bayNode,
                   bool overheated, std::uint32_t trigger, const TargetRec* rec, engine::MoeEntity* target,
                   const Vec3* lead, float value, bool locked, std::uint32_t a10, std::uint32_t a11,
                   std::uint32_t a12);
// +0x134 Barrel Class, +0x138 Barrel Class Name (int32 each)
std::int32_t MABarrel_barrelClass(const engine::MoeEntity* barrel);
std::int32_t MABarrel_barrelClassName(const engine::MoeEntity* barrel);
// +0xe4 Drop Height
float MABarrel_dropHeight(const engine::MoeEntity* barrel);

// --- G09: MAProjectile (MA 0x00128ee0 MAProjectile::MAProjectile) ---------------------------
// +0x1e4 Seeker, +0x25c Swarmer (bytes), +0x1e8 Projectile Type, +0x2a0
// Swarm Distance, +0x2a4 Swarm Speed.
bool MAProjectile_seeker(const engine::MoeEntity* projectile);
bool MAProjectile_swarmer(const engine::MoeEntity* projectile);
std::int32_t MAProjectile_type(const engine::MoeEntity* projectile);
float MAProjectile_swarmDistance(const engine::MoeEntity* projectile);
float MAProjectile_swarmSpeed(const engine::MoeEntity* projectile);

// --- G05: MAMech (MA 0x000f3cd0 MAMech::MAMech) ---------------------------------------------
// slot 57 (+0xe4) MA 0x000f41b0: jump-jetting; false while pending.
bool MAMech_slot57(engine::MoeEntity* mech);
// slot 58 (+0xe8) MA 0x000f41c0: the special locomotion state; false while
// pending.
bool MAMech_slot58(engine::MoeEntity* mech);
// +0x4b0 the torso's node (non-null when the mech has a torso) and +0x2b0
// the torso body's heading (degrees).
bool MAMech_hasTorso(const engine::MoeEntity* mech);
float MAMech_torsoYaw(const engine::MoeEntity* mech);
// +0x624 the node of a second aimed part and +0x424 its body's heading
// (degrees); InTurretArc reads them on the AI's vehicle.
bool MAMech_hasField624(const engine::MoeEntity* mech);
float MAMech_field424(const engine::MoeEntity* mech);

// --- G10: MATank (MA 0x001399e0 MATank::MATank) ---------------------------------------------
// +0x8a5: a byte (a tank with it ignores the zones and slopes in the probes).
bool MATank_field8a5(const engine::MoeEntity* tank);

// --- G17: the terrain ---------------------------------------------------------------------------
// MA 0x000de590 MATerrain::GetHeight(position); 0 while pending.
X87 MATerrain_getHeight(const Vec3& position);
// MA 0x0013b9f0 MATerrainInfo::Get: null while pending.
const void* MATerrainInfo_get();
// MATerrain +0x9c (MA 0x000debc0 MATerrain::MATerrain): what ProbeObstacles
// reads as the corporal flags of a terrain owner; 0 while pending.
std::uint32_t MATerrain_field9c(const engine::MoeEntity* terrain);

// --- G21: MAEffect (MA 0x001309f0 MAEffect::MAEffect) ---------------------------------------
// +0x1a8: a byte (an effect with it blocks the probes short of its radius);
// +0x18c: that radius.
bool MAEffect_field1a8(const engine::MoeEntity* effect);
float MAEffect_field18c(const engine::MoeEntity* effect);

// --- G25: MAModSubObjectState (MA 0x0015d530 MAModSubObjectState::MAModSubObjectState) -------
// +0xe0: its flags, among them the weapon bay bits.
std::uint32_t MAModSubObjectState_flags(const engine::MoeEntity* state);
// MA 0x0015d870 MAModSubObjectState::WeaponBayBit(bay): the flag bit of a
// weapon bay; 0 while pending.
std::uint32_t MAModSubObjectState_weaponBayBit(std::uint32_t bay);

} // namespace ma::game::g43_pending
