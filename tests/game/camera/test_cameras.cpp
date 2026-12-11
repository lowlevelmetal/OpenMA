// Unit G15: the camera manager and the cameras (docs/parity/G15-cameras.md).
// Each test names the original function whose rule it checks; the expected
// values are worked out by hand from the rules (local/re/maps/camera.md).
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/CameraController.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/camera/CameraManager.h"
#include "game/camera/LoadLog.h"
#include "game/camera/MACamera.h"
#include "game/camera/MACameraActiveMsg.h"
#include "game/camera/MACameraFirst.h"
#include "game/camera/MACameraFree.h"
#include "game/camera/MACameraNode.h"
#include "game/camera/MACameraPan.h"
#include "game/camera/MACameraSpiral.h"
#include "game/camera/MACameraThird.h"
#include "game/entity/MACorporal.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <memory>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::MoeEntity;

namespace {

class Cameras : public ::testing::Test {
protected:
    void SetUp() override {
        game::registerAll();
        World::destroy();
        engine::MoeMsgQueue::constructGlobal();
        PlayerList::clear();
        GameOptions::destroy();
        CameraManager::destroy();
        engine::gameTimer().reset(0.0);
        engine::gameTimer().setTimeScale(1.0);
        m_library = std::make_unique<engine::MoeEntityLibrary>();
    }
    void TearDown() override {
        m_library.reset();
        CameraManager::destroy();
        PlayerList::clear();
        GameOptions::destroy();
        engine::MoeMsgQueue::get().clear();
        engine::gameTimer().setTimeScale(1.0);
        World::destroy();
    }

    // An entity of the class from the registry, with a UID in the library's
    // UID map.
    MoeEntity* make(const char* className, MoeEntity* parent = nullptr) {
        MoeEntity* e = m_library->createEntity(engine::classId(className));
        EXPECT_NE(e, nullptr) << className;
        if (e == nullptr)
            return nullptr;
        e->setUid(m_library->allocateUid());
        m_library->registerUid(*e);
        if (parent != nullptr)
            e->attachTo(parent, true);
        return e;
    }
    template <class T>
    T* makeAs(const char* className, MoeEntity* parent = nullptr) {
        MoeEntity* e = make(className, parent);
        EXPECT_TRUE(e != nullptr && e->isExactly(engine::classId(className))) << className;
        return static_cast<T*>(e);
    }
    // One fixed game step of `dt` seconds (Timer::Step).
    static void step(double dt) { engine::gameTimer().step(dt, 0.0); }

    std::unique_ptr<engine::MoeEntityLibrary> m_library;
};

// A camera recording its view hooks (the render node's forwarding).
class HookCamera final : public MACamera {
public:
    int begins = 0;
    int ends = 0;
    void onViewBegin() override { ++begins; }
    void onViewEnd() override { ++ends; }
};

} // namespace

// --- MACamera -------------------------------------------------------------------------------------

// MA 0x001409f0 MACamera::MACamera, 0x0013f3d0, 0x0013f050
TEST_F(Cameras, BaseDefaults) {
    auto* camera = makeAs<MACamera>("MACamera");
    EXPECT_STREQ(camera->typeName(), "Game Camera");
    EXPECT_EQ(camera->nearPlane(), 1.0f);
    EXPECT_EQ(camera->farPlane(), 475.0f);
    EXPECT_EQ(camera->fov(), 48.0f);
    EXPECT_EQ(camera->maxRotationRate(), 5000.0f);
    EXPECT_EQ(camera->minRotationRate(), 5000.0f);
    EXPECT_EQ(camera->rotationRateMultiplier(), 1.0f);
    EXPECT_EQ(camera->duration(), 1.0f);
    EXPECT_EQ(camera->slowMoScale(), 1.0f);
    EXPECT_TRUE(camera->positionEditable());
    EXPECT_FALSE(camera->viewEnabled());
    EXPECT_EQ(camera->transitionColor()[0], 1.0f);
    EXPECT_NE(camera->flags() & engine::moe_flag::Group, 0u);
}

// MA 0x0013fcd0 MACamera::RotateToward: the rate |d| * multiplier * |d|
// within [min, max] degrees a second, the step that rate times the frame
// time, the target when within a step.
TEST_F(Cameras, RotateTowardChasesAtTheQuadraticRate) {
    auto* camera = makeAs<MACamera>("MACamera");
    step(0.1);
    // The retail "locked" rates (5000/5000): any turn completes in a frame.
    EXPECT_EQ(camera->rotateToward(0.0f, 170.0f), 170.0);
    camera->setRotationRates(360.0f, 1.0f, 1.0f);
    EXPECT_EQ(static_cast<float>(camera->rotateToward(0.0f, 90.0f)), 36.0f) << "8100 clamped to 360";
    EXPECT_EQ(static_cast<float>(camera->rotateToward(0.0f, 2.0f)), 0.4f) << "2 * 1 * 2 = 4 degrees a second";
    EXPECT_EQ(static_cast<float>(camera->rotateToward(350.0f, 10.0f)), 10.0f) << "20 the short way";
    EXPECT_EQ(static_cast<float>(camera->rotateToward(10.0f, 350.0f)), 350.0f);
    EXPECT_EQ(static_cast<float>(camera->rotateToward(-90.0f, 0.0f)), 306.0f) << "-90 is 270";
    camera->setRotationRates(360.0f, 10.0f, 1.0f);
    EXPECT_EQ(static_cast<float>(camera->rotateToward(0.0f, 2.0f)), 1.0f) << "the minimum rate";
}

