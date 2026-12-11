// OpenMA's direct mouse aim on the retail data (docs/controls.md, "Direct
// mouse aim"), on a real renderer (a hidden window, so that the player's
// 'Mech has its model and torso): Mission01 loaded through App::LoadLevel
// (MA 0x00015190) with OpenMA's virtual controllers as the World's input
// layer and the mouse captured. Once the player's 'Mech takes its input,
// the mouse's counts turn its aim (the body's heading plus the torso's
// twist, which the chase camera follows) and its view (the camera's user
// pitch) by the degrees they ask for, the way the right stick turns them;
// and the game frames are the same whether a game frame's counts come in
// one drawn frame (the console's 29.97 pictures a second) or spread over
// several (144 a second). Skips without game data or a usable graphics
// backend.
#include "TestData.h"
#include "core/Random.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/GameClock.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiManager.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/mgD3DRenderer.h"
#include "game/app/App.h"
#include "game/app/AppTestSupport.h"
#include "game/app/FrameLog.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACameraThird.h"
#include "game/entity/MAEntity.h"
#include "game/mech/MAMech.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerController.h"
#include "game/world/GameRandom.h"
#include "game/world/World.h"
#include "input/Pads.h"
#include "platform/Platform.h"
#include "render/Renderer.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "xgfx/Xbe.h"

#include <SDL3/SDL_hints.h>
#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::MoeEntity;

namespace {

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

std::unique_ptr<vfs::FileManager> missionFiles() {
    vfs::GameSource source = *ma::test::gameSource();
    std::vector<std::string> packages = vfs::bootPackagePaths();
    packages.emplace_back("D:\\Mission01.mgf");
    std::string error;
    auto files = vfs::mountPackages(source, packages, false, &error);
    EXPECT_TRUE(files) << error;
    return files;
}

void eachEntity(MoeEntity& e, const std::function<void(MoeEntity&)>& fn) {
    fn(e);
    for (MoeEntity* c = e.child(); c; c = c->sibling())
        eachEntity(*c, fn);
}

// The player's aim: the 'Mech body's heading plus its torso's twist (what
// the chase camera follows), and the camera's user pitch.
struct Aim {
    double heading = 0.0;
    double pitch = 0.0;
};

std::optional<Aim> playerAim(App& app) {
    engine::MoeEntityLibrary* library = app.game()->library();
    auto* player = static_cast<MAPlayer*>(PlayerList::getPlayer(0, nullptr));
    if (player == nullptr || library == nullptr)
        return std::nullopt;
    auto* mech = dynamic_cast<MAMech*>(library->findInUidMap(player->vehicleUid()));
    auto* camera = dynamic_cast<MACameraThird*>(library->findByUid(player->cameraUid(), true));
    if (mech == nullptr || mech->physicsBody() == nullptr || camera == nullptr)
        return std::nullopt;
    return Aim{static_cast<double>(mech->physicsBody()->state().heading) + mech->torsoTwist(),
               static_cast<double>(camera->userPitch())};
}

// The player's 'Mech is driven by its own controller (not the stand-in
// before it was enabled), unfrozen, with its camera.
bool mechTakesInput() {
    const auto* player = static_cast<const MAPlayer*>(PlayerList::getPlayer(0, nullptr));
    return player != nullptr && player->controller() != nullptr && !player->frozen() &&
           player->cameraUid() != 0 &&
           std::string_view(player->controller()->behaviourName()) == "Default 'Mech Behavior";
}

double wrap180(double a) {
    while (a > 180.0)
        a -= 360.0;
    while (a <= -180.0)
        a += 360.0;
    return a;
}

class RetailMouseAim : public ma::game::test::AppTest {
protected:
    // The renderer, once per test; false when there is none.
    bool startRenderer() {
        m_xbe = gameXbe();
        if (!m_xbe)
            return false;
        engine::setGameExecutable(m_xbe);
        SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE);
        SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
        std::string error;
        platform::InitOptions init;
        init.gamepad = false;
        if (!platform::init(init, &error))
            return false;
        m_platform = true;
        for (const render::Backend backend : {render::Backend::Vulkan, render::Backend::OpenGL}) {
            render::RendererConfig config;
            config.settings.backend = backend;
            config.settings.windowMode = platform::WindowMode::Windowed;
            config.settings.windowWidth = 320;
            config.settings.windowHeight = 240;
            config.settings.msaa = 1;
            config.settings.renderScale = 1.0f;
            config.settings.vsync = render::VsyncMode::Off;
            config.hiddenWindow = true;
            m_rhi = render::createRenderer(config, &error);
            if (m_rhi && m_rhi->device->backend() == backend)
                break;
            m_rhi.reset();
        }
        if (!m_rhi)
            return false;
        m_renderer = engine::mgD3DRenderer::instance();
        return m_renderer != nullptr && m_renderer->init({0, m_rhi->device.get()}, engine::DisplaySettings{});
    }

