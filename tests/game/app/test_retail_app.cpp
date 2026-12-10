// The App on the retail disc: App::LoadLevel (MA 0x00015190) with the loading
// screen's hooks over Mission01's activation, then GameSession::Frame (MA
// 0x000148f0) game frames on the cadence. Until the menus, the text manager
// and the game options are ported (G32, E06, G03), App::Init cannot run and
// the mission to load cannot be chosen through GameOptions, so the test loads
// the level file as Game::LoadLevelFile (which the front end's end calls)
// and runs the session from there.
#include "AppTestSupport.h"
#include "TestData.h"
#include "engine/core/GameTimer.h"
#include "game/app/LoadingScreen.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;

namespace {

class RetailApp : public AppTest {
protected:
    void TearDown() override {
        World::setFileManager(nullptr);
        AppTest::TearDown();
    }
};

constexpr double kStep = 1001.0 / 30000.0;

} // namespace

TEST_F(RetailApp, Mission01LoadsAndRunsSessionFrames) {
    MA_REQUIRE_GAME_DATA();
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    auto files = vfs::mountPackages(source, vfs::bootPackagePaths(), false, &error);
    ASSERT_TRUE(files) << error;
    World::setFileManager(files.get());
    World& world = World::get();
    ASSERT_TRUE(world.initFileCache(nullptr));
    ASSERT_TRUE(world.mountCoreArchives(files.get()));
    ASSERT_TRUE(world.loadGlobalLibraries());

    App app;
    app.setMenus(std::make_unique<engine::GoGuiManager>());
    ASSERT_TRUE(app.game()->loadLevelFile("\\Missions\\Mission01.wdf"));
    EXPECT_TRUE(app.loadLevel());
    EXPECT_EQ(LoadingScreen::current(), nullptr); // deleted at the end of the load
    ASSERT_NE(app.game()->library()->root(), nullptr);

    // A second of game frames: the game time advances by the console's
    // steps, the World counts the frames, the session goes on.
    app.setPhase(App::Phase::Session);
    const std::uint32_t frames = game_state::frameCounter();
    double t = 100.0;
    for (int i = 0; i < 30; ++i, t += kStep)
        app.gameFrame(t, false);
    EXPECT_EQ(app.phase(), App::Phase::Session);
    EXPECT_EQ(game_state::frameCounter(), frames + 30);
    // The first tick has no earlier reading; then 29 steps of 33 ms (the
    // sum of the steps' seconds truncated to ms: 29 * 1001/30000 s).
    EXPECT_EQ(engine::gameTimer().gameTimeMs(), 967u);
    EXPECT_EQ(engine::gameTimer().frameDtMs(), 33u);
    app.drawFrame(0.5f);
    EXPECT_TRUE(app.game()->reset());
}
