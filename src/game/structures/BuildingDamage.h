#pragma once

// The geometry of the building cutter (unit G20, _critic2.md 2.5 #3): the
// subdivision of the triangles a hole touches (the struct MA 0x001a4450
// builds on its stack, with its methods MA 0x001a8a30-0x001a97b0) and the
// SSE basis evaluation the shards use (MA 0x001a2e00, numerics.md 5).
//
// The x87 code of MA 0x001a8a30-0x001a97b0 was read in assembly: float
// stores, the order of the sums and the NaN polarity of each comparison
// follow it.

#include "core/Math.h"
#include "core/X87.h"

#include <cstdint>
#include <vector>

namespace ma::game {

struct CutVertex;

namespace building_damage {

// MA 0x001a2e00 BuildingDamage::EvalBasis3x4_SSE(st, base, tRows, sRows,
// out): out[j] = (base[j] + s sRows[j]) + t tRows[j] for the 12 floats of
// three aligned rows, each operation rounded to float (packed SSE).
void evalBasis3x4(const float st[2], const float base[12], const float tRows[12], const float sRows[12],
                  float out[12]);

// One edge of the triangle being shaped (0x14 bytes).
struct Edge {
    Vec3 vector;            // +0x00 b - a
    std::uint16_t a = 0;    // +0x0c
    std::uint16_t b = 0;    // +0x0e
    float length = 0.0f;    // +0x10
};

// The subdivider (0x70 bytes on MA 0x001a4450's stack).
struct Subdivider {
    float minArea = 0.0f;                         // +0x00 radius * 3, at most 10
    Vec3 centre;                                  // +0x04 the hole's centre (the node's space)
    float radiusSq = 0.0f;                        // +0x10
    Vec3 scale;                                   // +0x14 the node's local scale
    std::vector<CutVertex>* vertices = nullptr;   // +0x20
    std::vector<std::uint16_t>* indices = nullptr; // +0x24
    Edge edges[3];                                // +0x28, +0x3c, +0x50
    Edge* longest = nullptr;                      // +0x64
    Edge* middle = nullptr;                       // +0x68
    Edge* shortest = nullptr;                     // +0x6c

    // MA 0x001a8d50 (unnamed): the lists written into.
    void setLists(std::vector<CutVertex>* v, std::vector<std::uint16_t>* i) {
        vertices = v;
        indices = i;
    }
    // MA 0x001a8a30 (unnamed): the triangle's area in the node's scale: half
    // the FastLength3 of the scaled edges' cross product.
    X87 area(const Vec3& a, const Vec3& b, const Vec3& c) const;
    // MA 0x001a9570 (unnamed): a triangle at least minArea large whose
    // scaled distance to the centre is within the radius is split by its
    // shape (MA 0x001a8d70: 0 in four, 1 at two midpoints, 2 along its
    // sliver); anything else is emitted.
    void split(std::uint32_t i0, std::uint32_t i1, std::uint32_t i2, float area);
    // MA 0x001a8d70 (unnamed): the edges sorted by length; 2 when the middle
    // and shortest are nearly parallel (|m.s| above half their lengths'
    // product), 1 when the middle is more than 3 times the shortest, else 0.
    int shape(std::uint16_t i0, std::uint16_t i1, std::uint16_t i2);
    // MA 0x001a9270 (unnamed): split in four at the edges' midpoints while
    // near the centre and large, the corners recursively, the middle in the
    // loop; then emitted.
    void split4(std::uint32_t i0, std::uint32_t i1, std::uint32_t i2, float area);
    // MA 0x001a97b0 (unnamed): split at the middle and longest edges'
    // midpoints into three.
    void splitTwoMidpoints();
    // MA 0x001a8fe0 (unnamed): a sliver split in two at a point of the
    // longest edge.
    void splitSliver();
    // The three indices appended (the vector's push_back, MA 0x001a3640 when
    // it grows).
    void emit(std::uint32_t i0, std::uint32_t i1, std::uint32_t i2);
    // MA 0x001a43f0 (unnamed): the vertex list resized to n (new vertices
    // default).
    void resizeVertices(std::uint32_t n);
};

// The body MA 0x001a8a30 and MA 0x001a3030 share: half the FastLength3 of
// the scaled edges' cross product, with the original's float stores.
X87 halfScaledCrossLength(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& scale);

// MA 0x001a8b00 (unnamed): the midpoint of two vertices, each part (a + b)
// * 0.5.
void midpoint(const CutVertex& a, const CutVertex& b, CutVertex& out);
// MA 0x001a8c00 (unnamed): (1 - t) a + t b, each part.
void lerp(const CutVertex& a, const CutVertex& b, float t, CutVertex& out);

} // namespace building_damage
} // namespace ma::game
