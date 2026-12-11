// The App object and the process around it (MA 0x00012aa0 App::App, MA
// 0x00015140 App::HandleMessage, MA 0x000117f0 App::SetFlag48, MA 0x000116f0
// App::ActivateEntityCB, MA 0x00011520 main with the static initialisers, the
// relaunch, the debug options menu's classes, the controller picture).
#include "AppTestSupport.h"
#include "core/Random.h"
#include "engine/core/Memory.h"
#include "engine/movie/MovieManager.h"
#include "game/app/AppSingletons.h"
#include "game/app/DebugOpt.h"
#include "game/app/GameMain.h"
#include "game/camera/CameraManager.h"
#include "game/frontend/FrontEnd.h"
#include "game/frontend/MAFrontEndManager.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/gui/ControllerMonitor.h"
#include "game/mission/actions/MAActionNationWin.h"
#include "game/mission/triggers/MATriggerTimer.h"
#include "game/player/GameOptions.h"
#include "game/world/MAGameState.h"
#include "game/world/environment/MAEnvironment.h"
#include "input/InputLayer.h"

#include <bit>
#include <cstdint>
#include <vector>

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;

namespace {

class AppObject : public AppTest {};

// A host without a window: the renderer cannot be made.
class NoWindowHost final : public AppHost {
public:
    render::Device* rhi() override { return nullptr; }
    double frameClockNow() override { return 0.0; }
    void pictureOutsideDrawFrame() override { ++pictures; }
    void sleepMs(std::uint32_t) override {}
    int pictures = 0;
};

// An entity recording PreActivate and Activate.
class ActivatingEntity : public engine::MoeEntity {
public:
    explicit ActivatingEntity(bool works) : m_works(works) {}
    bool preActivate() override {
        steps.push_back("pre");
        return true;
    }
    bool activate() override {
        steps.push_back("activate");
        return m_works;
    }
    std::vector<std::string> steps;

private:
    bool m_works;
};

} // namespace

// App::App: vsync and the HUD flag on, an MAGame, no menus, no camera, no
// debug camera.
TEST_F(AppObject, ConstructorDefaults) {
    App app;
    EXPECT_TRUE(app.vsync());
    EXPECT_TRUE(app.drawHud());
    ASSERT_NE(app.game(), nullptr);
    EXPECT_EQ(Game::instance(), app.game());
    EXPECT_EQ(app.menus(), nullptr);
    EXPECT_EQ(app.camera(), nullptr);
    EXPECT_FALSE(app.debugCamera());
    EXPECT_EQ(app.loadMemory(), 0);
    EXPECT_EQ(app.phase(), App::Phase::NotStarted);
    EXPECT_EQ(engine::AppBase::instance(), &app);
}

// Slots 6 and 7: SetFlag48 answers the old value.
TEST_F(AppObject, DrawHudFlag) {
    App app;
    EXPECT_TRUE(app.setDrawHud(false));
    EXPECT_FALSE(app.drawHud());
    EXPECT_FALSE(app.setDrawHud(true));
    EXPECT_TRUE(app.drawHud());
}

// HandleMessage answers 1 whatever the message; message 2 with no message
// does nothing.
TEST_F(AppObject, HandleMessageAnswersOne) {
    App app;
    app.setMenus(std::make_unique<engine::GoGuiManager>());
    EXPECT_EQ(app.handleMessage(0, 1, 2), 1u);
    EXPECT_EQ(app.handleMessage(1, 0, 0), 1u);
    EXPECT_EQ(app.handleMessage(2, 0, 0), 1u);
    EXPECT_EQ(app.handleMessage(7, 0, 0), 1u);
    EXPECT_EQ(app.handleMessage2(nullptr), 0u);
}

// ActivateEntityCB: PreActivate, then Activate, which enables the entity's
// Execute when it works; always true.
TEST_F(AppObject, ActivateEntityCB) {
    ActivatingEntity works(true);
    EXPECT_TRUE(App::activateEntityCB(works));
    EXPECT_EQ(works.steps, (std::vector<std::string>{"pre", "activate"}));
    EXPECT_TRUE(works.isExecuteEnabled());
    ActivatingEntity fails(false);
    EXPECT_TRUE(App::activateEntityCB(fails));
    EXPECT_FALSE(fails.isExecuteEnabled());
}

