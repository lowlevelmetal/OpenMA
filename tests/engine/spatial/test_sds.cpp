// The spatial databases (engine/spatial/LQTSDS.h, DummySDS.h, LooseQuadTree.h,
// QuadHeap.h; MA 0x00203210-0x002063ea): the cell a sphere is filed in, the
// empty-subtree flags, and the order the queries return objects in on a
// small synthetic layout.
#include "engine/spatial/DummySDS.h"
#include "engine/spatial/Frustum.h"
#include "engine/spatial/LQTSDS.h"

#include <gtest/gtest.h>

#include <array>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

Plane makePlane(Vec3 p, Vec3 n) {
    Plane pl;
    pl.set(p, n);
    return pl;
}

// Objects are opaque pointers; these give them names.
std::array<int, 6> g_objects{};
void* obj(int i) {
    return &g_objects[static_cast<std::size_t>(i)];
}
constexpr int A = 0, B = 1, C = 2, D = 3, E = 4, G = 5;

std::vector<void*> objs(std::initializer_list<int> ids) {
    std::vector<void*> v;
    for (int i : ids)
        v.push_back(obj(i));
    return v;
}

// A 16 x 16 square, three levels (cells 16, 8 and 4 wide; loose radii 1e38,
// 8, 4), with:
//   A (2, 2) r 1     -> level 2 cell (0, 0)  index 5
//   B (14, 14) r 1   -> level 2 cell (3, 3)  index 5 + 15 = 20
//   C (6, 6) r 3     -> level 2 cell (1, 1)  index 5 + 3 = 8
//   D (8, 8) r 5     -> level 1 cell (1, 1)  index 1 + 3 = 4
//   E (2, 2) static  -> the root
struct Layout {
    LQTSDS sds{Vec3{0, 0, 0}, 16.0f, 3};
    SdsHandle* a = nullptr;
    SdsHandle* b = nullptr;
    SdsHandle* c = nullptr;
    SdsHandle* d = nullptr;
    SdsHandle* e = nullptr;
    Layout() {
        a = sds.insert(obj(A), {2, 0, 2}, 1.0f, 0);
        b = sds.insert(obj(B), {14, 5, 14}, 1.0f, 0); // y is ignored
        c = sds.insert(obj(C), {6, 0, 6}, 3.0f, 0);
        d = sds.insert(obj(D), {8, 0, 8}, 5.0f, 0);
        e = sds.insert(obj(E), {2, 0, 2}, 1.0f, kSdsStatic);
    }
};

int cellOf(const SdsHandle* h) {
    return static_cast<const LQTHandle*>(h)->cell.index;
}

} // namespace

// MA 0x00204590 QuadHeap::BuildMortonTable, MA 0x00204600 QuadHeap::CellRef
TEST(SpatialQuadHeap, MortonOrderAndLevelBases) {
    const auto m = QuadHeap::buildMortonTable();
    EXPECT_EQ(m[0], 0u);
    EXPECT_EQ(m[1], 1u);
    EXPECT_EQ(m[2], 4u);
    EXPECT_EQ(m[3], 5u);
    EXPECT_EQ(m[0xb], 0x45u);
    EXPECT_EQ(m[0xff], 0x5555u);
    const std::array<int, 8> bases{0, 1, 5, 21, 85, 341, 1365, 5461};
    for (int l = 0; l < 8; ++l)
        EXPECT_EQ(QuadHeap::levelBase(l), bases[static_cast<std::size_t>(l)]) << l;
    QuadHeap heap(8);
    EXPECT_EQ(heap.cellCount(), 21845);
    // x in the even bits, z in the odd ones.
    EXPECT_EQ(heap.cell(7, 3, 6).index, 5461 + (5 | (20 << 1)));
    EXPECT_EQ(heap.cell(1, 1, 0).index, 2);
    EXPECT_EQ(heap.cell(1, 0, 1).index, 3);
    EXPECT_EQ(heap.cell(0, 0, 0).index, 0);
}

