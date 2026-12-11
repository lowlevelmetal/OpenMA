// Unit G01 on the retail data with a renderer (a hidden window): the soft
// relaunch (GameMain::relaunch and GameMain::teardown, OpenMA's stand-in for
// XLaunchNewImage) must leave the process as a new one finds it. The original
// ends its process at every relaunch, so its globals start again from the
// executable's image; OpenMA's teardown destroys the World and the renderer,
// and every process global that held one of their objects has to let go of
// it. Before it did, the next boot's loading screen drew with the sprite
// batcher's freed meshes (Sprite2DMgr::DrawRect), the next level's first
// light glow AddRef'd a freed shader and PlayerList::ResetLives read the
// destroyed World's settings entity through GameOptions.
//
// Mission01 is booted from the command line (TryDirectMissionLaunch), its
// session run for some game frames, then relaunched as the pause menu's
// Restart Mission does (MAFrontEnd::RelaunchXbe, MA 0x00081810, with the
// launch data), booted again and run again: right after the relaunch the
// process globals are fresh, and the second session's game frames are the
// first's (every entity, every scene node, the random streams).
#include "AppTestSupport.h"
#include "TestData.h"
#include "audio/Mixer.h"
#include "core/Random.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/GameTimer.h"
#include "engine/movie/MovieManager.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/LightGlow.h"
#include "engine/scene/Object3D.h"
#include "engine/sprite/RenderHelper.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/app/AppHost.h"
#include "game/app/FrameLog.h"
#include "game/app/GameMain.h"
#include "game/camera/CameraManager.h"
#include "game/frontend/FrontEnd.h"
#include "game/fx/DecalMgr.h"
#include "game/player/GameOptions.h"
#include "game/world/GameRandom.h"
#include "game/world/MAGameState.h"
#include "input/InputLayer.h"
#include "platform/Platform.h"
#include "render/Renderer.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "xgfx/Xbe.h"

#include <SDL3/SDL_hints.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;

namespace {

constexpr double kStep = 1001.0 / 30000.0;
constexpr double kFirstClock = 1.0;
// Game frames compared once each session is running (Basic Controls up,
// the AI and the effects at work behind it).
constexpr int kSessionFrames = 150;
// A bound on the game frames a boot takes to reach its session.
constexpr int kBootFrames = 200;

std::shared_ptr<const xgfx::XbeImage> gameXbe() {
    const auto* disc = ma::test::gameData();
    const auto* source = ma::test::gameSource();
    if (!disc || !source || source->identityFile.empty())
        return nullptr;
    auto bytes = disc->readAll(source->identityFile);
    if (!bytes)
        return nullptr;
    auto xbe = xgfx::XbeImage::parse(std::move(*bytes));
    return xbe ? std::make_shared<const xgfx::XbeImage>(std::move(*xbe)) : nullptr;
}

// The application around GameMain as app::GameScreen is, without its window
// loop: the RHI frame is open while the game runs, a picture presented outside
// the drawn frames ends it and begins the next, and the relaunch unmounts the
// file layer's archives. The game frames' clock starts again at the relaunch,
// as a new process's would.
class HiddenWindowHost final : public AppHost {
public:
    HiddenWindowHost(render::Device& device, vfs::FileManager& files) : m_device(device), m_files(files) {}

    render::Device* rhi() override { return &m_device; }
    double frameClockNow() override { return clock; }
    void pictureOutsideDrawFrame() override {
        if (!m_inFrame)
            return;
        endFrame();
        beginFrame();
    }
    void sleepMs(std::uint32_t) override {}
    void processRestarting() override {
        m_files.unmountAll();
        clock = kFirstClock - kStep; // the next game frame's is the first one's
        ++restarts;
    }

    void beginFrame() { m_inFrame = m_device.beginFrame(); }
    void endFrame() {
        if (!m_inFrame)
            return;
        m_device.beginOverlay({0, 0, 0, 1});
        m_device.endOverlay();
        m_device.endFrame();
        m_inFrame = false;
    }

