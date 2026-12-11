#pragma once

// Unit G14's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads of other units' objects' fields go through stubs too, cited with the
// owning class's constructor (or the function the field belongs to) and the
// offset, so that the owner finds them the same way.

#include "core/Math.h"
#include "game/weapons/TargetList.h"

#include <cstdint>

namespace ma::engine {
class CameraNode;
class MoeEntity;
class MoePhysicsBody;
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class MechArmor;
// Unit G43's target list (MA 0x00116640 TargetList::TargetList, 0x9c bytes),
// which PlayerTargeting embeds at +0x3c.
class TargetList;

namespace g14_pending {

// --- vfs: missing from the file layer's port (docs/parity/files.md) ------------------------------
// MA 0x000242f0 StreamIO::EnableOpenLog
void StreamIO_EnableOpenLog(bool on);

} // namespace g14_pending
} // namespace ma::game
