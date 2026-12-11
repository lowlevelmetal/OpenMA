#include "game/weapons/G43Pending.h"

#include "core/Pending.h"

namespace ma::game::g43_pending {

using engine::MoeEntity;

// --- G08 -----------------------------------------------------------------------------------------

bool MABarrel_fire(MoeEntity* /*barrel*/, std::uint32_t /*projectileTemplate*/,
                   engine::SceneNode* /*bayNode*/, bool /*overheated*/, std::uint32_t /*trigger*/,
                   const TargetRec* /*rec*/, MoeEntity* /*target*/, const Vec3* /*lead*/, float /*value*/,
                   bool /*locked*/, std::uint32_t /*a10*/, std::uint32_t /*a11*/, std::uint32_t /*a12*/) {
    MA_PENDING(0x0010b510, "MABarrel::Fire");
    return false;
}

std::int32_t MABarrel_barrelClass(const MoeEntity* /*barrel*/) {
    MA_PENDING(0x0010bde0, "MABarrel +0x134 (Barrel Class)");
    return 0;
}

std::int32_t MABarrel_barrelClassName(const MoeEntity* /*barrel*/) {
    MA_PENDING(0x0010bde0, "MABarrel +0x138 (Barrel Class Name)");
    return 0;
}

float MABarrel_dropHeight(const MoeEntity* /*barrel*/) {
    MA_PENDING(0x0010bde0, "MABarrel +0xe4 (Drop Height)");
    return 0.0f;
}

// --- G09 -----------------------------------------------------------------------------------------

bool MAProjectile_seeker(const MoeEntity* /*projectile*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x1e4 (Seeker)");
    return false;
}

bool MAProjectile_swarmer(const MoeEntity* /*projectile*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x25c (Swarmer)");
    return false;
}

std::int32_t MAProjectile_type(const MoeEntity* /*projectile*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x1e8 (Projectile Type)");
    return 0;
}

float MAProjectile_swarmDistance(const MoeEntity* /*projectile*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x2a0 (Swarm Distance)");
    return 0.0f;
}

float MAProjectile_swarmSpeed(const MoeEntity* /*projectile*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x2a4 (Swarm Speed)");
    return 0.0f;
}

// --- G05 -----------------------------------------------------------------------------------------

bool MAMech_slot57(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f41b0, "MAMech slot 57 (jump-jetting)");
    return false;
}

bool MAMech_slot58(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f41c0, "MAMech slot 58 (special locomotion)");
    return false;
}

bool MAMech_hasTorso(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4b0 (torso node)");
    return false;
}

float MAMech_torsoYaw(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x2b0 (torso yaw)");
    return 0.0f;
}

bool MAMech_hasField624(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x624");
    return false;
}

float MAMech_field424(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x424");
    return 0.0f;
}

// --- G10 -----------------------------------------------------------------------------------------

bool MATank_field8a5(const MoeEntity* /*tank*/) {
    MA_PENDING(0x001399e0, "MATank +0x8a5");
    return false;
}

// --- G17 -----------------------------------------------------------------------------------------

X87 MATerrain_getHeight(const Vec3& /*position*/) {
    MA_PENDING(0x000de590, "MATerrain::GetHeight");
    return 0.0;
}

const void* MATerrainInfo_get() {
    MA_PENDING(0x0013b9f0, "MATerrainInfo::Get");
    return nullptr;
}

std::uint32_t MATerrain_field9c(const MoeEntity* /*terrain*/) {
    MA_PENDING(0x000debc0, "MATerrain +0x9c");
    return 0;
}

// --- G21 -----------------------------------------------------------------------------------------

bool MAEffect_field1a8(const MoeEntity* /*effect*/) {
    MA_PENDING(0x001309f0, "MAEffect +0x1a8");
    return false;
}

float MAEffect_field18c(const MoeEntity* /*effect*/) {
    MA_PENDING(0x001309f0, "MAEffect +0x18c");
    return 0.0f;
}

// --- G25 -----------------------------------------------------------------------------------------

std::uint32_t MAModSubObjectState_flags(const MoeEntity* /*state*/) {
    MA_PENDING(0x0015d530, "MAModSubObjectState +0xe0 (flags)");
    return 0;
}

std::uint32_t MAModSubObjectState_weaponBayBit(std::uint32_t /*bay*/) {
    MA_PENDING(0x0015d870, "MAModSubObjectState::WeaponBayBit");
    return 0;
}

} // namespace ma::game::g43_pending
