#include "game/weapons/G08Pending.h"

#include "core/Pending.h"

namespace ma::game::g08_pending {

using engine::MoeEntity;
using engine::SceneNode;

// --- G05 -----------------------------------------------------------------------------------------

std::int32_t MAMech_heatPercent(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x59c (heat percentage)");
    return 0;
}

float MAMech_heat(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x598 (heat)");
    return 0.0f;
}

float MAMech_maxHeat(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x590 (maximum heat)");
    return 0.0f;
}

void MAMech_setHeat(MoeEntity* /*mech*/, float /*heat*/) {
    MA_PENDING(0x000ef050, "MAMech::SetHeat");
}

void MAMech_setResourceZoneFlag(MoeEntity* /*mech*/, std::int32_t /*slot*/, bool /*on*/) {
    MA_PENDING(0x000ef030, "MAMech::SetResourceZoneFlag");
}

void MAMech_setField1c4(MoeEntity* /*mech*/, float /*value*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x1c4");
}

std::uint32_t MAMech_field9a8(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x9a8");
    return 0;
}

SceneNode* MAMech_torsoNode(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4b0 (torso node)");
    return nullptr;
}

bool MAMech_isVibrationEnabled(MoeEntity* /*self*/) {
    MA_PENDING(0x000f0a10, "MAMech::IsVibrationEnabled");
    return false;
}

// --- G43 -----------------------------------------------------------------------------------------

std::int32_t MAWpnGrp_fireClass(const MoeEntity* /*group*/) {
    MA_PENDING(0x001132f0, "MAWpnGrp +0xa8 (fire class)");
    return 0;
}

std::int32_t MAWpnGrp_level(const MoeEntity* /*group*/) {
    MA_PENDING(0x001132f0, "MAWpnGrp +0xb0 (upgrade level)");
    return 0;
}

bool MAWpnGrp_isSeeker(const MoeEntity* /*group*/) {
    MA_PENDING(0x001132f0, "MAWpnGrp +0xb8 (seeker)");
    return false;
}

MABarrel* MAWpnGrp_barrel(MoeEntity* /*group*/) {
    MA_PENDING(0x00113630, "MAWpnGrp::GetBarrelEntity (unnamed; its first child)");
    return nullptr;
}

SceneNode* MAWpnGrp_updateBarrelNode(MoeEntity* /*group*/) {
    MA_PENDING(0x00113770, "MAWpnGrp::UpdateBarrelNode (unnamed)");
    return nullptr;
}

bool MAWpnGrp_fire(MoeEntity* /*group*/, const Vec3* /*aim*/, bool /*overheated*/, std::uint32_t /*trigger*/,
                   MoeEntity* /*target*/, const Vec3* /*offset*/, float /*rateScale*/, bool /*locked*/) {
    MA_PENDING(0x00113790, "MAWpnGrp::Fire");
    return false;
}

bool MAWpnGrp_fireEffectOnly(MoeEntity* /*group*/, bool /*overheated*/, std::uint32_t /*trigger*/,
                             float /*rateScale*/) {
    MA_PENDING(0x00113810, "MAWpnGrp::FireEffectOnly");
    return false;
}

Vec3 MAWpnGrp_aimAtEntity(MoeEntity* /*shooter*/, const Vec3& /*from*/, MoeEntity* /*target*/,
                          MoeEntity* /*group*/, float /*scale*/, bool /*locked*/) {
    MA_PENDING(0x00114c40, "MAWpnGrp::AimAtEntity");
    return {};
}

Vec3 MAWpnGrp_aimAtPoint(MoeEntity* /*shooter*/, const Vec3& /*from*/, Vec3 /*point*/, MoeEntity* /*group*/,
                         float /*scale*/, bool /*locked*/) {
    MA_PENDING(0x00114f90, "MAWpnGrp::AimAtPoint");
    return {};
}

std::int32_t TargetList_currentCount(const TargetList* /*list*/) {
    MA_PENDING(0x00116640, "TargetList +0x94 (current list size)");
    return 0;
}

void TargetList_getCurrent(const TargetList* /*list*/, std::int32_t /*index*/, TargetRecord& out) {
    MA_PENDING(0x00115f90, "TargetList::GetCurrent");
    out = TargetRecord{};
}

TargetRecord* TargetList_getCurrentPtr(TargetList* /*list*/, std::int32_t /*index*/) {
    MA_PENDING(0x00115ff0, "TargetList::GetCurrentPtr");
    return nullptr;
}

// --- G09 -----------------------------------------------------------------------------------------

std::int32_t MAProjectile_type(const MoeEntity* /*projectile*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x1e8 (projectile type)");
    return 0;
}

bool MAProjectile_seeker(const MoeEntity* /*projectile*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x1e4 (seeker)");
    return false;
}

void MAProjectile_clearSeeker(MoeEntity* /*projectile*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x1e4 cleared");
}

bool MAProjectile_swarmer(const MoeEntity* /*projectile*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x25c (swarmer)");
    return false;
}

void MAProjectile_setTargetUid(MoeEntity* /*projectile*/, std::uint32_t /*uid*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x234 (target UID)");
}

void MAProjectile_setAimPointField(MoeEntity* /*projectile*/, const Vec3& /*point*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x238 (aim point)");
}

void MAProjectile_setTargetOffset(MoeEntity* /*projectile*/, const Vec3& /*offset*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x244 (target offset)");
}

void MAProjectile_SetAimPoint(MoeEntity* /*projectile*/, const Vec3& /*point*/) {
    MA_PENDING(0x00129f00, "maybe_MAProjectile::SetAimPoint");
}

void MAProjectile_initAntiMissile(MoeEntity* /*projectile*/) {
    MA_PENDING(0x00128bc0, "maybe_MAProjectile::InitAntiMissile");
}

void MAProjectile_setOwnerUid(MoeEntity* /*projectile*/, std::uint32_t /*uid*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x228 (shooter UID)");
}

void MAProjectile_c129ea0(MoeEntity* /*projectile*/, MABarrel* /*barrel*/) {
    MA_PENDING(0x00129ea0, "MAProjectile (unnamed), given the barrel");
}

void MAProjectile_setOrigin(MoeEntity* /*projectile*/, const Vec3& /*origin*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x21c (launch point)");
}

void MAProjectile_setDamage(MoeEntity* /*projectile*/, std::uint32_t /*damage*/, float /*splashRadius*/,
                            std::uint32_t /*splashDamage*/, float /*holeRadius*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x218/+0x1ec/+0x1f0/+0x204 (damage)");
}

void MAProjectile_setFuse(MoeEntity* /*projectile*/, bool /*fused*/, float /*explodeTime*/,
                          std::uint32_t /*damage*/) {
    MA_PENDING(0x00128ea0, "MAProjectile::SetFuse");
}

void MAProjectile_setOwnerPlayer(MoeEntity* /*projectile*/, std::int32_t /*playerIndex*/) {
    MA_PENDING(0x00128ee0, "MAProjectile +0x254/+0x258 (shooter player)");
}

// --- G21 -----------------------------------------------------------------------------------------

std::int32_t MAEffect_barrelKind(const MoeEntity* /*effect*/) {
    MA_PENDING(0x001309f0, "MAEffect +0x188");
    return 0;
}

void MAEffect_setBarrelKind(MoeEntity* /*effect*/, std::int32_t /*kind*/) {
    MA_PENDING(0x001309f0, "MAEffect +0x188 set");
}

// --- G17 -----------------------------------------------------------------------------------------

MoeEntity* MATerrain_instance() {
    MA_PENDING(0x000de590, "MATerrain instance (0x387d34)");
    return nullptr;
}

X87 MATerrain_getHeightXZ(float /*x*/, float /*z*/) {
    MA_PENDING(0x000de970, "MATerrain::GetHeightXZ");
    return 0.0;
}

// --- G14 -----------------------------------------------------------------------------------------

bool MAPlayerHUD_getPrimaryTarget(MAPlayerHUD* /*hud*/, Vec3& /*out*/) {
    MA_PENDING(0x001850a0, "MAPlayerHUD::GetPrimaryTarget (slot 16)");
    return false;
}

} // namespace ma::game::g08_pending