// MA 0x002056b0 LooseQuadTree::LocateCell on the world's tree (origin 0,
// side 4096, 8 levels).
TEST(SpatialLooseQuadTree, LocateCell) {
    const LooseQuadTree tree(Vec2{0, 0}, 4096.0f, 8);
    ASSERT_EQ(tree.radii().size(), 8u);
    EXPECT_EQ(tree.radii()[1], 2048.0f);
    EXPECT_EQ(tree.radii()[7], 32.0f);
    // r 10 < 32: level 7, cells 32 wide: (100, 200) is cell (3, 6).
    QuadHeapRef r = tree.locateCell({100, 200}, 10.0f);
    EXPECT_EQ(r.level, 7);
    EXPECT_EQ(r.index, tree.heap().cell(7, 3, 6).index);
    // r 50: level 6, cells 64 wide: cell (1, 3); truncation, not rounding.
    r = tree.locateCell({127.9f, 255.9f}, 50.0f);
    EXPECT_EQ(r.level, 6);
    EXPECT_EQ(r.index, tree.heap().cell(6, 1, 3).index);
    // A radius exactly at a level's bound goes one level up.
    EXPECT_EQ(tree.locateCell({100, 200}, 32.0f).level, 6);
    // Too big for any level, or outside the square: the root.
    EXPECT_EQ(tree.locateCell({100, 200}, 3000.0f).index, 0);
    r = tree.locateCell({-10, 200}, 10.0f);
    EXPECT_EQ(r.level, 0);
    EXPECT_EQ(r.index, 0);
    EXPECT_EQ(tree.locateCell({4096, 200}, 10.0f).index, 0);
}

// MA 0x00203920 LQTSDS::Insert, 0x00205420 QuadHeap::Insert, 0x00204e00
// QuadHeap::Remove: the cells and the empty-subtree flags.
TEST(SpatialLqtSds, InsertFilesAndFlags) {
    Layout l;
    EXPECT_EQ(cellOf(l.a), 5);
    EXPECT_EQ(cellOf(l.b), 20);
    EXPECT_EQ(cellOf(l.c), 8);
    EXPECT_EQ(cellOf(l.d), 4);
    EXPECT_EQ(cellOf(l.e), 0);
    const QuadHeap& heap = l.sds.tree().heap();
    // Root: own list used, children 1 and 4 used, 2 and 3 empty.
    EXPECT_EQ(heap.cellAt(0).flags, 0x6u);
    EXPECT_EQ(heap.cellAt(1).flags, 0x100u | 0x2u | 0x4u); // own empty; children 5 and 8 used
    EXPECT_EQ(heap.cellAt(2).flags, 0x10fu);
    EXPECT_EQ(heap.cellAt(4).flags, 0x7u); // D filed here; only child 20 used
    for (SdsHandle* h : {l.a, l.b, l.c, l.d, l.e})
        EXPECT_TRUE(l.sds.remove(h));
    for (int i = 0; i < heap.cellCount(); ++i)
        EXPECT_EQ(heap.cellAt(i).flags, 0x10fu) << i;
}

// MA 0x002035c0 LQTSDS::QueryAll, 0x00205eb0 QuadHeap::CollectSubtree: the
// cell, then children 1 to 4, depth first.
TEST(SpatialLqtSds, QueryAllIsPreOrder) {
    Layout l;
    std::vector<void*> out;
    EXPECT_EQ(l.sds.queryAll(out), 5);
    EXPECT_EQ(out, objs({E, A, C, D, B}));
}

// MA 0x00203720 LQTSDS::QuerySphere, 0x00206010, 0x00205b10, 0x0021ee90.
TEST(SpatialLqtSds, QuerySphere) {
    Layout l;
    std::vector<void*> out;
    // The root's objects come back whatever their position; A meets the
    // query; C's circle (6, 6, 3) does not; cell 4 is outside.
    EXPECT_EQ(l.sds.querySphere({2, 0, 2}, 1.0f, out), 2);
    EXPECT_EQ(out, objs({E, A}));
    out.clear();
    // A's cell is visited but A's circle is too far; C and D meet it.
    l.sds.querySphere({7, 0, 7}, 2.0f, out);
    EXPECT_EQ(out, objs({E, C, D}));
}

