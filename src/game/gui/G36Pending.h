#pragma once

// Unit G36's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its target,
// logs "pending: <address> <name>" once (core/Pending.h) and returns a neutral
// value its caller copes with. The unit that ports a target replaces the
// stub's callers with the real call and deletes the stub; search for
// "MA_PENDING(0x<address>".
//
// Reads of another unit's fields cite the constructor (or Create) of the
// class that owns them.
//
// What the neutral values leave working: the components load, initialise,
// update and draw; the briefing voice, the button sounds, the mission image
// and movie work in full. Without MAMech (G05) the stat sprites, the swipes
// and the right HUD read no armour, jump jets or heat from a 'Mech (other
// vehicles' hit points are read directly); without the weapons (G08, G43)
// the weapon-type, charged-weapon and jump-jet-available sprites find no
// weapon group; without MAComponentDamage (G37) the right HUD draws nothing.

#include <cstdint>

namespace ma::engine {
class GoGuiComponent;
class MoeEntity;
class mgTexture;
} // namespace ma::engine

namespace ma::game {

class MechArmor; // G07

namespace pendingG36 {

using engine::MoeEntity;

// --- G05: MAMech's fields (MA 0x000f3cd0, the class's constructor) ------------------------------
// +0x1e4 the armour (MechArmor, called directly), +0x50c and +0x514 the jump
// jets' fuel and duration, +0x590 and +0x598 the effective maximum and the
// current heat, +0x59c the heat percent (mech map 4). Neutral: none, 0.
MechArmor* MAMech_Armor(MoeEntity& mech);
float MAMech_JumpJetFuel(MoeEntity& mech);        // +0x50c
float MAMech_JumpJetDuration(MoeEntity& mech);    // +0x514
float MAMech_MaxHeat(MoeEntity& mech);            // +0x590
float MAMech_Heat(MoeEntity& mech);               // +0x598
std::int32_t MAMech_HeatPercent(MoeEntity& mech); // +0x59c

// --- G08: the weapon loadout and the charged weapons --------------------------------------------
// MA 0x000c5180 (unnamed; OpenMA: MAWeaponLoadout::SelectedGroup): the
// loadout's first child that is an MAWpnGrp of fire class `type` (+0xa8) and
// whose upgrade level (+0xb0) is the loadout's selection for that class
// (+0x9c + type * 4). Neutral: none.
MoeEntity* MAWeaponLoadout_SelectedGroup(MoeEntity& loadout, std::int32_t type);
// MA 0x00109b00 (unnamed; OpenMA: ChargedWeaponPercent): the percent the
// charged weapon of player slot `playerIndex` (MAPlayer +0xa8) is charged
// (the table 0x00388b38; 0 outside the player list). Neutral: 0.
std::int32_t ChargedWeaponPercent(std::int32_t playerIndex);

// --- G43: MAWpnGrp's fields (MA 0x001136c0 MAWpnGrp::Create) -------------------------------------
// +0x9c (the weapon's kind, which the weapon-type sprite multiplies by three)
// and +0xb0 "WpnUpgradeLevel". Neutral: 0.
std::int32_t MAWpnGrp_Int9c(MoeEntity& group);
std::int32_t MAWpnGrp_UpgradeLevel(MoeEntity& group);

// --- G37: MAComponentDamage's texture draw ------------------------------------------------------
// MA 0x000c2e60 (named maybe_MAComponentDamage::Helper_c2e60; OpenMA:
// DrawTexture): the whole of `texture` over the component's viewport with
// `colour` (four bytes) and blending 1; false without a texture. The right
// HUD calls it on itself. Neutral: nothing drawn, false.
bool MAComponentDamage_DrawTexture(engine::GoGuiComponent& component, engine::mgTexture* texture,
                                   const std::uint8_t* colour);

} // namespace pendingG36
} // namespace ma::game