// MA 0x0013fff0 MACamera::StartSequenceDelayed, MA 0x001408d0 Update, MA
// 0x001405c0 StartSequence: below 0.0002 at once, otherwise once the game
// time passes the start; the slow-motion scale is the timer's.
TEST_F(Cameras, DelayedStartAndSlowMotion) {
    auto* camera = makeAs<MACamera>("MACamera");
    const std::vector<std::uint32_t> list{camera->uid()};
    camera->startSequenceDelayed(-0.5f, 0, &list, 0);
    EXPECT_TRUE(camera->sequenceRunning()) << "a negative delay starts at once";
    EXPECT_EQ(CameraManager::get().slot(0).activeUid, camera->uid());

    auto* later = makeAs<MACamera>("MACamera");
    later->setSlowMoScale(0.5f);
    later->startSequenceDelayed(1.0f, 0, &list, 0);
    EXPECT_FALSE(later->sequenceRunning());
    EXPECT_TRUE(later->startPending());
    EXPECT_EQ(later->startTime(), 1.0f);
    step(0.5);
    later->update(500);
    EXPECT_FALSE(later->sequenceRunning());
    step(0.6);
    later->update(600);
    EXPECT_TRUE(later->sequenceRunning());
    EXPECT_FALSE(later->startPending());
    EXPECT_EQ(engine::gameTimer().timeScale(), 0.5);

    auto* never = makeAs<MACamera>("MACamera");
    never->startSequenceDelayed(std::numeric_limits<float>::quiet_NaN(), 0, &list, 0);
    EXPECT_TRUE(never->startPending()) << "NaN is not below 0.0002";
    step(100.0);
    never->update(33);
    EXPECT_FALSE(never->sequenceRunning()) << "nor is the time past a NaN start";
}

// MA 0x00140630 MACamera::NextInSequence, MA 0x000dd8b0
// CameraManager::EndSequence: each camera runs for its Duration and starts the
// next; after the last the time scale is 1 and the slot restored.
TEST_F(Cameras, SequenceRunsEachCameraForItsDuration) {
    auto* a = makeAs<MACamera>("MACamera");
    auto* b = makeAs<MACamera>("MACamera");
    a->setDuration(1.0f);
    b->setDuration(2.0f);
    b->setSlowMoScale(0.25f);
    CameraManager::get().registerCamera(a); // as Activate does
    CameraManager::get().registerCamera(b);
    const std::vector<std::uint32_t> list{a->uid(), b->uid()};
    a->startSequence(0, &list, 0);
    EXPECT_TRUE(a->viewEnabled());
    step(0.9);
    a->update(900);
    EXPECT_TRUE(a->sequenceRunning());
    step(0.2);
    a->update(200);
    EXPECT_FALSE(a->sequenceRunning());
    EXPECT_FALSE(a->viewEnabled()) << "slot 0 disabled for the next";
    EXPECT_TRUE(b->sequenceRunning());
    EXPECT_EQ(b->sequenceIndex(), 1);
    EXPECT_EQ(CameraManager::get().slot(0).activeUid, b->uid());
    EXPECT_EQ(engine::gameTimer().timeScale(), 0.25);
    step(2.1);
    b->update(2100);
    EXPECT_TRUE(b->sequenceRunning()) << "a quarter of 2.1 s of game time";
    step(8.0);
    b->update(8000);
    EXPECT_FALSE(b->sequenceRunning());
    EXPECT_FALSE(b->viewEnabled());
    EXPECT_EQ(engine::gameTimer().timeScale(), 1.0);
}

