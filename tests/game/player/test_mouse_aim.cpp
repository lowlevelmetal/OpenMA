// OpenMA's direct mouse aim on the game's side (game/player/MouseAim.h,
// docs/controls.md): the angles a game frame's mouse asks for become the
// stick's unit, a share of a full deflection, at the rate the game turns a
// full deflection into; what does not fit waits a little, what the game does
// not use in its frame is dropped, and without mouse motion the stick's value
// passes unchanged (the original's behaviour).
#include "PlayerTestSupport.h"
#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiManager.h"
#include "game/app/App.h"
#include "game/camera/MACameraThird.h"
#include "game/player/ControlMap.h"
#include "game/player/CorporalController.h"
#include "game/player/MouseAim.h"
#include "game/world/Game.h"
#include "input/MouseAim.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace ma;
using namespace ma::game;
using engine::MoeEntity;
namespace action = input_action;

namespace {

class MouseAimTest : public test::PlayerFixture {
protected:
    void SetUp() override {
        PlayerFixture::SetUp();
        m_layer->setAimSource(&m_aims);
        engine::gameTimer().reset(0.0);
        engine::gameTimer().step(1.0 / 30.0, 0.0);
        m_player = static_cast<MAPlayer*>(make("MAPlayer"));
    }

    // One Input::Update with port `port`'s mouse asking for `aim`.
    void frame(input::AimDelta aim, int port = 0) {
        m_aims = {};
        m_aims[static_cast<std::size_t>(port)] = aim;
        m_layer->frameClock(1.0 + 0.0333667 * ++m_frames);
        m_layer->update(false);
    }

    input::AimStates m_aims{};
    MAPlayer* m_player = nullptr;
    int m_frames = 0;
};

InputEvent eventOf(int id, float value) {
    InputEvent e;
    e.id = id;
    e.update(value, 100);
    return e;
}

} // namespace

// Without mouse motion the stick's twist and pitch pass bit for bit.
TEST_F(MouseAimTest, StickPassesUnchangedWithoutMouse) {
    DirectAim aim;
    frame({});
    aim.take(m_player, true, 1.0);
    for (const float stick : {0.0f, 0.37f, -1.0f, 1.0f, -0.0f}) {
        EXPECT_EQ(std::bit_cast<std::uint32_t>(aim.twist(stick, 164.0, 33)),
                  std::bit_cast<std::uint32_t>(stick));
        EXPECT_EQ(std::bit_cast<std::uint32_t>(aim.pitch(stick, 65.0, 0.0333667)),
                  std::bit_cast<std::uint32_t>(stick));
    }
}

// The yaw asked for, as the share of the full rate over the frame's whole
// milliseconds (what the bodies integrate); the stick's own twist adds, and
// the sum stays within a full deflection, the rest waiting.
TEST_F(MouseAimTest, YawBecomesTheTwistsShareOfTheFullRate) {
    DirectAim aim;
    frame({2.0f, 0.0f, 0});
    aim.take(m_player, true, 1.0);
    EXPECT_EQ(aim.twist(0.0f, 90.0, 33), static_cast<float>(2.0 / (90.0 * 33 * 0.001)));
    EXPECT_EQ(aim.pendingYaw(), 0.0f);

    // 10 degrees at 60 per second: 1.98 this frame, 8.02 wait.
    frame({10.0f, 0.0f, 0});
    aim.take(m_player, true, 1.0);
    EXPECT_EQ(aim.twist(0.0f, 60.0, 33), 1.0f);
    EXPECT_NEAR(aim.pendingYaw(), 10.0 - 60.0 * 0.033, 1e-5);
    frame({});
    aim.take(m_player, true, 1.0);
    EXPECT_EQ(aim.twist(0.0f, 60.0, 33), 1.0f);
    EXPECT_NEAR(aim.pendingYaw(), 10.0 - 2 * 60.0 * 0.033, 1e-5);

    // With the stick at 0.5 the mouse gets the other half.
    frame({});
    aim.take(m_player, true, 1.0);
    EXPECT_EQ(aim.twist(0.5f, 60.0, 33), 1.0f);
    EXPECT_NEAR(aim.pendingYaw(), 10.0 - 2.5 * 60.0 * 0.033, 1e-5);

    // The stick full left and the mouse asking left too: no room, it waits.
    DirectAim left;
    frame({-1.0f, 0.0f, 0});
    left.take(m_player, true, 1.0);
    EXPECT_EQ(left.twist(-1.0f, 60.0, 33), -1.0f);
    EXPECT_EQ(left.pendingYaw(), -1.0f);
    // Asking right against the stick full left: all of it, within two
    // deflections of room.
    DirectAim right;
    frame({1.0f, 0.0f, 0});
    right.take(m_player, true, 1.0);
    EXPECT_EQ(right.twist(-1.0f, 60.0, 33), static_cast<float>(-1.0 + 1.0 / (60.0 * 33 * 0.001)));
    EXPECT_EQ(right.pendingYaw(), 0.0f);
}

