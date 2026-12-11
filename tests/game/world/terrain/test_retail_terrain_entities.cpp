// Unit G17 against the retail levels (docs/parity/G17-terrain.md): every
// level's MATerrain and MATerrainInfo loaded from its .wdf and activated as
// the level load does, then
//  - the terrain made from the entity (MA 0x000dea40 MATerrain::Activate):
//    the settings and the cells of MA 0x000de500 ApplyHeightBitmap;
//  - the zone layer (MA 0x0013c560, 0x00192180, 0x0019b300): one
//    "Impassable" layer, 512 x 512 16-bit pixels, channels 0-4 in every level
//    and the others where local/re/maps/world.md 3 lists them;
//  - the zones sampled at fixed points (MA 0x0013baa0 IsInZone, 0x00191180
//    SampleWorld, 0x0013bb00) against the pixels read straight from the
//    layer's bitmap, without a row flip; on Mission01 the shallow water lies
//    low and the impassable ground high (world.md 3).
// Skips without OPENMA_GAME_DATA.
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/terrain/Terrain.h"
#include "fmt/RetailFiles.h"
#include "game/world/WorldTestSupport.h"
#include "game/world/terrain/MATerrain.h"
#include "game/world/terrain/MATerrainInfo.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <set>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;

namespace {

struct LevelBags {
    moe::PropertyBag terrain;
    moe::PropertyBag info;
};

std::optional<LevelBags> readLevel(const ma::test::RetailFile& wdf) {
    std::string error;
    const auto stream = moe::readEntityStream(ma::test::readRetailFile(wdf), &error);
    if (!stream) {
        ADD_FAILURE() << wdf.path << ": " << error;
        return std::nullopt;
    }
    std::optional<moe::PropertyBag> terrain;
    std::optional<moe::PropertyBag> info;
    for (const auto& record : stream->entities) {
        if (record.classId == classId("MATerrain"))
            terrain = record.makeBag();
        else if (record.classId == classId("MATerrainInfo"))
            info = record.makeBag();
    }
    if (!terrain || !info) {
        ADD_FAILURE() << wdf.path << ": no MATerrain or MATerrainInfo";
        return std::nullopt;
    }
    return LevelBags{std::move(*terrain), std::move(*info)};
}

// The level's name: "Mission01" from "\Missions\Mission01.wdf".
std::string levelName(const std::string& path) {
    const std::size_t slash = path.find_last_of('\\');
    const std::size_t dot = path.find_last_of('.');
    return path.substr(slash + 1, dot - slash - 1);
}

bool listed(const std::string& level, std::initializer_list<const char*> names) {
    return std::ranges::any_of(names, [&](const char* n) { return str::iequals(level, n); });
}

// A multiplayer level's game type and map: "GRI" and "Colosseum" from
// "GRI_Colosseum"; empty for a mission.
std::string gameType(const std::string& level) {
    const std::size_t u = level.find('_');
    return u == std::string::npos ? std::string() : level.substr(0, u);
}
std::string mapName(const std::string& level) {
    const std::size_t u = level.find('_');
    return u == std::string::npos ? std::string() : level.substr(u + 1);
}

// A pixel of the layer's bitmap read from its bytes (row y is world z row y).
std::uint32_t pixelAt(const fmt::PicImage& bitmap, std::uint32_t x, std::uint32_t y) {
    const std::size_t at = std::size_t{y} * bitmap.pitch + std::size_t{x} * 2;
    return static_cast<std::uint32_t>(bitmap.bits[at]) |
           (static_cast<std::uint32_t>(bitmap.bits[at + 1]) << 8);
}

class RetailTerrainEntities : public game::test::WorldTest {};

} // namespace

