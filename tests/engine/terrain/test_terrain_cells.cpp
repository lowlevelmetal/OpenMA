// Unit E13: the terrain's ray casts, cells, index lists, patches, scene node
// and wireframe shader (docs/parity/E13-terrain.md). The meshes, vertex
// groups, index lists and materials are units E04's and E05's and pending:
// the renderer makes none, so the tests check what the terrain computes
// itself. Each test names the original function whose rule it checks.
#include "TerrainTestSupport.h"
#include "core/Geometry.h"
#include "core/Math.h"
#include "engine/render/VertexData.h"
#include "engine/scene/SceneQuery.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/Frustum.h"
#include "engine/terrain/Terrain.h"
#include "engine/terrain/TerrainSceneNode.h"
#include "engine/terrain/TerrainStats.h"
#include "engine/terrain/TerrainVertexShader.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <set>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

constexpr std::int32_t kN = 32;
constexpr std::uint8_t kFlatIndex = 128;

fmt::PicImage flatBitmap() {
    return terrain_test::makeHeightBitmap(kN, [](int, int) { return kFlatIndex; });
}

Ray makeRay(const Vec3& origin, const Vec3& dir) {
    Ray r;
    r.origin = origin;
    r.dir = dir;
    return r;
}

// A frustum whose first plane has every cell outside (or, with `inside`,
// every plane has them inside).
Frustum frustumFor(bool inside) {
    Frustum f;
    for (Plane& p : f.planes) {
        p.normal = inside ? Vec3{0.0f, 1.0f, 0.0f} : Vec3{0.0f, -1.0f, 0.0f};
        p.d = inside ? -10000.0f : 10000.0f;
    }
    return f;
}

using Triangle = std::array<int, 3>;

Triangle sorted(int a, int b, int c) {
    Triangle t{a, b, c};
    std::ranges::sort(t);
    return t;
}

// The triangles each quad of a (cols x rows) grid of (cols + 1) vertices per
// row must give: split along the diagonal (x, z)-(x + 1, z + 1).
std::multiset<Triangle> expectedQuads(int cols, int rows) {
    std::multiset<Triangle> out;
    const auto v = [cols](int x, int z) { return z * (cols + 1) + x; };
    for (int z = 0; z < rows; ++z) {
        for (int x = 0; x < cols; ++x) {
            out.insert(sorted(v(x, z), v(x + 1, z), v(x + 1, z + 1)));
            out.insert(sorted(v(x, z), v(x, z + 1), v(x + 1, z + 1)));
        }
    }
    return out;
}

std::multiset<Triangle> stripTriangles(const std::vector<std::uint16_t>& strip) {
    std::multiset<Triangle> out;
    for (std::size_t i = 2; i < strip.size(); ++i) {
        const int a = strip[i - 2];
        const int b = strip[i - 1];
        const int c = strip[i];
        if (a == b || b == c || a == c)
            continue;
        out.insert(sorted(a, b, c));
    }
    return out;
}

std::multiset<Triangle> listTriangles(const std::vector<std::uint16_t>& list) {
    std::multiset<Triangle> out;
    for (std::size_t i = 0; i + 2 < list.size(); i += 3) {
        const int a = list[i];
        const int b = list[i + 1];
        const int c = list[i + 2];
        if (a == b || b == c || a == c)
            continue;
        out.insert(sorted(a, b, c));
    }
    return out;
}

// A vertex group over plain memory, for the cell fills to write into (the
// renderer's are unit E04's).
class MemoryVertices final : public VertexGroup {
public:
    explicit MemoryVertices(std::size_t bytes) : m_bytes(bytes) {}
    bool setData(const void*) override { return false; }
    void* lock(std::uint32_t) override { return m_bytes.data(); }
    bool unlock() override { return true; }
    std::uint32_t fvf() const override { return 0; }
    std::int32_t count() const override { return 0; }
    std::int32_t stride() const override { return static_cast<std::int32_t>(Terrain::kLitStride); }
    int refCount() const override { return 1; }
    void addRef() override {}
    int release() override { return 1; }

