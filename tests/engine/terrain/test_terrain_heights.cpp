// Unit E13: the terrain object's defaults and settings, the heightfield's row
// table and palette, and the two height samplers
// (docs/parity/E13-terrain.md). Each test names the original function whose
// rule it checks.
#include "TerrainTestSupport.h"
#include "core/Math.h"
#include "engine/terrain/Terrain.h"
#include "engine/terrain/TerrainStats.h"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <random>

using namespace ma;
using namespace ma::engine;

namespace {

constexpr std::int32_t kN = 32;

std::uint8_t pattern(int x, int j) {
    return static_cast<std::uint8_t>((x * 37 + j * 91 + (x * j) % 13) & 0xff);
}

} // namespace

// MA 0x000662b0 Terrain::Terrain, MA 0x00062320 ClearFields, MA 0x000613b0
// SetDefaults
TEST(Terrain, ConstructorDefaults) {
    Terrain terrain;
    EXPECT_EQ(terrain.flags(), Terrain::kBandedStrips);
    EXPECT_EQ(terrain.quadsX(), 1024);
    EXPECT_EQ(terrain.quadsZ(), 1024);
    EXPECT_EQ(terrain.minHeight(), -20.0);
    EXPECT_EQ(terrain.maxHeight(), 100.0);
    EXPECT_EQ(terrain.sampleSpacing(), 4.0);
    EXPECT_EQ(terrain.cellVerts(), 32);
    EXPECT_EQ(terrain.detailMultiplier(), 32.0f);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(terrain.detailBlend()), 0x3ea8f5c3u);
    EXPECT_EQ(terrain.materialMode(), -1);
    EXPECT_FALSE(terrain.hasRowTable());
    EXPECT_TRUE(terrain.cells().empty());
    EXPECT_EQ(terrain.stats().cyclesPerSecond, 1e9);
}

// MA 0x00066ed0 SetLighting, MA 0x00064560 SetDetailModulate, MA 0x000611f0
// GetVertexDims, MA 0x00061280 GetWorldSizeX
TEST(Terrain, FlagsAndSizes) {
    Terrain terrain;
    terrain.setLighting(true);
    EXPECT_TRUE(terrain.isLit());
    terrain.setLighting(false);
    EXPECT_FALSE(terrain.isLit());
    terrain.setDetailModulate(true);
    EXPECT_NE(terrain.flags() & Terrain::kDetailModulate, 0u);
    std::int32_t w = 0;
    std::int32_t d = 0;
    EXPECT_TRUE(terrain.vertexDims(&w, &d));
    EXPECT_EQ(w, 1025);
    EXPECT_EQ(d, 1025);
    EXPECT_EQ(terrain.worldSizeX(), 4096.0);
}

// MA 0x00066f10 SetHeightBitmap: bitmap row j is world row N - j; MA
// 0x00064cf0 Initialize: the linear curve (MA 0x00062220) and the palette
// (MA 0x00060ee0), the cells (16 x 16 quads each).
TEST(Terrain, HeightBitmapRowsAndPalette) {
    Terrain terrain;
    const auto bitmap = terrain_test::makeHeightBitmap(kN, pattern);
    terrain_test::setUpTerrain(terrain, bitmap);
    EXPECT_NE(terrain.flags() & Terrain::kInitialized, 0u);
    EXPECT_EQ(terrain.quadsX(), kN);
    EXPECT_EQ(terrain.quadsZ(), kN);
    for (int z = 0; z <= kN; ++z)
        for (int x = 0; x <= kN; ++x)
            ASSERT_EQ(terrain.sample(z, x), pattern(x, kN - z)) << x << ", " << z;
    // Column -1 reads the last padding byte of the bitmap row before.
    EXPECT_EQ(terrain.sample(kN - 1, -1), 0xc8);
    for (int i = 0; i < 256; ++i) {
        const auto curve = static_cast<float>(static_cast<double>(i) / 255.0f);
        EXPECT_EQ(terrain.curve()[static_cast<std::size_t>(i)], curve);
        EXPECT_EQ(terrain.palette()[static_cast<std::size_t>(i)], static_cast<float>(120.0 * curve + -20.0));
    }
    EXPECT_EQ(terrain.cellsX(), 2);
    EXPECT_EQ(terrain.cellsZ(), 2);
    ASSERT_EQ(terrain.cells().size(), 4u);
    for (const auto& cell : terrain.cells())
        EXPECT_EQ(cell.flags, Terrain::kCellBoundsComputed);
}

