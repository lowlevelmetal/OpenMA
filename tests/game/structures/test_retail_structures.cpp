// Unit G20 on the retail data: every MABuilding, MABuildingDestroyed and
// MASpawner of the first mission (\Missions\Mission01.wdf with the global
// library as its templates) is a real one whose fields are its record's
// values, or the constructor's where the record has no key (MA 0x00117e80 /
// 0x00118bc0 MABuilding, MA 0x00126fd0 / 0x001278c0 MABuildingDestroyed, MA
// 0x00119610 / 0x0011a580 MASpawner). The reference is computed here from the
// same file's records.
#include "TestData.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeSystem.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/structures/MABuilding.h"
#include "game/structures/MABuildingDestroyed.h"
#include "game/structures/MASpawner.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

std::unique_ptr<vfs::FileManager> bootFiles() {
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    auto files = vfs::mountPackages(source, vfs::bootPackagePaths(), false, &error);
    EXPECT_TRUE(files) << error;
    return files;
}

moe::EntityStream readStream(vfs::FileManager& files, const char* path) {
    vfs::StreamIO s;
    EXPECT_TRUE(s.open(&files, path, vfs::StreamIO::kRead)) << path;
    std::vector<std::byte> data(s.size());
    EXPECT_EQ(s.read(data), data.size());
    std::string error;
    auto stream = moe::readEntityStream(data, &error);
    EXPECT_TRUE(stream) << path << ": " << error;
    return stream ? std::move(*stream) : moe::EntityStream{};
}

} // namespace

TEST(G20Retail, Mission01StructuresLoadTheirRecords) {
    MA_REQUIRE_GAME_DATA();
    game::registerAll();
    const auto files = bootFiles();
    ASSERT_TRUE(files);

    engine::MoeSystem global;
    ASSERT_TRUE(global.createLibrary());
    global.setFileManager(files.get());
    ASSERT_TRUE(global.loadRoot("\\Templates\\GlobalEntities.wdf"));

    engine::MoeSystem level;
    ASSERT_TRUE(level.createLibrary());
    level.setFileManager(files.get());
    engine::MoeEntityLibrary& lib = *level.library();
    lib.setTemplateLibrary(global.library());
    ASSERT_TRUE(level.loadRoot("\\Missions\\Mission01.wdf"));
    const moe::EntityStream stream = readStream(*files, "\\Missions\\Mission01.wdf");

    std::vector<MoeEntity*> entities;
    for (MoeEntity* e = lib.head(); e; e = e->next())
        entities.push_back(e);
    ASSERT_EQ(entities.size(), stream.entities.size());

    int buildings = 0;
    int collapses = 0;
    int spawners = 0;
    for (std::size_t i = 0; i < entities.size(); ++i) {
        const moe::PropertyBag bag = stream.entities[i].makeBag();
        SCOPED_TRACE(entities[i]->description());
        if (entities[i]->isExactly(classId("MABuilding"))) {
            ++buildings;
            const auto& b = static_cast<const MABuilding&>(*entities[i]);
            EXPECT_EQ(b.destroyedTemplate(), bag.get("DestroyedBuilding", Variant::makeUInt32(0)).asUInt32());
            EXPECT_EQ(b.damageThreshold(), bag.get("MinDamThres", Variant::makeUInt32(0)).asUInt32());
            EXPECT_TRUE(b.holes().empty());
            EXPECT_EQ(b.shadowCasterType(), bag.get("ShadowCasterType", Variant::makeInt32(1)).asInt32());
        } else if (entities[i]->isExactly(classId("MABuildingDestroyed"))) {
            ++collapses;
            const auto& d = static_cast<const MABuildingDestroyed&>(*entities[i]);
            EXPECT_EQ(d.damageRate(), bag.get("DamageRate", Variant::makeFloat(500.0f)).asFloat());
            EXPECT_EQ(d.damageDuration(), bag.get("DamageDuration", Variant::makeUInt32(5000)).asUInt32());
        } else if (entities[i]->isExactly(classId("MASpawner"))) {
            ++spawners;
            const auto& s = static_cast<const MASpawner&>(*entities[i]);
            EXPECT_EQ(s.maxSpawners(), bag.get("MaxSpawners", Variant::makeUInt32(0)).asUInt32());
            EXPECT_EQ(s.spawnRate(), bag.get("SpawnRate", Variant::makeFloat(0.0f)).asFloat());
            EXPECT_EQ(s.spawnDelay(), bag.get("SpawnDelay", Variant::makeFloat(0.0f)).asFloat());
            EXPECT_EQ(s.heading(), bag.get("Heading", Variant::makeFloat(0.0f)).asFloat());
            EXPECT_EQ(s.isAnimated(), bag.get("IsAnimated", Variant::makeInt32(0)).asInt32() != 0);
            EXPECT_EQ(s.isGameCritical(), bag.get("IsGameCritical", Variant::makeInt32(0)).asInt32() != 0);
            EXPECT_EQ(s.animTime(), bag.get("AnimTime", Variant::makeFloat(0.0f)).asFloat());
            EXPECT_EQ(s.triggerEnableId(), bag.get("TriggerEnableID", Variant::makeUInt32(0)).asUInt32());
            EXPECT_EQ(s.maxActiveSpawners(), bag.get("MaxActiveSpawners", Variant::makeUInt32(0)).asUInt32());
            EXPECT_FALSE(s.updatesChildren());
        }
    }
    // Every record of these classes became one (none is a stand-in).
    int records[3] = {};
    for (const auto& r : stream.entities) {
        records[0] += r.classId == classId("MABuilding") ? 1 : 0;
        records[1] += r.classId == classId("MABuildingDestroyed") ? 1 : 0;
        records[2] += r.classId == classId("MASpawner") ? 1 : 0;
    }
    EXPECT_EQ(buildings, records[0]);
    EXPECT_EQ(collapses, records[1]);
    EXPECT_EQ(spawners, records[2]);
    EXPECT_GT(buildings, 0);
}