    // The float at `offset` of vertex (row, column) of a (side x side) cell.
    float at(std::int32_t side, std::int32_t row, std::int32_t column, std::size_t offset) const {
        float v = 0.0f;
        std::memcpy(
            &v, m_bytes.data() + static_cast<std::size_t>(row * side + column) * Terrain::kLitStride + offset,
            sizeof v);
        return v;
    }

private:
    std::vector<std::byte> m_bytes;
};

} // namespace

// MA 0x00064d50 Terrain::RayIntersect, MA 0x000625d0 RayHitsCell: a ray down
// onto a flat terrain hits the cell under it exactly.
TEST(TerrainRay, StraightDownHitsTheCellUnderTheOrigin) {
    Terrain terrain;
    terrain_test::setUpTerrain(terrain, flatBitmap());
    const float ground = terrain.palette()[kFlatIndex];
    float length = 1000.0f;
    ASSERT_TRUE(terrain.rayIntersect(makeRay({100.0f, 80.0f, 100.0f}, {0.0f, -1.0f, 0.0f}), &length));
    EXPECT_NEAR(length, 80.0f - ground, 1e-4);
    float t = 0.0f;
    EXPECT_TRUE(terrain.rayHitsCell(makeRay({100.0f, 80.0f, 100.0f}, {0.0f, -1.0f, 0.0f}), &t));
    // Outside [0, N·s] the cell test does not run.
    EXPECT_FALSE(terrain.rayHitsCell(makeRay({-1.0f, 80.0f, 100.0f}, {0.0f, -1.0f, 0.0f}), &t));
}

// MA 0x00064d50: an origin under the ground reports 1e-6 (0x358637bd).
TEST(TerrainRay, OriginUnderTheGround) {
    Terrain terrain;
    terrain_test::setUpTerrain(terrain, flatBitmap());
    const float ground = terrain.palette()[kFlatIndex];
    float length = 1000.0f;
    ASSERT_TRUE(terrain.rayIntersect(makeRay({100.0f, ground - 1.0f, 100.0f}, {0.0f, -1.0f, 0.0f}), &length));
    EXPECT_EQ(std::bit_cast<std::uint32_t>(length), 0x358637bdu);
}

// MA 0x00064d50 with MA 0x000642b0 RayMarchStep: a slanted ray entering from
// outside the terrain is marched cell by cell and bisected to a step of at
// most 0.01.
TEST(TerrainRay, SlantedRayIsMarchedAndBisected) {
    Terrain terrain;
    terrain_test::setUpTerrain(terrain, flatBitmap());
    const float ground = terrain.palette()[kFlatIndex];
    Vec3 dir{1.0f, -0.5f, 0.3f};
    dir.normalize();
    const Vec3 origin{-10.0f, 80.0f, 50.0f};
    float length = 1000.0f;
    ASSERT_TRUE(terrain.rayIntersect(makeRay(origin, dir), &length));
    const double exact = (80.0 - ground) / -static_cast<double>(dir.y);
    EXPECT_NEAR(length, exact, 0.02);
    EXPECT_LE(Terrain::marchStep(), 0.01f);
    EXPECT_NEAR(Terrain::lastHitPoint().y, ground, 1e-4);
    // Going up from above: the march gives up (2).
    float up = 1000.0f;
    EXPECT_FALSE(terrain.rayIntersect(makeRay(origin, Vec3{0.8f, 0.6f, 0.0f}), &up));
}