// A flick far beyond the rate keeps at most a quarter second of the full
// rate waiting: the aim does not go on turning long after the hand stopped.
TEST_F(MouseAimTest, BacklogIsCut) {
    DirectAim aim;
    frame({180.0f, -90.0f, 0});
    aim.take(m_player, true, 1.0);
    EXPECT_EQ(aim.twist(0.0f, 164.0, 33), 1.0f);
    EXPECT_FLOAT_EQ(aim.pendingYaw(), static_cast<float>(164.0 * DirectAim::kBacklogSeconds));
    EXPECT_EQ(aim.pitch(0.0f, 65.0, 0.0333667), 1.0f) << "look down 90: the camera rises";
    EXPECT_FLOAT_EQ(aim.pendingPitch(), static_cast<float>(65.0 * DirectAim::kBacklogSeconds)) << "+: raised";
}

// What a game frame does not use (the player inactive, the 'Mech's turn
// locked) is dropped; a request is taken once per Input::Update.
TEST_F(MouseAimTest, UnusedAimIsDroppedAndTakenOnce) {
    DirectAim aim;
    frame({3.0f, 0.0f, 0});
    aim.take(m_player, true, 1.0);
    aim.take(m_player, true, 1.0);
    EXPECT_EQ(aim.pendingYaw(), 3.0f) << "taken once";
    frame({1.0f, 0.0f, 0});
    aim.take(m_player, true, 1.0);
    EXPECT_EQ(aim.pendingYaw(), 1.0f) << "the unused 3 dropped";
    // Another port's mouse is not this player's.
    frame({5.0f, 0.0f, 0}, 1);
    aim.take(m_player, true, 1.0);
    EXPECT_EQ(aim.pendingYaw(), 0.0f);
    m_player->setPort(1);
    frame({5.0f, 0.0f, 0}, 1);
    aim.take(m_player, true, 1.0);
    EXPECT_EQ(aim.pendingYaw(), 5.0f);
}

// The pitch: + looks up (the camera lowers); as the stick's (MouseLookY
// Game) the controller's invert flag decides, as for the right stick; the
// slow-down flag scales by the HUD's input scale.
TEST_F(MouseAimTest, PitchDirectionAndSlowDown) {
    DirectAim aim;
    frame({0.0f, 4.0f, 0});
    aim.take(m_player, true, 1.0);
    EXPECT_EQ(aim.pendingPitch(), -4.0f) << "look up: lower the camera";
    frame({0.0f, 4.0f, input::kAimPitchAsStick});
    aim.take(m_player, true, 1.0);
    EXPECT_EQ(aim.pendingPitch(), 4.0f) << "the stick up with Invert Y on raises the camera";
    frame({0.0f, 4.0f, input::kAimPitchAsStick});
    aim.take(m_player, false, 1.0);
    EXPECT_EQ(aim.pendingPitch(), -4.0f);
    frame({10.0f, 0.0f, input::kAimSlowDown});
    aim.take(m_player, true, 0.3);
    EXPECT_FLOAT_EQ(aim.pendingYaw(), 3.0f);
    frame({10.0f, 0.0f, 0});
    aim.take(m_player, true, 0.3);
    EXPECT_FLOAT_EQ(aim.pendingYaw(), 10.0f) << "slow-down off";
}

