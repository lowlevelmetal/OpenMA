// Unit G02 on the retail data with a renderer (a hidden window): the World's
// end while a level's scene is still up, as when OpenMA quits or relaunches
// during a session. Game::UnloadLevel (MA 0x000ccec0) ends the level's scene
// with the particle module's teardown byte (0x5253e0) set, because the scene
// deletes the node-per-particle emitters' nodes itself; ~World (which the
// original never runs: it relaunches its executable) must end the scene the
// same way, or an effect node the scene deletes after its particles makes its
// emitter destroy them again.
#include "TestData.h"
#include "WorldTestSupport.h"
#include "engine/core/GameTimer.h"
#include "engine/fx/FxSceneNode.h"
#include "engine/fx/Manager.h"
#include "engine/fx/NodeParticleEmitter.h"
#include "engine/fx/Sequencer.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/SceneMgr.h"
#include "platform/Platform.h"
#include "render/Renderer.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "xgfx/Xbe.h"

#include <SDL3/SDL_hints.h>
#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;

namespace {

// An effect of Mission01 whose one emitter is a node-per-particle emitter
// (type 1, the model MD_Electric_SM.NODE).
constexpr const char* kEffect = "\\SpecialEffects\\BD_ElectricArc_XLG\\BD_ElectricArc_XLG.cfx";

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

// A plain node of the scene that notes whether the particle module's teardown
// byte is set when the scene's end deletes it (what the effect's emitter
// reads in its destructor at the same moment).
class TeardownProbe final : public engine::SceneNode {
public:
    explicit TeardownProbe(int* seen) : m_seen(seen) {}
    ~TeardownProbe() override { *m_seen = engine::mgfx::NodeParticleEmitter::teardown() ? 1 : 0; }

private:
    int* m_seen;
};

// The World made as the game makes it on a renderer of `backend`, an effect
// with live particle nodes left in its scene, then the World's end. False
// when the backend cannot be made.
bool endAWorldWithParticleNodes(render::Backend backend, vfs::FileManager& files) {
    render::RendererConfig config;
    config.settings.backend = backend;
    config.settings.windowMode = platform::WindowMode::Windowed;
    config.settings.windowWidth = 320;
    config.settings.windowHeight = 240;
    config.settings.msaa = 1;
    config.settings.renderScale = 1.0f;
    config.settings.vsync = render::VsyncMode::Off;
    config.hiddenWindow = true;
    std::string error;
    std::optional<render::Renderer> rhi = render::createRenderer(config, &error);
    if (!rhi.has_value() || rhi->device->backend() != backend)
        return false;
    engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::instance();
    EXPECT_TRUE(renderer->init({0, rhi->device.get()}, engine::DisplaySettings{}));
    World::setFileManager(&files);
    World& world = World::get();
    EXPECT_TRUE(world.mountCoreArchives(&files));
    EXPECT_TRUE(world.initRenderLink(renderer));
    EXPECT_TRUE(world.initScene(nullptr));
    EXPECT_TRUE(world.initFX(nullptr));
    engine::SceneMgr* scene = world.sceneMgr();
    EXPECT_NE(scene, nullptr);

    // The effect runs for a second of game frames: its particles' nodes go
    // into the scene as they are born.
    auto* effect = new engine::mgfx::SceneNode(renderer, scene, world.fxManager());
    engine::mgfx::NodeParticleEmitter* emitter = nullptr;
    if (scene != nullptr && effect->loadEffect(kEffect, true))
        emitter = dynamic_cast<engine::mgfx::NodeParticleEmitter*>(effect->sequencer()->getEmitter(0));
    EXPECT_NE(emitter, nullptr) << kEffect;
    if (emitter != nullptr) {
        engine::gameTimer().reset(0.0);
        double now = 1.0;
        for (int frame = 0; frame < 30; ++frame, now += 1001.0 / 30000.0) {
            engine::gameTimer().tick(false, now);
            world.fxManager()->update();
        }
        EXPECT_FALSE(emitter->nodes().empty()) << "the effect made no particles";

        // The effect is put into the scene and removed from it, as an effect
        // entity's removal does: it stops and waits under a holder node, after
        // its particles in the scene's tree, for them to finish.
        EXPECT_TRUE(scene->addToScene(effect, 1, true));
        effect->destroyTree();
        EXPECT_TRUE(effect->stopped());
        EXPECT_FALSE(emitter->nodes().empty());
    } else {
        delete effect;
    }
    int seen = -1;
    if (scene != nullptr) {
        EXPECT_TRUE(scene->addToScene(new TeardownProbe(&seen), 1, true));
    }

    // The World's end: the scene deletes the particle nodes, then the holder
    // and the effect node with its sequencer; the emitter leaves the nodes
    // alone, as the byte tells it (before ~World set it, the emitter destroyed
    // the freed nodes a second time).
    World::destroy();
    EXPECT_EQ(seen, 1) << "the scene ended without the particle module's teardown byte";
    EXPECT_FALSE(engine::mgfx::NodeParticleEmitter::teardown()) << "the byte is cleared again";
    World::setFileManager(nullptr);
    delete renderer;
    engine::RenderStateCache::destroyInstance();
    return true;
}

} // namespace

TEST(G02Retail, WorldEndsALevelSceneWithParticleNodes) {
    MA_REQUIRE_GAME_DATA();
    registerGame();
    auto xbe = gameXbe();
    ASSERT_NE(xbe, nullptr) << "the game source's executable does not read";
    engine::setGameExecutable(xbe);
    SDL_SetHintWithPriority(SDL_HINT_VIDEO_DRIVER, "offscreen", SDL_HINT_OVERRIDE);
    SDL_SetHintWithPriority(SDL_HINT_AUDIO_DRIVER, "dummy", SDL_HINT_OVERRIDE);
    std::string error;
    platform::InitOptions init;
    init.gamepad = false;
    if (!platform::init(init, &error)) {
        engine::setGameExecutable(nullptr);
        GTEST_SKIP() << "no platform: " << error;
    }
    vfs::GameSource source = *ma::test::gameSource();
    std::vector<std::string> packages = vfs::bootPackagePaths();
    packages.emplace_back("D:\\Mission01.mgf");
    auto files = vfs::mountPackages(source, packages, false, &error);
    ASSERT_TRUE(files) << error;
    World::destroy();
    game_state::reset();
    engine::RenderStateCache::destroyInstance();

    bool ran = false;
    for (const render::Backend backend : {render::Backend::Vulkan, render::Backend::OpenGL}) {
        if (endAWorldWithParticleNodes(backend, *files)) {
            ran = true;
            break; // one backend is enough
        }
    }
    engine::gameTimer().reset(0.0);
    engine::setGameExecutable(nullptr);
    platform::shutdown();
    if (!ran)
        GTEST_SKIP() << "neither backend is available";
}
