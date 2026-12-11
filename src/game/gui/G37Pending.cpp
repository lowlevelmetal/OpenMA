// Unit G37's pending stubs (game/gui/G37Pending.h). Field reads cite the
// constructor of the class that owns the field.
#include "game/gui/G37Pending.h"

#include "core/Pending.h"

namespace ma::game::pendingG37 {

// --- G05 ----------------------------------------------------------------------------------------

MechArmor* MAMech_Armor(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x1e4 (the armour)");
    return nullptr;
}

std::uint32_t MAMech_Legs(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4b0 (the legs)");
    return 0;
}

std::int32_t MAMech_Type(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f3cd0, "MAMech +0x4bc (the mech type)");
    return 0;
}

double MAMech_GetTorsoTwist(MoeEntity& /*mech*/) {
    MA_PENDING(0x000f09f0, "MAMech::GetTorsoTwist");
    return 0.0;
}

// --- G08 ----------------------------------------------------------------------------------------

std::int32_t MAWeaponLoadout_CurrentAmmo(MoeEntity* /*loadout*/, std::int32_t /*type*/) {
    MA_PENDING(0x000c5c90, "MAWeaponLoadout current ammunition");
    return 0;
}

std::int32_t MAWeaponLoadout_MaxAmmo(MoeEntity* /*loadout*/, std::int32_t /*type*/) {
    MA_PENDING(0x000c5d30, "MAWeaponLoadout maximum ammunition");
    return 0;
}

// --- G14 ----------------------------------------------------------------------------------------

std::uint8_t MAPlayerHUD_TargetingMode(MAPlayerHUD& /*hud*/) {
    MA_PENDING(0x00185190, "MAPlayerHUD +0xe4 (the targeting mode)");
    return 0;
}

// --- G11 ----------------------------------------------------------------------------------------

bool MAAIBrain_IsAlerted(MAAIBrain& /*brain*/) {
    MA_PENDING(0x0018a230, "MAAIBrain +0x84 (alerted)");
    return false;
}

// --- G40 / G41 ----------------------------------------------------------------------------------

std::int32_t CD1Net_GameType() {
    MA_PENDING(0x001b0600, "CD1Net +0x350 (the game type)");
    return 0;
}

} // namespace ma::game::pendingG37
