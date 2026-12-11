// Unit G03: the player controllers without game data: the action handlers'
// slots and order, the end of the frame, the stick response curve and the
// smoothing (local/re/maps/input.md 3.4, 4.4, 5.1-5.2), the behaviour names,
// and scripted pad input going through MAInput, the message queue and
// MAPlayer to its controller. Each test names the original function whose
// rule it checks.
#include "PlayerTestSupport.h"
#include "core/X87.h"
#include "engine/core/GameTimer.h"
#include "game/player/ControlMap.h"
#include "game/player/CorporalController.h"
#include "game/player/MAInput.h"
#include "game/player/MAPlayer.h"
#include "game/player/MechController.h"
#include "game/player/PlayerController.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::MoeEntity;
namespace action = input_action;
using Fixture = game::test::PlayerFixture;

namespace {

// A controller that records which handler slot runs.
class RecordingController : public PlayerController {
public:
    std::vector<std::string> calls;
    void deactivate() override { calls.push_back("deactivate"); }
    void onAltMode() override {
        PlayerController::onAltMode();
        calls.push_back("28:alt");
    }
    void onJumpJets() override { calls.push_back("31:jump"); }
    void onThrottle() override { calls.push_back("32:throttle"); }
    void onLookPitch() override { calls.push_back("33:pitch"); }
    void onTurn() override { calls.push_back("36:turn"); }
    void onTwist() override { calls.push_back("37:twist"); }
    void onSpecial() override { calls.push_back("40:special"); }
    void onCycleWeapon() override { calls.push_back("41:cycle"); }
    void onFire() override { calls.push_back("48:fire"); }
    void onAction22() override { calls.push_back("49:22"); }
    void onToggleSteer() override { calls.push_back("55:steer"); }
    void onFrameEnd() override { calls.push_back("56:end"); }
    void onWhite() override { calls.push_back("57:white"); }
    void onBlack() override { calls.push_back("58:black"); }
};

InputEvent eventOf(int id, float value) {
    InputEvent e;
    e.id = id;
    e.update(value, 100);
    return e;
}

// The curve as input.md 5.1 writes it, in doubles.
float curveOf(float v) {
    const double s = v < 0.0f ? -1.0 : 1.0;
    double t = static_cast<double>(v) * s - 0.5;
    if (t < 0.0)
        t = 0.0;
    const double r = (static_cast<double>(v) * v * 1.0 + (t * s) * (t * s) * 1.0) * s;
    float out = static_cast<float>(r);
    return out < -1.0f ? -1.0f : (out > 1.0f ? 1.0f : out);
}

} // namespace

// MA 0x001979c0 PlayerController::OnAction, MA 0x001977b0 DispatchAction:
// events are stored and marked; the end of the frame runs the dirty actions'
// handlers in id order (ids 1, 3-20, 22-30 to their slots; 31 always), then
// unbinds, clearing the marks.
TEST(G03Controller, DispatchOrderAndSlots) {
    RecordingController c;
    for (int id : {20, 13, 4, 1, 22, 30, 29, 28, 0, 2, 21, 12})
        c.onAction(eventOf(id, 1.0f));
    EXPECT_TRUE(c.dirty(20));
    EXPECT_EQ(c.event(4).value, 1.0f);
    EXPECT_TRUE(c.calls.empty()) << "nothing runs before the end of the frame";
    c.onAction(eventOf(action::EndOfFrame, 0.0f));
    const std::vector<std::string> want = {"28:alt", "32:throttle", "40:special", "41:cycle", "48:fire",
                                           "49:22",  "55:steer",    "57:white",   "58:black", "56:end"};
    EXPECT_EQ(c.calls, want);
    for (int id = 0; id < 31; ++id)
        EXPECT_FALSE(c.dirty(id)) << id;
    EXPECT_TRUE(c.altMode()) << "action 1 non-zero and dirty";

    // A frame without action 1 leaves alt mode as it was; one with it at 0
    // clears it.
    c.calls.clear();
    c.onAction(eventOf(action::EndOfFrame, 0.0f));
    EXPECT_EQ(c.calls, std::vector<std::string>{"56:end"});
    EXPECT_TRUE(c.altMode());
    c.onAction(eventOf(action::AltMode, 0.0f));
    c.onAction(eventOf(action::EndOfFrame, 0.0f));
    EXPECT_FALSE(c.altMode());
}

// MA 0x00197590 PlayerController::OnActionInactive: only the end of the
// frame acts: Deactivate, then the unbind.
TEST(G03Controller, InactiveFrameEnd) {
    RecordingController c;
    c.onAction(eventOf(action::Throttle, 1.0f));
    c.onActionInactive(eventOf(action::Throttle, 1.0f));
    EXPECT_TRUE(c.calls.empty());
    c.onActionInactive(eventOf(action::EndOfFrame, 0.0f));
    EXPECT_EQ(c.calls, std::vector<std::string>{"deactivate"});
    EXPECT_FALSE(c.dirty(action::Throttle));
}

