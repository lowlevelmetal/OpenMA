#pragma once

// Unit G34's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its target,
// logs "pending: <address> <name>" once (core/Pending.h) and returns a neutral
// value its caller copes with. The unit that ports a target replaces the
// stub's callers with the real call and deletes the stub; search for
// "MA_PENDING(0x<address>".
//
// Reads of another unit's fields cite the constructor or getter of the class
// that owns them.
//
// What the neutral values leave working: the components load, initialise,
// update, walk their forms and draw through the 2D layer, the text writer and
// the movies (unit E06), with the players, GameOptions (G03), MechArmor (G07)
// and ChatterBox (G30) called directly. Without MAMech (G05) and the weapon
// loadout (G08) the HUD bars read nothing; without the powerups (G21) the
// powerup icon has no texture; without the active port mask (G41) the
// controller monitor's network check finds no active port.

#include <cstdint>

namespace ma::engine {
class MoeEntity;
class mgTexture;
} // namespace ma::engine

namespace ma::game {

class MechArmor; // G07

namespace pendingG34 {

using engine::MoeEntity;

// --- G41: the active ports ------------------------------------------------------------------------
// The bit mask of the active controller ports (0x0034e19c, set by MA
// 0x001a9ff0). Neutral: none.
std::uint32_t ActivePortMask();

// --- G21: the powerups' HUD icons ---------------------------------------------------------------
// MA 0x000cf000 (unnamed): the texture of HUD icon `index` (the table
// 0x387c40), with a reference added (its slot 9). Neutral: none.
engine::mgTexture* PowerupIcons_Texture(std::int32_t index);

// --- G05 / G08: the vehicle's state for the HUD bars -----------------------------------------------
// MAMech fields (MA 0x000f3cd0, the class's constructor): +0x1e4 the armour
// (MechArmor, called directly), +0x50c and +0x514 the jump jets' charge and
// capacity, +0x590 and +0x598 the heat values the heat bar divides. Neutral:
// none, 0.
MechArmor* MAMech_Armor(MoeEntity& mech);
float MAMech_Float50c(MoeEntity& mech);
float MAMech_Float514(MoeEntity& mech);
float MAMech_Float590(MoeEntity& mech);
float MAMech_Float598(MoeEntity& mech);
// MA 0x000c5c90, MA 0x000c5d30 (unnamed): the weapon loadout's current and
// maximum ammunition of weapon type `type` (0 primary ... 3 defensive).
// Neutral: 0.
std::int32_t MAWeaponLoadout_CurrentAmmo(MoeEntity* loadout, std::int32_t type);
std::int32_t MAWeaponLoadout_MaxAmmo(MoeEntity* loadout, std::int32_t type);

} // namespace pendingG34
} // namespace ma::game