    void TearDown() override {
        // The World goes before the renderer it uses, the renderer before its
        // device. The App's Game stays in GameOptions (+0x124).
        GameOptions::get().setGame(nullptr);
        World::destroy();
        World::setInputLayer(nullptr);
        World::setFileManager(nullptr);
        GameRandom::setSeedOverride(std::nullopt);
        delete m_renderer;
        m_renderer = nullptr;
        engine::RenderStateCache::destroyInstance();
        m_rhi.reset();
        engine::setGameExecutable(nullptr);
        if (m_platform)
            platform::shutdown();
        ma::game::test::AppTest::TearDown();
    }

    // Mission01 from a fresh World, driven by `pads` on `drawRate` drawn
    // frames a second (0: the console's, one game frame each). `script(k)`
    // is what game frame k gets: its keys and buttons, held in every drawn
    // frame before it, and its mouse motion, spread over them.
    // `onGameFrame(k)` runs after game frame k.
    void runMission01(input::Pads& pads, double drawRate, int gameFrames,
                      const std::function<input::KeyboardMouseSample(int)>& script,
                      const std::function<void(App&, int)>& onGameFrame) {
        World::destroy();
        game_state::reset();
        app_state::reset();
        engine::gameTimer() = Timer();
        crtRand().seed(1);
        engine::statics::randomA() = MTRandom();
        engine::statics::randomB() = MTRandom();
        GameRandom::setSeedOverride(1234u);
        auto files = missionFiles();
        ASSERT_TRUE(files);
        World::setFileManager(files.get());
        World::setInputLayer(&pads.layer());
        World& world = World::get();
        ASSERT_TRUE(world.initFileCache(nullptr));
        ASSERT_TRUE(world.mountCoreArchives(files.get()));
        ASSERT_TRUE(world.initRenderLink(m_renderer));
        ASSERT_TRUE(world.initScene(nullptr));
        ASSERT_TRUE(world.initFX(nullptr));
        ASSERT_TRUE(world.loadGlobalLibraries());
        {
            App app;
            app.setMenus(std::make_unique<engine::GoGuiManager>());
            ASSERT_TRUE(app.game()->loadLevelFile("\\Missions\\Mission01.wdf"));
            ASSERT_TRUE(app.loadLevel());
            // The player's 'Mech is the front end's choice (units G03/G33);
            // it is activated as the level's activation would.
            eachEntity(*app.game()->library()->root(), [](MoeEntity& e) {
                if (e.isExactly(engine::classId("MAMech")) && e.parent() != nullptr &&
                    e.parent()->isExactly(engine::classId("MAPlayer")) &&
                    !e.hasFlag(engine::moe_flag::ExecuteEnabled))
                    engine::traversePreOrder(e, &MAEntity::activateCB);
            });
            CameraManager::get().initPlayerCameras(); // as App::GameSession's start
            app.setPhase(App::Phase::Session);

            const bool original = drawRate <= 0.0;
            const double step = original ? engine::GameClock::kFrameSeconds : 1.0 / drawRate;
            engine::GameClock clock(original ? engine::GameClock::Mode::Original
                                             : engine::GameClock::Mode::Blended);
            int k = 0;
            input::KeyboardMouseSample next = script(0);
            Vec2 owed = next.mouseCounts;
            while (k < gameFrames) {
                clock.advance(step);
                // The drawn frame's motion: a share of what the next game
                // frame gets, all of the rest when it runs.
                input::KeyboardMouseSample s = next;
                s.mouseCounts = clock.pendingFrames() > 0
                                    ? owed
                                    : Vec2{std::trunc(owed.x / 2.0f), std::trunc(owed.y / 2.0f)};
                owed = owed - s.mouseCounts;
                pads.sample(s, {}, step);
                while (clock.pendingFrames() > 0 && k < gameFrames) {
                    app.gameFrame(100.0 + clock.beginGameFrame(), false);
                    onGameFrame(app, k);
                    ++k;
                    next = script(k);
                    owed = next.mouseCounts;
                }
            }
            EXPECT_TRUE(app.game()->reset());
            GameOptions::get().setGame(nullptr);
        }
        World::destroy();
        World::setInputLayer(nullptr);
        World::setFileManager(nullptr);
        engine::MoeMsgQueue::get().clear();
    }

    std::shared_ptr<const xgfx::XbeImage> m_xbe;
    bool m_platform = false;
    std::optional<render::Renderer> m_rhi;
    engine::mgD3DRenderer* m_renderer = nullptr;
};

