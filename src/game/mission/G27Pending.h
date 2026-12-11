#pragma once

// Unit G27's calls into code that is not ported yet (port plan 4.7): one stub
// per target, named after it, each citing the target's address so that
// searching for "MA_PENDING(0x<address>" finds it when the owner lands.
//
// What the neutral values leave working: without MAMech (G05) a resource zone
// counts its resources but changes nothing on the mech. The players and their
// statistics (G03), MechArmor (G07), the mgFX scene node (E12) and the render
// helper (E06) are called directly.

#include "core/Math.h"

#include <cstdint>
#include <string_view>

namespace ma::engine {
class MoeEntity;
} // namespace ma::engine

namespace ma::game {
class MechArmor; // G07
} // namespace ma::game

namespace ma::game::g27_pending {

// --- G05: the mech a resource zone serves -----------------------------------------
// MA 0x000ef030 (named MAMech::AddWeaponHeat; it stores `inside` at +0x4c0 +
// type, OpenMA: MAMech::SetResourceZoneFlag)
void MAMech_SetResourceZoneFlag(engine::MoeEntity* mech, std::int32_t type, bool inside);
// MAMech +0x598 (heat) and +0x590 (its maximum) (constructor MA 0x000f43b0)
float MAMech_Heat(engine::MoeEntity* mech);
float MAMech_MaxHeat(engine::MoeEntity* mech);
// MA 0x000ef050 MAMech::SetHeat
void MAMech_SetHeat(engine::MoeEntity* mech, float heat);
// MAMech +0x50c (the jump jets' charge) and +0x514 (its maximum)
float MAMech_JumpJetCharge(engine::MoeEntity* mech);
float MAMech_JumpJetMax(engine::MoeEntity* mech);
void MAMech_SetJumpJetCharge(engine::MoeEntity* mech, float charge);
// MAMech +0x1e4 (constructor MA 0x000f3cd0): the location armour, whose
// MechArmor::ApplyDamage (MA 0x001052f0) is called directly. Neutral: none.
MechArmor* MAMech_Armor(engine::MoeEntity* mech);

} // namespace ma::game::g27_pending
