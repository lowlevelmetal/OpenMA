// Unit G40 on the retail disc (docs/parity/G40-d1net.md): a multiplayer
// level's players come from the session, not from the level file. DES_RiverCity
// holds no MAPlayer; set up as a local game of pad 1 (what the split-screen
// menus leave, and the direct launch's OPENMA_DEBUG_NET_LOCAL), CD1Net makes
// the player with its camera, its input and its 'Mech before the level's
// activation (MA 0x001b3090, 0x001b2cc0), places the 'Mech at a start point
// after it (MA 0x001b2a90), and the player's camera takes slot 1. Without
// the set-up (the original's direct launch) the level has no player, which
// is the black screen a direct launch of a multiplayer level showed.
#include "../app/AppTestSupport.h"
#include "TestData.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACamera.h"
#include "game/entity/Nation.h"
#include "game/mission/MALevelStart.h"
#include "game/net/CD1Net.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/world/EntityAccess.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"

#include <string>

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;
using engine::MoeEntity;

namespace {

constexpr const char* kLevel = "\\Multiplay\\DES_RiverCity.wdf";
constexpr std::uint32_t kSeed = 0x2468;

class RetailNet : public AppTest {
protected:
    void SetUp() override {
        AppTest::SetUp();
        CD1Net::destroy();
        CameraManager::destroy();
        PlayerList::clear();
        MALevelStart::spawnPoints().clear();
    }
    void TearDown() override {
        GameOptions::get().setMultiplayer(false);
        GameOptions::get().setString00("");
        GameOptions::get().setGame(nullptr); // the App's game is gone
        CD1Net::destroy();
        CameraManager::destroy();
        PlayerList::clear();
        MALevelStart::spawnPoints().clear();
        World::setFileManager(nullptr);
        AppTest::TearDown();
    }

    // The boot's archives and the global libraries, and the App with the
    // multiplayer level file loaded (Game::LoadLevelFile, which the front
    // end's end calls) and its mission table (App::EnterFrontEnd).
    bool boot(std::unique_ptr<vfs::FileManager>& files, App& app) {
        vfs::GameSource source = *ma::test::gameSource();
        std::string error;
        files = vfs::mountPackages(source, vfs::bootPackagePaths(), false, &error);
        EXPECT_TRUE(files) << error;
        if (!files)
            return false;
        World::setFileManager(files.get());
        World& world = World::get();
        if (!world.initFileCache(nullptr) || !world.mountCoreArchives(files.get()) ||
            !world.loadGlobalLibraries())
            return false;
        world.loadMpMissionTable();
        app.setMenus(std::make_unique<engine::GoGuiManager>());
        GameOptions::get().setMultiplayer(true);
        GameOptions::get().setString00(kLevel);
        return app.game()->loadLevelFile(kLevel);
    }
};

MoeEntity* childOfClass(MoeEntity& parent, const char* className) {
    for (MoeEntity* c = parent.child(); c != nullptr; c = c->sibling())
        if (c->isKindOf(engine::classId(className)))
            return c;
    return nullptr;
}

} // namespace

TEST_F(RetailNet, DirectLaunchWithoutASessionHasNoPlayer) {
    MA_REQUIRE_GAME_DATA();
    std::unique_ptr<vfs::FileManager> files;
    App app;
    ASSERT_TRUE(boot(files, app));
    CD1Net& net = CD1Net::get();
    EXPECT_EQ(net.mode(), CD1Net::kSystemLink);
    EXPECT_TRUE(net.createPlayers());
    EXPECT_TRUE(app.loadLevel());
    EXPECT_FALSE(MALevelStart::spawnPoints().empty()) << "the level has start points";
    EXPECT_TRUE(PlayerList::players().empty()) << "and no player of its own";
    EXPECT_TRUE(app.game()->reset());
}

