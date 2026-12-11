#pragma once

// Unit G26's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its
// target, logs "pending: <address> <name>" once (core/Pending.h) and returns
// a neutral value its caller copes with. The unit that ports a target
// replaces the stub's callers with the real call and deletes the stub;
// search for "MA_PENDING(0x<address>".
//
// What the neutral values leave working: the terrain is flat at height 0 (a
// collapsing piece falls to y = 0 and fades or is removed there), and a
// destroyed building gives its pieces no kick (its last hole's normal is 0).
// The World, the game RNG, the physics body, the scene nodes and the sound
// voices (units G02, E16, E07, E02) are called directly.

#include "core/Vector.h"
#include "core/X87.h"

namespace ma::engine {
class MoeEntity;
}

namespace ma::game::pendingG26 {

// --- G17: the terrain -------------------------------------------------------------------------
// MA 0x000de590 MATerrain::GetHeight(position) (the World's terrain height
// under a point, 0 without a terrain): 0 while pending.
X87 MATerrain_getHeight(const Vec3& position);

// --- G20: buildings ---------------------------------------------------------------------------
// MA 0x00126f40 MABuildingDestroyed::GetImpactDir: the destroyed building's
// impact direction (its last hole's normal, subobj.md 6.2); (0, 0, 0) while
// pending.
Vec3 MABuildingDestroyed_getImpactDir(engine::MoeEntity& building);

} // namespace ma::game::pendingG26