// MA 0x000642b0: a near-vertical ray (dir.y >= 0.995) compares its origin
// with the ground under it.
TEST(TerrainRay, MarchStepVerticalRay) {
    Terrain terrain;
    terrain_test::setUpTerrain(terrain, flatBitmap());
    const float ground = terrain.palette()[kFlatIndex];
    float hit = -1.0f;
    EXPECT_EQ(terrain.rayMarchStep(makeRay({50.0f, ground + 1.0f, 50.0f}, {0.0f, 1.0f, 0.0f}), 3.0f, &hit),
              1);
    EXPECT_EQ(terrain.rayMarchStep(makeRay({50.0f, ground - 1.0f, 50.0f}, {0.0f, 1.0f, 0.0f}), 3.0f, &hit),
              0);
    EXPECT_EQ(hit, -1.0f);
}

// MA 0x000642b0 and MA 0x00064d50: the compares keep the listing's NaN
// polarity (TEST AH,1 tests C0 only, which an unordered compare sets).
TEST(TerrainRay, MarchStepAndIntersectNaNPolarity) {
    Terrain terrain;
    terrain_test::setUpTerrain(terrain, flatBitmap());
    const float ground = terrain.palette()[kFlatIndex];
    const float nan = std::numeric_limits<float>::quiet_NaN();
    float hit = -1.0f;
    // A NaN origin height on a vertical ray answers 0 (C0 set), not a hit.
    EXPECT_EQ(terrain.rayMarchStep(makeRay({50.0f, nan, 50.0f}, {0.0f, 1.0f, 0.0f}), 3.0f, &hit), 0);
    // A NaN direction is not vertical: the march point is NaN, above the
    // ground for the compare, outside neither height limit: go on (0). (The
    // vertical branch would have answered 1 for an origin above the ground.)
    EXPECT_EQ(terrain.rayMarchStep(makeRay({50.0f, ground + 1.0f, 50.0f}, {0.0f, nan, 0.0f}), 3.0f, &hit), 0);
    EXPECT_EQ(hit, -1.0f);
    // RayIntersect: a NaN origin height is not "under the ground" (the
    // original goes on to the cell test and the march instead of reporting
    // 1e-6 at once).
    float length = 50.0f;
    terrain.rayIntersect(makeRay({50.0f, nan, 50.0f}, {0.0f, -1.0f, 0.0f}), &length);
    EXPECT_NE(length, std::bit_cast<float>(0x358637bdu));
}

// MA 0x00062f20 GetCellOrigin, MA 0x00063e70 ComputeCellBounds, MA
// 0x00060f40 GetCellCenter
TEST(TerrainCells, OriginsAndBounds) {
    Terrain terrain;
    terrain_test::setUpTerrain(terrain, flatBitmap());
    Vec3 origin;
    Terrain::SampleIndex first;
    ASSERT_TRUE(terrain.cellOrigin(3, &origin, &first));
    EXPECT_EQ(origin, (Vec3{128.0f, 0.0f, 128.0f}));
    EXPECT_EQ(first.x, 16);
    EXPECT_EQ(first.z, 16);
    const float ground = terrain.palette()[kFlatIndex];
    const auto& cell = terrain.cells()[3];
    EXPECT_EQ(cell.minY, ground);
    EXPECT_EQ(cell.maxY, ground);
    EXPECT_EQ(cell.midY, ground);
    // sqrt(0 + s² · (cv · 0.5 · 0.5 · cv) · 2) = sqrt(64 · 128)
    EXPECT_EQ(cell.radius, static_cast<float>(std::sqrt(8192.0)));
    Vec3 center;
    terrain.cellCenter(3, &center);
    EXPECT_EQ(center, (Vec3{192.0f, ground, 192.0f}));
}

// MA 0x00063e70: the rows are clamped to N - 1 (the far edge repeats row
// N - 1).
TEST(TerrainCells, BoundsClampTheFarRow) {
    Terrain terrain;
    // A peak only on world row N (bitmap row 0): never in the bounds.
    terrain_test::setUpTerrain(terrain, terrain_test::makeHeightBitmap(kN, [](int, int j) {
                                   return static_cast<std::uint8_t>(j == 0 ? 255 : 10);
                               }));
    for (const auto& cell : terrain.cells())
        EXPECT_EQ(cell.maxY, terrain.palette()[10]);
}

