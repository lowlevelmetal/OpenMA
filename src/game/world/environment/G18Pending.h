#pragma once

// Unit G18's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its
// target, logs "pending: <address> <name>" once (core/Pending.h) and returns
// a neutral value its caller copes with. The unit that ports a target
// replaces the stub's callers with the real call and deletes the stub;
// search for "MA_PENDING(0x<address>".
//
// What the neutral values leave working: until MASky (unit G19) lands, a
// level's sky is a stand-in that is no MASky, so the environment finds no
// sky and none of these is reached from the retail data; called with an
// entity anyway, the sky's fog reads as unset and the lightning's sky flash
// changes nothing.

#include "game/world/environment/MAEnvironment.h"

#include <cstdint>

namespace ma::engine {
class MoeEntity;
}

namespace ma::game::pendingG18 {

// --- G19: MASky -------------------------------------------------------------------
// MA 0x0012dda0 MASky::GetFog(on, colour, start, end). Neutral: the outputs
// left as they are.
void MASky_GetFog(engine::MoeEntity* sky, bool* on, EnvColour* colour, float* start, float* end);
// MA 0x0012e2f0 MASky::SetFog(on, colour, start, end). Neutral: nothing.
void MASky_SetFog(engine::MoeEntity* sky, bool on, const EnvColour& colour, float start, float end);
// MA 0x0012e200 MASky::GetFogColorPacked: the sky's fog colour as four bytes
// (B, G, R, A). Neutral: 0.
std::uint32_t MASky_GetFogColorPacked(engine::MoeEntity* sky);
// MA 0x0012e290 MASky::SetFogColorPacked(colour): the four bytes by value.
// Neutral: nothing.
void MASky_SetFogColorPacked(engine::MoeEntity* sky, std::uint32_t colour);

} // namespace ma::game::pendingG18
