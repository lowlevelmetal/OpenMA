#pragma once

// The 2D layer's meshes (MA 0x00046ce0-0x00047a1c): the quad, line, line-loop
// and point meshes Sprite2DMgr (unit E06, constructor MA 0x00048a20) keeps
// pools of, the pool itself (two STLport deques and a factory), and the
// corners of a rotated screen rectangle. The original's mesh makers are
// Sprite2DMgr methods that read only its renderer (+0x04) and use a member
// as scratch for the locked vertices; OpenMA's take the renderer. The pool's
// constructor (MA 0x00048990) is unit E06's.
//
// Every mesh is made with pre-transformed vertices (FVF_RHW) and a SOLID or
// BASE material whose state sets "unlit" (bits 0x101 or 0x1) and the mask
// bits for it.

#include "core/Vector.h"

#include <cstdint>
#include <deque>

namespace ma::engine {

class mgRenderer;
class mgMesh;

// MA 0x00046ce0: the textured quad: four vertices with the FVF flags 0x1029
// (position, rhw 0, diffuse, one UV set; the first vertex's colour
// 0x0fffffff, the rest zero), a BASE material (mask | 0x1, bits & ~0x2 |
// 0x1), the indices 0 1 2 3 2 1, an indexed triangle list.
mgMesh* makeSpriteQuadMesh(mgRenderer* renderer);
// MA 0x00046e20: the solid quad: four vertices with the FVF flags 0x29, a
// SOLID material (mask | 0x11, bits & ~0x2 | 0x101), the same indices.
mgMesh* makeSolidQuadMesh(mgRenderer* renderer);
// MA 0x00047180: one vertex (FVF 0x29), the index 0, the SOLID material, a
// point mesh.
mgMesh* makeSpritePointMesh(mgRenderer* renderer);
// MA 0x00047260: two vertices (FVF 0x29), the indices 0 1, the SOLID
// material, a line mesh.
mgMesh* makeSpriteLineMesh(mgRenderer* renderer);
// MA 0x00047350: `count` vertices (FVF 0x29) joined into a closed loop of
// lines (the indices i, i + 1 for i < count - 1, then count - 1, 0), the
// SOLID material, a line mesh.
mgMesh* makeSpriteLineLoopMesh(mgRenderer* renderer, std::int32_t count);

// The factories the sprite manager gives its pools (MA 0x00048a20): each
// takes the sprite manager (SpriteBatch::Get, MA 0x000111d0) and makes its
// mesh with its renderer. MA 0x00047470 the solid quad, MA 0x00047480 the
// textured quad, MA 0x00047490 the 40-segment loop, MA 0x000474a0 the line.
mgMesh* createSolidQuadForPool();
mgMesh* createSpriteQuadForPool();
mgMesh* createLineLoopForPool();
mgMesh* createLineForPool();

// MA 0x00046f60 (the arguments on the stack, RET 0x18): the corners of the
// rectangle (x, y, width, height as ints) rotated by `angle` radians
// (wrapped into [0, 2pi)) about its centre: (w/2, -h/2), (-w/2, -h/2),
// (w/2, h/2), (-w/2, h/2), each rotated (x' = cos x - sin y, y' = cos y +
// sin x) and moved to the centre; z 0. Sine and cosine come from
// Math::SinCos (float) once per corner.
void rotatedRectCorners(const std::int32_t* rect, float angle, Vec3* c0, Vec3* c1, Vec3* c2, Vec3* c3);

// A pool of meshes (0x58 bytes in the sprite manager): meshes ready to use
// (+0x00, a deque) and meshes in use (+0x28), the number it keeps ready
// (+0x50) and the factory (+0x54).
class SpriteMeshPool {
public:
    using Factory = mgMesh* (*)();

    // The members as MA 0x00048990 (unit E06) sets them: empty deques, the
    // count, the factory.
    SpriteMeshPool(std::int32_t count, Factory create) : m_count(count), m_create(create) {}
    // MA 0x00047640: the two deques freed (the meshes are released by
    // releaseAll before).
    ~SpriteMeshPool() = default;
    SpriteMeshPool(const SpriteMeshPool&) = delete;
    SpriteMeshPool& operator=(const SpriteMeshPool&) = delete;

    // MA 0x00047690: `count` new meshes onto the ready deque.
    void fill();
    // MA 0x000476e0: the first ready mesh moves to the in-use deque and is
    // returned; while fewer than `count` are ready, a new one is made when
    // the pool holds fewer than 500, otherwise the oldest in use is taken
    // back to the ready deque.
    mgMesh* acquire();
    // MA 0x00047890 (in no unit; next to the pool's methods): every mesh in
    // use back to the ready deque, oldest first.
    void recycleAll();
    // MA 0x00047970: recycleAll, then every ready mesh released (slot 29).
    void releaseAll();

    const std::deque<mgMesh*>& ready() const { return m_ready; }
    const std::deque<mgMesh*>& inUse() const { return m_inUse; }
    std::int32_t count() const { return m_count; }

private:
    std::deque<mgMesh*> m_ready; // +0x00 (STLport deque: MA 0x00047530 _M_initialize_map, 0x000474b0)
    std::deque<mgMesh*> m_inUse; // +0x28
    std::int32_t m_count = 0;    // +0x50
    Factory m_create = nullptr;  // +0x54
};

} // namespace ma::engine
