#pragma once

// Unit G29's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its
// target, logs "pending: <address> <name>" once (core/Pending.h) and returns
// a neutral value its caller copes with. The unit that ports a target
// replaces the stub's callers with the real call and deletes the stub;
// search for "MA_PENDING(0x<address>".
//
// Reads and writes of another unit's fields (MAMech +0x598, MAAIBrain
// +0x84, ...) are stubbed the same way and cited with the constructor of the
// class that owns the field; calls through another unit's vtables are cited
// with the slot.
//
// What the neutral values leave working: without MAMech, MAFlyer, MASpawner
// and MACamera (G05, G10, G15, G20) those classes are stand-ins and the
// actions' class tests skip them; without the AI brain (G11) the AI action
// leaves a mover's brain alone. The World, the Game, MAGameState, MAEntity,
// MACorporal, the Moe runtime, GameOptions, the players, MAMover and its
// messages, the triggers and the ChatterBox (units G02, G03, G04, G07, G28,
// G30, E15) are called directly.

#include "core/Math.h"

#include <cstdint>
#include <vector>

namespace ma::engine {
class MoeEntity;
class MoeEntityLibrary;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MAAIBrain; // G11

namespace pendingG29 {

// --- G11: the AI brain ---------------------------------------------------------------------
// MAAIBrain +0x84 (constructor MA 0x0018a230): the brain runs (MAMover's "AI
// Enabled"); MAMover's slot 42 hands the brain out. Neutral: false.
bool MAAIBrain_AiEnabled(MAAIBrain* brain);
void MAAIBrain_SetAiEnabled(MAAIBrain* brain, bool enabled);

// --- G05: MAMech ---------------------------------------------------------------------------
// MAMech +0x598 (the heat) and +0x590 (the heat capacity), constructor MA
// 0x000f3cd0. Neutral: 0.
float MAMech_Heat(engine::MoeEntity* mech);
float MAMech_MaxHeat(engine::MoeEntity* mech);
// MA 0x000ef050 MAMech::SetHeat(heat).
void MAMech_SetHeat(engine::MoeEntity* mech, float heat);
// MAMech slot 47 (+0xbc): the jump jets on or off (MAActionAttribute's
// "JumpJet").
void MAMech_Slot47(engine::MoeEntity* mech, bool on);

// --- G10: MAFlyer --------------------------------------------------------------------------
// MAFlyer +0x447, +0x446, +0x445 (constructor MA 0x001115f0): the drop
// ship's take-off, landing and crash orders.
void MAFlyer_SetDropShipOrders(engine::MoeEntity* flyer, bool takeOff, bool land, bool crash);

// --- G15: MACamera -------------------------------------------------------------------------
// MACamera slot 27 (+0x6c) MA 0x0013fff0 (no Ghidra function; camera.md 2):
// StartSequenceDelayed(delay, slot, list, index).
void MACamera_StartSequenceDelayed(engine::MoeEntity* camera, float delay, std::int32_t slot,
                                   const std::vector<std::uint32_t>* list, std::int32_t index);

// --- G20: MASpawner ------------------------------------------------------------------------
// MA 0x00119280 (unnamed; OpenMA: MASpawner::SetEnabled).
void MASpawner_SetEnabled(engine::MoeEntity* spawner, bool enabled);

} // namespace pendingG29
} // namespace ma::game