// MA 0x00066b60 Terrain::UpdateCellVisibility: the first miss marks the
// cell, a visible cell clears the mark (its mesh is pending, unit E04).
TEST(TerrainCells, VisibilityHysteresis) {
    Terrain terrain;
    terrain_test::setUpTerrain(terrain, flatBitmap());
    EXPECT_FALSE(terrain.updateCellVisibility(0, frustumFor(false)));
    EXPECT_EQ(terrain.cells()[0].flags & Terrain::kCellMissed, Terrain::kCellMissed);
    EXPECT_FALSE(terrain.updateCellVisibility(0, frustumFor(false)));
    EXPECT_TRUE(terrain.updateCellVisibility(0, frustumFor(true)));
    EXPECT_EQ(terrain.cells()[0].flags & Terrain::kCellMissed, 0u);
    EXPECT_EQ(terrain.cells()[0].mesh, nullptr);
}

// MA 0x00060630 BuildCellIndexBuffer: the count of world.md 2.9, every index
// written, and the strip's triangles are the quads split along the
// (x, z)-(x + 1, z + 1) diagonal.
TEST(TerrainIndices, BandedStripsCoverEveryQuad) {
    for (const int cv : {1, 4, 12, 13, 14, 16, 26, 32}) {
        SCOPED_TRACE(cv);
        const int bands = cv / 13 + (cv % 13 != 0 ? 1 : 0);
        const int count = Terrain::cellIndexCount(cv);
        EXPECT_EQ(count,
                  4 * bands + 2 * cv + 2 * cv * cv + 2 * cv * bands + 4 * bands * (cv - 1) - 2 + 2 * bands);
        std::vector<std::uint16_t> indices(static_cast<std::size_t>(count) + 8, 0xbeef);
        Terrain::writeCellIndices(cv, indices.data());
        for (int i = 0; i < count; ++i)
            ASSERT_NE(indices[static_cast<std::size_t>(i)], 0xbeef) << i;
        for (std::size_t i = static_cast<std::size_t>(count); i < indices.size(); ++i)
            ASSERT_EQ(indices[i], 0xbeef);
        indices.resize(static_cast<std::size_t>(count));
        EXPECT_EQ(stripTriangles(indices), expectedQuads(cv, cv));
    }
}

// MA 0x00060360 (BuildCellIndexBufferRows): lists of two triangles per quad
// with the same diagonal.
TEST(TerrainIndices, RowListsCoverEveryQuad) {
    for (const int cv : {4, 12, 16, 24}) {
        SCOPED_TRACE(cv);
        const int count = Terrain::cellIndexCountRows(cv);
        std::vector<std::uint16_t> indices(static_cast<std::size_t>(count) + 3, 0xbeef);
        Terrain::writeCellIndicesRows(cv, indices.data());
        for (std::size_t i = static_cast<std::size_t>(count); i < indices.size(); ++i)
            ASSERT_EQ(indices[i], 0xbeef);
        indices.resize(static_cast<std::size_t>(count));
        EXPECT_EQ(listTriangles(indices), expectedQuads(cv, cv));
    }
}

