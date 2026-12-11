#pragma once

// Unit G13's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its
// target, logs "pending: <address> <name>" once (core/Pending.h) and returns
// a neutral value its caller copes with. The unit that ports a target
// replaces the stub's callers with the real call and deletes the stub;
// search for "MA_PENDING(0x<address>".
//
// Reads and writes of another unit's fields are stubbed the same way and
// cited with the constructor of the class that owns the field.
//
// What the neutral values leave working: no environment rains, so road
// models keep their plain paths; an AI group is not handed to its mover's
// brain (unit G11's class), which no brain reads before that unit lands.

#include <cstdint>

namespace ma::engine {
class MoeEntity;
}

namespace ma::game {
class MAAIBrain;
}

namespace ma::game::pendingG13 {

// --- G18: the environment ------------------------------------------------------------------
// MA 0x000d4cb0 MAEnvironment::GetPrecipEffectID: the precipitation effect's
// template UID (0 for none). Neutral: 0.
std::uint32_t MAEnvironment_getPrecipEffectId(engine::MoeEntity* environment);
// g_rainEffect 0x00387d0c, the RainEffect key (MA 0x000da690
// MAEnvironment::LoadProperties). Neutral: false.
bool MAEnvironment_rainEffect();

// --- G11: the AI brain -------------------------------------------------------------------
// MAAIBrain +0x174 (constructor MA 0x0018a230): the AI group whose orders the
// brain follows. Neutral: not stored.
void MAAIBrain_setAIGroup(MAAIBrain* brain, engine::MoeEntity* group);

} // namespace ma::game::pendingG13
