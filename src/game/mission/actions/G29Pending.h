#pragma once

// Unit G29's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its
// target, logs "pending: <address> <name>" once (core/Pending.h) and returns
// a neutral value its caller copes with. The unit that ports a target
// replaces the stub's callers with the real call and deletes the stub;
// search for "MA_PENDING(0x<address>".
//
// Reads and writes of another unit's fields (MAMover +0x18c, MAMech +0x598,
// ...) are stubbed the same way and cited with the constructor of the class
// that owns the field; calls through another unit's vtables are cited with
// the slot.
//
// What the neutral values leave working: without MATrigger (G28) no trigger
// has a triggering entity, so the actions that act on it ("use the trigger's
// nation", StatInc's player, Attribute without targets) do nothing; without
// MAMover, MAMech, MAFlyer, MASpawner and MACamera (G05, G07, G10, G15, G20)
// those classes are stand-ins and the actions' class tests skip them; without
// the ChatterBox (G30) sound actions play nothing (handle 0). The World, the
// Game, MAGameState, MAEntity, MACorporal and the Moe runtime (units G02, G04,
// E15) are called directly.

#include "core/Math.h"

#include <cstdint>
#include <vector>

namespace ma::engine {
class MoeEntity;
class MoeEntityLibrary;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class ChatterBox;      // G30
class Game;            // G02 (its pointer is GameOptions +0x124, unit G03)
class MAGameState;     // G02
class MusicController; // G30

namespace pendingG29 {

// --- G28: the triggers ----------------------------------------------------------------------
// MA 0x00175980 MATrigger::GetTriggeringEntity: the entity of the UID at
// +0x84 (FindByUID), the entity that set the trigger off. Neutral: none.
engine::MoeEntity* MATrigger_GetTriggeringEntity(engine::MoeEntity* trigger);
// MA 0x001759a0 MATrigger::SetEnabled(enabled): slot 21 when the state
// changes, then +0x82.
void MATrigger_SetEnabled(engine::MoeEntity* trigger, bool enabled);
// MATriggerPoint +0x90 (constructor MA 0x00175150): the point's position.
// Neutral: the origin.
Vec3 MATriggerPoint_Position(engine::MoeEntity* trigger);

// --- G03: players and game options ---------------------------------------------------------
// MA 0x000d2770 PlayerList::GetPlayer(index, library). Neutral: none.
engine::MoeEntity* PlayerList_GetPlayer(int index, engine::MoeEntityLibrary* library);
// MA 0x000d2880 MAPlayer::GetVehicle. Neutral: none.
engine::MoeEntity* MAPlayer_GetVehicle(engine::MoeEntity* player);
// MA 0x000e5850 MAPlayer::AddStat(stat, amount).
void MAPlayer_AddStat(engine::MoeEntity* player, std::int32_t stat, std::int32_t amount);
// GameOptions (MA 0x000e5620 GameOptions::Get, constructor MA 0x000e52d0)
// +0x11c: the game condition (0 none, 1 failure, 2 success, 3 done), written
// through MA 0x00216f80 (an ICF "+0x11c" setter named
// MoePhysicsBody::SetMaxAccel).
void GameOptions_SetGameCondition(std::int32_t condition);
// GameOptions +0x124: the Game. Neutral: none.
Game* GameOptions_Game();

// --- G27: mission state and global statistics ---------------------------------------------
// MA 0x00103100 MAGlobalStats::Get(stat). Neutral: 0.
std::int32_t MAGlobalStats_Get(std::int32_t stat);
// MA 0x00103150 MAGlobalStats::Set(stat, value).
void MAGlobalStats_Set(std::int32_t stat, std::int32_t value);
// The mission variables (the byte array 0x388670, 30 entries; MA 0x000fc440
// MissionState::Reset clears them, MARoot loads and saves them):
// variable[index] = state.
void MissionState_SetVariable(std::int32_t index, bool state);

// --- G07: MAMover, MAGameState's tracked list, the destroyed message ------------------------
// MA 0x00107430 (unnamed): appends a UID to MAGameState's tracked-entity
// vector (+0x9e4).
void MAGameState_Track(MAGameState& state, std::uint32_t uid);
// MAMover slot 42 (+0xa8): the mover's AI object (its +0x84 is "AI
// Enabled"). Neutral: none.
void* MAMover_Slot42(engine::MoeEntity* mover);
bool MAMoverSlot42_AiEnabled(void* object);
void MAMoverSlot42_SetAiEnabled(void* object, bool enabled);
// MAMover +0x18c "Base Accuracy" (constructor MA 0x00105ca0). Neutral: 0.
float MAMover_Accuracy(engine::MoeEntity* mover);
// MA 0x00105bd0 (unnamed; OpenMA: MAMover::SetAccuracy): +0x18c clamped to
// 0..100.
void MAMover_SetAccuracy(engine::MoeEntity* mover, float accuracy);
// MAMover +0x1a0 "Engagement Radius".
void MAMover_SetEngageRadius(engine::MoeEntity* mover, float radius);
// MAMover slot 43 (+0xac) MA 0x00107320: the defensive system on or off
// (mech.md 1.2).
void MAMover_Slot43(engine::MoeEntity* mover, bool on, std::int32_t arg);
// MA 0x00186ed0 MADestroyedMsg::MADestroyedMsg(receiver, sender), its +0x18
// byte set, MA 0x00186fc0 MADestroyedMsg::Post, MA 0x00186f40 (the
// destructor).
void MADestroyedMsg_Post(engine::MoeEntity* receiver, engine::MoeEntity* sender, bool flag18);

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

// --- G30: sound events and music -----------------------------------------------------------
// MA 0x000d2220 ChatterBox::Get. Neutral: none.
ChatterBox* ChatterBox_Get();
// MA 0x000d2060 ChatterBox::PlayEvent(name, owner, flag). Neutral: handle 0.
std::uint32_t ChatterBox_PlayEvent(ChatterBox* chatter, const char* name, engine::MoeEntity* owner,
                                   std::int32_t flag);
// MA 0x000d1290 ChatterBox::StopEvent(handle).
void ChatterBox_StopEvent(ChatterBox* chatter, std::uint32_t handle);
// MA 0x000d1670 ChatterBox::HasEvent(name): the event map holds the name's
// hash. Neutral: false.
bool ChatterBox_HasEvent(ChatterBox* chatter, const char* name);
// MA 0x00181570 MusicController::SetEnabled(enabled).
void MusicController_SetEnabled(MusicController* music, bool enabled);

// --- E10: scene node types -----------------------------------------------------------------
// MA 0x00058150 SwitchNode::Select(index) on a basic switch node (type 7).
void SwitchNode_Select(engine::SceneNode* node, std::int32_t index);

} // namespace pendingG29
} // namespace ma::game