// The behaviour names (slot 5) and the defaults of the constructors (MA
// 0x00197720, 0x00183e30, 0x001840b0, 0x00184670, 0x00184f60, 0x00197a10,
// 0x001847f0).
TEST(G03Controller, ClassesAndDefaults) {
    NullController null;
    CorporalController corporal;
    FlyerController flyer;
    MoverController mover;
    MechControllerBase mechBase;
    MechController mech;
    EXPECT_STREQ(null.behaviourName(), "Generic Default Behavior");
    EXPECT_STREQ(corporal.behaviourName(), "Default Corporal Behavior");
    EXPECT_STREQ(flyer.behaviourName(), "Default Flyer Behavior");
    EXPECT_STREQ(mover.behaviourName(), "Default Mover Behavior");
    EXPECT_STREQ(mechBase.behaviourName(), "Default 'Mech Behavior");
    EXPECT_STREQ(mech.behaviourName(), "Default 'Mech Behavior");

    EXPECT_FALSE(null.invertY());
    EXPECT_FALSE(null.drivesCorporal());
    EXPECT_TRUE(corporal.invertY());
    EXPECT_TRUE(corporal.drivesCorporal());
    corporal.setInvertY(false);
    EXPECT_FALSE(corporal.invertY());
    EXPECT_EQ(corporal.param0(), static_cast<X87>(0.9f));
    EXPECT_EQ(corporal.param1(), static_cast<X87>(0.9f));
    EXPECT_EQ(corporal.param2(), static_cast<X87>(0.4f));
    EXPECT_EQ(corporal.param3(), static_cast<X87>(0.3f));
    EXPECT_EQ(corporal.mechParam0(), 0.0);
    EXPECT_EQ(mech.mechParam0(), static_cast<X87>(0.9f));
    EXPECT_EQ(mech.mechParam3(), static_cast<X87>(0.3f));
    EXPECT_EQ(mech.turnFactor(), 1.0);
    EXPECT_EQ(mech.heading(), 0.0);
    EXPECT_TRUE(mech.isTargetDead()) << "no vehicle";
}

// The stick response curve (MA 0x00184420, 0x00184970; input.md 5.1): the
// table of values from the formula.
TEST(G03Controller, StickCurveTable) {
    for (float v = -1.25f; v <= 1.25f; v += 0.0625f) {
        SCOPED_TRACE(v);
        EXPECT_EQ(applyStickCurve(v, kTwistCurve), curveOf(v));
        EXPECT_EQ(applyStickCurve(v, kPitchCurve), curveOf(v));
    }
    EXPECT_EQ(applyStickCurve(0.25f, kTwistCurve), 0.0625f);
    EXPECT_EQ(applyStickCurve(0.75f, kTwistCurve), 0.625f);
    EXPECT_EQ(applyStickCurve(-0.75f, kTwistCurve), -0.625f);
    EXPECT_EQ(applyStickCurve(1.0f, kTwistCurve), 1.0f) << "1.25 clamped";
    EXPECT_EQ(applyStickCurve(0.0f, kTwistCurve), 0.0f);
}

// MA 0x00184970 MechController::ReadSticks: throttle and lateral straight
// (0 unless dirty); the twist curved and smoothed at 3.5 per second toward
// the target, dropping at once to a smaller magnitude or to 0.
TEST(G03Controller, ReadSticksSmoothing) {
    engine::gameTimer().reset(0.0);
    engine::gameTimer().step(1.0 / 30.0, 0.0);
    const double dt = engine::gameTimer().frameDt();
    MechController c;
    float throttle = 1.0f;
    float lateral = 1.0f;
    float twist = 1.0f;
    c.readSticks(throttle, lateral, twist);
    EXPECT_EQ(throttle, 0.0f);
    EXPECT_EQ(lateral, 0.0f);
    EXPECT_EQ(twist, 0.0f);

    c.onAction(eventOf(action::Throttle, 0.5f));
    c.onAction(eventOf(action::Lateral, -0.25f));
    c.onAction(eventOf(action::Twist, 0.75f));
    c.readSticks(throttle, lateral, twist);
    EXPECT_EQ(throttle, 0.5f);
    EXPECT_EQ(lateral, -0.25f);
    const float target = curveOf(0.75f);
    const float first = static_cast<float>(dt * 3.5 * (static_cast<double>(target) - 0.0) + 0.0);
    EXPECT_EQ(twist, first);
    EXPECT_EQ(c.smoothedTwist(), static_cast<X87>(first));
    c.readSticks(throttle, lateral, twist);
    const float second = static_cast<float>(dt * 3.5 * (static_cast<double>(target) - first) + first);
    EXPECT_EQ(twist, second);

    // The smoothing closes a fixed share of the gap each frame, so it
    // approaches the target without passing it; a smaller magnitude takes
    // effect at once; the opposite sign starts from 0.
    float previous = twist;
    for (int i = 0; i < 60; ++i) {
        c.readSticks(throttle, lateral, twist);
        EXPECT_GE(twist, previous);
        EXPECT_LE(twist, target);
        previous = twist;
    }
    EXPECT_GT(twist, 0.62f);
    c.onAction(eventOf(action::Twist, 0.5f));
    c.readSticks(throttle, lateral, twist);
    EXPECT_EQ(twist, curveOf(0.5f));
    c.onAction(eventOf(action::Twist, -0.75f));
    c.readSticks(throttle, lateral, twist);
    EXPECT_EQ(twist, static_cast<float>(dt * 3.5 * static_cast<double>(curveOf(-0.75f))));
    c.onAction(eventOf(action::Twist, 0.0f));
    c.readSticks(throttle, lateral, twist);
    EXPECT_EQ(twist, 0.0f);
    EXPECT_EQ(c.smoothedTwist(), 0.0);
}

