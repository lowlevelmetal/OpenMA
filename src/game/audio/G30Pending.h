#pragma once

// Unit G30's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its
// target, logs "pending: <address> <name>" once (core/Pending.h) and returns
// a neutral value its caller copes with. The unit that ports a target
// replaces the stub's callers with the real call and deletes the stub;
// search for "MA_PENDING(0x<address>".
//
// What the neutral values leave working: without the AI brains (G11) no unit
// is a threat to the music controller. The blob shadows' conforming decals
// (unit G09) draw nothing until the decal node (unit G20) and the terrain
// (unit G17) land; without MAEnvironment (G18) their alpha stays 0.3. The
// World, MACorporal, the sound manager, the scene nodes, the renderer,
// GameOptions and the players, MAMover, MARoot and the decal manager (units
// G02, G03, G04, G07, G27, G09, E02, E07, E03) are called directly.
// blob shadows draw nothing. The World, MACorporal, the sound manager, the
// scene nodes, the renderer, GameOptions and the players, MAMover, MARoot and
// MAEnvironment (units G02, G03, G04, G07, G27, G18, E02, E07, E03) are
// called directly.

#include "core/Vector.h"

#include <cstdint>

namespace ma {
struct Ray;
}

namespace ma::engine {
class MoeEntity;
class mgMaterialBase;
} // namespace ma::engine

namespace ma::game {
class MAAIBrain; // G11
} // namespace ma::game

namespace ma::game::pendingG30 {

} // namespace ma::game::pendingG30
