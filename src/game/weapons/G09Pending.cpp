// Unit G09's calls into functions other units port, as MA_PENDING stubs
// (core/Pending.h, local/re/port/PLAN.md 4.7).
#include "game/weapons/G09Pending.h"

#include "core/Pending.h"

namespace ma::game::g09_pending {

using engine::MoeEntity;

// --- G20 -------------------------------------------------------------------------------------------

engine::Object3D* DecalNode_create(engine::mgD3DRenderer* /*renderer*/, Decal* /*owner*/) {
    MA_PENDING(0x001a8850, "the decal node (Object3D, vtable 0x312e10)");
    return nullptr;
}

// --- G13 -------------------------------------------------------------------------------------------

engine::SceneNode* MARoad_node(MoeEntity* /*road*/) {
    MA_PENDING(0x0011d1c0, "MARoad's scene node");
    return nullptr;
}

// --- G17 -------------------------------------------------------------------------------------------

engine::Terrain* Terrain_instance() {
    MA_PENDING(0x000dea40, "the terrain global 0x387d38 (MATerrain::Activate)");
    return nullptr;
}

MoeEntity* TerrainEntity() {
    MA_PENDING(0x000debc0, "MATerrain instance (0x387d34)");
    return nullptr;
}

X87 MATerrain_getHeightXZ(float /*x*/, float /*z*/) {
    MA_PENDING(0x000de970, "MATerrain::GetHeightXZ");
    return 0.0;
}

void* MATerrainInfo_get() {
    MA_PENDING(0x0013b9f0, "MATerrainInfo::Get");
    return nullptr;
}

bool MATerrainInfo_isInZone(void* /*info*/, std::int32_t /*layer*/, std::int32_t /*zone*/, float /*x*/,
                            float /*z*/) {
    MA_PENDING(0x0013baa0, "MATerrainInfo::IsInZone");
    return false;
}

std::int32_t MATerrainInfo_zoneEffect(void* /*info*/, std::int32_t /*zone*/, bool /*large*/) {
    MA_PENDING(0x0013ba30, "MATerrainInfo (the zone's hit effect)");
    return 0;
}

// --- G08 -------------------------------------------------------------------------------------------

bool MABarrel_isAntiMissile(const MoeEntity* /*barrel*/) {
    MA_PENDING(0x001135b0, "MABarrel +0xd8 (Anti-Missile Weapon)");
    return false;
}

float MABarrel_antiMissileLifetime(const MoeEntity* /*barrel*/) {
    MA_PENDING(0x001135b0, "MABarrel +0xdc (Anti-Missile Lifetime)");
    return 0.0f;
}

float MABarrel_projectileRange(const MoeEntity* /*barrel*/) {
    MA_PENDING(0x001135b0, "MABarrel +0xf8 (Projectile Range)");
    return 0.0f;
}

std::uint32_t MABarrel_ownerUid(const MoeEntity* /*barrel*/) {
    MA_PENDING(0x001135b0, "MABarrel +0x98 (its carrier's UID)");
    return 0;
}

void placeEntity(Vec3& out, const Vec3& point, Transform& /*transform*/, MoeEntity* /*entity*/) {
    MA_PENDING(0x0010a0c0, "G08 0x10a0c0 (an entity placed at a point)");
    out = point;
}

// --- G43 -------------------------------------------------------------------------------------------

X87 angleDifference(float /*a*/, float /*b*/) {
    MA_PENDING(0x00114070, "G43 0x114070 (the wrapped angle difference)");
    return 0.0;
}

// --- G21 -------------------------------------------------------------------------------------------

void MAEffect_attachTo(MoeEntity* /*effect*/, MoeEntity* /*entity*/, std::int32_t /*arg*/) {
    MA_PENDING(0x00130d30, "MAEffect::AttachTo");
}

void MAEffect_setKillTimer(MoeEntity* /*effect*/, bool /*on*/, float /*seconds*/) {
    MA_PENDING(0x00130b40, "MAEffect::SetKillTimer");
}

void MAEffect_setDirectDamageTimer(MoeEntity* /*effect*/, bool /*on*/, float /*time*/, float /*damage*/) {
    MA_PENDING(0x00130860, "MAEffect::SetDirectDamageTimer");
}

void MAEffect_setPlayerIndex(MoeEntity* /*effect*/, std::int32_t /*index*/) {
    MA_PENDING(0x001309f0, "MAEffect +0x22c (the source's player index)");
}

std::uint32_t MAEffectShield_ownerUid(const MoeEntity* /*shield*/) {
    MA_PENDING(0x001309f0, "MAEffectShield +0x1ac (the shielded mover)");
    return 0;
}

// --- G05 -------------------------------------------------------------------------------------------

void MAMech_setAntiMissileEffect(MoeEntity* /*mech*/, std::uint32_t /*uid*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x9a8 (the anti-missile effect)");
}

// --- G11 -------------------------------------------------------------------------------------------

void MAAIBrain_onProjectileHit(MAAIBrain* /*brain*/, MAProjectile* /*projectile*/) {
    MA_PENDING(0x0018acf0, "MAAIBrain::OnProjectileHit");
}

} // namespace ma::game::g09_pending
