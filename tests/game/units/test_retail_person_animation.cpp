// Unit G10 with E10 on the retail data, on a real renderer (headless window):
// Mission01 loaded through App::LoadLevel (MA 0x00015190) with the World's
// scene, so its people have their models. A person driven forward plays its
// walk, then its run, through the whole chain the game frame runs:
// MAPerson's state from its speed (MA 0x00110a80) and the animation started
// by name (MA 0x00110590, AnimNode::PlayAnimationIdx MA 0x00053990), the
// queued start at its synch point (AnimNode::ProcessTransitions MA
// 0x00053a50), the node woken by the prepare pass (AnimNode::Prepare MA
// 0x00052170) and the pose sampled at the game clock in the scene update
// (AnimNode::ComputeWorldMatrix MA 0x000526b0) onto the bone nodes. The
// animation's clock follows the game clock, the legs swing, and the drawn
// frames between game frames blend the bones' matrices (PLAN 4.11). The
// person's bones are its near LOD's: beyond the LOD switch's first distance
// the model drawn has none, so a far person slides in one pose, as in the
// original. The brain (unit G11) is kept from thinking so that the test
// drives the body as its steering would. The player's 'Mech then walks the
// same way, its walk's rate the drive's (MAMech::ApplyAnimSpeed). Skips
// without game data or a usable graphics backend.
#include "TestData.h"
#include "engine/gogui/GoGuiManager.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/AnimNode.h"
#include "engine/scene/CameraNode.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SwitchNode.h"
#include "game/ai/MAAIBrain.h"
#include "game/app/AppTestSupport.h"
#include "game/mech/MAMech.h"
#include "game/player/GameOptions.h"
#include "game/units/MAPerson.h"
#include "model/Control.h"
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

constexpr double kStep = 1001.0 / 30000.0;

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

bool isUnder(const engine::SceneNode* node, const engine::SceneNode* ancestor) {
    for (; node != nullptr; node = node->parent())
        if (node == ancestor)
            return true;
    return false;
}

engine::SwitchLODNode* lodSwitchOf(engine::AnimNode& anim) {
    for (engine::SceneNode* child : anim.children())
        if (child->type() == engine::SceneNodeType::SwitchLod)
            return static_cast<engine::SwitchLODNode*>(child);
    return nullptr;
}

// The angle (degrees) between two bases' second rows: how far a leg turned
// about its hip's axis.
double rowAngle(const Mat44& a, const Mat44& b) {
    double dot = 0.0, la = 0.0, lb = 0.0;
    for (int j = 0; j < 3; ++j) {
        dot += static_cast<double>(a.m[1][j]) * b.m[1][j];
        la += static_cast<double>(a.m[1][j]) * a.m[1][j];
        lb += static_cast<double>(b.m[1][j]) * b.m[1][j];
    }
    const double c = dot / std::sqrt(la * lb);
    return std::acos(c > 1.0 ? 1.0 : c) * 57.29577951308232;
}

class RetailPersonAnimation : public ma::game::test::AppTest {
protected:
    void TearDown() override {
        World::setFileManager(nullptr);
        ma::game::test::AppTest::TearDown();
    }
};

} // namespace