// MA 0x00140120 MACamera::Activate, MA 0x0013fac0 EnableView, MA 0x001406e0
// UpdateFadeIn, MA 0x00140050 StartFadeIn: the overlay fades from opaque to
// clear over the fade-in time; letterboxed cameras get two black bars.
TEST_F(Cameras, FadeInAndLetterbox) {
    auto* camera = makeAs<MACamera>("MACamera");
    camera->setFadeTimes(1.0f, 0.0f);
    camera->setLetterBoxed(true);
    ASSERT_TRUE(camera->activate());
    ASSERT_NE(camera->renderNode(), nullptr);
    EXPECT_EQ(camera->renderNode()->ownerCamera(), camera);
    EXPECT_EQ(camera->renderNode()->owner(), static_cast<MoeEntity*>(camera));
    EXPECT_FALSE(camera->renderNode()->active());
    ASSERT_NE(camera->fadeOverlay(), nullptr);
    ASSERT_NE(camera->topBar(), nullptr);
    ASSERT_NE(camera->bottomBar(), nullptr);
    EXPECT_EQ(camera->topBar()->rect()[3], 0.2f);
    EXPECT_EQ(camera->bottomBar()->rect()[1], 0.8f);
    EXPECT_EQ(CameraManager::get().cameraCount(), 1);

    camera->enableView();
    EXPECT_TRUE(camera->renderNode()->active());
    EXPECT_TRUE(camera->fadeInActive());
    EXPECT_EQ(camera->fadeOverlay()->color()[0], 1.0f);
    camera->update(33); // the end set: now + 1
    EXPECT_EQ(camera->fadeInEnd(), 1.0f);
    step(0.25);
    camera->update(250);
    EXPECT_FLOAT_EQ(camera->fadeOverlay()->color()[0], 0.75f);
    step(1.0);
    camera->update(1000);
    EXPECT_EQ(camera->fadeOverlay()->color()[0], 0.0f);
    EXPECT_FALSE(camera->fadeInActive());

    camera->onRemove();
    EXPECT_EQ(camera->renderNode(), nullptr);
    EXPECT_EQ(camera->fadeOverlay(), nullptr);
    EXPECT_EQ(CameraManager::get().cameraCount(), 0);
}

// MA 0x001408d0 Update, MA 0x001400c0 ArmFadeOut, MA 0x001407f0
// UpdateFadeOut: armed when the sequence's end is no further than the
// fade-out time away; the overlay then goes from clear to opaque.
TEST_F(Cameras, FadeOutBeforeTheSequenceEnds) {
    auto* camera = makeAs<MACamera>("MACamera");
    camera->setFadeTimes(0.0f, 0.5f);
    camera->setDuration(2.0f);
    ASSERT_TRUE(camera->activate());
    const std::vector<std::uint32_t> list{camera->uid()};
    camera->startSequence(0, &list, 0);
    camera->update(33);
    EXPECT_TRUE(camera->fadeOutActive());
    EXPECT_EQ(camera->fadeOutEnd(), 0.0f) << "2 s left: not armed yet";
    step(1.6);
    camera->update(1600);
    EXPECT_FLOAT_EQ(camera->fadeOutEnd(), 2.1f) << "0.4 s left: armed, ends at now + 0.5";
    step(0.25);
    camera->update(250);
    EXPECT_NEAR(camera->fadeOverlay()->color()[0], 0.5f, 1e-5f);
}

// MA 0x00192610, 0x001926a0 MACameraActiveMsg; MA 0x000d3140
// MAPlayer::OnCameraActiveMsg: enabling and disabling the view tell the
// parent player which camera is active.
TEST_F(Cameras, ActiveMessageReachesThePlayer) {
    auto* player = makeAs<MAPlayer>("MAPlayer");
    player->setExecuteEnabled(true);
    auto* camera = makeAs<MACameraThird>("MACameraThird", player);
    camera->enableView();
    ASSERT_EQ(engine::MoeMsgQueue::get().size(), 1u);
    const auto* msg = MACameraActiveMsg::from(*engine::MoeMsgQueue::get().front());
    ASSERT_NE(msg, nullptr);
    EXPECT_TRUE(msg->active);
    engine::MoeMsgQueue::get().dispatchAll();
    EXPECT_EQ(player->cameraUid(), camera->uid());
    camera->disableView();
    engine::MoeMsgQueue::get().dispatchAll();
    EXPECT_EQ(player->cameraUid(), 0u);
}

// MA 0x001416f0 MACamera::Validate, MA 0x0013f060 IsValidParent, MA
// 0x0013efc0 MACameraFree::Validate, MA 0x0013e6a0 (MACameraPan's)
TEST_F(Cameras, ParentsAndValidation) {
    auto* camera = makeAs<MACamera>("MACamera");
    std::string error;
    EXPECT_FALSE(camera->validate(nullptr, error));
    EXPECT_EQ(error, "MACamera must have a parent");
    MoeEntity* plain = make("MoeEntity");
    camera->attachTo(plain, true);
    error.clear();
    EXPECT_FALSE(camera->validate(nullptr, error));
    EXPECT_EQ(error, "MACamera parent must be an MAEntity class");
    EXPECT_FALSE(camera->isValidParent(plain));
    EXPECT_TRUE(camera->isValidParent(make("MAEntity")));
    EXPECT_TRUE(camera->isValidParent(make("MAActionCamera")));

    auto* free = makeAs<MACameraFree>("MACameraFree", make("MAEntity"));
    error.clear();
    EXPECT_FALSE(free->validate(nullptr, error));
    EXPECT_EQ(error, "MACameraFree parent must be an MAPlayer class");
    EXPECT_TRUE(free->isValidParent(make("MAPlayer")));
    auto* pan = makeAs<MACameraPan>("MACameraPan");
    error.clear();
    EXPECT_FALSE(pan->validate(nullptr, error));
    EXPECT_EQ(error, "MACameraPan must have a parent");
    EXPECT_TRUE(pan->isValidParent(plain));
}