// Through VehicleController::OnLookPitch (MA 0x00184420): the camera's user
// pitch moves by the degrees asked, at most its pitch rate a frame, and
// stops at its limit without a backlog against it.
TEST_F(MouseAimTest, LookPitchMovesTheUserPitch) {
    auto* camera = static_cast<MACameraThird*>(make("MACameraThird"));
    MoeEntity* corporal = make("MACorporal");
    CorporalController c;
    c.setOwner(m_player);
    const double dt = engine::gameTimer().frameDt();
    auto pitchFrame = [&](float lookUp) {
        frame({0.0f, lookUp, 0});
        c.bind(camera, corporal, nullptr);
        c.onAction(eventOf(action::LookPitch, 0.0f));
        c.onLookPitch();
    };
    camera->setPitch(50.0f, -45.0f, 65.0f);
    camera->setUserPitch(0.0f);
    pitchFrame(-1.5f); // look down 1.5 degrees
    EXPECT_NEAR(camera->userPitch(), 1.5, 1e-4);
    pitchFrame(0.0f);
    EXPECT_NEAR(camera->userPitch(), 1.5, 1e-4) << "nothing more";
    pitchFrame(-20.0f);
    EXPECT_NEAR(camera->userPitch(), 1.5 + 65.0 * dt, 1e-4) << "the pitch rate";
    for (int i = 0; i < 40; ++i)
        pitchFrame(-20.0f);
    EXPECT_EQ(camera->userPitch(), 50.0f);
    EXPECT_EQ(c.directAim().pendingPitch(), 0.0f) << "nothing waits against the limit";
    pitchFrame(2.0f);
    EXPECT_NEAR(camera->userPitch(), 48.0, 1e-4) << "back at once";
}

// The game wants the mouse only while a session runs with the HUD on top
// and the player taking input (MouseAim.h gameTakesPointer), and a menu has
// the screen anywhere but over the HUD (menuHasScreen); the policy's other
// inputs are input::PointerLock's (tests/input). The App is the one the
// static initialiser makes for a host (App::instance).
TEST(MouseAimPointer, OnlyASessionWithTheHudTakesThePointer) {
    class Host final : public AppHost {
    public:
        render::Device* rhi() override { return nullptr; }
        double frameClockNow() override { return 0.0; }
        void pictureOutsideDrawFrame() override {}
        void sleepMs(std::uint32_t) override {}
    } host;
    EXPECT_FALSE(gameTakesPointer(0)) << "no App";
    EXPECT_TRUE(menuHasScreen()) << "no App";
    App::setHost(&host);
    registerAll(engine::registry());
    App* app = App::instance();
    ASSERT_NE(app, nullptr);
    app->setMenus(std::make_unique<engine::GoGuiManager>());
    EXPECT_FALSE(gameTakesPointer(0)) << "not started";
    app->setPhase(App::Phase::FrontEnd);
    EXPECT_FALSE(gameTakesPointer(0)) << "the front end";
    EXPECT_TRUE(menuHasScreen()) << "the front end";
    app->setPhase(App::Phase::Session);
    EXPECT_FALSE(gameTakesPointer(0)) << "no screen";
    EXPECT_TRUE(menuHasScreen()) << "no screen";
    ASSERT_TRUE(app->menus()->switchTo(engine::classId("MASingleHUDScreen")));
    EXPECT_FALSE(menuHasScreen()) << "the HUD";
    EXPECT_FALSE(gameTakesPointer(0)) << "the HUD without a local player";
    ASSERT_TRUE(app->menus()->switchTo(engine::classId("MAMenuPause")));
    EXPECT_TRUE(menuHasScreen()) << "the pause menu";
    EXPECT_FALSE(gameTakesPointer(0)) << "the pause menu";
    app->setPhase(App::Phase::EndOfGame);
    EXPECT_FALSE(gameTakesPointer(0));
    EXPECT_TRUE(menuHasScreen());
    App::destroyInstance();
    App::setHost(nullptr);
    World::destroy();
    game_state::reset();
    app_state::reset();
}
