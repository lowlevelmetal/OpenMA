// Unit G03 on the retail data: the players and their pads of the first
// mission (\Missions\Mission01.wdf, loaded through MoeSystem::LoadRoot as
// the game loads it, with the global library as its templates) and the
// global library's MechAssaultSettings are real MAPlayer, MAInput and
// MechAssaultSettings entities whose fields are their records' values, or
// the constructors' where a record has no key (MA 0x000d3fe0 MAPlayer::MAPlayer, 0x000d23b0 its
// LoadProperties, 0x00142a30 MAInput::LoadProperties, 0x0016f9e0 MechAssaultSettings::LoadProperties). Each
// pad's parent is a player (0x001429a0 MAInput::Validate). The reference is computed here from the same
// file's records.
#include "TestData.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeSystem.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/player/MAInput.h"
#include "game/player/MAPlayer.h"
#include "game/player/MechAssaultSettings.h"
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

TEST(G03Retail, Mission01PlayersPadsAndSettings) {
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

    int players = 0;
    int pads = 0;
    int settings = 0;
    for (std::size_t i = 0; i < entities.size(); ++i) {
        MoeEntity* e = entities[i];
        const moe::PropertyBag bag = stream.entities[i].makeBag();
        SCOPED_TRACE(e->description());
        if (e->isExactly(classId("MAPlayer"))) {
            ++players;
            const auto& p = static_cast<const MAPlayer&>(*e);
            const MAPlayer defaults;
            EXPECT_EQ(const_cast<MAPlayer&>(p).position(),
                      bag.get("ObjPosition", Variant::makeVec3(Vec3{})).asVec3());
            EXPECT_EQ(p.hitPoints(), bag.get("MACurHitPoints", Variant::makeInt32(1)).asInt32());
            EXPECT_EQ(p.index(), defaults.index()) << "listed only when activated";
            EXPECT_TRUE(p.isLocal());
        } else if (e->isExactly(classId("MAInput"))) {
            ++pads;
            const auto& in = static_cast<const MAInput&>(*e);
            EXPECT_EQ(in.cameraOnly(), bag.get("CameraController", Variant::makeInt32(0)).asInt32() != 0);
            EXPECT_EQ(in.device(), 0) << "set when activated";
            ASSERT_NE(e->parent(), nullptr);
            EXPECT_TRUE(e->parent()->isExactly(classId("MAPlayer")));
            std::string error;
            EXPECT_TRUE(static_cast<MAInput*>(e)->validate(nullptr, error)) << error;
        }
    }
    // As many as the stream has records of the classes (one player and two
    // pads in the retail mission).
    int playerRecords = 0;
    int padRecords = 0;
    for (const auto& r : stream.entities) {
        playerRecords += r.classId == classId("MAPlayer") ? 1 : 0;
        padRecords += r.classId == classId("MAInput") ? 1 : 0;
    }
    EXPECT_EQ(players, playerRecords);
    EXPECT_EQ(pads, padRecords);
    EXPECT_GE(players, 1);
    EXPECT_GE(pads, 1);

    // The settings are the global library's: the child of its root that
    // GameOptions finds by class name (MA 0x000e54a0).
    const moe::EntityStream globalStream = readStream(*files, "\\Templates\\GlobalEntities.wdf");
    std::vector<MoeEntity*> globals;
    for (MoeEntity* e = global.library()->head(); e; e = e->next())
        globals.push_back(e);
    ASSERT_EQ(globals.size(), globalStream.entities.size());
    for (std::size_t i = 0; i < globals.size(); ++i) {
        if (!globals[i]->isExactly(classId("MechAssaultSettings")))
            continue;
        ++settings;
        const moe::PropertyBag bag = globalStream.entities[i].makeBag();
        const auto& s = static_cast<const MechAssaultSettings&>(*globals[i]);
        EXPECT_EQ(s.mechLives(), bag.get("MechLives", Variant::makeInt32(3)).asInt32());
        EXPECT_EQ(s.respawnSpot(), bag.get("RespawnSpot", Variant::makeInt32(1)).asInt32() != 0);
        EXPECT_EQ(s.reloadMission(), bag.get("ReloadMsn", Variant::makeInt32(0)).asInt32() != 0);
        EXPECT_EQ(global.library()->root()->findChildByClassName("MechAssaultSettings"), globals[i]);
    }
    EXPECT_EQ(settings, 1);
}