// MA 0x00140cb0 MACamera::SaveProperties, MA 0x00141780 LoadProperties: the
// keys and the colour packed as 0xAARRGGBB.
TEST_F(Cameras, PropertiesRoundTrip) {
    auto* camera = makeAs<MACamera>("MACamera");
    camera->setLens(2.0f, 300.0f, 60.0f);
    camera->setDefaultCamera(true);
    camera->setLetterBoxed(true);
    camera->setFadeTimes(0.5f, 1.5f);
    moe::PropertyBag bag;
    ASSERT_TRUE(camera->saveProperties(bag));
    EXPECT_EQ(bag.get("TransitionFilterColor", moe::Variant()).asUInt32(), 0xff000000u);
    EXPECT_EQ(bag.get("CameraFarPlane", moe::Variant()).asFloat(), 300.0f);
    auto* copy = makeAs<MACamera>("MACamera");
    ASSERT_TRUE(copy->loadProperties(bag));
    EXPECT_EQ(copy->nearPlane(), 2.0f);
    EXPECT_EQ(copy->fov(), 60.0f);
    EXPECT_TRUE(copy->isDefaultCamera());
    EXPECT_TRUE(copy->letterBoxed());
    EXPECT_EQ(copy->fadeOutTime(), 1.5f);
    EXPECT_EQ(copy->transitionColor()[0], 1.0f);
}

// MA 0x001927f0 MACameraNode::BeginView, MA 0x00192810 EndView: the scene's
// view hooks reach the camera's slots 29 and 30. OpenMA: a view begun twice
// (the preparing of an undrawn game frame) is ended before the next begins.
TEST_F(Cameras, RenderNodeForwardsTheViewHooks) {
    HookCamera camera;
    MACameraNode node(nullptr);
    node.setOwnerCamera(&camera);
    node.beginView();
    node.endView();
    EXPECT_EQ(camera.begins, 1);
    EXPECT_EQ(camera.ends, 1);
    node.beginView();
    node.beginView();
    EXPECT_EQ(camera.begins, 3);
    EXPECT_EQ(camera.ends, 2) << "the open view ended first";
    node.endView();
    EXPECT_EQ(camera.ends, 3);
    node.setOwnerCamera(nullptr);
    node.beginView();
    EXPECT_EQ(camera.begins, 3);
}

// OpenMA: a render camera destroyed before its camera (the scene torn down
// while the level lives) is forgotten by the camera, overlays included.
TEST_F(Cameras, RenderNodeGoingFirstIsForgotten) {
    auto* camera = makeAs<MACamera>("MACamera");
    camera->setFadeTimes(1.0f, 0.0f);
    camera->setLetterBoxed(true);
    ASSERT_TRUE(camera->activate());
    ASSERT_NE(camera->renderNode(), nullptr);
    camera->renderNode()->destroyTree();
    EXPECT_EQ(camera->renderNode(), nullptr);
    EXPECT_EQ(camera->fadeOverlay(), nullptr);
    EXPECT_EQ(camera->topBar(), nullptr);
    camera->onRemove(); // nothing left to take down
    EXPECT_EQ(CameraManager::get().cameraCount(), 1) << "OnRemove does nothing without a render camera";
}

// --- CameraManager --------------------------------------------------------------------------------

