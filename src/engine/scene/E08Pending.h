#pragma once

// Unit E08's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's body (or
// its callers' calls) with the real call and deletes it; search for
// "MA_PENDING(0x<address>".
//
// Calls through other units' vtables cite the implementation the game uses
// and the slot. The stubs E07 already has for the same targets
// (MaterialRenderState's constructor, the sprite batch) are E07's
// (engine/scene/E07Pending.h) and are called from there. The renderer and
// its camera (unit E03) are called directly.

#include "core/Math.h"
#include "engine/scene/SceneTypes.h"

#include <cstddef>
#include <cstdint>

namespace ma::engine {

class RenderHelper;
class SceneNode;

namespace pending {

// --- G01: the debug drawing ---------------------------------------------------------------------
// MA 0x00011900 RenderHelper::Get: the debug drawing helper, made on first
// use; null while pending.
RenderHelper* renderHelperGet();

} // namespace pending
} // namespace ma::engine
