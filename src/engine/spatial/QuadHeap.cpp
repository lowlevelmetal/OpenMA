#include "engine/spatial/QuadHeap.h"

#include "core/X87.h"
#include "engine/spatial/E18Pending.h"
#include "engine/spatial/SDS.h"

#include <algorithm>
#include <bit>

namespace ma::engine {

namespace {

// 0.33333334f (0x3eaaaaab), MA 0x2eea64.
constexpr float kOneThird = std::bit_cast<float>(0x3eaaaaabu);

// The heaps the original allocates the quadtree on (MA 0x517bdc
// "SDS\QuadHeap", 0x517be8 "SDS\QuadHeapElem"), created on first use. The
// port's heaps are accounting categories only (boot map section 7).
void ensureHeap(void*& heap, const char* path) {
    if (!heap)
        heap = e18pending::memCreateHeap(0x7fffffff, path);
}

// The Morton increments GatherLevelStats inlines: the next x (even bits)
// and the next z (odd bits) of a code d inside a level, the other
// coordinate's bits unchanged.
constexpr std::uint32_t nextX(std::uint32_t d) {
    return ((((d | 0x2aaaaaaau) + 1u) ^ d) & 0x55555555u) ^ d;
}
constexpr std::uint32_t nextZ(std::uint32_t d) {
    return ((((d | 0xd5555555u) + 1u) ^ d) & 0x55555555u) ^ ((d | 0x55555555u) + 1u);
}

int cellObjects(const QuadHeapCell& c) {
    return static_cast<int>(c.handles.size());
}

} // namespace

// MA 0x00206380 QuadHeapCell::~QuadHeapCell
QuadHeapCell::~QuadHeapCell() {
    for (LQTHandle* h : handles)
        delete h;
}

// MA 0x00204d90 QuadHeapCell::Remove
bool QuadHeapCell::remove(const LQTHandle* handle) {
    for (auto it = handles.end(); it != handles.begin(); --it) {
        if (*(it - 1) == handle) {
            handles.erase(it - 1);
            if (handles.empty())
                flags |= kOwnEmpty;
            return true;
        }
    }
    return false;
}

// MA 0x00206370 QuadHeapCell::GetMemoryUsage
int QuadHeapCell::memoryUsage() const {
    return cellObjects(*this) * 0x20 + 0x10;
}

// MA 0x00205260 QuadHeap::QuadHeap
QuadHeap::QuadHeap(int levels) : m_levels(levels) {
    int count = 1;
    int levelCells = 1;
    for (int k = 1; k < levels; ++k) {
        levelCells *= 4;
        count += levelCells;
    }
    m_cellCount = count;
    // MA 0x00206330 QuadHeap::AllocCells
    static void* elemHeap = nullptr;
    ensureHeap(elemHeap, "SDS\\QuadHeapElem");
    m_cells = std::make_unique<QuadHeapCell[]>(static_cast<std::size_t>(count));
    m_morton = buildMortonTable();
}

// MA 0x00204560 QuadHeap::~QuadHeap
QuadHeap::~QuadHeap() = default;

// MA 0x002047a0 QuadHeap::operator new
std::unique_ptr<QuadHeap> QuadHeap::create(int levels) {
    static void* heap = nullptr;
    ensureHeap(heap, "SDS\\QuadHeap");
    return std::make_unique<QuadHeap>(levels);
}

// MA 0x00204590 QuadHeap::BuildMortonTable
std::array<std::uint32_t, 256> QuadHeap::buildMortonTable() {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t spread = 0;
        int shift = 0;
        for (std::uint32_t bit = 1; bit < 0x100; bit <<= 1)
            spread |= (bit & i) << shift++;
        table[i] = spread;
    }
    return table;
}

int QuadHeap::levelBase(int level) {
    return ftol32(static_cast<X87>(1 << (2 * level)) * kOneThird);
}

// MA 0x002045e0 QuadHeap::RootRef
QuadHeapRef QuadHeap::root() {
    return {this, 0, 0};
}