TEST_F(RetailPersonAnimation, Mission01PersonAndMechWalkWithTheirAnimations) {
    MA_REQUIRE_GAME_DATA();
    auto files = missionFiles();
    ASSERT_TRUE(files);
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
    std::optional<render::Renderer> rhi;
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
        rhi = render::createRenderer(config, &error);
        if (rhi && rhi->device->backend() == backend)
            break;
        rhi.reset();
    }
    if (!rhi) {
        engine::setGameExecutable(nullptr);
        platform::shutdown();
        GTEST_SKIP() << "neither backend is available";
    }
    engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::instance();
    // The World goes before the renderer it uses, the renderer before its
    // device, also when an assertion ends the test early.
    struct Cleanup {
        std::optional<render::Renderer>& rhi;
        engine::mgD3DRenderer* renderer;
        ~Cleanup() {
            // The App's Game stays in GameOptions (+0x124; the original's
            // App is never deleted).
            GameOptions::get().setGame(nullptr);
            World::destroy();
            World::setFileManager(nullptr);
            delete renderer;
            engine::RenderStateCache::destroyInstance();
            rhi.reset();
            engine::setGameExecutable(nullptr);
            platform::shutdown();
        }
    } cleanup{rhi, renderer};
    ASSERT_TRUE(renderer->init({0, rhi->device.get()}, engine::DisplaySettings{}));
    {
        World::setFileManager(files.get());
        World& world = World::get();
        ASSERT_TRUE(world.initFileCache(nullptr));
        ASSERT_TRUE(world.mountCoreArchives(files.get()));
        ASSERT_TRUE(world.initRenderLink(renderer));
        ASSERT_TRUE(world.initScene(nullptr));
        ASSERT_TRUE(world.initFX(nullptr));
        ASSERT_TRUE(world.loadGlobalLibraries());
        App app;
        app.setMenus(std::make_unique<engine::GoGuiManager>());
        ASSERT_TRUE(app.game()->loadLevelFile("\\Missions\\Mission01.wdf"));
        ASSERT_TRUE(app.loadLevel());
        MoeEntity* root = app.game()->library()->root();
        ASSERT_NE(root, nullptr);
        // The player's 'Mech is the front end's (units G03/G33); its
        // placeholder is activated as the level's activation would.
        eachEntity(*root, [](MoeEntity& e) {
            if (e.isExactly(engine::classId("MAMech")) && e.parent() != nullptr &&
                e.parent()->isExactly(engine::classId("MAPlayer")) &&
                !e.hasFlag(engine::moe_flag::ExecuteEnabled))
                engine::traversePreOrder(e, &MAEntity::activateCB);
        });
        app.setPhase(App::Phase::Session);
        double t = 100.0;
        for (int i = 0; i < 5; ++i, t += kStep)
            app.gameFrame(t, false);

        // The person nearest the active camera (the AI keeps the bodies near
        // it moving, MA 0x00181d30), on the ground (one on a building's roof
        // may not move), with its model.
        Vec3 eye{};
        for (engine::SceneNode* camera : world.sceneMgr()->cameras())
            if (static_cast<engine::CameraNode*>(camera)->active())
                eye = camera->position();
        MAPerson* person = nullptr;
        double nearest = 0.0;
        int people = 0;
        eachEntity(*root, [&](MoeEntity& e) {
            MAPerson* p = asPerson(&e);
            if (p == nullptr)
                return;
            ++people;
            if (!p->hasFlag(engine::moe_flag::ExecuteEnabled) || p->physicsBody() == nullptr ||
                p->modelNode() == nullptr || p->modelNode()->type() != engine::SceneNodeType::AnimNode ||
                (p->parent() != nullptr && p->parent()->isKindOf(engine::classId("MACorporal"))))
                return;
            const Vec3& at = p->physicsBody()->state().position;
            const double d = (static_cast<double>(at.x) - eye.x) * (static_cast<double>(at.x) - eye.x) +
                             (static_cast<double>(at.z) - eye.z) * (static_cast<double>(at.z) - eye.z);
            if (person == nullptr || d < nearest) {
                person = p;
                nearest = d;
            }
        });
        ASSERT_GT(people, 0) << "Mission01 places people";
        ASSERT_NE(person, nullptr) << "no active person with an animation node";
        SCOPED_TRACE(person->description());
        auto& anim = *static_cast<engine::AnimNode*>(person->modelNode());
        ASSERT_TRUE(anim.loaded());
        const std::int32_t walk = anim.findAnimation("walk");
        const std::int32_t run = anim.findAnimation("run");
        ASSERT_NE(walk, 0);
        ASSERT_NE(run, 0);

        // The bones are the near LOD's (BindBonesByName, first match).
        engine::SceneNode* leg = nullptr;
        int bound = 0;
        engine::SwitchLODNode* lod = lodSwitchOf(anim);
        ASSERT_NE(lod, nullptr);
        ASSERT_FALSE(lod->children().empty());
        for (engine::SceneNode* bone : anim.bones()) {
            if (bone == nullptr)
                continue;
            ++bound;
            EXPECT_TRUE(isUnder(bone, lod->children()[0])) << bone->name();
            if (bone->name() == "joint_luleg")
                leg = bone;
        }
        EXPECT_GT(bound, 10);
        ASSERT_NE(leg, nullptr);

        // Walking: the throttle MAPersonAIBrain::MoveTo gives a walk (30 %).
        MAAIBrain* brain = person->brain();
        ASSERT_NE(brain, nullptr);
        brain->m_enabled = false;
        engine::MoePhysicsBody* body = person->physicsBody();
        const Vec3 start = body->state().position;
        for (int i = 0; i < 10; ++i, t += kStep) {
            body->setThrottlePercent(30, true);
            app.gameFrame(t, false);
        }
        EXPECT_EQ(person->animState(), person_anim::Walk);
        EXPECT_EQ(anim.primaryAnimation(), walk);
        EXPECT_TRUE(anim.playing());
        const model::Control* control = anim.animations()[static_cast<std::size_t>(walk - 1)].control();
        ASSERT_NE(control, nullptr);
        const double duration = control->localDuration();
        ASSERT_GT(duration, 0.0);
        // The walk's progress follows the game clock (speed 1), and the leg
        // swings with it.
        double advanced = 0.0;
        double last = anim.animationProgress(walk);
        const double clockFrom = engine::gameTimer().gameTime();
        Transform swing = leg->rotation();
        const Mat44 legFrom = swing.matrix();
        double widest = 0.0;
        int changed = 0;
        for (int i = 0; i < 40; ++i, t += kStep) {
            body->setThrottlePercent(30, true);
            Transform before = leg->rotation();
            const Mat44 legBefore = before.matrix();
            app.gameFrame(t, false);
            ASSERT_EQ(anim.primaryAnimation(), walk);
            const double progress = anim.animationProgress(walk);
            advanced += progress >= last ? progress - last : progress + 1.0 - last;
            last = progress;
            Transform now = leg->rotation();
            const Mat44 legNow = now.matrix();
            changed += rowAngle(legBefore, legNow) > 0.01 ? 1 : 0;
            widest = std::max(widest, rowAngle(legFrom, legNow));
        }
        const double elapsed = engine::gameTimer().gameTime() - clockFrom;
        EXPECT_NEAR(advanced, elapsed / duration, 2e-3);
        EXPECT_GE(changed, 36) << "the pose reaches the bone in (almost) every game frame";
        EXPECT_GT(widest, 20.0) << "the upper leg swings";
        const Vec3& walked = body->state().position;
        EXPECT_GT(std::hypot(walked.x - start.x, walked.z - start.z), 3.0);

        // Running: full throttle. The run starts when the walk passes its
        // synch point.
        for (int i = 0; i < 45; ++i, t += kStep) {
            body->setThrottlePercent(100, true);
            app.gameFrame(t, false);
        }
        EXPECT_EQ(person->animState(), person_anim::Run);
        EXPECT_EQ(anim.primaryAnimation(), run);

        // Between game frames the drawn bone is blended (PLAN 4.11): its
        // position halfway between the last two game frames' at alpha 0.5.
        body->setThrottlePercent(100, true);
        app.gameFrame(t, false);
        t += kStep;
        const Mat44& from = leg->previousWorld();
        const Mat44& to = leg->world();
        EXPECT_GT(std::hypot(to.m[3][0] - from.m[3][0], to.m[3][2] - from.m[3][2]), 0.05)
            << "the leg moved in the game frame";
        const Mat44 half = leg->drawWorld(0.5f);
        for (int j = 0; j < 3; ++j)
            EXPECT_NEAR(half.m[3][j], 0.5 * (static_cast<double>(from.m[3][j]) + to.m[3][j]), 1e-3) << j;
        const Mat44 whole = leg->drawWorld(1.0f);
        for (int r = 0; r < 4; ++r)
            for (int c = 0; c < 4; ++c)
                EXPECT_EQ(whole.m[r][c], to.m[r][c]);

        // The player's 'Mech the same way (MAMech::UpdateAfterStep MA
        // 0x000f4870 and the 26-entry table): half throttle walks, and the
        // walk's rate is the one MAMech::ApplyAnimSpeed (MA 0x000f25f0) gives
        // the control from the drive's speed.
        MAMech* mech = nullptr;
        eachEntity(*root, [&](MoeEntity& e) {
            if (MAMech* m = asMech(&e);
                m != nullptr && e.parent() != nullptr && e.parent()->isExactly(engine::classId("MAPlayer")))
                mech = m;
        });
        ASSERT_NE(mech, nullptr);
        ASSERT_NE(mech->physicsBody(), nullptr);
        ASSERT_NE(mech->modelNode(), nullptr);
        ASSERT_EQ(mech->modelNode()->type(), engine::SceneNodeType::AnimNode);
        auto& mechModel = *static_cast<engine::AnimNode*>(mech->modelNode());
        const std::int32_t mechWalk = mech->animHandle(mech_anim::Walk);
        ASSERT_NE(mechWalk, 0);
        for (int i = 0; i < 30; ++i, t += kStep) {
            mech->physicsBody()->setThrottlePercent(50, true);
            app.gameFrame(t, false);
        }
        EXPECT_EQ(mech->animationIndex(), mech_anim::Walk);
        ASSERT_EQ(mechModel.primaryAnimation(), mechWalk);
        const float rate = mechModel.animationSpeed(mechWalk);
        EXPECT_GT(rate, 0.0f);
        const model::Control* walkControl =
            mechModel.animations()[static_cast<std::size_t>(mechWalk - 1)].control();
        ASSERT_NE(walkControl, nullptr);
        const double walkDuration = walkControl->localDuration();
        double mechAdvanced = 0.0;
        double mechLast = mechModel.animationProgress(mechWalk);
        const double mechFrom = engine::gameTimer().gameTime();
        for (int i = 0; i < 30; ++i, t += kStep) {
            mech->physicsBody()->setThrottlePercent(50, true);
            app.gameFrame(t, false);
            ASSERT_EQ(mechModel.primaryAnimation(), mechWalk);
            EXPECT_EQ(mechModel.animationSpeed(mechWalk), rate) << "a steady drive keeps the rate";
            const double progress = mechModel.animationProgress(mechWalk);
            mechAdvanced += progress >= mechLast ? progress - mechLast : progress + 1.0 - mechLast;
            mechLast = progress;
        }
        EXPECT_NEAR(mechAdvanced, (engine::gameTimer().gameTime() - mechFrom) * rate / walkDuration, 2e-3);
        EXPECT_TRUE(app.game()->reset());
    }
}