// MA 0x00060100 BuildPatchIndexStrip, MA 0x00060260 PatchVertexCount, MA
// 0x00060290 PatchIndexCount, MA 0x000602c0 GetPatchExtent
TEST(TerrainPatches, CountsExtentAndStrip) {
    EXPECT_EQ(Terrain::patchVertexCount(3, 2), 12);
    EXPECT_EQ(Terrain::patchIndexCount(3, 2), (2 * 2 + 2) * 3 - 4 + 3 * 4);
    for (const auto& [w, d] : {std::pair{1, 1}, std::pair{3, 2}, std::pair{5, 7}}) {
        const int count = Terrain::patchIndexCount(w, d);
        std::vector<std::uint16_t> indices(static_cast<std::size_t>(count) + 2, 0xbeef);
        Terrain::writePatchIndices(w, d, indices.data());
        EXPECT_EQ(indices[static_cast<std::size_t>(count)], 0xbeef);
        indices.resize(static_cast<std::size_t>(count));
        EXPECT_EQ(stripTriangles(indices), expectedQuads(w, d));
    }
    Terrain terrain;
    terrain_test::setUpTerrain(terrain, flatBitmap());
    std::int32_t w = 0;
    std::int32_t d = 0;
    terrain.patchExtent(Vec3{10.0f, 0.0f, 10.0f}, Vec3{30.0f, 0.0f, 25.0f}, &w, &d);
    EXPECT_EQ(w, 3);
    EXPECT_EQ(d, 3);
}

// MA 0x00061b70 FillPatchPositions: positions relative to the origin, y
// raised by the offset, on the sample grid from the first sample.
TEST(TerrainPatches, PositionsFollowTheGrid) {
    Terrain terrain;
    terrain_test::setUpTerrain(terrain, flatBitmap());
    const float ground = terrain.palette()[kFlatIndex];
    constexpr int kColumns = 6;
    constexpr int kRows = 3;
    std::vector<std::byte> out(kColumns * kRows * 12);
    const Vec3 origin{20.0f, 1.0f, 30.0f};
    terrain.fillPatchPositions(2, 4, kColumns, kRows, origin, 0.25f, out.data(), 12);
    for (int r = 0; r < kRows; ++r) {
        for (int c = 0; c < kColumns; ++c) {
            float v[3];
            std::memcpy(v, out.data() + (r * kColumns + c) * 12, sizeof v);
            EXPECT_EQ(v[0], (2 + c) * 8.0f - 20.0f);
            EXPECT_EQ(v[1], static_cast<float>((0.25 + ground) - 1.0));
            EXPECT_EQ(v[2], (4 + r) * 8.0f - 30.0f);
        }
    }
}

// MA 0x00061e00 ComputeSmoothNormals: a flat field's normals are straight up;
// a plane's are its normal.
TEST(TerrainNormals, FlatAndSloped) {
    Terrain terrain;
    terrain_test::setUpTerrain(terrain, flatBitmap());
    std::vector<std::byte> out(4 * 4 * 12);
    terrain.computeSmoothNormals(5, 5, 4, 4, out.data(), 12);
    for (int i = 0; i < 16; ++i) {
        float n[3];
        std::memcpy(n, out.data() + i * 12, sizeof n);
        EXPECT_EQ(n[0], 0.0f);
        EXPECT_EQ(n[1], 1.0f);
        EXPECT_EQ(n[2], 0.0f);
    }
    // A ramp rising with x by one palette step per sample.
    Terrain ramp;
    terrain_test::setUpTerrain(ramp, terrain_test::makeHeightBitmap(
                                         kN, [](int x, int) { return static_cast<std::uint8_t>(x * 4); }));
    ramp.computeSmoothNormals(5, 5, 2, 2, out.data(), 12);
    const double rise = ramp.palette()[4] - ramp.palette()[0];
    const double len = std::sqrt(rise * rise + 64.0);
    float n[3];
    std::memcpy(n, out.data(), sizeof n);
    EXPECT_NEAR(n[0], -rise / len, 1e-5);
    EXPECT_NEAR(n[1], 8.0 / len, 1e-5);
    EXPECT_NEAR(n[2], 0.0, 1e-5);
}