// MA 0x00204600 QuadHeap::CellRef
QuadHeapRef QuadHeap::cell(int level, int ix, int iz) {
    const int base = levelBase(level);
    std::uint32_t code = 0;
    std::uint32_t mask = 0xff;
    int shift = 0;
    // Each byte of ix and iz in turn, until the mask passes the level's
    // width (one pass for the eight levels the game uses).
    do {
        // SAR of the masked value, as the original's signed shift.
        const auto xm = static_cast<std::int32_t>(static_cast<std::uint32_t>(ix) & mask);
        const auto zm = static_cast<std::int32_t>(static_cast<std::uint32_t>(iz) & mask);
        const auto xByte = static_cast<std::uint32_t>(xm >> shift) & 0xffu;
        const auto zByte = static_cast<std::uint32_t>(zm >> shift) & 0xffu;
        code |= m_morton[xByte] | (m_morton[zByte] << 1);
        mask <<= 8;
        shift += 8;
    } while (shift < 32 && static_cast<std::int32_t>(mask) < (1 << level));
    return {this, static_cast<int>(code + static_cast<std::uint32_t>(base)), level};
}

// MA 0x00205420 QuadHeap::Insert
bool QuadHeap::insert(const QuadHeapRef& ref, LQTHandle* handle) {
    QuadHeap& heap = *ref.heap;
    std::uint32_t index = static_cast<std::uint32_t>(ref.index);
    std::uint32_t flags = heap.cellAt(ref.index).flags;
    while ((flags & QuadHeapCell::kSubtreeEmpty) == QuadHeapCell::kSubtreeEmpty && index != 0) {
        const std::uint32_t child = index;
        index = (index - 1) >> 2;
        QuadHeapCell& parent = heap.cellAt(static_cast<int>(index));
        flags = parent.flags;
        parent.flags &= ~(1u << ((child - 1) & 3));
    }
    QuadHeapCell& c = heap.cellAt(ref.index);
    c.handles.push_back(handle);
    c.flags &= ~QuadHeapCell::kOwnEmpty;
    return true;
}

// MA 0x00204e00 QuadHeap::Remove
bool QuadHeap::remove(const QuadHeapRef& ref, const LQTHandle* handle) {
    QuadHeap& heap = *ref.heap;
    if (!heap.cellAt(ref.index).remove(handle))
        return false;
    std::uint32_t index = static_cast<std::uint32_t>(ref.index);
    std::uint32_t flags = heap.cellAt(ref.index).flags;
    while ((flags & QuadHeapCell::kSubtreeEmpty) == QuadHeapCell::kSubtreeEmpty && index != 0) {
        const std::uint32_t child = index;
        index = (index - 1) >> 2;
        QuadHeapCell& parent = heap.cellAt(static_cast<int>(index));
        parent.flags |= 1u << ((child - 1) & 3);
        flags = parent.flags;
    }
    return true;
}

// MA 0x00205a90 QuadHeap::CollectCell
int QuadHeap::collectCell(const QuadHeapRef& ref, const void* exclude, std::vector<void*>& out) {
    int n = 0;
    for (const LQTHandle* h : ref.heap->cellAt(ref.index).handles) {
        if (h->object != exclude) {
            out.push_back(h->object);
            ++n;
        }
    }
    return n;
}

// MA 0x00205b10 QuadHeap::CollectCellCircle
int QuadHeap::collectCellCircle(const QuadHeapRef& ref, const Circle& query, const void* exclude,
                                std::vector<void*>& out) {
    const QuadHeapCell& c = ref.heap->cellAt(ref.index);
    if (c.handles.empty())
        return 0;
    int n = 0;
    for (const LQTHandle* h : c.handles) {
        if (h->object == exclude)
            continue;
        const X87 dx = static_cast<X87>(h->x) - query.x;
        const X87 dz = static_cast<X87>(h->z) - query.z;
        const X87 sum = static_cast<X87>(h->radius) + query.r;
        if (dz * dz + dx * dx < sum * sum) {
            out.push_back(h->object);
            ++n;
        }
    }
    return n;
}