    double clock = kFirstClock;
    int restarts = 0;

private:
    render::Device& m_device;
    vfs::FileManager& m_files;
    bool m_inFrame = false;
};

// The process around the game as the application makes it: the executable,
// a hidden window and its RHI device, the file layer (the game mounts its own
// archives), an input layer without pads and a mixer without an output
// (nothing plays in real time).
class RetailRelaunch : public AppTest {
protected:
    // False (with the reason in `skip`) when the platform or neither backend
    // can be made.
    bool openWindow(std::string* skip) {
        auto xbe = gameXbe();
        if (xbe == nullptr) {
            *skip = "the game source's executable does not read";
            return false;
        }
        engine::setGameExecutable(xbe);
        SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE);
        SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
        std::string error;
        platform::InitOptions init;
        init.gamepad = false;
        if (!platform::init(init, &error)) {
            *skip = "no platform: " + error;
            return false;
        }
        m_platform = true;
        for (const render::Backend backend : {render::Backend::Vulkan, render::Backend::OpenGL}) {
            render::RendererConfig config;
            config.settings.backend = backend;
            config.settings.windowMode = platform::WindowMode::Windowed;
            config.settings.windowWidth = 640;
            config.settings.windowHeight = 480;
            config.settings.msaa = 1;
            config.settings.renderScale = 1.0f;
            config.settings.vsync = render::VsyncMode::Off;
            config.hiddenWindow = true;
            m_rhi = render::createRenderer(config, &error);
            if (m_rhi.has_value() && m_rhi->device->backend() == backend)
                break;
            m_rhi.reset();
        }
        if (!m_rhi.has_value()) {
            *skip = "neither backend is available";
            return false;
        }
        vfs::GameSource source = *ma::test::gameSource();
        m_files = vfs::mountPackages(source, {}, false, &error);
        if (!m_files) {
            *skip = "the game data does not mount: " + error;
            return false;
        }
        World::setFileManager(m_files.get());
        World::setInputLayer(&m_input);
        World::setSoundOutput(std::make_shared<audio::Mixer>());
        // A new process: the C runtime's rand() at 1, the game RNG's seed
        // fixed (GetTickCount's in the original; OPENMA_DEBUG_SEED's in the
        // app).
        crtRand().seed(1);
        engine::statics::randomA() = MTRandom();
        engine::statics::randomB() = MTRandom();
        GameRandom::setSeedOverride(1234u);
        return true;
    }

    void TearDown() override {
        World::setFileManager(nullptr);
        World::setInputLayer(nullptr);
        World::setSoundOutput(nullptr);
        GameRandom::setSeedOverride(std::nullopt);
        engine::RenderStateCache::destroyInstance();
        m_files.reset();
        m_rhi.reset();
        if (m_platform)
            platform::shutdown();
        engine::gameTimer().reset(0.0);
        engine::setGameExecutable(nullptr);
        AppTest::TearDown();
    }

    std::optional<render::Renderer> m_rhi;
    std::unique_ptr<vfs::FileManager> m_files;
    input::InputLayer m_input;
    bool m_platform = false;
};

// One game frame and its drawn frame, inside an RHI frame.
void step(GameMain& main, HiddenWindowHost& host) {
    host.beginFrame();
    main.gameFrame(host.clock, false);
    main.drawFrame(1.0f);
    host.endFrame();
    host.clock += kStep;
}

// Game frames until the App runs its session, then kSessionFrames more; the
// state after each of those.
std::vector<frame_log::GameFrameState> runSession(GameMain& main, HiddenWindowHost& host) {
    std::vector<frame_log::GameFrameState> states;
    int boot = 0;
    for (; boot < kBootFrames; ++boot) {
        step(main, host);
        const App* app = App::instance();
        if (main.initFailed() || (app != nullptr && app->phase() == App::Phase::Session))
            break;
    }
    EXPECT_FALSE(main.initFailed());
    EXPECT_LT(boot, kBootFrames) << "the session did not start";
    if (main.initFailed() || boot == kBootFrames)
        return states;
    for (int i = 0; i < kSessionFrames; ++i) {
        step(main, host);
        states.push_back(frame_log::captureGameFrame());
    }
    return states;
}

