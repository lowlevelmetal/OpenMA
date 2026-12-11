#pragma once

// Unit G03's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads and writes of other units' objects' fields go through stubs too,
// cited with the owning class's constructor (or the function the field
// belongs to) and the offset. Virtual calls into classes that are not ported
// yet (MAMover, MAFlyer and MAMech slots 43-58) are stubs
// named after the slot's implementation in the class that introduces it.

#include "core/Math.h"

#include <cstdint>
#include <string_view>

namespace ma::engine {
class MoeEntity;
class MoeEntityLibrary;
class MoeMsg;
class SceneMgr;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

// Unit G43: the target list MAPlayer embeds at +0xf8 (0x9c bytes).
class TargetList;
class MechArmor; // G07

namespace g03_pending {

// --- G33: the player profiles (0x00386260 player 1, 0x003849f0 player 2) ---------------------
// The profile blocks are the campaign manager's (MA 0x00089ac0
// MACampaignManager::CreateDefaultProfile sets their defaults). While they
// are pending the stubs answer a new profile's values: invert Y on (+0x11c),
// the default thumbstick (+0x120) and button (+0x124) layouts.
bool Profile_invertY(int profile);
std::int32_t Profile_stickScheme(int profile);
std::int32_t Profile_buttonScheme(int profile);

// --- G43: the target list -------------------------------------------------------------------
// MA 0x00116640 TargetList::TargetList, MA 0x001166d0 TargetList::~TargetList
TargetList* TargetList_create();
void TargetList_destroy(TargetList* list);

} // namespace g03_pending
} // namespace ma::game
