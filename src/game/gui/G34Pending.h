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
// the movies (unit E06), with the players, GameOptions (G03), MAMech (G05),
// MechArmor (G07), ChatterBox (G30), the weapon loadout (G08) and the
// powerups' HUD icons (G21) called directly. Without the active port mask
// (G41) the controller monitor's network check finds no active port. The
// component classes of units G35, G36 and G37 are their own since those units
// landed (until then each was registered here as its nearest ported
// ancestor).

#include <cstdint>

namespace ma::game::pendingG34 {

// --- G41: the active ports ------------------------------------------------------------------------
// The bit mask of the active controller ports (0x0034e19c, set by MA
// 0x001a9ff0). Neutral: none.
std::uint32_t ActivePortMask();

} // namespace ma::game::pendingG34
