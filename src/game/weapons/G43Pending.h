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

// --- G25: MAModSubObjectState (MA 0x0015d530 MAModSubObjectState::MAModSubObjectState) -------
// +0xe0: its flags, among them the weapon bay bits.
std::uint32_t MAModSubObjectState_flags(const engine::MoeEntity* state);
// MA 0x0015d870 MAModSubObjectState::WeaponBayBit(bay): the flag bit of a
// weapon bay; 0 while pending.
std::uint32_t MAModSubObjectState_weaponBayBit(std::uint32_t bay);

} // namespace ma::game::g43_pending
