// Adapted from OpenMM2 (GPL-3.0-or-later, same author): blendTransform and isJump
// (src/game/Interpolation.h there), for the engine's row-vector matrices.
#pragma once

// OpenMA presentation (local/re/port/PLAN.md 4.11, docs/architecture.md
// "Frame rate"): what a drawn frame shows between two game frames. Nothing
// here feeds back into the game.

#include "core/Math.h"

namespace ma::engine {

// Two placements blended (rows 0-2 the basis, row 3 the position): the
// positions lerped, the orientations slerped the short way, each basis row's
// length (a scale) lerped. t <= 0 gives `from` and t >= 1 `to`, exactly; a
// degenerate or mirrored basis is not slerped (the nearer one, moved).
Mat44 blendTransform(const Mat44& from, const Mat44& to, float t);

// How far a node can move in one game frame before the move counts as a jump
// (a teleport, a respawn, a reused node): drawn where it is, not blended.
struct JumpLimits {
    float distance = 10.0f; // world units in one game frame (300 per second at 30 Hz)
    float angle = 1.6f;     // radians
};
// OpenMA: SceneNode::drawWorld adds this many times the node's move in the
// game frame before to the distance limit (a node keeps being blended as long
// as its move at most doubles, plus the limit, from one game frame to the
// next).
inline constexpr float kJumpSpeedFactor = 2.0f;
bool isJump(const Mat44& from, const Mat44& to, const JumpLimits& limits = {});

} // namespace ma::engine