// MA 0x000dceb0 CameraManager::GetSlotViewport: side by side for two local
// players, quarters for three or four (the fourth empty with three).
TEST_F(Cameras, SlotViewports) {
    engine::ViewportRect v;
    auto viewport = [&](int slot) {
        v = {-1, -1, -1, -1};
        const bool ok = CameraManager::slotViewport(slot, &v);
        return ok ? std::vector<int>{v.x, v.y, v.width, v.height} : std::vector<int>{};
    };
    EXPECT_EQ(viewport(0), (std::vector<int>{0, 0, 640, 480})) << "no players";
    EXPECT_TRUE(viewport(1).empty());
    std::vector<MAPlayer*> players;
    for (int i = 0; i < 4; ++i) {
        players.push_back(makeAs<MAPlayer>("MAPlayer"));
        PlayerList::add(players.back());
    }
    EXPECT_EQ(viewport(1), (std::vector<int>{0, 0, 320, 240}));
    EXPECT_EQ(viewport(2), (std::vector<int>{320, 0, 320, 240}));
    EXPECT_EQ(viewport(3), (std::vector<int>{0, 240, 320, 240}));
    EXPECT_EQ(viewport(4), (std::vector<int>{320, 240, 320, 240}));
    EXPECT_TRUE(viewport(5).empty());
    PlayerList::clear();
    PlayerList::add(players[0]);
    PlayerList::add(players[1]);
    EXPECT_EQ(viewport(1), (std::vector<int>{0, 0, 320, 480}));
    EXPECT_EQ(viewport(2), (std::vector<int>{320, 0, 320, 480}));
    EXPECT_TRUE(viewport(3).empty());
    PlayerList::add(players[2]);
    EXPECT_EQ(viewport(3), (std::vector<int>{0, 240, 320, 240}));
    EXPECT_TRUE(viewport(4).empty());
}

// MA 0x000dd4a0 Register, 0x000dd010 RemoveCamera, 0x000dcfe0
// FindDefaultCamera, 0x000dce70 FindCameraByUID, 0x000dce40 GetCameraAt
TEST_F(Cameras, ManagerRegistry) {
    CameraManager& m = CameraManager::get();
    auto* a = makeAs<MACamera>("MACamera");
    auto* b = makeAs<MACamera>("MACamera");
    m.registerCamera(a);
    m.registerCamera(a);
    m.registerCamera(b);
    EXPECT_EQ(m.cameraCount(), 2) << "a UID registers once";
    EXPECT_EQ(m.findDefaultCamera(), nullptr);
    b->setDefaultCamera(true);
    EXPECT_EQ(m.findDefaultCamera(), b);
    MACamera* found = nullptr;
    EXPECT_TRUE(m.findCameraByUid(a->uid(), &found));
    EXPECT_EQ(found, a);
    EXPECT_FALSE(m.findCameraByUid(0x7777, &found));
    EXPECT_EQ(found, nullptr);
    EXPECT_EQ(m.cameraAt(1), b);
    EXPECT_EQ(m.cameraAt(-1), nullptr);
    m.removeCamera(a);
    EXPECT_EQ(m.cameraAt(0), b);
    m.reset();
    EXPECT_EQ(m.cameraCount(), 0);
}

// MA 0x000dd6c0 InitPlayerCameras, 0x000dd5a0 GetNextPlayerCamera, 0x000dd200
// ActivateCamera (slot 0 freezes the players), 0x000dd8b0 EndSequence
// (restores and unfreezes them).
TEST_F(Cameras, PlayerSlotsAndCutScenes) {
    auto* player = makeAs<MAPlayer>("MAPlayer");
    PlayerList::add(player);
    make("MACorporal", player); // its vehicle (SetFrozen needs one)
    auto* first = makeAs<MACamera>("MACamera", player);
    auto* chase = makeAs<MACamera>("MACamera", player);
    chase->setDefaultCamera(true);
    CameraManager& m = CameraManager::get();
    m.registerCamera(first);
    m.registerCamera(chase);
    m.initPlayerCameras();
    EXPECT_TRUE(chase->viewEnabled()) << "the default camera";
    EXPECT_EQ(m.slot(1).activeUid, chase->uid());
    EXPECT_EQ(m.slot(1).playerCameraUid, chase->uid());
    EXPECT_EQ(m.nextPlayerCamera(0), first) << "after the last enabled one wraps to the first";
    chase->disableView();
    EXPECT_EQ(m.nextPlayerCamera(0), first) << "none enabled: the first";
    first->enableView();
    EXPECT_EQ(m.nextPlayerCamera(0), chase);
    first->disableView();

    auto* cut = makeAs<MACamera>("MACamera");
    m.registerCamera(cut);
    chase->enableView();
    m.activateCamera(cut, 0);
    EXPECT_TRUE(cut->viewEnabled());
    EXPECT_FALSE(chase->viewEnabled());
    EXPECT_TRUE(player->frozen());
    m.endSequence(0);
    EXPECT_FALSE(cut->viewEnabled());
    EXPECT_TRUE(chase->viewEnabled()) << "the slot's player camera restored";
    EXPECT_FALSE(player->frozen());
}

// --- LoadLog --------------------------------------------------------------------------------------

// MA 0x000ddc10, 0x000dd910 Open, 0x000dd9f0 Close
TEST_F(Cameras, LoadLogOpenAndClose) {
    LoadLog log;
    EXPECT_FALSE(log.close()) << "not open";
    EXPECT_TRUE(log.open("t:\\mission01.txt"));
    EXPECT_TRUE(log.isOpen());
    EXPECT_TRUE(log.fileName().empty()) << "the path is not used";
    log.records().push_back({"MACorporal", "error", 1, 2});
    EXPECT_TRUE(log.close());
    EXPECT_TRUE(log.records().empty());
    EXPECT_FALSE(log.isOpen());
    EXPECT_EQ(log.unknown158(), 20u);
}

