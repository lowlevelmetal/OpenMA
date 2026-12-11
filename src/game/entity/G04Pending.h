#pragma once

// Unit G04's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's callers
// with the real call and deletes the stub; search for "MA_PENDING(0x<address>".
//
// Reads and writes of other units' objects' fields go through stubs too,
// cited with the owning class's constructor (or the function the field
// belongs to) and the offset, so that the owner finds them the same way.
// Where the original calls through World::Get (MA 0x000cb000, unit G02) the
// stub stands for the pair.

#include "core/Math.h"
#include "game/entity/G04Types.h"

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

namespace ma::engine {
class BoundingVolume;
class MoeEntity;
class MoeEntityLibrary;
class MoeMsg;
class MoePathGraph;
class RenderHelper;
class SDS;
class SceneMgr;
class SceneNode;
} // namespace ma::engine

namespace ma::game::g04_pending {

// --- G25: MAModSubObjectState ----------------------------------------------------------------
// MAModSubObjectState +0xe0 (constructor in unit G25): its flags (0x200000
// marks the target node).
std::uint32_t MAModSubObjectState_flags(const engine::MoeEntity* modifier);

} // namespace ma::game::g04_pending