// The process globals right after the relaunch's boot (App::Init has run,
// App::Run has only set its first phase): nothing of the World and renderer
// the teardown destroyed.
void expectFreshProcess() {
    engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::current();
    ASSERT_NE(renderer, nullptr);
    // App::InitRenderer's attaches (MA 0x00048bf0, 0x0004ae80) were first
    // ones: they filled the pools from the new renderer. The sprite batcher's
    // second is SceneMgr::Init's (MA 0x0004be50, World::InitScene in
    // Game::Init); the old App's made a third.
    engine::Sprite2DMgr* batch = engine::Sprite2DMgr::current();
    ASSERT_NE(batch, nullptr);
    EXPECT_EQ(batch->attachCount(), 2);
    EXPECT_EQ(batch->renderer(), renderer) << "the sprite batcher kept the destroyed renderer";
    engine::RenderHelper* helper = engine::RenderHelper::current();
    ASSERT_NE(helper, nullptr);
    EXPECT_EQ(helper->attachCount(), 1);
    EXPECT_EQ(helper->renderer(), renderer) << "the debug-shape helper kept the destroyed renderer";
    // The shared resources of the light glows and the Object3Ds are made by
    // the next level's first ones.
    EXPECT_EQ(engine::LightGlow::sharedQuad(), nullptr);
    EXPECT_EQ(engine::LightGlow::sharedShader(), nullptr);
    EXPECT_EQ(engine::Object3D::shadowVolumeShader(), nullptr);
    EXPECT_EQ(engine::Object3D::lightmapPassShader(), nullptr);
    EXPECT_EQ(engine::Object3D::projectedShadowMaterial(), nullptr);
    EXPECT_EQ(engine::Object3D::shadowVolumeMaterial(), nullptr);
    // GameOptions is a new one: its settings entity is looked for again
    // once the global libraries load (expectSettingsOfThisWorld).
    EXPECT_EQ(GameOptions::get().missionEndRequest(), 0);
    // The movie manager Game::Init asked for has the new sound manager.
    ASSERT_NE(engine::MovieManager::current(), nullptr);
    EXPECT_EQ(engine::MovieManager::current()->soundMgr(), World::get().soundMgr());
    // The session's managers went with it.
    EXPECT_EQ(DecalMgr::instance(), nullptr);
    EXPECT_EQ(MAGameState::instance(), nullptr);
    EXPECT_EQ(CameraManager::instance(), nullptr);
    EXPECT_EQ(frontend::modalFrameHook(), nullptr);
}

// GameOptions' settings entity (MA 0x000e54a0, found once and kept) is the
// running World's: PlayerList::ResetLives (MA 0x000d2cd0) read the
// destroyed World's at the relaunched session's start.
void expectSettingsOfThisWorld() {
    World& world = World::get();
    ASSERT_NE(world.globalLibrary(), nullptr);
    ASSERT_NE(world.globalLibrary()->root(), nullptr);
    engine::MoeEntity* settings = world.globalLibrary()->root()->findChildByClassName("MechAssaultSettings");
    ASSERT_NE(settings, nullptr);
    EXPECT_EQ(GameOptions::get().settingsEntity(), settings);
}

} // namespace