// MA 0x00066e00 SetMinHeight / MA 0x00066e40 SetMaxHeight rebuild the palette.
TEST(Terrain, MinMaxRebuildThePalette) {
    Terrain terrain;
    terrain_test::setUpTerrain(terrain, terrain_test::makeHeightBitmap(kN, pattern));
    terrain.setMaxHeight(200.0f);
    terrain.setMinHeight(0.0f);
    EXPECT_EQ(terrain.palette()[255], 200.0f);
    EXPECT_EQ(terrain.palette()[0], 0.0f);
    EXPECT_EQ(terrain.palette()[51], static_cast<float>(200.0 * static_cast<float>(51.0 / 255.0f)));
}

// MA 0x00060b40 EnsureHeightRows: without a bitmap, a flat one at the palette
// index whose interval holds 0 (MA 0x0005ff20).
TEST(Terrain, DefaultHeightRowsAreFlatAtZero) {
    Terrain terrain; // 1024 x 1024 quads by default
    terrain.initialize();
    ASSERT_TRUE(terrain.hasRowTable());
    // -20 + 120 (i + 1) / 255 > 0 first for i + 1 = 43.
    EXPECT_EQ(terrain.sample(0, 0), 42);
    EXPECT_EQ(terrain.sample(1024, 1024), 42);
    EXPECT_EQ(terrain.heightBitmap().pitch, 1088u);
    EXPECT_EQ(terrain.heightBitmap().width, 1025u);
    Vec3 p{100.0f, 0.0f, 100.0f};
    EXPECT_EQ(terrain.getHeight(p), terrain.palette()[42]);
}

// MA 0x000628a0 Terrain::GetHeight against the reference of world.md 2.4,
// bit for bit, at random points and at the edges.
TEST(Terrain, GetHeightMatchesTheReference) {
    Terrain terrain;
    const auto bitmap = terrain_test::makeHeightBitmap(kN, pattern);
    terrain_test::setUpTerrain(terrain, bitmap);
    const terrain_test::ReferenceField reference{&bitmap, kN};
    std::mt19937 random(1234);
    std::uniform_real_distribution<float> along(0.0f, kN * 8.0f);
    std::uniform_real_distribution<float> awayFromMinusZ(2.0f, kN * 8.0f);
    for (int i = 0; i < 20000; ++i) {
        Vec3 p{along(random), 123.0f, awayFromMinusZ(random)};
        const float want = reference.height(p.x, p.z);
        const float got = terrain.getHeight(p);
        ASSERT_EQ(std::bit_cast<std::uint32_t>(got), std::bit_cast<std::uint32_t>(want))
            << p.x << ", " << p.z;
        ASSERT_EQ(p.y, got);
    }
    // Integral coordinates (the even/odd rounding of quirk 2).
    for (int x = 0; x < kN - 1; ++x) {
        for (int z = 1; z < kN - 1; ++z) {
            Vec3 p{x * 8.0f, 0.0f, z * 8.0f};
            ASSERT_EQ(std::bit_cast<std::uint32_t>(terrain.getHeight(p)),
                      std::bit_cast<std::uint32_t>(reference.height(p.x, p.z)));
        }
    }
}

// MA 0x000628a0: the quirks of world.md 2.4.
TEST(Terrain, GetHeightQuirks) {
    Terrain terrain;
    const auto bitmap = terrain_test::makeHeightBitmap(kN, pattern);
    terrain_test::setUpTerrain(terrain, bitmap);
    // Quirk 1: the last 8 m strip at +x and +z is 0.
    Vec3 p{(kN - 1) * 8.0f + 1.0f, 5.0f, 40.0f};
    EXPECT_EQ(terrain.getHeight(p), 0.0f);
    EXPECT_EQ(p.y, 0.0f);
    p = Vec3{40.0f, 5.0f, (kN - 1) * 8.0f};
    EXPECT_EQ(terrain.getHeight(p), 0.0f);
    // Negative coordinates are outside.
    p = Vec3{-0.001f, 5.0f, 40.0f};
    EXPECT_EQ(terrain.getHeight(p), 0.0f);
    // Quirk 3: the first 2 m at -x use the cell -1 (the padding byte 0xc8).
    const terrain_test::ReferenceField reference{&bitmap, kN};
    p = Vec3{1.0f, 0.0f, 40.5f};
    EXPECT_EQ(terrain_test::ReferenceField::roundedIndex(1.0f / 8.0f), -1);
    EXPECT_EQ(terrain.getHeight(p), reference.height(1.0f, 40.5f));
    // OpenMA: a NaN is outside (the original indexes memory with it).
    p = Vec3{std::numeric_limits<float>::quiet_NaN(), 0.0f, 40.0f};
    EXPECT_EQ(terrain.getHeight(p), 0.0f);
    // Before Initialize the height is 0.
    Terrain blank;
    p = Vec3{10.0f, 3.0f, 10.0f};
    EXPECT_EQ(blank.getHeight(p), 0.0f);
    EXPECT_EQ(p.y, 0.0f);
}

