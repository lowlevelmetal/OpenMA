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

class MechArmor; // G07

namespace g03_pending {

} // namespace g03_pending
} // namespace ma::game
