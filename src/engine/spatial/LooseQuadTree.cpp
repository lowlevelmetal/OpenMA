#include "engine/spatial/LooseQuadTree.h"

#include "core/X87.h"
#include "engine/spatial/E18Pending.h"
#include "engine/spatial/SDS.h"

#include <bit>

namespace ma::engine {

// MA 0x00205930 LooseQuadTree::LooseQuadTree
LooseQuadTree::LooseQuadTree(const Vec2& origin, float side, int levels)
    : m_origin(origin), m_side(side), m_levels(levels), m_heap(QuadHeap::create(levels)) {
    m_radii.push_back(std::bit_cast<float>(0x7e967699u)); // 1e38f: level 0 takes anything
    m_radii.push_back(m_side * 0.5f);
    for (int k = 2; k < levels; ++k)
        m_radii.push_back(m_radii[static_cast<std::size_t>(k - 1)] * 0.5f);
}

// MA 0x002058d0 LooseQuadTree::~LooseQuadTree
LooseQuadTree::~LooseQuadTree() = default;

// MA 0x00205640 LooseQuadTree::operator new
std::unique_ptr<LooseQuadTree> LooseQuadTree::create(const Vec2& origin, float side, int levels) {
    static void* heap = nullptr; // MA 0x517be4
    if (!heap)
        heap = e18pending::memCreateHeap(0x7fffffff, "SDS\\LooseQuadTree");
    return std::make_unique<LooseQuadTree>(origin, side, levels);
}

// MA 0x002056b0 LooseQuadTree::LocateCell
QuadHeapRef LooseQuadTree::locateCell(const Vec2& point, float radius) const {
    int level = 0;
    for (int k = m_levels - 1; k > 0; --k) {
        if (radius < m_radii[static_cast<std::size_t>(k)]) {
            level = k;
            break;
        }
    }
    const auto n = static_cast<float>(1 << level); // FILD, stored
    const X87 dx = static_cast<X87>(point.x) - m_origin.x;
    const X87 dz = static_cast<X87>(point.y) - m_origin.y;
    const X87 inv = 1.0 / (static_cast<X87>(m_side) / n);
    float fx = static_cast<float>(dx * inv);
    float fz = static_cast<float>(dz * inv);
    // Outside the square: the root (ordered tests, a NaN stays where it is).
    if (fx >= n || fx < 0.0f || fz >= n || fz < 0.0f) {
        level = 0;
        fx = 0.0f;
        fz = 0.0f;
    }
    const int iz = ftol32(fz);
    const int ix = ftol32(fx);
    return m_heap->cell(level, ix, iz);
}

// MA 0x00205800 LooseQuadTree::Insert
bool LooseQuadTree::insert(void* object, const Vec2& point, float radius, LQTHandle* handle) {
    (void)object;
    const QuadHeapRef ref = locateCell(point, radius);
    handle->cell = ref;
    return QuadHeap::insert(ref, handle);
}

// MA 0x002055e0 LooseQuadTree::InsertAt
bool LooseQuadTree::insertAt(const QuadHeapRef& ref, LQTHandle* handle) {
    handle->cell = ref;
    return QuadHeap::insert(ref, handle);
}

// MA 0x00205860 LooseQuadTree::Move
bool LooseQuadTree::move(LQTHandle* handle, const Vec2& point, float radius) {
    const QuadHeapRef ref = locateCell(point, radius);
    if (handle->cell.index == ref.index)
        return true;
    if (!QuadHeap::remove(handle->cell, handle))
        return false;
    return insertAt(ref, handle);
}

// MA 0x00205680 LooseQuadTree::Remove
bool LooseQuadTree::remove(LQTHandle* handle) {
    return QuadHeap::remove(handle->cell, handle);
}

// MA 0x002057a0 LooseQuadTree::CollectStats
void LooseQuadTree::collectStats(std::vector<LevelStats>& out) const {
    m_heap->collectStats(out);
    for (int k = 0; k < m_levels; ++k)
        out[static_cast<std::size_t>(k)].looseRadius = m_radii[static_cast<std::size_t>(k)];
    // The original writes level 0 unconditionally (a tree has a level).
    if (!out.empty())
        out[0].looseRadius = -1.0f;
}

// MA 0x00205630 LooseQuadTree::GetMemoryUsage
int LooseQuadTree::memoryUsage() const {
    return m_heap->memoryUsage() + 0x20;
}

} // namespace ma::engine
