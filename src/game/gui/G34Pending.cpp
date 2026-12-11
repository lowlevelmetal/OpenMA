// Unit G34's pending stubs (game/gui/G34Pending.h). Field reads cite the
// constructor of the class that owns the field.
#include "game/gui/G34Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG34 {

// --- G41 ----------------------------------------------------------------------------------------

std::uint32_t ActivePortMask() {
    MA_PENDING(0x001a9ff0, "the active port mask 0x34e19c");
    return 0;
}

// --- G21 ----------------------------------------------------------------------------------------

engine::mgTexture* PowerupIcons_Texture(std::int32_t /*index*/) {
    MA_PENDING(0x000cf000, "powerup HUD icon texture");
    return nullptr;
}

// --- G05 / G08 ------------------------------------------------------------------------------------

MechArmor* MAMech_Armor(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x1e4 (the armour)");
    return nullptr;
}

float MAMech_Float50c(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x50c (the jump jets' charge)");
    return 0.0f;
}

float MAMech_Float514(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x514 (the jump jets' capacity)");
    return 0.0f;
}

float MAMech_Float590(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x590 (heat)");
    return 0.0f;
}

float MAMech_Float598(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x598 (heat)");
    return 0.0f;
}

std::int32_t MAWeaponLoadout_CurrentAmmo(MoeEntity* /*loadout*/, std::int32_t /*type*/) {
    MA_PENDING(0x000c5c90, "MAWeaponLoadout current ammunition");
    return 0;
}

std::int32_t MAWeaponLoadout_MaxAmmo(MoeEntity* /*loadout*/, std::int32_t /*type*/) {
    MA_PENDING(0x000c5d30, "MAWeaponLoadout maximum ammunition");
    return 0;
}

} // namespace ma::game::pendingG34
