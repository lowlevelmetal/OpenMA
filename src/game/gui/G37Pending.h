#pragma once

// Unit G37's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its target,
// logs "pending: <address> <name>" once (core/Pending.h) and returns a neutral
// value its caller copes with. The unit that ports a target replaces the
// stub's callers with the real call and deletes the stub; search for
// "MA_PENDING(0x<address>".
//
// Reads of another unit's fields cite the constructor or getter of the class
// that owns them.
//
// What the neutral values leave working: the HUD instruments load,
// initialise, update and draw. Without MAMech (G05) the compass and the
// radar take the body's heading only (no torso twist, no legs), the damage
// paper doll has no armour and no chassis; without the weapon loadout (G08)
// the ammunition texts read 0; without the player's HUD (G14) the targeting
// mode stays 0; without the AI brains (G11) no enemy shows on the radar;
// without the network game (G40/G41) the game type is 0.

#include <cstdint>

namespace ma::engine {
class MoeEntity;
}

namespace ma::game {

class MAAIBrain;   // G11
class MAPlayerHUD; // G14
class MechArmor;   // G07

namespace pendingG37 {

using engine::MoeEntity;

// --- G05: MAMech --------------------------------------------------------------------------------
// MAMech fields (MA 0x000f3cd0, the class's constructor): +0x1e4 the armour
// (MechArmor, called directly), +0x4b0 the legs (non-zero when the torso
// turns apart from them), +0x4bc the mech type (10 Catapult, 12 Madcat,
// 0x15 and 0x16 special). Neutral: none, 0.
MechArmor* MAMech_Armor(MoeEntity& mech);
std::uint32_t MAMech_Legs(MoeEntity& mech);
std::int32_t MAMech_Type(MoeEntity& mech);
// MA 0x000f09f0 MAMech::GetTorsoTwist: the torso's twist from the legs in
// degrees (ST0). Neutral: 0.
double MAMech_GetTorsoTwist(MoeEntity& mech);

// --- G08: MAWeaponLoadout -----------------------------------------------------------------------
// MA 0x000c5c90, MA 0x000c5d30 (unnamed): the loadout's current and maximum
// ammunition of weapon group `type`. Neutral: 0.
std::int32_t MAWeaponLoadout_CurrentAmmo(MoeEntity* loadout, std::int32_t type);
std::int32_t MAWeaponLoadout_MaxAmmo(MoeEntity* loadout, std::int32_t type);

// --- G14: the player's HUD ----------------------------------------------------------------------
// MAPlayerHUD +0xe4 (MA 0x00185190, the class's constructor; MAPlayer's
// OnWeaponGroupSelected writes it): the targeting mode (0 normal, 1 multi
// targeting). Neutral: 0.
std::uint8_t MAPlayerHUD_TargetingMode(MAPlayerHUD& hud);

// --- G11: the AI brains -------------------------------------------------------------------------
// MAAIBrain +0x84 (MA 0x0018a230 MAAIBrain::MAAIBrain): the brain is
// alerted (it has noticed the player). Neutral: false.
bool MAAIBrain_IsAlerted(MAAIBrain& brain);

// --- G40 / G41: the network game ----------------------------------------------------------------
// CD1Net +0x350 (MA 0x001b0600 CD1Net::Get): the game type. Neutral: 0.
std::int32_t CD1Net_GameType();

} // namespace pendingG37
} // namespace ma::game