// --- MACameraThird ---------------------------------------------------------------------------------

// MA 0x000e3f00 MACameraThird::MACameraThird, MA 0x000e2690 Activate (the
// distance from Height and Camera Angle), MA 0x000e3bb0 ConfigureForMech
TEST_F(Cameras, ThirdPersonActivationAndConfiguration) {
    auto* camera = makeAs<MACameraThird>("MACameraThird");
    EXPECT_STREQ(camera->typeName(), "Camera - Third Person");
    EXPECT_EQ(camera->height(), 100.0f);
    EXPECT_EQ(camera->cameraAngle(), 45.0f);
    EXPECT_EQ(camera->terrainPushSpeed(), 30.0f);
    EXPECT_EQ(camera->maxPitch(), 50.0f);
    EXPECT_EQ(camera->minPitch(), -45.0f);
    EXPECT_EQ(camera->pitchRate(), 65.0f);
    EXPECT_EQ(camera->fadeInTime(), 0.25f);
    EXPECT_TRUE(camera->followHeading());
    camera->setCameraAngle(0.0f);
    ASSERT_TRUE(camera->activate());
    EXPECT_FLOAT_EQ(camera->distance(), std::sqrt(100.0f * 100.0f + 100.0f * 100.0f)) << "tan 0 counts as 1";
    EXPECT_EQ(camera->currentAngle(), 0.0f);
    camera->configureForSlot();
    EXPECT_EQ(camera->minPitch(), -35.0f);
    EXPECT_EQ(camera->distance(), 40.0f);
    EXPECT_EQ(camera->focus(), (Vec3{0.0f, 10.0f, -2.5f}));
}

// MA 0x000e2f80 AddUserPitch, MA 0x000e3000 AddHeadingOffset, MA 0x000e2570
// UndoHeadingOffset, MA 0x000e2560 ResetUserPitch
TEST_F(Cameras, ThirdPersonPitchAndHeadingOffset) {
    auto* camera = makeAs<MACameraThird>("MACameraThird");
    step(0.1);
    camera->addUserPitch(1.0f);
    EXPECT_FLOAT_EQ(camera->userPitch(), 6.5f) << "65 degrees a second";
    for (int i = 0; i < 20; ++i)
        camera->addUserPitch(1.0f);
    EXPECT_EQ(camera->userPitch(), 50.0f);
    for (int i = 0; i < 40; ++i)
        camera->addUserPitch(-1.0f);
    EXPECT_EQ(camera->userPitch(), -45.0f);
    camera->resetUserPitch();
    EXPECT_EQ(camera->userPitch(), 0.0f);
    // 100 ms * 0.1 * direction.
    camera->addHeadingOffset(-1.0f);
    EXPECT_EQ(camera->defaultHeading(), -10.0f) << "fmod keeps the sign";
    EXPECT_EQ(camera->headingOffset(), -10.0f);
    camera->undoHeadingOffset();
    EXPECT_EQ(camera->defaultHeading(), 0.0f);
    EXPECT_EQ(camera->headingOffset(), 0.0f);
}

// MA 0x000e3110 MACameraThird::UpdateView (camera.md 4.3) without a scene:
// the position from the angle, distance and focus at the target's heading,
// the look-at point at the target's focus, the pull-in toward 12 at the
// minimum pitch, 2 units over the ground.
TEST_F(Cameras, ThirdPersonFollowsItsCorporal) {
    auto* corporal = makeAs<MACorporal>("MACorporal");
    corporal->setPosition({100.0f, 0.0f, 50.0f});
    corporal->setHeading(0.0f);
    auto* camera = makeAs<MACameraThird>("MACameraThird", corporal);
    camera->setCameraAngle(13.0f);
    camera->setHeight(8.0f);
    ASSERT_TRUE(camera->activate());
    camera->setDistance(40.0f);
    camera->setFocus({0.0f, 10.0f, -0.5f});
    step(0.1);
    camera->updateView(100);
    const float s = std::sin(13.0f * 0.017453292f);
    const float c = std::cos(13.0f * 0.017453292f);
    EXPECT_NEAR(camera->position().x, 100.0f, 1e-3f);
    EXPECT_NEAR(camera->position().y, 40.0f * s + 10.0f, 1e-3f);
    EXPECT_NEAR(camera->position().z, 50.0f - 40.0f * c - 0.5f, 1e-3f);
    EXPECT_EQ(camera->lookAt(), (Vec3{100.0f, 10.0f, 49.5f}));
    const Vec3& node = camera->renderNode()->position();
    EXPECT_NEAR(node.x, camera->position().x, 1e-3f);
    EXPECT_NEAR(node.y, camera->position().y, 1e-3f);
    EXPECT_NEAR(node.z, camera->position().z, 1e-3f);

    // Turned 90 degrees with the retail lock (5000 degrees a second): the
    // camera swings behind the new heading at once.
    corporal->setHeading(90.0f);
    camera->updateView(100);
    EXPECT_EQ(camera->currentHeading(), 90.0f);
    EXPECT_NEAR(camera->position().x, 100.0f - 40.0f * c - 0.5f, 1e-3f);
    EXPECT_NEAR(camera->position().z, 50.0f, 1e-3f);

    // Lowered to the minimum pitch the arm is 12 long.
    camera->setUserPitch(camera->minPitch());
    camera->updateView(100);
    const Vec3 d = camera->position() - camera->lookAt();
    EXPECT_NEAR(std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z), 12.0f, 1e-3f);
}