// MA 0x000636d0 Terrain::FillCellVerticesLit: the base UV runs across the
// whole terrain, but the detail UV (+0x20) is the base UV times the detail
// multiplier less the cell's start times the multiplier (MA 0x00061060,
// 0x00061080, 0x00061040), so it starts at 0 in every cell. Where a cell's
// width in detail tiles, cellVerts * mult / N, is not a whole number, the
// detail textures' pattern breaks along every cell edge: Mission01's
// TerrainDetailMult of 65 with 16-quad cells over 256 quads makes a cell
// 4.0625 tiles wide, so the two detail textures jump by 1/16 of a tile (16
// texels of the 256x256 maps) at each edge, the vertical and horizontal
// seams on its ravine cliff. That is the original's picture (no texture
// transform per cell either, MA 0x000673c0 Terrain::Render), not a port
// error.
TEST(TerrainCells, DetailUvStartsAgainInEveryCell) {
    constexpr std::int32_t kQuads = 256;
    Terrain terrain;
    terrain_test::setUpTerrain(
        terrain, terrain_test::makeHeightBitmap(kQuads, [](int, int) { return kFlatIndex; }), 4.0f, 16);
    ASSERT_EQ(terrain.quadsX(), kQuads);
    terrain.setDetailParams(65.0f, 0.9f, true);
    constexpr std::int32_t kSide = 17;
    const auto fill = [&](std::int32_t cell) {
        auto vertices = std::make_unique<MemoryVertices>(std::size_t{kSide} * kSide * Terrain::kLitStride);
        VertexGroup* group = vertices.get();
        EXPECT_TRUE(terrain.fillCellVerticesLit(cell, &group, false));
        return vertices;
    };
    const auto first = fill(0);
    const auto right = fill(1);
    const auto below = fill(terrain.cellsX());
    // The shared column: the same base u in both cells (16 / 256), detail u
    // 4.0625 at cell 0's last column and 0 at cell 1's first.
    for (std::int32_t row = 0; row < kSide; ++row) {
        EXPECT_EQ(first->at(kSide, row, 16, 0x18), 0.0625f);
        EXPECT_EQ(right->at(kSide, row, 0, 0x18), 0.0625f);
        EXPECT_EQ(first->at(kSide, row, 16, 0x20), 4.0625f);
        EXPECT_EQ(right->at(kSide, row, 0, 0x20), 0.0f);
    }
    // The shared row (v runs from 1 down): base v 1 - 16 / 256 in both,
    // detail v -4.0625 at cell 0's last row and 0 at the next row's first.
    for (std::int32_t column = 0; column < kSide; ++column) {
        EXPECT_EQ(first->at(kSide, 16, column, 0x1c), 0.9375f);
        EXPECT_EQ(below->at(kSide, 0, column, 0x1c), 0.9375f);
        EXPECT_EQ(first->at(kSide, 16, column, 0x24), -4.0625f);
        EXPECT_EQ(below->at(kSide, 0, column, 0x24), 0.0f);
    }
}

