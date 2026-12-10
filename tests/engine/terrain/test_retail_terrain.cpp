// Unit E13 against the retail levels (docs/parity/E13-terrain.md): every
// level's MATerrain heightfield (the "TerrainHeight Field" blob of its .wdf)
// set up as MATerrain::Activate does, then MA 0x000628a0 Terrain::GetHeight
// checked at every node of the level's mech path graph (the graph builder
// put them 2 m above the ground: the median is exactly +2.000,
// local/re/maps/world.md 2.3) and, bit for bit, at random points against the
// reference of world.md 2.4. Skips without OPENMA_GAME_DATA.
#include "TerrainTestSupport.h"
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/bootstrap/Registry.h"
#include "engine/terrain/Terrain.h"
#include "fmt/PathGraph.h"
#include "fmt/PicImage.h"
#include "fmt/RetailFiles.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <optional>
#include <random>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

struct LevelTerrain {
    float spacing = 0.0f;
    std::int32_t cellVerts = 0;
    float minHeight = 0.0f;
    float maxHeight = 0.0f;
    fmt::PicImage bitmap;
};

std::optional<LevelTerrain> readLevelTerrain(const ma::test::RetailFile& wdf) {
    const auto data = ma::test::readRetailFile(wdf);
    std::string error;
    const auto stream = moe::readEntityStream(data, &error);
    if (!stream) {
        ADD_FAILURE() << wdf.path << ": " << error;
        return std::nullopt;
    }
    const std::uint32_t terrainClass = classId("MATerrain");
    for (const auto& record : stream->entities) {
        if (record.classId != terrainClass)
            continue;
        const moe::PropertyBag bag = record.makeBag();
        const auto value = [&](const char* key) { return bag.find(moe::PropertyBag::hashKey(key)); };
        const auto* field = value("TerrainHeight Field");
        if (field == nullptr || field->type() != moe::VariantType::Blob) {
            ADD_FAILURE() << wdf.path << ": no height field";
            return std::nullopt;
        }
        LevelTerrain level;
        level.spacing = value("TerrainWorldScale")->asFloat();
        level.cellVerts = value("TerrainCellSize")->asInt32();
        level.minHeight = value("TerrainMinHeight")->asFloat();
        level.maxHeight = value("TerrainMaxHeight")->asFloat();
        auto bitmap = fmt::readPic(field->blob(), 0, &error);
        if (!bitmap) {
            ADD_FAILURE() << wdf.path << ": " << error;
            return std::nullopt;
        }
        level.bitmap = std::move(*bitmap);
        return level;
    }
    ADD_FAILURE() << wdf.path << ": no MATerrain";
    return std::nullopt;
}

} // namespace

TEST(RetailTerrain, MechGraphNodesStandTwoMetresAboveTheGround) {
    MA_REQUIRE_GAME_DATA();
    const auto* common = ma::test::archiveIndex("Common.mgf");
    ASSERT_NE(common, nullptr);
    int levels = 0;
    std::size_t nodesChecked = 0;
    std::size_t nodesExact = 0;
    for (const auto& archive : ma::test::archiveIndexes()) {
        const ma::test::RetailFile* map = nullptr;
        for (const auto& member : archive.members)
            if (str::iendsWith(member.path, "_mech.map"))
                map = &member;
        if (map == nullptr)
            continue;
        const std::string level = archive.archive.substr(0, archive.archive.size() - 4); // ".mgf"
        const ma::test::RetailFile* wdf = common->find("\\Missions\\" + level + ".wdf");
        if (wdf == nullptr)
            wdf = common->find("\\Multiplay\\" + level + ".wdf");
        ASSERT_NE(wdf, nullptr) << level;
        SCOPED_TRACE(level);
        const auto setup = readLevelTerrain(*wdf);
        ASSERT_TRUE(setup);
        ASSERT_EQ(setup->bitmap.width, setup->bitmap.height);
        ASSERT_EQ(setup->bitmap.bytesPerPixel, 1u);

        Terrain terrain;
        ma::engine::terrain_test::setUpTerrain(terrain, setup->bitmap, setup->spacing, setup->cellVerts,
                                               setup->minHeight, setup->maxHeight);
        ASSERT_EQ(terrain.quadsX(), static_cast<std::int32_t>(setup->bitmap.width) - 1);

        // The nodes: the median height above the ground is exactly 2.
        const auto graph = fmt::readPathGraph(ma::test::readRetailFile(*map));
        ASSERT_TRUE(graph);
        std::vector<float> above;
        for (const auto& node : graph->nodes) {
            Vec3 p{node.position[0], node.position[1], node.position[2]};
            const float ground = terrain.getHeight(p);
            const float diff = node.position[1] - ground;
            above.push_back(diff);
            if (diff == 2.0f)
                ++nodesExact;
        }
        ASSERT_FALSE(above.empty());
        std::ranges::nth_element(above, above.begin() + static_cast<std::ptrdiff_t>(above.size() / 2));
        EXPECT_NEAR(above[above.size() / 2], 2.0f, 1e-3f);
        nodesChecked += above.size();

        // Random points against the reference, bit for bit (z from 2 m: the
        // original reads memory before its row table for z in [0, 0.25 s)).
        const ma::engine::terrain_test::ReferenceField reference{
            &setup->bitmap, terrain.quadsX(), setup->spacing, setup->minHeight, setup->maxHeight};
        const auto size = static_cast<float>(terrain.worldSizeX());
        std::mt19937 random(static_cast<std::uint32_t>(levels + 1));
        std::uniform_real_distribution<float> along(0.0f, size);
        std::uniform_real_distribution<float> awayFromMinusZ(2.0f, size);
        for (int i = 0; i < 20000; ++i) {
            Vec3 p{along(random), 0.0f, awayFromMinusZ(random)};
            const float want = reference.height(p.x, p.z);
            ASSERT_EQ(std::bit_cast<std::uint32_t>(terrain.getHeight(p)), std::bit_cast<std::uint32_t>(want))
                << p.x << ", " << p.z;
        }
        ++levels;
    }
    EXPECT_GE(levels, 20);
    RecordProperty("levels", levels);
    RecordProperty("nodes", static_cast<int>(nodesChecked));
    RecordProperty("nodesExactlyTwo", static_cast<int>(nodesExact));
}