TEST_F(RetailTerrainEntities, EveryLevelsTerrainAndZones) {
    MA_REQUIRE_GAME_DATA();
    const auto* common = ma::test::archiveIndex("Common.mgf");
    ASSERT_NE(common, nullptr);
    int levels = 0;
    std::size_t samples = 0;
    std::size_t inZone = 0;
    for (const auto& member : common->members) {
        if (!str::iendsWith(member.path, ".wdf") || str::istartsWith(member.path, "\\Templates\\"))
            continue;
        const std::string level = levelName(member.path);
        SCOPED_TRACE(member.path);
        const auto bags = readLevel(member);
        ASSERT_TRUE(bags);

        // The terrain entity, activated: the engine's terrain from its data.
        MATerrain terrainEntity;
        ASSERT_TRUE(terrainEntity.loadProperties(bags->terrain));
        ASSERT_NE(terrainEntity.heightBitmap(), nullptr);
        ASSERT_TRUE(terrainEntity.activate());
        engine::Terrain* terrain = MATerrain::terrain();
        ASSERT_NE(terrain, nullptr);
        EXPECT_EQ(MATerrain::instance(), &terrainEntity);
        EXPECT_EQ(terrain->sampleSpacing(), static_cast<double>(terrainEntity.sampleSpacing()));
        EXPECT_EQ(terrain->cellVerts(), terrainEntity.cellVerts());
        EXPECT_EQ(terrain->minHeight(), static_cast<double>(terrainEntity.minHeight()));
        EXPECT_EQ(terrain->maxHeight(), static_cast<double>(terrainEntity.maxHeight()));
        EXPECT_TRUE(terrain->isLit());
        EXPECT_EQ(terrainEntity.cellsX(), (terrain->quadsX() + 1) / terrain->cellVerts());
        EXPECT_EQ(terrainEntity.cellsZ(), (terrain->quadsZ() + 1) / terrain->cellVerts());
        EXPECT_TRUE(terrainEntity.heightMapName().empty());
        EXPECT_TRUE(terrainEntity.curveName().empty());

        // The zone layer.
        MATerrainInfo info;
        ASSERT_TRUE(info.loadProperties(bags->info));
        ASSERT_TRUE(info.activate());
        ASSERT_EQ(info.layers().size(), 1u);
        const TerrainLayer* layer = info.impassableLayer();
        ASSERT_NE(layer, nullptr);
        EXPECT_EQ(layer->name(), "Impassable");
        const fmt::PicImage* bitmap = layer->bitmap();
        ASSERT_NE(bitmap, nullptr);
        ASSERT_EQ(bitmap->width, 512u);
        ASSERT_EQ(bitmap->height, 512u);
        ASSERT_EQ(bitmap->bytesPerPixel, 2u);
        ASSERT_EQ(bitmap->pitch, 1024u);
        ASSERT_FALSE(bitmap->isSwizzled());
        ASSERT_GE(bitmap->bits.size(), std::size_t{1024} * 512);
        for (int c = MATerrainInfo::ImpassableAll; c <= MATerrainInfo::DeepWater; ++c)
            EXPECT_NE(info.channel(0, c), nullptr) << "channel " << c;
        // The optional channels: world.md 3's lists for the missions; a
        // multiplayer map has the same in every game type, and the GRI maps
        // have "Impassable - Player" too.
        const std::string map = mapName(level);
        EXPECT_EQ(info.channel(0, MATerrainInfo::Waterway) != nullptr,
                  listed(level, {"Mission06a", "Mission06b", "Mission12", "Mission19"}));
        EXPECT_EQ(info.channel(0, MATerrainInfo::Lava) != nullptr,
                  listed(level, {"Mission15a", "Mission15b", "Mission17", "Mission18", "Mission19",
                                 "Mission20a", "Mission20B"}) ||
                      listed(map, {"Colosseum", "Number51"}));
        EXPECT_EQ(info.channel(0, MATerrainInfo::DeepLava) != nullptr,
                  listed(level, {"Mission15a", "Mission15b", "Mission17", "Mission19", "Mission20B"}) ||
                      listed(map, {"Number51"}));
        EXPECT_EQ(info.channel(0, MATerrainInfo::ImpassablePlayer) != nullptr,
                  listed(level, {"Mission09", "Mission10", "Mission18", "Mission20B"}) ||
                      str::iequals(gameType(level), "GRI"));

        // Fixed points: a 97 x 97 grid over the world and a margin beyond it.
        const auto sizeX = static_cast<float>(terrain->worldSizeX());
        const auto sizeZ = static_cast<float>(terrain->worldSizeZ());
        double heightSum = 0.0;
        double waterHeightSum = 0.0;
        double wallHeightSum = 0.0;
        std::size_t points = 0;
        std::size_t water = 0;
        std::size_t walls = 0;
        for (int i = -2; i <= 98; ++i) {
            for (int k = -2; k <= 98; ++k) {
                const float x = sizeX * static_cast<float>(i) / 96.0f + 0.37f;
                const float z = sizeZ * static_cast<float>(k) / 96.0f + 0.61f;
                // The reference: the pixel of world.md 3 (truncation; inside
                // [0, 511]; nothing outside [0, 512]), read from the bytes.
                const double fx = std::trunc(512.0 / sizeX * x);
                const double fz = std::trunc(512.0 / sizeZ * z);
                std::optional<std::uint32_t> raw;
                if (fx >= 0.0 && fx <= 511.0 && fz >= 0.0 && fz <= 511.0)
                    raw = pixelAt(*bitmap, static_cast<std::uint32_t>(fx), static_cast<std::uint32_t>(fz));
                else if (fx < 0.0 || fx > 512.0 || fz < 0.0 || fz > 512.0)
                    raw = 0;
                if (!raw)
                    continue; // the edge column/row reads past the row (covered by the synthetic tests)
                ASSERT_EQ(info.zoneBitsAt(x, z), *raw) << x << ", " << z;
                for (int c = 0; c < MATerrainInfo::kChannelCount; ++c) {
                    const TerrainBitfield* bf = info.channel(0, c);
                    const std::uint32_t want = bf != nullptr ? (bf->mask & *raw) >> (bf->shift & 31) : 0u;
                    ASSERT_EQ(info.isInZone(0, c, x, z), want) << c << " at " << x << ", " << z;
                    if (want != 0)
                        ++inZone;
                }
                ++samples;
                if (x < 0.0f || z < 0.0f || x >= sizeX || z >= sizeZ)
                    continue;
                const double h = MATerrain::getHeightXZ(x, z);
                heightSum += h;
                ++points;
                if (info.isInZone(0, MATerrainInfo::ShallowWater, x, z) != 0) {
                    waterHeightSum += h;
                    ++water;
                }
                if (info.isInZone(0, MATerrainInfo::ImpassableAll, x, z) != 0) {
                    wallHeightSum += h;
                    ++walls;
                }
            }
        }
        if (str::iequals(level, "Mission01")) {
            // world.md 3 (zone_check.py): the water averages a few metres, the
            // impassable ground lies above the level's mean.
            ASSERT_GT(water, 0u);
            ASSERT_GT(walls, 0u);
            const double mean = heightSum / static_cast<double>(points);
            EXPECT_LT(waterHeightSum / static_cast<double>(water), 10.0);
            EXPECT_GT(wallHeightSum / static_cast<double>(walls), mean);
            RecordProperty("mission01WaterHeight",
                           std::to_string(waterHeightSum / static_cast<double>(water)));
        }

        terrainEntity.onRemove();
        EXPECT_EQ(MATerrain::terrain(), nullptr);
        ++levels;
    }
    EXPECT_GE(levels, 50);
    RecordProperty("levels", levels);
    RecordProperty("samples", static_cast<int>(samples));
    RecordProperty("inZone", static_cast<int>(inZone));
}