// MA 0x002136b0 TerrainSceneNode::TerrainSceneNode and its slots 10, 19, 25,
// 26 and the render item's 6.
TEST(TerrainSceneNode, ConstructorAndQueries) {
    Terrain terrain;
    terrain_test::setUpTerrain(terrain, flatBitmap());
    auto node = std::make_unique<TerrainSceneNode>(nullptr, nullptr, &terrain);
    EXPECT_EQ(node->type(), SceneNodeType::Terrain);
    EXPECT_EQ(node->name(), "Terrain");
    EXPECT_EQ(node->flags() & node_flags::kCastsShadow, 0u);
    // +0x168: no shadow light until BlobShadow::Init (unit G02) gives one.
    EXPECT_EQ(node->shadowLight(), nullptr);
    auto* volume = dynamic_cast<SphereVolume*>(node->volume());
    ASSERT_NE(volume, nullptr);
    const Sphere& sphere = volume->bounds();
    EXPECT_EQ(sphere.center, (Vec3{128.0f, 60.0f, 128.0f}));
    EXPECT_EQ(sphere.radius,
              static_cast<float>(std::sqrt(static_cast<float>(128.0 * 128.0 + 60.0 * 60.0 + 128.0 * 128.0))));
    void* item = nullptr;
    ASSERT_TRUE(node->getInterface(1, &item));
    EXPECT_EQ(static_cast<RenderItem*>(item), static_cast<RenderItem*>(node.get()));
    EXPECT_EQ(node->testFrustum(Frustum{}), 2);
    EXPECT_FALSE(node->isTransparent());

    const float ground = terrain.palette()[kFlatIndex];
    SceneQuery query;
    query.type = 2;
    query.origin = Vec3{100.0f, 80.0f, 100.0f};
    query.dir = Vec3{0.0f, -1.0f, 0.0f};
    query.length = 1000.0f;
    SceneQueryResult result;
    ASSERT_TRUE(node->intersect(query, result));
    EXPECT_EQ(result.type, 2);
    EXPECT_EQ(result.node, node.get());
    EXPECT_EQ(result.leaf, node.get());
    EXPECT_NEAR(result.distance, 80.0f - ground, 1e-4);
    query.length = 10.0f;
    EXPECT_FALSE(node->intersect(query, result));

    const Vec3 ray[2] = {Vec3{100.0f, 80.0f, 100.0f}, Vec3{0.0f, -1.0f, 0.0f}};
    float length = 10.0f;
    SceneNode* hit = nullptr;
    node->rayIntersect(ray, &length, &hit);
    EXPECT_EQ(length, 10.0f);
    EXPECT_EQ(hit, nullptr);
    length = 500.0f;
    node->rayIntersect(ray, &length, &hit);
    EXPECT_NEAR(length, 80.0f - ground, 1e-4);
    EXPECT_EQ(hit, node.get());
}

// MA 0x000681d0 (TerrainVertexShader::SetColor): the alpha byte becomes
// ftol(alpha * 0.25f).
TEST(TerrainVertexShader, ColorAndWidth) {
    TerrainVertexShader shader(0);
    EXPECT_EQ(shader.shader(), nullptr);
    EXPECT_EQ(shader.refCount(), 1);
    shader.setColor(0x80402010u);
    EXPECT_EQ(shader.color()[0], 0x10);
    EXPECT_EQ(shader.color()[1], 0x20);
    EXPECT_EQ(shader.color()[2], 0x40);
    EXPECT_EQ(shader.color()[3], 0x20);
    shader.setWidth(2.0f);
    EXPECT_EQ(shader.width(), 2.0f);
}

// MA 0x00067f50, 0x00067c80, 0x00067ef0, 0x00067e40: the statistics' timer
// stack and per-frame reset.
TEST(TerrainStats, TimerStackAndReset) {
    TerrainStats stats;
    stats.startTimer();
    stats.startTimer();
    EXPECT_GE(stats.stopTimer(), 0);
    EXPECT_EQ(stats.timerStack.size(), 1u);
    stats.cellsDrawn = 5;
    stats.frames = 7;
    stats.lastFrameCycles = 9;
    stats.resetFrame();
    EXPECT_EQ(stats.cellsDrawn, 0);
    EXPECT_EQ(stats.frames, 7);
    EXPECT_EQ(stats.lastFrameCycles, 9);
    EXPECT_EQ(TerrainStats::measuredCyclesPerSecond(), 1e9);
}

// MA 0x000673c0 Terrain::Render without an active camera (OpenMA: nothing is
// drawn) still keeps the frame's statistics; the release totals only grow.
TEST(TerrainStats, RenderCountsFrames) {
    Terrain terrain;
    terrain_test::setUpTerrain(terrain, flatBitmap());
    const std::int32_t released = Terrain::totalReleasedMeshes();
    EXPECT_FALSE(Terrain().render(nullptr)); // not initialised
    EXPECT_TRUE(terrain.render(nullptr));
    EXPECT_TRUE(terrain.render(nullptr));
    EXPECT_EQ(terrain.stats().frames, 2);
    EXPECT_GE(Terrain::totalReleasedMeshes(), released);
    EXPECT_GE(Terrain::totalReleaseCycles(), 0);
}
