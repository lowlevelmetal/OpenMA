#pragma once

// What unit E07 (the scene manager and the scene-node base) holds of other
// units' classes while they are ported in parallel or later
// (local/re/port/PLAN.md 4.7): forward declarations of the classes it keeps
// pointers to, and the plain data it keeps by value. Every call into these
// classes goes through engine/scene/E07Pending.h until their units land; the
// unit that ports a class replaces the declaration here with its header.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {

// Unit E18 (spatial database and volumes).
// The abstract volume, vtable 0x2eba88: [0] dtor, [1] clone, [2] transform,
// [3] kind, [5] intersect.
class Volume;
class Frustum; // MA 0x001f9490 Frustum::ClassifySphere
class Sds;     // the spatial database interface, vtable 0x31aa04 (11 slots)

// Unit E01 (memory): a named heap of mgCore\Memory.cpp (MA 0x0001e220
// Mem::CreateHeap).
class MemHeap;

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

// A volume's kind, Volume slot 3 (local/re/maps/scene.md 3.3).
enum class VolumeKind : std::int32_t { Sphere = 0, Obb = 1, Compound = 2 };

// A centre and a radius: the data of E18's Sphere (MA 0x001fac70 Sphere::Set,
// 0x001face0 Sphere::Merge), which volumes, nodes and the spatial database
// pass by address. Replace with E18's type when it lands.
struct BoundingSphere {
    Vec3 center;      // +0x0
    float radius = 0; // +0xc
};

// The SphereVolume (E18, vtable 0x31a638, 0x24 bytes) every SceneNode embeds
// at +0xd4 as its world bounding sphere: the sphere in world space at +4 (the
// node's +0xd8 centre and +0xe4 radius, which the scene reads directly) and
// the local one at +0x14. SphereVolume::SphereVolumeDefault (MA 0x001fa8d0,
// pending) sets both to the origin with radius 0.0002f.
struct NodeSphereVolume {
    BoundingSphere world; // +0x04 (node +0xd8)
    BoundingSphere local; // +0x14 (node +0xe8)
};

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

// A handle the spatial database returns from Insert (SceneNode +0xf8).
using SdsHandle = void*;

} // namespace ma::engine