TEST_F(RetailNet, LocalGameMakesAndPlacesThePlayer) {
    MA_REQUIRE_GAME_DATA();
    std::unique_ptr<vfs::FileManager> files;
    App app;
    ASSERT_TRUE(boot(files, app));
    CD1Net& net = CD1Net::get();
    CD1Net::setTickCountOverride(kSeed);
    net.setUpLocalGame(1, kLevel);
    EXPECT_EQ(net.mode(), CD1Net::kLocal);
    EXPECT_EQ(net.gameType(), 10) << "FFADeathmatch, from MissionEntryTable.ini";
    EXPECT_EQ(net.slot(0), 0);
    EXPECT_EQ(net.slot(1), -1);
    EXPECT_EQ(net.randomSeed(), kSeed);
    const std::uint32_t mech = net.portMech(0);
    EXPECT_NE(mech, 0u) << "the mission's first allowed 'Mech";
    EXPECT_EQ(mech, World::firstAllowedMech(0));

    // Before the level's activation: the player, its camera, its input and
    // its 'Mech under the level's MATerrain.
    ASSERT_TRUE(net.createPlayers());
    engine::MoeEntityLibrary* lib = app.game()->library();
    MoeEntity* terrain = lib->findFirstOfClass(*lib->root(), engine::classId("MATerrain"));
    ASSERT_NE(terrain, nullptr);
    MoeEntity* made = lib->findFirstOfClass(*lib->root(), engine::classId("MAPlayer"));
    ASSERT_NE(made, nullptr);
    EXPECT_EQ(made->parent(), terrain);
    EXPECT_EQ(made->description(), "undef");

    EXPECT_TRUE(app.loadLevel());
    ASSERT_EQ(PlayerList::players().size(), 1u);
    MAPlayer* player = PlayerList::players()[0];
    EXPECT_EQ(player, made);
    EXPECT_EQ(player->name(), u"undef");
    EXPECT_TRUE(player->isLocal());
    EXPECT_EQ(player->port(), 0);
    EXPECT_EQ(player->netId(), 0);
    EXPECT_EQ(player->netKey(), 1) << "global id 0, port 0 + 1";
    EXPECT_TRUE(player->canBeIt());
    EXPECT_EQ(player->nation(), nation::fromTeamIndex(0)) << "free for all: the port's team";
    EXPECT_EQ(player->loadoutTemplate(), mech);
    EXPECT_EQ(CD1Net::findPlayerByNetKey(1), player);

    MoeEntity* camera = childOfClass(*player, "MACamera");
    ASSERT_NE(camera, nullptr);
    EXPECT_EQ(camera->description(), "undef's Camera");
    EXPECT_TRUE(static_cast<MACamera*>(camera)->isDefaultCamera());
    MoeEntity* input = childOfClass(*player, "MAInput");
    ASSERT_NE(input, nullptr);
    EXPECT_EQ(input->description(), "undef's Input");
    MoeEntity* vehicle = player->vehicle();
    ASSERT_NE(vehicle, nullptr);
    EXPECT_TRUE(vehicle->isExactly(engine::classId("MAMech")));
    EXPECT_EQ(vehicle->templateId(), mech);
    EXPECT_EQ(entity_access::nation(vehicle), player->nation());

    // After it: the 'Mech at its start point, half the point's random
    // distance along the angle 0 (+z), turned to the point's orientation.
    ASSERT_TRUE(net.placeStartingMechs());
    EXPECT_EQ(player->teamSpawnIndex(), static_cast<std::int32_t>(kSeed));
    const std::uint32_t startUid = CD1Net::pickStartPoint(kSeed, nation::toTeamIndex(player->nation()));
    MoeEntity* start = lib->findByUid(startUid, true);
    ASSERT_NE(start, nullptr);
    const Vec3 at = entity_access::dummyPosition(start);
    const auto radius = static_cast<float>(static_cast<X87>(MALevelStart::randomDistanceOf(start)) * 0.5f);
    const Vec3 expected{at.x, at.y, static_cast<float>(static_cast<X87>(at.z) + static_cast<X87>(radius))};
    EXPECT_EQ(player->position(), expected);
    EXPECT_EQ(entity_access::position(vehicle), expected);
    EXPECT_FLOAT_EQ(static_cast<float>(entity_access::heading(vehicle)),
                    static_cast<float>(static_cast<X87>(MALevelStart::orientationOf(start)) * 57.295776f));
    EXPECT_EQ(World::get().itPlayer(), -1);

    // The session's start: the player's camera in slot 1, which a direct
    // launch of the level used to leave empty (nothing drawn).
    CameraManager& cameras = CameraManager::get();
    cameras.initPlayerCameras();
    EXPECT_EQ(cameras.slot(1).activeUid, camera->uid());
    EXPECT_TRUE(app.game()->reset());
}