// MA 0x00197540 PlayerController::Bind and the subclasses' Bind (MA
// 0x001846a0, 0x00184f90, 0x00197a80, 0x00183e70): a vehicle of the wrong
// class binds only the camera.
TEST_F(Fixture, BindFiltersTheVehicle) {
    MoeEntity* corporal = make("MACorporal");
    MoeEntity* camera = make("MACameraFree");
    FlyerController flyer;
    flyer.bind(camera, corporal, nullptr);
    EXPECT_EQ(flyer.camera(), camera);
    EXPECT_EQ(flyer.vehicle(), nullptr);
    CorporalController plain;
    plain.bind(camera, corporal, nullptr);
    EXPECT_EQ(plain.vehicle(), corporal);
    EXPECT_FALSE(plain.isTargetDead()) << "1 hit point";
    MechController mech;
    mech.bind(camera, corporal, nullptr);
    EXPECT_EQ(mech.vehicle(), nullptr);
    NullController null;
    null.bind(camera, nullptr, nullptr);
    EXPECT_EQ(null.camera(), camera) << "an MACameraFree (unit G15)";
    MoeEntity* other = make("MACamera");
    null.bind(other, nullptr, nullptr);
    EXPECT_EQ(null.camera(), nullptr) << "a camera that is no MACameraFree";
}

// The input pipeline (gameobj.md 7, input.md 4): MAInput posts during its
// Update, the queue delivers after it, MAPlayer::OnInputMsg hands the events
// to its controller (made by AttachController: a NullController without a
// vehicle), and the end of the frame unbinds it. Blocked input, a frozen
// player or a missing camera send everything to OnActionInactive.
TEST_F(Fixture, ScriptedPadDrivesTheController) {
    auto* player = static_cast<MAPlayer*>(make("MAPlayer"));
    player->setExecuteEnabled(true);
    ASSERT_TRUE(player->activate());
    auto* input = static_cast<MAInput*>(make("MAInput", player));
    ASSERT_TRUE(input->activate());
    MoeEntity* camera = make("MACamera");
    player->setCameraUid(camera->uid());

    player->update(33); // AttachController makes the controller
    ASSERT_NE(player->controller(), nullptr);
    EXPECT_STREQ(player->controller()->behaviourName(), "Generic Default Behavior");

    setChannel(input::kChLeftY, 1, 0.5f);
    setChannel(input::kChRightX, 1, -1.0f);
    setChannel(input::kChA, 1, 1.0f);
    input->update(33);
    ASSERT_TRUE(engine::MoeMsgQueue::get().dispatchAll());
    const PlayerController& c = *player->controller();
    EXPECT_EQ(c.event(action::Throttle).value, 0.5f);
    EXPECT_EQ(c.event(action::Twist).value, -1.0f);
    EXPECT_EQ(c.event(action::FireSelected).value, 1.0f);
    EXPECT_FALSE(c.dirty(action::Throttle)) << "the end of the frame unbound it";

    // Blocked input: the events are not stored.
    PlayerList::setInputBlocked(true);
    setChannel(input::kChLeftY, 1, -0.5f);
    input->update(33);
    ASSERT_TRUE(engine::MoeMsgQueue::get().dispatchAll());
    EXPECT_EQ(c.event(action::Throttle).value, 0.5f);
    PlayerList::setInputBlocked(false);

    // Without the camera in the library, likewise.
    player->setCameraUid(0);
    input->update(33);
    ASSERT_TRUE(engine::MoeMsgQueue::get().dispatchAll());
    EXPECT_EQ(c.event(action::Throttle).value, 0.5f);
    player->setCameraUid(camera->uid());
    input->update(33);
    ASSERT_TRUE(engine::MoeMsgQueue::get().dispatchAll());
    EXPECT_EQ(c.event(action::Throttle).value, -0.5f);

    // A player not executing gets no messages at all.
    player->setExecuteEnabled(false);
    setChannel(input::kChLeftY, 1, 0.25f);
    input->update(33);
    ASSERT_TRUE(engine::MoeMsgQueue::get().dispatchAll());
    EXPECT_EQ(c.event(action::Throttle).value, -0.5f);
}
