#pragma once

// Unit E07's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value. The unit that ports a target replaces the stub's body (or
// its callers' calls) with the real call and deletes it; search for
// "MA_PENDING(0x<address>".
//
// Calls through other units' vtables (the renderer and its light) are
// stubbed the same way, cited with the slot.

#include "core/Math.h"
#include "engine/scene/SceneTypes.h"

#include <cstdint>

namespace ma::engine {

class Sprite2DMgr;

class OBBVolume;
class SceneNode;

namespace pending {

// --- G01: the sprite batch ---------------------------------------------------------------
// MA 0x000111d0 SpriteBatch::Get: the Sprite2DMgr singleton, made on first
// use; null while pending.
Sprite2DMgr* spriteBatchGet();

// --- core: the box classes' corner points ------------------------------------------
// The world box of an OBBVolume (+0x14) through its vtable slot 0, MA
// 0x001f71e0 (core's, not ported yet): its eight corners. Leaves them as
// they are while pending.
void obbVolumeCorners(const OBBVolume& obb, Vec3 (&corners)[8]);

} // namespace pending
} // namespace ma::engine
