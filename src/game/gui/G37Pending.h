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

// --- G08: MAWeaponLoadout -----------------------------------------------------------------------

// --- G14: the player's HUD ----------------------------------------------------------------------

// --- G11: the AI brains -------------------------------------------------------------------------

// --- G40 / G41: the network game ----------------------------------------------------------------
// CD1Net +0x350 (MA 0x001b0600 CD1Net::Get): the game type. Neutral: 0.
std::int32_t CD1Net_GameType();

} // namespace pendingG37
} // namespace ma::game