// MA 0x00205eb0 QuadHeap::CollectSubtree
int QuadHeap::collectSubtree(const QuadHeapRef& ref, const void* exclude, std::vector<void*>& out) {
    const QuadHeap& heap = *ref.heap;
    if ((heap.cellAt(ref.index).flags & QuadHeapCell::kSubtreeEmpty) == QuadHeapCell::kSubtreeEmpty)
        return 0;
    int n = collectCell(ref, exclude, out);
    if ((heap.cellAt(ref.index).flags & QuadHeapCell::kChildrenEmpty) != QuadHeapCell::kChildrenEmpty) {
        // The first child, then its siblings: the index steps on while the
        // child is not the fourth (a leaf would recurse on itself, which a
        // complete tree never asks).
        QuadHeapRef child = ref;
        if (ref.index * 4 + 1 < heap.m_cellCount) {
            child.index = ref.index * 4 + 1;
            ++child.level;
        }
        const auto step = [&child] {
            if (child.index != 0 && ((child.index - 1) & 3) != 3)
                ++child.index;
        };
        const int n1 = collectSubtree(child, exclude, out);
        step();
        const int n2 = collectSubtree(child, exclude, out);
        step();
        const int n3 = collectSubtree(child, exclude, out);
        step();
        const int n4 = collectSubtree(child, exclude, out);
        n += n1 + n2 + n3 + n4;
    }
    return n;
}

namespace {

// The children of a cell for the recursive queries: child c (1..4) of
// `ref`, its circle (centre +- quarter, half the radius) and side.
struct ChildCell {
    QuadHeapRef ref;
    Circle circle;
};

ChildCell childOf(const QuadHeapRef& ref, int c, const Circle& cell, float childRadius, float quarter) {
    ChildCell ch;
    ch.ref = {ref.heap, ref.index * 4 + c, ref.level + 1};
    const float dx = (c == 1 || c == 3) ? -quarter : quarter;
    const float dz = (c == 1 || c == 2) ? -quarter : quarter;
    ch.circle = {dx + cell.x, dz + cell.z, childRadius};
    return ch;
}

} // namespace

// MA 0x00205bd0 QuadHeap::QueryRayRec
int QuadHeap::queryRayRec(const QuadHeapRef& ref, const Ray2& ray, float length, const Circle& cellCircle,
                          float cellSide, std::vector<void*>& out) {
    const QuadHeap& heap = *ref.heap;
    if ((heap.cellAt(ref.index).flags & QuadHeapCell::kSubtreeEmpty) == QuadHeapCell::kSubtreeEmpty)
        return 0;
    float t = 0.0f;
    const int r = rayCircle(ray, cellCircle, &t);
    if (r == 0)
        return 0;
    if (r == 1 && t > length)
        return 0;
    int n = collectCell(ref, nullptr, out);
    const float childRadius = cellCircle.r * 0.5f;
    const float childSide = cellSide * 0.5f;
    const float quarter = cellSide * 0.25f;
    for (int c = 1; c <= 4; ++c) {
        if (ref.index * 4 + c < heap.m_cellCount) {
            const ChildCell ch = childOf(ref, c, cellCircle, childRadius, quarter);
            n += queryRayRec(ch.ref, ray, length, ch.circle, childSide, out);
        }
    }
    return n;
}

// MA 0x00206010 QuadHeap::QueryCircleRec
int QuadHeap::queryCircleRec(const QuadHeapRef& ref, const Circle& query, const Circle& cellCircle,
                             float cellSide, const void* exclude, std::vector<void*>& out) {
    const QuadHeap& heap = *ref.heap;
    if ((heap.cellAt(ref.index).flags & QuadHeapCell::kSubtreeEmpty) == QuadHeapCell::kSubtreeEmpty)
        return 0;
    const CircleOverlap overlap = classify(cellCircle, query);
    if (overlap == CircleOverlap::Inside)
        return collectSubtree(ref, nullptr, out);
    if (overlap == CircleOverlap::Outside)
        return 0;
    int n = ref.level > 0 ? collectCellCircle(ref, query, exclude, out) : collectCell(ref, exclude, out);
    const float childRadius = cellCircle.r * 0.5f;
    const float childSide = cellSide * 0.5f;
    const float quarter = cellSide * 0.25f;
    for (int c = 1; c <= 4; ++c) {
        if (ref.index * 4 + c < heap.m_cellCount) {
            const ChildCell ch = childOf(ref, c, cellCircle, childRadius, quarter);
            n += queryCircleRec(ch.ref, query, ch.circle, childSide, exclude, out);
        }
    }
    return n;
}