// MA 0x002036c0 LQTSDS::QueryHandle: the owner is excluded, except where a
// cell lies wholly inside the circle (the original passes no exclusion to
// CollectSubtree).
TEST(SpatialLqtSds, QueryHandleExclusion) {
    Layout l;
    std::vector<void*> out;
    l.sds.queryHandle(l.a, out);
    EXPECT_EQ(out, objs({E}));
    // G is large enough for its circle to hold the root's (radius 16 sqrt 2).
    SdsHandle* g = l.sds.insert(obj(G), {2, 0, 2}, 40.0f, 0);
    EXPECT_EQ(cellOf(g), 0);
    out.clear();
    l.sds.queryHandle(g, out);
    EXPECT_EQ(out, objs({E, G, A, C, D, B}));
}

// MA 0x002039e0 LQTSDS::Update, 0x00205860 LooseQuadTree::Move.
TEST(SpatialLqtSds, UpdateMovesBetweenCells) {
    Layout l;
    EXPECT_TRUE(l.sds.update(l.a, {14, 0, 2}, 1.0f)); // level 2 cell (3, 0): 5 + 5
    EXPECT_EQ(cellOf(l.a), 10);
    const auto* h = static_cast<const LQTHandle*>(l.a);
    EXPECT_EQ(h->x, 14.0f);
    EXPECT_EQ(h->z, 2.0f);
    const QuadHeap& heap = l.sds.tree().heap();
    EXPECT_EQ(heap.cellAt(5).flags, 0x10fu);
    EXPECT_EQ(heap.cellAt(1).flags & 0x1u, 0x1u);   // child 5 now empty
    EXPECT_EQ(heap.cellAt(2).flags, 0x100u | 0xdu); // child 10 used
    // A static handle leaves the root when updated.
    EXPECT_TRUE(l.sds.update(l.e, {2, 0, 2}, 1.0f));
    EXPECT_EQ(cellOf(l.e), 5);
    // A radius of 0 counts as 1e-6.
    EXPECT_TRUE(l.sds.update(l.b, {14, 0, 14}, 0.0f));
    EXPECT_EQ(h->radius, 1.0f);
    EXPECT_EQ(static_cast<const LQTHandle*>(l.b)->radius, kNormalizeEpsilon);
}

// MA 0x00205bd0 QuadHeap::QueryRayRec: every object of every cell whose
// circle the ray meets before `length`.
TEST(SpatialLqtSds, RayQueryCells) {
    Layout l;
    Ray2 ray;
    ray.origin = {-1, 2};
    ray.dir = {1, 0};
    QuadHeap& heap = l.sds.tree().heap();
    std::vector<void*> out;
    EXPECT_EQ(QuadHeap::queryRayRec(heap.root(), ray, 100.0f, l.sds.rootCircle(), 16.0f, out), 4);
    EXPECT_EQ(out, objs({E, A, C, D}));
    out.clear();
    QuadHeap::queryRayRec(heap.root(), ray, 5.0f, l.sds.rootCircle(), 16.0f, out);
    EXPECT_EQ(out, objs({E, A, C}));
}

// MA 0x00203cf0 SDS::BoundingCircleXZ, 0x00203fc0 LQTSDS::QueryFrustum.
TEST(SpatialLqtSds, FrustumQuery) {
    Circle circle{9, 9, 9};
    LQTSDS::boundingCircleXZ({}, circle);
    EXPECT_EQ(circle.x, 9.0f);
    EXPECT_EQ(circle.r, 0.0f);
    LQTSDS::boundingCircleXZ({{0, 7, 0}, {4, 0, 0}, {0, 0, 4}, {4, 0, 4}}, circle);
    EXPECT_EQ(circle.x, 2.0f);
    EXPECT_EQ(circle.z, 2.0f);
    EXPECT_EQ(circle.r, static_cast<float>(math::sqrtClamped(8.0f)));

    Layout l;
    Frustum f;
    f.planes[0] = makePlane({0, 0, 1}, {0, 0, -1});
    f.planes[1] = makePlane({0, 0, 10}, {0, 0, 1});
    f.planes[2] = makePlane({-5, 0, 0}, {-1, 0, 0});
    f.planes[3] = makePlane({5, 0, 0}, {1, 0, 0});
    f.planes[4] = makePlane({0, -5, 0}, {0, -1, 0});
    f.planes[5] = makePlane({0, 5, 0}, {0, 1, 0});
    std::vector<void*> out;
    l.sds.queryFrustum(f, out);
    EXPECT_EQ(out, objs({E, A, C, D}));
}

