#pragma once

// The loose quadtree's storage (MA 0x00204560-0x002063ea, scene map section
// 8): a complete quadtree in one array. Level L starts at cell
// trunc(4^L 0.33333334f) (the sum of the levels above); the children of cell
// i are 4i+1 (-x -z), 4i+2 (+x -z), 4i+3 (-x +z), 4i+4 (+x +z) and its
// parent (i-1) >> 2. Inside a level cells are in Morton order: x in the even
// bits, z in the odd bits. Each cell keeps the handles filed in it and
// flags: 0x100 its own list is empty, bit c child c's whole subtree is
// empty; 0x10f the whole subtree is empty, which every query prunes. The
// parity record is docs/parity/E18-spatial.md.

#include "engine/spatial/Circle.h"

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

namespace ma::engine {

class QuadHeap;
struct LQTHandle;

// A cell by reference: the original passes these 12 bytes by value.
struct QuadHeapRef {
    QuadHeap* heap = nullptr; // +0x00
    int index = 0;            // +0x04
    int level = 0;            // +0x08
};

// One level's statistics (LQTSDS::DumpStats), 0x34 bytes.
struct LevelStats {
    int cells = 0;              // +0x00 4^level
    int objects = 0;            // +0x04
    float looseRadius = 0.0f;   // +0x08 the level's radius bound (the "theoretical max radius")
    float realMaxRadius = 0.0f; // +0x0c the largest radius filed at the level
    int maxPerCell = 0;         // +0x10
    int minPerCell = 0;         // +0x14
    float average = 0.0f;       // +0x18 objects per cell
    int emptyCells = 0;         // +0x1c
    std::array<int, 5> bins{};  // +0x20 cells by load in fifths of (max + 1)
};

// A cell: 16 bytes.
class QuadHeapCell {
public:
    static constexpr std::uint32_t kOwnEmpty = 0x100;
    static constexpr std::uint32_t kChildrenEmpty = 0x0f;
    static constexpr std::uint32_t kSubtreeEmpty = kOwnEmpty | kChildrenEmpty;

    // MA 0x00205240 QuadHeapCell::QuadHeapCell: empty, flags 0x10f.
    QuadHeapCell() = default;
    // MA 0x00206380 QuadHeapCell::~QuadHeapCell: frees the handles still
    // filed here (MemPool::Free in the original).
    ~QuadHeapCell();
    QuadHeapCell(const QuadHeapCell&) = delete;
    QuadHeapCell& operator=(const QuadHeapCell&) = delete;

    // MA 0x00204d90 QuadHeapCell::Remove: searches from the back, erases the
    // handle keeping the others' order, sets 0x100 when the list empties.
    bool remove(const LQTHandle* handle);
    // MA 0x00206370 QuadHeapCell::GetMemoryUsage: 0x20 per handle + 0x10.
    int memoryUsage() const;

    std::uint32_t flags = kSubtreeEmpty; // +0x00
    std::vector<LQTHandle*> handles;     // +0x04, owned
};

class QuadHeap {
public:
    // MA 0x00205260 QuadHeap::QuadHeap: Σ 4^k cells for k < levels (one for
    // fewer than two levels), allocated on "SDS\QuadHeapElem" (MA 0x00206330
    // QuadHeap::AllocCells), and the Morton table (MA 0x00204590).
    explicit QuadHeap(int levels);
    // MA 0x00204560 QuadHeap::~QuadHeap: destroys the cells.
    ~QuadHeap();
    QuadHeap(const QuadHeap&) = delete;
    QuadHeap& operator=(const QuadHeap&) = delete;

    // MA 0x002047a0 QuadHeap::operator new: a heap on "SDS\QuadHeap".
    static std::unique_ptr<QuadHeap> create(int levels);

    // MA 0x00204590 QuadHeap::BuildMortonTable: entry i spreads the 8 bits of
    // i to the even bit positions.
    static std::array<std::uint32_t, 256> buildMortonTable();

    // MA 0x002045e0 QuadHeap::RootRef
    QuadHeapRef root();
    // MA 0x00204600 QuadHeap::CellRef: the cell (ix, iz) of `level`: index
    // trunc(float(4^level) 0.33333334f) (_ftol) + Morton(ix, iz), where the
    // Morton code ORs the table entries of each byte of ix (and of iz shifted
    // left once) without moving the higher bytes' bits up: only the low byte
    // interleaves correctly, enough for the eight levels the game uses.
    QuadHeapRef cell(int level, int ix, int iz);