// The static initialiser of slot 3 makes the App only for a host (tools and
// tests that register the classes make none).
TEST_F(AppObject, StaticInitialiserMakesTheAppForAHost) {
    EXPECT_EQ(App::instance(), nullptr);
    NoWindowHost host;
    App::setHost(&host);
    registerAll(engine::registry());
    EXPECT_NE(App::instance(), nullptr);
    App::destroyInstance();
    App::setHost(nullptr);
}

// main: the static initialisers make the App; App::Init fails without a
// window (Renderer::Init has no device), which leaves main's blue screen.
TEST_F(AppObject, MainWithoutAWindowFailsInit) {
    NoWindowHost host;
    {
        GameMain main(host);
        EXPECT_FALSE(main.booted());
        main.gameFrame(1.0, false);
        EXPECT_TRUE(main.booted());
        EXPECT_TRUE(main.initFailed());
        EXPECT_NE(App::instance(), nullptr);
        main.drawFrame(1.0f);
    }
    EXPECT_EQ(App::instance(), nullptr);
    EXPECT_EQ(App::host(), nullptr);
}

// XLaunchNewImage never returns: the first relaunch requested counts.
TEST_F(AppObject, FirstRelaunchRequestWins) {
    EXPECT_FALSE(launch::relaunchRequested());
    launch::requestRelaunch(std::vector<std::byte>{std::byte{1}});
    launch::requestRelaunch(std::nullopt);
    EXPECT_TRUE(launch::relaunchRequested());
    const auto data = launch::takeRelaunch();
    ASSERT_TRUE(data.has_value());
    EXPECT_EQ(data->size(), 1u);
    EXPECT_FALSE(launch::relaunchRequested());
}

// The command line is the store's "cmd" entry.
TEST_F(AppObject, CommandLineFollowsTheStore) {
    launch::store().setString("cmd", "-timelimit:90 -aa");
    float limit = 0.0f;
    EXPECT_EQ(launch::commandLine().get(false, false, "timelimit:%f", &limit), 2);
    EXPECT_EQ(limit, 90.0f);
    EXPECT_EQ(launch::commandLine().get(false, false, "aa"), 1);
    launch::store().remove("cmd");
    EXPECT_EQ(launch::commandLine().get(false, false, "aa"), 0);
}

// The debug options menu's classes (slots 1 and 2): made by class id, their
// three words zero, DebugOptOption a kind of DebugOptMenu.
TEST_F(AppObject, DebugOptionClasses) {
    const auto makeMenu = engine::registry().runtimeFactory(engine::classId("DebugOptMenu"));
    const auto makeOption = engine::registry().runtimeFactory(engine::classId("DebugOptOption"));
    ASSERT_NE(makeMenu, nullptr);
    ASSERT_NE(makeOption, nullptr);
    const auto menu = makeMenu();
    const auto option = makeOption();
    EXPECT_EQ(menu->className(), "DebugOptMenu");
    EXPECT_EQ(option->className(), "DebugOptOption");
    EXPECT_EQ(option->classId(), engine::classId("DebugOptOption"));
    EXPECT_TRUE(option->isKindOf(engine::classId("DebugOptMenu")));
    EXPECT_FALSE(menu->isKindOf(engine::classId("DebugOptOption")));
    const auto* m = static_cast<const DebugOptMenu*>(menu.get());
    EXPECT_EQ(m->word8(), 0u);
    EXPECT_EQ(m->wordC(), 0u);
    EXPECT_EQ(m->word10(), 0u);
}

// The controller picture (slot 4): not loaded at first; without the texture
// Load fails (the renderer's texture manager is not ported yet).
TEST_F(AppObject, ControllerPicture) {
    ControllerPicture::construct();
    ControllerPicture& picture = ControllerPicture::instance();
    EXPECT_FALSE(picture.loaded());
    EXPECT_FALSE(picture.load("Sprites\\Load\\controller_config.tif"));
    EXPECT_FALSE(picture.loaded());
    EXPECT_TRUE(picture.draw(nullptr));
    EXPECT_TRUE(picture.shutdown());
}