// MA 0x002048d0 QuadHeap::GatherLevelStats, 0x002057a0, 0x00204070.
TEST(SpatialLqtSds, Statistics) {
    Layout l;
    std::vector<LevelStats> stats;
    l.sds.tree().collectStats(stats);
    ASSERT_EQ(stats.size(), 3u);
    EXPECT_EQ(stats[0].cells, 1);
    EXPECT_EQ(stats[0].objects, 1);
    EXPECT_EQ(stats[0].looseRadius, -1.0f);
    EXPECT_EQ(stats[1].cells, 4);
    EXPECT_EQ(stats[1].objects, 1);
    EXPECT_EQ(stats[1].emptyCells, 3);
    EXPECT_EQ(stats[1].looseRadius, 8.0f);
    EXPECT_EQ(stats[1].realMaxRadius, 5.0f);
    EXPECT_EQ(stats[2].cells, 16);
    EXPECT_EQ(stats[2].objects, 3);
    EXPECT_EQ(stats[2].maxPerCell, 1);
    EXPECT_EQ(stats[2].minPerCell, 0);
    EXPECT_EQ(stats[2].emptyCells, 13);
    EXPECT_EQ(stats[2].bins[2], 3); // 1 * 5 / (1 + 1)
    EXPECT_EQ(stats[2].realMaxRadius, 3.0f);
    EXPECT_EQ(stats[2].average, 0.1875f);

    const std::string text = l.sds.stats();
    EXPECT_EQ(text.rfind("SDS type: Loose quad tree SDS\nLower left origin : 0.00 0.00\n"
                         "World side        : 16.00\nLevels            : 3\n",
                         0),
              0u);
    EXPECT_NE(text.find("Level 2:\n  Number of cells     : 16\n  Number of objects   : 3\n"),
              std::string::npos);
    EXPECT_NE(
        text.find("  Average objects/cell: 0.25\n  Max objects/cell    : 1\n  Min objects/cell    : 0\n"),
        std::string::npos); // level 1
    EXPECT_NE(text.find("  Cell distribution   : Empty:13  1-20%:0 21-40%:0 41-60%:3 61-80%:0 81-100%:0\n"),
              std::string::npos);
    EXPECT_NE(text.find("  Theoretical max radius: -1.00  Real max radius: 1.00\n"), std::string::npos);

    // 21 cells of 0x10, five handles of 0x20, then the three objects' sizes.
    EXPECT_EQ(l.sds.memoryUsage(), 21 * 0x10 + 5 * 0x20 + 0x40c + 0x20 + 0x24);
}

// MA 0x002032e0-0x002034e5: the list database.
TEST(SpatialDummySds, EveryQueryReturnsEverything) {
    DummySDS sds;
    SdsHandle* a = sds.insert(obj(A), {0, 0, 0}, 1.0f, 0);
    SdsHandle* b = sds.insert(obj(B), {100, 0, 0}, 1.0f, 0);
    sds.insert(nullptr, {0, 0, 0}, 1.0f, 0);
    std::vector<void*> out;
    EXPECT_EQ(sds.querySphere({1000, 0, 0}, 1.0f, out), 2); // null objects are left out
    EXPECT_EQ(out, objs({A, B}));
    out.clear();
    // Only the handle's object is left out here, so the null one comes back.
    EXPECT_EQ(sds.queryHandle(a, out), 2);
    EXPECT_EQ(out, (std::vector<void*>{obj(B), nullptr}));
    EXPECT_TRUE(sds.update(a, {5, 5, 5}, 2.0f));
    EXPECT_EQ(sds.memoryUsage(), 3 * 0xc + 8);
    EXPECT_EQ(sds.stats(), "Dummy SDS. No stats.");
    EXPECT_TRUE(sds.remove(b));
    out.clear();
    sds.queryAll(out);
    EXPECT_EQ(out, objs({A}));
}