    // MA 0x00205420 QuadHeap::Insert: walks up from the cell while the cells
    // it leaves were wholly empty, clearing their bit in each parent, then
    // appends the handle and clears 0x100. Returns true.
    static bool insert(const QuadHeapRef& ref, LQTHandle* handle);
    // MA 0x00204e00 QuadHeap::Remove: QuadHeapCell::Remove, then while the
    // cell's subtree is wholly empty sets its bit in the parent and walks up.
    static bool remove(const QuadHeapRef& ref, const LQTHandle* handle);

    // MA 0x00205a90 QuadHeap::CollectCell: every object of the cell but
    // `exclude`, in filing order. Returns how many.
    static int collectCell(const QuadHeapRef& ref, const void* exclude, std::vector<void*>& out);
    // MA 0x00205b10 QuadHeap::CollectCellCircle: the cell's objects but
    // `exclude` whose circles meet the query: (dx² + dz²) unrounded <
    // (r + rq)² (NaN fails).
    static int collectCellCircle(const QuadHeapRef& ref, const Circle& query, const void* exclude,
                                 std::vector<void*>& out);
    // MA 0x00205eb0 QuadHeap::CollectSubtree: pre-order, the cell then its
    // four children, pruning empty subtrees.
    static int collectSubtree(const QuadHeapRef& ref, const void* exclude, std::vector<void*>& out);
    // MA 0x00205bd0 QuadHeap::QueryRayRec: the cell circle against the 2D
    // ray (MA 0x0021ef00); a miss, or an entry beyond `length`, prunes the
    // subtree; a hit takes every object of the cell (no per-object test) and
    // recurses into the children (circle centre +- side/4, radius / 2, side
    // / 2, all stored as floats).
    static int queryRayRec(const QuadHeapRef& ref, const Ray2& ray, float length, const Circle& cellCircle,
                           float cellSide, std::vector<void*>& out);
    // MA 0x00206010 QuadHeap::QueryCircleRec: Circle::Classify(cell, query):
    // Outside prunes; Inside takes the whole subtree (without the exclusion:
    // the original passes 0 there); Overlaps takes the root cell's objects
    // whole and the other levels' by their circles, then recurses as the ray
    // query does.
    static int queryCircleRec(const QuadHeapRef& ref, const Circle& query, const Circle& cellCircle,
                              float cellSide, const void* exclude, std::vector<void*>& out);

    // MA 0x00204810 QuadHeap::GetMemoryUsage: the cells' sizes + 0x40c.
    int memoryUsage() const;
    // MA 0x00204690 QuadHeap::GetMemoryUsageRec
    int memoryUsageRec(int index, int level) const;

    // MA 0x00205560 QuadHeap::CollectStats: `out` cleared, resized to the
    // levels (zero, minimum 100000) and each filled by GatherLevelStats.
    void collectStats(std::vector<LevelStats>& out) const;
    // MA 0x002048d0 QuadHeap::GatherLevelStats: walks the level row by row in
    // Morton order (x then z increments, each kept inside the level),
    // counting objects, the minimum and maximum per cell, the empty cells and
    // the load bins (n * 5 / (max + 1)), and the largest radius filed; the
    // average is objects / cells rounded to float.
    void gatherLevelStats(int level, LevelStats& out) const;

    int levels() const { return m_levels; }
    int cellCount() const { return m_cellCount; }
    QuadHeapCell& cellAt(int index) { return m_cells[static_cast<std::size_t>(index)]; }
    const QuadHeapCell& cellAt(int index) const { return m_cells[static_cast<std::size_t>(index)]; }
    // The index of the first cell of a level, as CellRef computes it.
    static int levelBase(int level);

private:
    int m_levels = 0;                          // +0x00
    int m_cellCount = 0;                       // +0x04
    std::unique_ptr<QuadHeapCell[]> m_cells;   // +0x08
    std::array<std::uint32_t, 256> m_morton{}; // +0x0c
};

} // namespace ma::engine