TEST_F(RetailRelaunch, RelaunchedMission01StartsAsAFreshProcess) {
    MA_REQUIRE_GAME_DATA();
    std::string skip;
    if (!openWindow(&skip))
        GTEST_SKIP() << skip;
    launch::store().setString("cmd", "-m:\"Mission01\"");

    std::vector<frame_log::GameFrameState> first;
    std::vector<frame_log::GameFrameState> second;
    {
        HiddenWindowHost host(*m_rhi->device, *m_files);
        GameMain main(host);
        first = runSession(main, host);
        ASSERT_EQ(first.size(), static_cast<std::size_t>(kSessionFrames));
        EXPECT_GT(first.back().entityCount, 100u) << "Mission01's entities";
        expectSettingsOfThisWorld();

        // Restart Mission: RelaunchXbe("") with the store (its "cmd" kept),
        // done by GameMain at the end of the game frame.
        frontend::relaunchXbe("");
        step(main, host);
        ASSERT_EQ(main.relaunches(), 1u);
        ASSERT_EQ(host.restarts, 1);
        expectFreshProcess();
        // A process still holding the old objects would draw the next load
        // with them: stop here.
        if (HasFailure())
            return;

        second = runSession(main, host);
        expectSettingsOfThisWorld();
    } // GameMain's end: the second session's teardown
    EXPECT_EQ(World::instance(), nullptr);
    EXPECT_EQ(engine::Sprite2DMgr::current(), nullptr);
    EXPECT_EQ(engine::RenderHelper::current(), nullptr);
    EXPECT_EQ(engine::mgD3DRenderer::current(), nullptr);

    ASSERT_EQ(second.size(), first.size());
    for (std::size_t i = 0; i < first.size(); ++i)
        ASSERT_EQ(second[i], first[i])
            << "session game frame " << i + 1 << ": the first boot's " << first[i].describe()
            << ", the relaunched one's " << second[i].describe();
}

// The front end of a relaunched boot starts as a new process's does
// (MA 0x000813f0 MAFrontEndManager::Start, once per process: 0x00383855):
// with the screen the launch data's "menu_start" names, which it removes.
// RelaunchXbe keeps a "menu_start" already in the store (the campaign's
// MACampaignManager, which goes on with the campaign after a mission) and
// otherwise stores MAMenuMain. Before the relaunch reset the byte, the next
// boot went straight to MAMenuMain and left "menu_start" in the store.
TEST_F(RetailRelaunch, RelaunchedFrontEndStartsWithTheLaunchDataScreen) {
    MA_REQUIRE_GAME_DATA();
    std::string skip;
    if (!openWindow(&skip))
        GTEST_SKIP() << skip;
    HiddenWindowHost host(*m_rhi->device, *m_files);
    GameMain main(host);
    const auto frontEndScreen = [&]() -> engine::GoGuiDispatch* {
        for (int i = 0; i < kBootFrames; ++i) {
            step(main, host);
            const App* app = App::instance();
            if (main.initFailed() || app == nullptr)
                return nullptr;
            if (app->phase() == App::Phase::FrontEnd && app->menus() != nullptr &&
                app->menus()->current() != nullptr)
                return app->menus()->current();
        }
        return nullptr;
    };
    engine::GoGuiDispatch* title = frontEndScreen();
    ASSERT_NE(title, nullptr) << "the front end did not start";
    EXPECT_EQ(title->classId(), engine::classId("MAMenuTitle"));

    // A screen other than the main menu, as the campaign's MACampaignManager
    // is (that one goes on to load the campaign's next mission).
    const std::uint32_t options = engine::classId("MAMenuOptions");
    std::vector<std::byte> start(4);
    for (std::size_t b = 0; b < 4; ++b)
        start[b] = static_cast<std::byte>((options >> (8 * b)) & 0xffu);
    launch::store().set("menu_start", start);
    frontend::relaunchXbe("");
    step(main, host);
    ASSERT_EQ(main.relaunches(), 1u);
    engine::GoGuiDispatch* screen = frontEndScreen();
    ASSERT_NE(screen, nullptr) << "the relaunched front end did not start";
    EXPECT_EQ(screen->classId(), options) << "the relaunched front end opened " << screen->className();
    EXPECT_FALSE(launch::store().has("menu_start"));
}