void capture(input::Pads& pads) {
    input::PointerLock::Inputs in{.enabled = true, .gameplay = true, .focused = true};
    pads.pointerLock().update(in);
    in.dt = 1.0;
    pads.pointerLock().update(in);
}

// The script: A tapped through the intro's cut-scene (which freezes the
// player) as tools/framerate/mkplay.py does; then 30 game frames of 40
// counts right (2 degrees each at the default 0.05 per count), a rest, 30
// game frames of the right stick's right (keyboard L, to compare the
// direction), a rest, then 10 game frames of 20 counts forward (1 degree up
// each).
constexpr int kMouseYawFrom = 600, kMouseYawTo = 630;
constexpr int kStickFrom = 650, kStickTo = 680;
constexpr int kPitchFrom = 700, kPitchTo = 710;
constexpr int kScriptFrames = 720;

input::KeyboardMouseSample script(int k) {
    input::KeyboardMouseSample s;
    if (k < 549 && k % 60 < 3)
        s.keys.set(static_cast<std::size_t>(platform::Key::Return)); // A
    if (k >= kMouseYawFrom && k < kMouseYawTo)
        s.mouseCounts = {40.0f, 0.0f};
    if (k >= kStickFrom && k < kStickTo)
        s.keys.set(static_cast<std::size_t>(platform::Key::L)); // the right stick's right
    if (k >= kPitchFrom && k < kPitchTo)
        s.mouseCounts = {0.0f, -20.0f};
    return s;
}

} // namespace

// The degrees the mouse asks for, turned: the 'Mech stands, so its torso
// turns them (at its 164 degrees a second, more than the 60 asked), the
// way the right stick's right turns it; and the view looks up by those the
// mouse asks. Then the same game frames at 144 drawn frames a second, each
// game frame's counts spread over the four or five drawn before it: a game
// frame's aim is the motion since the game frame before, whatever the
// display rate. (One test: the scene's statics outlive a renderer, so a
// second renderer in the same process is not used.)
TEST_F(RetailMouseAim, Mission01DirectAimTurnsTheAimAlikeAtEveryDisplayRate) {
    MA_REQUIRE_GAME_DATA();
    if (!startRenderer())
        GTEST_SKIP() << "no usable graphics backend";
    std::vector<std::optional<Aim>> aims;
    std::vector<frame_log::GameFrameState> original;
    bool playing = false;
    {
        input::Pads pads;
        capture(pads);
        runMission01(pads, 0.0, kScriptFrames, script, [&](App& app, int k) {
            aims.push_back(playerAim(app));
            original.push_back(frame_log::captureGameFrame());
            if (k == kMouseYawFrom - 1)
                playing = mechTakesInput();
        });
    }
    ASSERT_EQ(aims.size(), static_cast<std::size_t>(kScriptFrames));
    ASSERT_TRUE(playing) << "the player's 'Mech takes input by game frame " << kMouseYawFrom;
    for (const int k :
         {kMouseYawFrom - 1, kMouseYawTo + 5, kStickFrom - 1, kStickTo + 5, kPitchFrom - 1, kPitchTo + 5})
        ASSERT_TRUE(aims[static_cast<std::size_t>(k)].has_value()) << "game frame " << k;
    auto at = [&aims](int k) { return *aims[static_cast<std::size_t>(k)]; };

    const double mouseTurn = wrap180(at(kMouseYawTo + 5).heading - at(kMouseYawFrom - 1).heading);
    EXPECT_NEAR(std::fabs(mouseTurn), 30 * 40 * input::kDegreesPerCount, 0.5) << "turned " << mouseTurn;
    const double stickTurn = wrap180(at(kStickTo + 5).heading - at(kStickFrom - 1).heading);
    EXPECT_GT(mouseTurn * stickTurn, 0.0)
        << "the mouse's right is the stick's right: " << mouseTurn << ", " << stickTurn;
    // One game frame's share: 2 degrees.
    EXPECT_NEAR(std::fabs(wrap180(at(kMouseYawFrom + 10).heading - at(kMouseYawFrom + 9).heading)), 2.0,
                0.05);
    const double look = at(kPitchTo + 5).pitch - at(kPitchFrom - 1).pitch;
    EXPECT_NEAR(look, -10.0 * 20 * input::kDegreesPerCount, 1e-3) << "looking up lowers the camera";

    std::vector<frame_log::GameFrameState> fast;
    {
        input::Pads pads;
        capture(pads);
        runMission01(pads, 144.0, kScriptFrames, script,
                     [&](App&, int) { fast.push_back(frame_log::captureGameFrame()); });
    }
    ASSERT_EQ(fast.size(), original.size());
    for (std::size_t i = 0; i < original.size(); ++i)
        ASSERT_EQ(original[i], fast[i]) << "game frame " << i << ": original " << original[i].describe()
                                        << ", 144 Hz " << fast[i].describe();
}
