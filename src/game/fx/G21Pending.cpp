#include "game/fx/G21Pending.h"

#include "core/Pending.h"

namespace ma::game::g21_pending {

using engine::MoeEntity;

// --- G05 -----------------------------------------------------------------------------------------

MechArmor* MAMech_armor(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x1e4 (the location armour)");
    return nullptr;
}

void MAMech_clearLegFlags(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x8a4/+0x8a5 (the destroyed-leg bytes)");
}

engine::SceneNode* MAMech_skeletonNode(const MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4b0 (the skeleton node)");
    return nullptr;
}

void MAMech_clearField9a8(MoeEntity* /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x9a8");
}

// --- G08 -----------------------------------------------------------------------------------------

bool MAWeaponLoadout_c6320(MoeEntity* /*loadout*/) {
    MA_PENDING(0x000c6320, "MAWeaponLoadout 0x000c6320");
    return true;
}

std::int32_t MAWeaponLoadout_countActiveBarrels(MoeEntity* /*loadout*/, std::int32_t /*group*/,
                                                std::int32_t /*a*/, std::int32_t /*b*/) {
    MA_PENDING(0x000c58f0, "MAWeaponLoadout::CountActiveBarrels");
    return 0;
}

bool MAWeaponLoadout_c5030(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c5030, "MAWeaponLoadout 0x000c5030");
    return true;
}

bool MAWeaponLoadout_c62e0(MoeEntity* /*loadout*/, std::int32_t /*group*/) {
    MA_PENDING(0x000c62e0, "MAWeaponLoadout 0x000c62e0");
    return true;
}

// --- G09 -----------------------------------------------------------------------------------------

void BlastDamage_fire(BlastDamage& /*blast*/, const Vec3& /*position*/, MoeEntity* /*source*/) {
    MA_PENDING(0x0018ef00, "BlastDamage::Fire");
}

// --- G17 -----------------------------------------------------------------------------------------

MoeEntity* MATerrain_instance() {
    MA_PENDING(0x000dea40, "the MATerrain instance 0x387d34 (MATerrain::Activate)");
    return nullptr;
}

// --- G23 -----------------------------------------------------------------------------------------

void MAModSubObjectShield_onHit(MoeEntity* /*modifier*/, const Vec3& /*direction*/) {
    MA_PENDING(0x00145de0, "MAModSubObjectShield::OnHit (unnamed)");
}

void MAModSubObjectShield_setRipple(MoeEntity* /*modifier*/, float /*frequency*/, float /*amplitude*/) {
    MA_PENDING(0x00145b60, "MAModSubObjectShield +0xfc/+0x100 (the ripple)");
}

} // namespace ma::game::g21_pending
