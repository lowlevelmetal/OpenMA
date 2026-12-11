// Unit G36's pending stubs (game/gui/G36Pending.h). Field reads cite the
// constructor of the class that owns the field.
#include "game/gui/G36Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG36 {

// --- G05 ------------------------------------------------------------------------------------------

MechArmor* MAMech_Armor(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x1e4 (the armour)");
    return nullptr;
}

float MAMech_JumpJetFuel(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x50c (the jump jets' fuel)");
    return 0.0f;
}

float MAMech_JumpJetDuration(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x514 (the jump jets' duration)");
    return 0.0f;
}

float MAMech_MaxHeat(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x590 (the effective maximum heat)");
    return 0.0f;
}

float MAMech_Heat(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x598 (the current heat)");
    return 0.0f;
}

std::int32_t MAMech_HeatPercent(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x59c (the heat percent)");
    return 0;
}

// --- G08 ------------------------------------------------------------------------------------------

MoeEntity* MAWeaponLoadout_SelectedGroup(MoeEntity& /*loadout*/, std::int32_t /*type*/) {
    MA_PENDING(0x000c5180, "MAWeaponLoadout selected weapon group of a fire class");
    return nullptr;
}

std::int32_t ChargedWeaponPercent(std::int32_t /*playerIndex*/) {
    MA_PENDING(0x00109b00, "charged weapon percent of a player slot");
    return 0;
}

// --- G43 ------------------------------------------------------------------------------------------

std::int32_t MAWpnGrp_Int9c(MoeEntity& /*group*/) {
    MA_PENDING(0x001136c0, "MAWpnGrp +0x9c");
    return 0;
}

std::int32_t MAWpnGrp_UpgradeLevel(MoeEntity& /*group*/) {
    MA_PENDING(0x001136c0, "MAWpnGrp +0xb0 (WpnUpgradeLevel)");
    return 0;
}

// --- G37 ------------------------------------------------------------------------------------------

bool MAComponentDamage_DrawTexture(engine::GoGuiComponent& /*component*/, engine::mgTexture* /*texture*/,
                                   const std::uint8_t* /*colour*/) {
    MA_PENDING(0x000c2e60, "MAComponentDamage texture draw");
    return false;
}

} // namespace ma::game::pendingG36
