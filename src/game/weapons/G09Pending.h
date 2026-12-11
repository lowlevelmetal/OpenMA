#pragma once

// Unit G09's calls into original functions other units port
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

namespace ma::engine {
class MoeEntity;
class mgD3DRenderer;
class Object3D;
class SceneNode;
class Terrain;
} // namespace ma::engine

namespace ma {
class Transform;
} // namespace ma

namespace ma::game {
class Decal;
class MAAIBrain;
class MAProjectile;
} // namespace ma::game

namespace ma::game::g09_pending {

// --- G20: the decal's scene node -------------------------------------------------------------
// MA 0x001a8850 (unnamed, unit G20): a 0x190-byte Object3D (vtable
// 0x00312e10, the building cutter's node class) that keeps its owner (the
// decal) at +0x180. Null while pending.
engine::Object3D* DecalNode_create(engine::mgD3DRenderer* renderer, Decal* owner);

// --- G13: roads ----------------------------------------------------------------------------------
// MA 0x0011d1c0 (unnamed, unit G13): an MARoad's scene node. Null while
// pending.
engine::SceneNode* MARoad_node(engine::MoeEntity* road);

// --- G17: the terrain ------------------------------------------------------------------------------
// MA 0x00387d38: the terrain (engine::Terrain) MATerrain::Activate (MA
// 0x000dea40, unit G17) makes. Null while pending.
engine::Terrain* Terrain_instance();
// MA 0x00387d34: the MATerrain entity (MA 0x000debc0 MATerrain::MATerrain,
// unit G17), the parent of spawned projectiles and effects. Null while
// pending.
engine::MoeEntity* TerrainEntity();
// MA 0x000de970 MATerrain::GetHeightXZ(x, z) (unit G17): 0 while pending.
X87 MATerrain_getHeightXZ(float x, float z);
// MA 0x0013b9f0 MATerrainInfo::Get (unit G17): null while pending.
void* MATerrainInfo_get();
// MA 0x0013baa0 MATerrainInfo::IsInZone(layer, zone, x, z): false while
// pending.
bool MATerrainInfo_isInZone(void* info, std::int32_t layer, std::int32_t zone, float x, float z);
// MA 0x0013ba30 (unnamed, unit G17)(zone, large): the hit-effect template
// for a zone (3 water/lava/..., -1 ground) and the projectile's size class;
// 0 while pending.
std::int32_t MATerrainInfo_zoneEffect(void* info, std::int32_t zone, bool large);

// --- G08: the barrels ------------------------------------------------------------------------------
// MABarrel (constructor MA 0x001135b0, unit G08) +0xd8: "Anti-Missile
// Weapon". False while pending.
bool MABarrel_isAntiMissile(const engine::MoeEntity* barrel);
// MABarrel +0xdc: "Anti-Missile Lifetime" (seconds). 0 while pending.
float MABarrel_antiMissileLifetime(const engine::MoeEntity* barrel);
// MABarrel +0xf8: "Projectile Range". 0 while pending.
float MABarrel_projectileRange(const engine::MoeEntity* barrel);
// MABarrel +0x98: the UID of the entity that carries the barrel. 0 while
// pending.
std::uint32_t MABarrel_ownerUid(const engine::MoeEntity* barrel);
// MA 0x0010a0c0 (unnamed, unit G08)(out, point, transform, entity): the
// entity's body at the point, its angles the transform's Euler angles in
// degrees; out = the point. Nothing while pending.
void placeEntity(Vec3& out, const Vec3& point, Transform& transform, engine::MoeEntity* entity);

// --- G43: angles --------------------------------------------------------------------------------------
// MA 0x00114070 (unnamed, unit G43)(a, b): WrapDegrees180 of the difference
// of the two angles each wrapped to (-180, 180]. 0 while pending.
X87 angleDifference(float a, float b);

// --- G21: effects -----------------------------------------------------------------------------------
// MA 0x00130d30 MAEffect::AttachTo(entity, arg) (unit G21).
void MAEffect_attachTo(engine::MoeEntity* effect, engine::MoeEntity* entity, std::int32_t arg);
// MA 0x00130b40 MAEffect::SetKillTimer(on, seconds).
void MAEffect_setKillTimer(engine::MoeEntity* effect, bool on, float seconds);
// MA 0x00130860 MAEffect::SetDirectDamageTimer(on, time, damage).
void MAEffect_setDirectDamageTimer(engine::MoeEntity* effect, bool on, float time, float damage);
// MAEffect (constructor MA 0x001309f0) +0x22c: the player index of its
// source.
void MAEffect_setPlayerIndex(engine::MoeEntity* effect, std::int32_t index);
// MAEffectShield (unit G21) +0x1ac: the UID of the mover it shields. 0
// while pending.
std::uint32_t MAEffectShield_ownerUid(const engine::MoeEntity* shield);

// --- G05: MAMech -----------------------------------------------------------------------------------
// MAMech (constructor MA 0x000f3cd0, unit G05) +0x9a8: the UID of the
// anti-missile effect fired from its barrel.
void MAMech_setAntiMissileEffect(engine::MoeEntity* mech, std::uint32_t uid);

// --- G11: the AI brains ---------------------------------------------------------------------------
// MA 0x0018acf0 MAAIBrain::OnProjectileHit(projectile) (unit G11).
void MAAIBrain_onProjectileHit(MAAIBrain* brain, MAProjectile* projectile);

} // namespace ma::game::g09_pending