// MA 0x00062ad0 Terrain::GetHeightAndNormal: floor cells and [0, N) bounds;
// the height planar per triangle; the normal of the triangle with the world
// spacing.
TEST(Terrain, GetHeightAndNormal) {
    Terrain terrain;
    const auto bitmap = terrain_test::makeHeightBitmap(kN, pattern);
    terrain_test::setUpTerrain(terrain, bitmap);
    const terrain_test::ReferenceField reference{&bitmap, kN};
    std::mt19937 random(99);
    std::uniform_real_distribution<float> along(0.0f, kN * 8.0f);
    for (int i = 0; i < 5000; ++i) {
        const float x = along(random);
        const float z = along(random);
        Vec3 p{x, 0.0f, z};
        Vec3 n{7.0f, 7.0f, 7.0f};
        const float h = terrain.getHeightAndNormal(p, n);
        EXPECT_EQ(p.y, h);
        const auto fx = static_cast<float>(static_cast<double>(x) / 8.0f);
        const auto fz = static_cast<float>(static_cast<double>(z) / 8.0f);
        const auto ix = static_cast<int>(std::floor(fx));
        const auto iz = static_cast<int>(std::floor(fz));
        const double tx = fx - ix;
        const double tz = fz - iz;
        const double h00 = reference.palette(reference.byteAt(iz, ix));
        const double h11 = reference.palette(reference.byteAt(iz + 1, ix + 1));
        double nx = 0.0;
        double nz = 0.0;
        if (tx > tz) {
            const double h10 = reference.palette(reference.byteAt(iz, ix + 1));
            nx = 8.0 * (h00 - h10);
            nz = -8.0 * (h11 - h10);
        } else {
            const double h01 = reference.palette(reference.byteAt(iz + 1, ix));
            nx = -8.0 * (h11 - h01);
            nz = 8.0 * (h00 - h01);
        }
        const double ny = 64.0;
        const double len = std::sqrt(nx * nx + ny * ny + nz * nz);
        ASSERT_NEAR(n.x, nx / len, 1e-5);
        ASSERT_NEAR(n.y, ny / len, 1e-5);
        ASSERT_NEAR(n.z, nz / len, 1e-5);
        // Away from the floor/round differences the two samplers agree.
        if (fx < kN - 1 && fz < kN - 1 && fz >= 0.25f && fx >= 0.25f) {
            ASSERT_NEAR(h, reference.height(x, z), 1e-3);
        }
    }
    // The last quad row and column are inside; the normal is not written
    // outside.
    Vec3 p{(kN - 1) * 8.0f + 4.0f, 0.0f, 12.0f};
    Vec3 n{};
    terrain.getHeightAndNormal(p, n);
    EXPECT_GT(n.y, 0.0f);
    p = Vec3{kN * 8.0f, 9.0f, 12.0f};
    n = Vec3{1.0f, 2.0f, 3.0f};
    EXPECT_EQ(terrain.getHeightAndNormal(p, n), 0.0f);
    EXPECT_EQ(p.y, 0.0f);
    EXPECT_EQ(n, (Vec3{1.0f, 2.0f, 3.0f}));
}

// MA 0x0005ff80 (unnamed): the clamped, truncated sample under a point.
TEST(Terrain, SampleIndexClamps) {
    Terrain terrain;
    terrain_test::setUpTerrain(terrain, terrain_test::makeHeightBitmap(kN, pattern));
    auto s = terrain.sampleIndexAt(Vec3{-5.0f, 0.0f, 1000.0f});
    EXPECT_EQ(s.x, 0);
    EXPECT_EQ(s.z, kN);
    s = terrain.sampleIndexAt(Vec3{17.9f, 0.0f, 8.0f});
    EXPECT_EQ(s.x, 2);
    EXPECT_EQ(s.z, 1);
}

// MA 0x00066a90 Terrain::Shutdown: back to the defaults, not initialised.
TEST(Terrain, ShutdownRestoresTheDefaults) {
    Terrain terrain;
    terrain_test::setUpTerrain(terrain, terrain_test::makeHeightBitmap(kN, pattern));
    EXPECT_TRUE(terrain.shutdown());
    EXPECT_EQ(terrain.flags(), Terrain::kBandedStrips);
    EXPECT_FALSE(terrain.hasRowTable());
    EXPECT_TRUE(terrain.cells().empty());
    EXPECT_EQ(terrain.quadsX(), 1024);
    EXPECT_FALSE(terrain.shutdown());
}