// Every level's heightfield (missions and multiplayer maps, with or without a
// mech graph): GetHeight against the reference at random points, bit for
// bit; MA 0x00062ad0 GetHeightAndNormal's height where both samplers take
// the same cell (fractions strictly between 0 and one half, away from the
// -x and -z edges), and its normal
// pointing up.
TEST(RetailTerrain, EveryLevelMatchesTheReference) {
    MA_REQUIRE_GAME_DATA();
    const auto* common = ma::test::archiveIndex("Common.mgf");
    ASSERT_NE(common, nullptr);
    int levels = 0;
    for (const auto& member : common->members) {
        if (!str::iendsWith(member.path, ".wdf") || str::istartsWith(member.path, "\\Templates\\"))
            continue;
        SCOPED_TRACE(member.path);
        const auto setup = readLevelTerrain(member);
        ASSERT_TRUE(setup);
        Terrain terrain;
        ma::engine::terrain_test::setUpTerrain(terrain, setup->bitmap, setup->spacing, setup->cellVerts,
                                               setup->minHeight, setup->maxHeight);
        const ma::engine::terrain_test::ReferenceField reference{
            &setup->bitmap, terrain.quadsX(), setup->spacing, setup->minHeight, setup->maxHeight};
        const auto size = static_cast<float>(terrain.worldSizeX());
        std::mt19937 random(static_cast<std::uint32_t>(1000 + levels));
        std::uniform_real_distribution<float> along(0.0f, size);
        std::uniform_real_distribution<float> awayFromMinusZ(2.0f, size);
        for (int i = 0; i < 5000; ++i) {
            Vec3 p{along(random), 0.0f, awayFromMinusZ(random)};
            const float want = reference.height(p.x, p.z);
            ASSERT_EQ(std::bit_cast<std::uint32_t>(terrain.getHeight(p)), std::bit_cast<std::uint32_t>(want))
                << p.x << ", " << p.z;
            Vec3 q{p.x, 0.0f, p.z};
            Vec3 normal;
            const float h = terrain.getHeightAndNormal(q, normal);
            const auto fx = static_cast<float>(static_cast<double>(p.x) / setup->spacing);
            const auto fz = static_cast<float>(static_cast<double>(p.z) / setup->spacing);
            const float tx = fx - std::floor(fx);
            const float tz = fz - std::floor(fz);
            if (fx < static_cast<float>(terrain.quadsX() - 1) &&
                fz < static_cast<float>(terrain.quadsZ() - 1) && fx >= 1.0f && fz >= 1.0f && tx > 0.0f &&
                tx < 0.5f && tz > 0.0f && tz < 0.5f) {
                ASSERT_EQ(std::bit_cast<std::uint32_t>(h), std::bit_cast<std::uint32_t>(want))
                    << p.x << ", " << p.z;
            }
            ASSERT_GT(normal.y, 0.0f);
        }
        ++levels;
    }
    EXPECT_GE(levels, 50);
    RecordProperty("levels", levels);
}
