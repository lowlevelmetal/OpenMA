#pragma once

// The loose quadtree over the XZ plane (0x20 bytes, MA 0x002055e0-0x00205a8f;
// scene map section 8): the square from the origin (lower left) with the
// given side, `levels` levels deep. Level k's cells are side / 2^k wide; an
// object is filed in the cell holding its centre at the deepest level whose
// loose radius (half the cell side: radii[k] = side / 2^k) exceeds its own,
// so cells overlap their neighbours by half a cell on each side. The parity
// record is docs/parity/E18-spatial.md.

#include "core/Vector.h"
#include "engine/spatial/QuadHeap.h"

#include <memory>
#include <vector>

namespace ma::engine {

struct LQTHandle;

class LooseQuadTree {
public:
    // MA 0x00205930 LooseQuadTree::LooseQuadTree: the heap of `levels`
    // levels; radii[0] = 1e38 (0x7e967699), radii[1] = side * 0.5f,
    // radii[k] = radii[k - 1] * 0.5f for k < levels (two entries at least).
    LooseQuadTree(const Vec2& origin, float side, int levels);
    // MA 0x002058d0 LooseQuadTree::~LooseQuadTree
    ~LooseQuadTree();
    LooseQuadTree(const LooseQuadTree&) = delete;
    LooseQuadTree& operator=(const LooseQuadTree&) = delete;

    // MA 0x00205640 LooseQuadTree::operator new: on "SDS\LooseQuadTree".
    static std::unique_ptr<LooseQuadTree> create(const Vec2& origin, float side, int levels);

    // MA 0x002056b0 LooseQuadTree::LocateCell: the level L is the deepest k
    // from levels - 1 down to 1 with radius < radii[k] (else 0); with n =
    // float(2^L), inv = 1 / (side / n) unrounded, fx = float((x - ox) inv)
    // and fz = float((z - oz) inv); a centre outside [0, n) on either axis
    // files at the root (L = 0, fx = fz = 0); the cell is (_ftol(fx),
    // _ftol(fz)) (truncation). `point` is (x, z).
    QuadHeapRef locateCell(const Vec2& point, float radius) const;
    // MA 0x00205800 LooseQuadTree::Insert: files the handle in the located
    // cell and records the cell in it. `object` is not used.
    bool insert(void* object, const Vec2& point, float radius, LQTHandle* handle);
    // MA 0x002055e0 LooseQuadTree::InsertAt: files the handle in `ref`.
    bool insertAt(const QuadHeapRef& ref, LQTHandle* handle);
    // MA 0x00205860 LooseQuadTree::Move: refiles the handle when the located
    // cell's index differs from its own.
    bool move(LQTHandle* handle, const Vec2& point, float radius);
    // MA 0x00205680 LooseQuadTree::Remove
    bool remove(LQTHandle* handle);

    // MA 0x002057a0 LooseQuadTree::CollectStats: the heap's statistics with
    // each level's loose radius; level 0's is -1.
    void collectStats(std::vector<LevelStats>& out) const;
    // MA 0x00205630 LooseQuadTree::GetMemoryUsage: the heap's + 0x20.
    int memoryUsage() const;

    QuadHeap& heap() const { return *m_heap; }
    const std::vector<float>& radii() const { return m_radii; }

private:
    Vec2 m_origin;                    // +0x00 (x, z)
    float m_side = 0.0f;              // +0x08
    int m_levels = 0;                 // +0x0c
    std::unique_ptr<QuadHeap> m_heap; // +0x10
    std::vector<float> m_radii;       // +0x14
};

} // namespace ma::engine