// MA 0x00204810 QuadHeap::GetMemoryUsage
int QuadHeap::memoryUsage() const {
    return memoryUsageRec(0, 0) + 0x40c;
}

// MA 0x00204690 QuadHeap::GetMemoryUsageRec
int QuadHeap::memoryUsageRec(int index, int level) const {
    int bytes = cellAt(index).memoryUsage();
    if (index * 4 + 1 < m_cellCount) {
        // The children; one past the array would be the cell itself again
        // (never in a complete tree).
        const auto child = [&](int c) {
            const int i = index * 4 + c;
            return i < m_cellCount ? memoryUsageRec(i, level + 1) : memoryUsageRec(index, level);
        };
        const int b1 = memoryUsageRec(index * 4 + 1, level + 1);
        const int b2 = child(2);
        const int b3 = child(3);
        const int b4 = child(4);
        bytes += b1 + b2 + b3 + b4;
    }
    return bytes;
}

// The statistics vector's STLport code is std::vector's: MA 0x00203ab0,
// 0x00203af0 (deallocate, destructor), 0x002047e0, 0x00204830, 0x00204880,
// 0x00204e90, 0x00204ec0 (fill and copy helpers), 0x00205080, 0x00205300,
// 0x00205500 (insert, fill insert, resize) and the unwind handler 0x00205214.

// MA 0x00205560 QuadHeap::CollectStats
void QuadHeap::collectStats(std::vector<LevelStats>& out) const {
    out.clear();
    LevelStats blank;
    blank.minPerCell = 100000;
    out.resize(static_cast<std::size_t>(std::max(m_levels, 0)), blank);
    for (int level = 0; level < m_levels; ++level)
        gatherLevelStats(level, out[static_cast<std::size_t>(level)]);
}

// MA 0x002048d0 QuadHeap::GatherLevelStats
void QuadHeap::gatherLevelStats(int level, LevelStats& s) const {
    // The level's first cell, as deep as the tree goes.
    int first = 0;
    int depth = 0;
    for (int k = 0; k < level; ++k) {
        const int child = first * 4 + 1;
        if (child < m_cellCount) {
            first = child;
            ++depth;
        }
    }
    s.cells = 1 << (2 * level);
    const int side = 1 << level;
    const auto inLevel = static_cast<std::uint32_t>(1) << (2 * depth);
    const int base = levelBase(depth);
    // Steps a cell index along x (or a row start along z), staying put at the
    // level's edge.
    const auto stepX = [&](int index) {
        const std::uint32_t next = nextX(static_cast<std::uint32_t>(index - base));
        return next < inLevel ? static_cast<int>(next) + base : index;
    };
    const auto stepZ = [&](int index) {
        const std::uint32_t next = nextZ(static_cast<std::uint32_t>(index - base));
        return next < inLevel ? static_cast<int>(next) + base : index;
    };
    // First pass: objects, maximum and minimum per cell.
    int rowStart = first;
    for (int row = 0; row < side; ++row) {
        int index = rowStart;
        for (int col = 0; col < side; ++col) {
            const int n = cellObjects(cellAt(index));
            s.objects += n;
            s.maxPerCell = n < s.maxPerCell ? s.maxPerCell : n;
            s.minPerCell = s.minPerCell < n ? s.minPerCell : n;
            index = stepX(index);
        }
        rowStart = stepZ(rowStart);
    }
    // Second pass: empty cells, the load bins, the largest radius.
    rowStart = first;
    for (int row = 0; row < side; ++row) {
        int index = rowStart;
        for (int col = 0; col < side; ++col) {
            const QuadHeapCell& c = cellAt(index);
            const int n = cellObjects(c);
            if (n == 0)
                ++s.emptyCells;
            else
                ++s.bins[static_cast<std::size_t>((n * 5) / (s.maxPerCell + 1))];
            for (const LQTHandle* h : c.handles)
                s.realMaxRadius = h->radius < s.realMaxRadius ? s.realMaxRadius : h->radius;
            index = stepX(index);
        }
        rowStart = stepZ(rowStart);
    }
    s.average = static_cast<float>(static_cast<X87>(s.objects) / s.cells);
}

} // namespace ma::engine
