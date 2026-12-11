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
// What the neutral values leave working: everything but the network game
// (G40/G41), whose game type reads 0. The stubs into MAMech (G05), the
// weapon loadout (G08), the player's HUD (G14) and the AI brains (G11) were
// replaced by the real calls at the wave-4 merge.

#include <cstdint>

namespace ma::engine {
class MoeEntity;
}

namespace ma::game {
namespace pendingG37 {

using engine::MoeEntity;

// --- G40 / G41: the network game ----------------------------------------------------------------
// CD1Net +0x350 (MA 0x001b0600 CD1Net::Get): the game type. Neutral: 0.
std::int32_t CD1Net_GameType();

} // namespace pendingG37
} // namespace ma::game
