#pragma once

// What unit E07 (the scene manager and the scene-node base) holds of other
// units' classes while they are ported in parallel or later
// (local/re/port/PLAN.md 4.7): forward declarations of the classes it keeps
// pointers to, and the plain data it keeps by value. Every call into these
// classes goes through engine/scene/E07Pending.h until their units land; the
// unit that ports a class replaces the declaration here with its header.
// (The volumes, the frustum test and the spatial databases are unit E18's,
// engine/spatial; the heaps unit E01's, engine/core/Memory.h.)

#include <cstdint>

namespace ma::engine {

// Unit E03 (renderer core) and E05 (its lights).
class mgD3DRenderer;
class D3DLight; // the light object the renderer makes (renderer slot +0x98)

// Unit E08 (scene rendering): the renderer of the views and the two scene
// query objects SceneMgr owns (+0x18 from MA 0x000516a0, +0x1c from MA
// 0x00051e00).
class SceneRenderer;
class SceneCollisionQuery;
class SceneRayQuery;

// Unit E10 (scene node types).
class AnimationMgr;

// The render-state override a node carries (MaterialRenderState of unit E05,
// render.md 7): a mask of the overridden fields, the packed bits, an alpha
// and a scale. Its constructor (MA 0x0003d530) and MaterialRenderState::Merge
// (MA 0x0003d570) are E05's and pending; E05 replaces this with its class.
struct MaterialRenderState {
    std::uint32_t mask = 0; // +0x0
    std::uint32_t bits = 0; // +0x4
    float alpha = 0;        // +0x8
    float scale = 0;        // +0xc
};

} // namespace ma::engine