// MA 0x00011380 App::AccountModuleMemory: a "Modules" heap.
TEST_F(AppObject, AccountModuleMemoryMakesTheModulesHeap) {
    GameMain::accountModuleMemory();
    engine::mem::Heap* heap = nullptr;
    EXPECT_TRUE(engine::mem::findHeap("Modules", &heap));
}

// App::midFrameClock: FrameClock::Now as Timer::Tick reads it in the middle of
// a game frame (EnterFrontEnd, a modal dialog's own frames, the entity error
// screen): the host's clock live, and the recording's while one plays back
// (the modal dialog and the error screen read the steady clock instead before
// the drift review).
TEST_F(AppObject, MidFrameClockIsTheHostsOrTheRecordings) {
    NoWindowHost host;
    App::setHost(&host);
    EXPECT_EQ(App::midFrameClock(), 0.0); // no input layer: the host's
    input::PortStates none{};
    input::InputLayer layer;
    layer.pad().setSource(&none);
    World::setInputLayer(&layer);
    EXPECT_EQ(App::midFrameClock(), 0.0); // live
    std::vector<std::byte> stream;
    const auto bits = std::bit_cast<std::uint64_t>(7.5) | 20u; // a frame's clock, low dword at least 20
    for (int i = 0; i < 8; ++i)
        stream.push_back(static_cast<std::byte>((bits >> (8 * i)) & 0xffu));
    layer.recorder().startPlayback(stream);
    EXPECT_EQ(App::midFrameClock(), std::bit_cast<double>(bits));
    World::setInputLayer(nullptr);
    App::setHost(nullptr);
}

// The soft relaunch's teardown (OpenMA; the original's process ends at
// XLaunchNewImage) leaves the process globals as a new process finds them:
// the session's managers gone, the front end's first start to come, the
// session's game-ms times, the HUD timer, the winner and the rain cleared,
// the C runtime's rand() at 1. (The renderer's objects are checked on the
// retail data, test_retail_relaunch.cpp.)
TEST_F(AppObject, TeardownLeavesTheProcessAsANewOne) {
    NoWindowHost host;
    {
        GameMain main(host);
        main.gameFrame(1.0, false); // App::Init fails without a window, after GameOptions::Get
        ASSERT_TRUE(main.booted());
        GameOptions::get().setMissionEndRequest(3);
        (void)MAGameState::get();
        (void)CameraManager::get();
        MAFrontEndManager::setStartedOnce(true);
        MAGoGuiDispatch::setMenuDevice(2);
        MAGoGuiDispatch::setLastInputTime(31177);
        MATriggerTimer::setHudTimeLeft(12.0f);
        MAActionNationWin::setWinningNation(3);
        ControllerMonitor::setNetworkCheck(true);
        frontend::setModalOwnFrames(true);
        crtRand().seed(77);
    } // the teardown
    EXPECT_EQ(World::instance(), nullptr);
    EXPECT_EQ(MAGameState::instance(), nullptr);
    EXPECT_EQ(CameraManager::instance(), nullptr);
    EXPECT_EQ(engine::MovieManager::current(), nullptr);
    EXPECT_FALSE(MAFrontEndManager::startedOnce());
    EXPECT_EQ(MAGoGuiDispatch::menuDevice(), 0);
    EXPECT_EQ(MAGoGuiDispatch::lastInputTime(), 0u);
    EXPECT_EQ(MATriggerTimer::hudTimeLeft(), MATriggerTimer::kNoHudTime);
    EXPECT_EQ(MAActionNationWin::winningNation(), 0);
    EXPECT_FALSE(ControllerMonitor::networkCheck());
    EXPECT_FALSE(MAEnvironment::rainEffect());
    EXPECT_FALSE(MAEnvironment::precipEnabledGlobal());
    EXPECT_TRUE(MAEnvironment::mechDarken());
    EXPECT_EQ(crtRand().state(), 1u);
    // A new GameOptions: none of the session's choices.
    EXPECT_EQ(GameOptions::get().missionEndRequest(), 0);
    GameOptions::destroy();
}