// MA 0x000e3110 (no corporal to follow): the look-at point 40 across and the
// height down; MA 0x000e24e0 SetFollowTorso needs an MAMech.
TEST_F(Cameras, ThirdPersonWithoutATarget) {
    auto* camera = makeAs<MACameraThird>("MACameraThird", make("MAEntity"));
    ASSERT_TRUE(camera->activate());
    camera->setPosition({1.0f, 20.0f, 3.0f});
    camera->setHeight(8.0f);
    camera->updateView(0);
    EXPECT_EQ(camera->lookAt(), (Vec3{41.0f, 12.0f, 43.0f}));
    EXPECT_EQ(camera->renderNode()->position(), (Vec3{1.0f, 20.0f, 3.0f}));
    EXPECT_TRUE(camera->setFollowTorso(false));
    EXPECT_FALSE(camera->setFollowTorso(true));
}

// MA 0x000e4610, 0x000e4b40 MACameraThird's properties
TEST_F(Cameras, ThirdPersonPropertiesRoundTrip) {
    auto* camera = makeAs<MACameraThird>("MACameraThird");
    camera->setFocus({0.0f, 10.0f, -1.5f});
    camera->setPitch(40.0f, -30.0f, 55.0f);
    moe::PropertyBag bag;
    ASSERT_TRUE(camera->saveProperties(bag));
    auto* copy = makeAs<MACameraThird>("MACameraThird");
    ASSERT_TRUE(copy->loadProperties(bag));
    EXPECT_EQ(copy->focus(), (Vec3{0.0f, 10.0f, -1.5f}));
    EXPECT_EQ(copy->maxPitch(), 40.0f);
    EXPECT_EQ(copy->minPitch(), -30.0f);
    EXPECT_EQ(copy->pitchRate(), 55.0f);
    EXPECT_EQ(copy->fadeInTime(), 0.25f);
}

// --- MACameraFirst, MACameraSpiral -----------------------------------------------------------------

// MA 0x000e18d0 MACameraFirst::MACameraFirst, MA 0x000e1ad0 UpdateView: at the
// target plus the offset turned by its heading.
TEST_F(Cameras, FirstPersonSitsOnItsMover) {
    auto* mover = make("MAMover");
    auto* corporal = static_cast<MACorporal*>(mover);
    corporal->setPosition({5.0f, 1.0f, 5.0f});
    corporal->setHeading(90.0f);
    auto* camera = makeAs<MACameraFirst>("MACameraFirst", mover);
    EXPECT_EQ(camera->offset(), (Vec3{0.0f, 10.0f, 0.0f}));
    camera->setOffset({0.0f, 2.0f, 1.0f});
    ASSERT_TRUE(camera->activate());
    step(0.1);
    camera->updateView(100);
    EXPECT_EQ(camera->currentHeading(), 90.0f);
    EXPECT_NEAR(camera->position().x, 6.0f, 1e-5f);
    EXPECT_NEAR(camera->position().y, 3.0f, 1e-5f);
    EXPECT_NEAR(camera->position().z, 5.0f, 1e-5f);
}

// MA 0x000e0830 MACameraSpiral::MACameraSpiral, MA 0x000e05b0 Activate, MA
// 0x000e0bb0 UpdateView: radius, angle and height grow at their speeds.
TEST_F(Cameras, SpiralCircles) {
    auto* camera = makeAs<MACameraSpiral>("MACameraSpiral");
    EXPECT_EQ(camera->height(), 5.0f);
    EXPECT_EQ(camera->radius(), 10.0f);
    EXPECT_EQ(camera->angularSpeed(), 90.0f);
    ASSERT_TRUE(camera->activate());
    EXPECT_EQ(camera->position().y, 5.0f);
    step(0.5);
    camera->updateView(500);
    EXPECT_EQ(camera->currentRadius(), 15.0f);
    EXPECT_EQ(camera->angle(), 45.0f);
    EXPECT_NEAR(camera->position().x, 15.0f * std::sqrt(0.5f), 1e-4f);
    EXPECT_NEAR(camera->position().z, 15.0f * std::sqrt(0.5f), 1e-4f);
    EXPECT_EQ(camera->position().y, 7.5f);
}

