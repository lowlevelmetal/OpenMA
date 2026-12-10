#pragma once

// Unit E06's calls into original functions other units port
// (local/re/port/PLAN.md 4.7). Each stub is named after its target, logs
// "pending: <address> <name>" once per call site (core/Pending.h) and returns
// a neutral value; none dereferences the object it is given. The unit that
// ports a target replaces the stub's callers' calls with the real ones and
// deletes it; search for "MA_PENDING(0x<address>".
//
// The renderer (E03), the meshes, vertex groups, index lists and the sprite
// layers' pools (E04), the materials and their render state (E05) and the
// sound manager (E02) are called directly.

#include "core/Geometry.h"

namespace ma::engine::e06pending {

// --- core: missing from the foundation module ---------------------------------------------------
// MA 0x001f71e0 (the OBB's slot 0, vtable 0x2eba14): its eight corners.
// While pending: all at the centre.
void obbCorners(const Obb& box, Vec3 (&corners)[8]);

} // namespace ma::engine::e06pending