// --- MACameraPan -------------------------------------------------------------------------------------

// MA 0x0013d810 GetSplineSegment, MA 0x0013d440 CatmullRom::Evaluate, MA
// 0x0013d660 ArcLength, MA 0x0013d6d0 ParamAtLength
TEST_F(Cameras, PanSplineSegments) {
    const std::vector<Vec3> points{{0, 0, 0}, {0, 0, 10}, {0, 0, 20}, {0, 0, 30}};
    CatmullRomSegment s;
    MACameraPan::splineSegment(points, 1, &s);
    EXPECT_EQ(s.p[0], points[1]) << "the first segment's reflected point";
    EXPECT_EQ(s.p[1], points[0]);
    EXPECT_EQ(s.p[3], points[2]);
    MACameraPan::splineSegment(points, 3, &s);
    EXPECT_EQ(s.p[3], points[2]) << "the last segment's";
    MACameraPan::splineSegment(points, 2, &s);
    EXPECT_EQ(s.p[0], points[0]);
    EXPECT_EQ(s.p[3], points[3]);

    auto* pan = makeAs<MACameraPan>("MACameraPan");
    EXPECT_TRUE(pan->letterBoxed());
    EXPECT_EQ(pan->fadeInTime(), 1.0f);
    EXPECT_FALSE(pan->positionEditable());
    // The basis Activate sets with a spline and a group; set it by loading a
    // camera that has both is unit G13's, so this checks the identity basis:
    // the weights are the powers of t halved.
    EXPECT_EQ(pan->evaluate(0.0f, s), (Vec3{0.0f, 0.0f, 15.0f})) << "0.5 * P3";
}

// MA 0x0013e170 (Activate's basis) through a hand-built pan: the curve
// passes through P1 at 0 and P2 at 1, and a straight segment is as long as
// it is.
TEST_F(Cameras, PanCatmullRom) {
    struct Probe : MACameraPan {
        void setBasis() {
            const float rows[4][4] = {{-1, 3, -3, 1}, {2, -5, 4, -1}, {-1, 0, 1, 0}, {0, 2, 0, 0}};
            for (int i = 0; i < 4; ++i)
                for (int j = 0; j < 4; ++j)
                    m_basis.m[i][j] = rows[i][j];
        }
        void setControl(const CatmullRomSegment& s) { m_control = s; }
    } pan;
    pan.setBasis();
    CatmullRomSegment s;
    const std::vector<Vec3> points{{0, 0, 0}, {0, 0, 10}, {0, 0, 20}, {0, 0, 30}};
    MACameraPan::splineSegment(points, 2, &s);
    pan.setControl(s);
    EXPECT_EQ(pan.evaluate(0.0f, s), points[1]);
    EXPECT_EQ(pan.evaluate(1.0f, s), points[2]);
    EXPECT_NEAR(pan.evaluate(0.5f, s).z, 15.0f, 1e-5f);
    EXPECT_NEAR(static_cast<float>(pan.arcLength(0.0f, 1.0f, MACameraPan::kSegmentTolerance)), 10.0f, 1e-4f);
    float found = 0.0f;
    const float t = static_cast<float>(pan.paramAtLength(5.0f, MACameraPan::kParamTolerance, &found));
    EXPECT_NEAR(t, 0.5f, 0.01f);
    EXPECT_NEAR(found, 5.0f, 0.05f);
}

// --- MACameraFree -------------------------------------------------------------------------------------

// MA 0x0013ecc0 MACameraFree::Activate (10 above the player), MA 0x0013ed40
// Move (100 units a second along the view, 0.5 over the ground).
TEST_F(Cameras, FreeCameraFliesAboveTheGround) {
    auto* player = makeAs<MAPlayer>("MAPlayer");
    auto* camera = makeAs<MACameraFree>("MACameraFree", player);
    EXPECT_STREQ(camera->typeName(), "Camera - Free");
    ASSERT_TRUE(camera->activate());
    EXPECT_EQ(camera->renderNode()->position(), (Vec3{0.0f, 10.0f, 0.0f}));
    step(0.1);
    camera->move(1.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.0f);
    const Vec3& p = camera->renderNode()->position();
    EXPECT_NEAR(p.z, 10.0f, 1e-4f);
    EXPECT_NEAR(p.y, 0.5f, 1e-6f) << "10 down is below the clearance";
    EXPECT_NEAR(p.x, 0.0f, 1e-6f);
}
