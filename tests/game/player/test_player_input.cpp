// Unit G03: the logical actions without game data: InputEvent's edges and
// times, the combine modes, the control map's bindings for every thumbstick
// and button layout (local/re/maps/input.md 3.3), the shift rule, the active
// bit, and MAInput with its messages. Each test names the original function
// whose rule it checks.
#include "PlayerTestSupport.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeMsg.h"
#include "game/player/ControlMap.h"
#include "game/player/InputEvent.h"
#include "game/player/MAInput.h"
#include "game/player/MAInputMsg.h"
#include "game/player/MAPlayer.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <map>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using moe::Variant;
namespace action = input_action;
namespace flag = input_action_flag;
using Fixture = game::test::PlayerFixture;

namespace {

// The channels an action reads, by channel number.
std::vector<int> channelsOf(const ControlMap& map, int a, const input::InputLayer& layer) {
    std::vector<int> out;
    for (const float* p : map.action(a).inputs) {
        for (int ch = 0; ch < input::kChannelCount; ++ch) {
            if (p == &layer.channels().get(ch, map.device())->value)
                out.push_back(ch);
        }
    }
    return out;
}

// A map of device `device` bound with the given layouts, as Setup binds it.
void bindWith(ControlMap& map, int device, int stick, int button) {
    map.init(device, false);
    map.setSchemes(stick, button);
    map.clearBindings();
    map.bindWhiteBlack();
    map.bindThumbsticks();
    map.bindButtons();
}

// An entity that records the input messages it receives.
class MessageLog : public MoeEntity {
public:
    void handleMessage(engine::MoeMsg& msg) override {
        if (msg.type() == MAInputMsg::kType)
            messages.push_back(static_cast<const MAInputMsg&>(msg));
    }
    std::vector<MAInputMsg> messages;
};

} // namespace

// MA 0x00183d50 InputEvent::InputEvent, MA 0x00183d70 InputEvent::Update, MA
// 0x000d2350 InputEvent::WasPressed: the edge stamp, the held and released
// times (the stamp difference as a signed int, +2^32 when negative, times
// 0.001f), the delta that lags a frame.
TEST(G03InputEvent, UpdateAndPress) {
    InputEvent e;
    EXPECT_EQ(e.id, -1);
    EXPECT_EQ(e.value, 0.0f);
    EXPECT_FALSE(e.wasPressed());

    e.update(0.5f, 1000);
    EXPECT_EQ(e.lastEdgeMs, 1000u);
    EXPECT_EQ(e.heldSeconds, 0.0f);
    EXPECT_TRUE(e.wasPressed());
    e.update(0.75f, 1250);
    EXPECT_EQ(e.lastEdgeMs, 1000u);
    EXPECT_EQ(e.heldSeconds, static_cast<float>(250.0 * static_cast<double>(0.001f)));
    EXPECT_EQ(e.releasedSeconds, 0.0f);
    EXPECT_FALSE(e.wasPressed());
    EXPECT_EQ(e.delta, 0.5f) << "the old value minus the one before it";
    e.update(0.0f, 1500);
    EXPECT_EQ(e.lastEdgeMs, 1500u);
    EXPECT_EQ(e.heldSeconds, 0.0f);
    EXPECT_EQ(e.releasedSeconds, 0.0f);
    EXPECT_EQ(e.delta, 0.25f);
    e.update(0.0f, 1700);
    EXPECT_EQ(e.releasedSeconds, static_cast<float>(200.0 * static_cast<double>(0.001f)));

    // A stamp before the edge: the signed difference plus 2^32.
    e.update(0.0f, 1400);
    EXPECT_EQ(e.releasedSeconds, static_cast<float>((-100.0 + 4294967296.0) * static_cast<double>(0.001f)));
}

// MA 0x00192a90, 0x00192ac0, 0x00192b30, 0x00192bc0, 0x00192c00: the combine
// modes.
TEST(G03InputAction, CombineModes) {
    const float a = 0.5f;
    const float b = -0.5f;
    const float c = 0.25f;
    const float zero = 0.0f;
    const InputAction::Inputs inputs{&zero, &a, &b, &c};
    EXPECT_EQ(InputAction::combine(inputs, flag::CombineMaxAbs), 0.5) << "equal magnitudes keep the first";
    EXPECT_EQ(InputAction::combine(inputs, flag::CombineMinAbs), 0.0);
    EXPECT_EQ(InputAction::combine({&a, &b, &c}, flag::CombineMinAbs), 0.25);
    EXPECT_EQ(InputAction::combine(inputs, flag::CombineFirstNonZero), 0.5);
    EXPECT_EQ(InputAction::combine(inputs, flag::CombineSum), 0.25);
    EXPECT_EQ(InputAction::combine(inputs, 0x3), 0.0) << "an unknown mode gives 0";
    EXPECT_EQ(InputAction::combine({}, flag::CombineMinAbs), 0.0);
    const float big = 3.0f;
    EXPECT_EQ(InputAction::combine({&big}, flag::CombineMinAbs), 0.0) << "the 2.0 sentinel stays";
    EXPECT_EQ(InputAction::combine({}, flag::CombineMaxAbs), 0.0);
}

// MA 0x00236670 StaticInit_InputActionNames: thirty names and an empty one.
TEST(G03InputAction, ActionNames) {
    EXPECT_EQ(inputActionName(0), "[Pause]");
    EXPECT_EQ(inputActionName(action::JumpJets), "[Jumpjets]");
    EXPECT_EQ(inputActionName(action::FireSelected), "[Fire Selected Weapon]");
    EXPECT_EQ(inputActionName(action::White), "[Team Chat]");
    EXPECT_EQ(inputActionName(action::Black), "");
    EXPECT_EQ(inputActionName(31), "");
}

// MA 0x00193080 ControlMap::ClearBindings, MA 0x001931b0 BindWhiteBlack, MA
// 0x00193270 BindThumbsticks, MA 0x00193510 BindButtons: every layout of
// input.md 3.3, the flags and the primed events.
TEST_F(Fixture, ControlMapBindings) {
    using Map = std::map<int, std::vector<int>>;
    const int LS = input::kChLeftThumb, RS = input::kChRightThumb, LT = input::kChLeftTrigger,
              RT = input::kChRightTrigger, A = input::kChA, B = input::kChB, X = input::kChX, Y = input::kChY;
    // jump jets, cycle, energy, ballistic, missile, fire, defensive, special
    const std::map<int, Map> buttons = {
        {0, {{3, {LS}}, {13, {LT}}, {15, {X}}, {16, {Y}}, {17, {B}}, {20, {RT, A}}, {18, {RS}}, {12, {RS}}}},
        {1, {{3, {LS}}, {13, {RS}}, {15, {X}}, {16, {Y}}, {17, {B}}, {20, {RT, A}}, {18, {LT}}, {12, {LT}}}},
        {2, {{3, {LT}}, {13, {RS}}, {15, {X}}, {16, {Y}}, {17, {B}}, {20, {RT}}, {18, {A}}, {12, {A}}}},
        {3, {{3, {RS}}, {13, {LT}}, {15, {X}}, {16, {Y}}, {17, {B}}, {20, {RT, A}}, {18, {LS}}, {12, {LS}}}},
        {4, {{3, {RS}}, {13, {}}, {15, {X}}, {16, {Y}}, {17, {B}}, {20, {RT, A}}, {18, {LT}}, {12, {LT}}}},
        {5, {{3, {LT}}, {13, {}}, {15, {X}}, {16, {Y}}, {17, {B}}, {20, {RT}}, {18, {A}}, {12, {A}}}},
    };
    for (const int stick : {0, 1, 2, -1}) {
        for (const int button : {0, 1, 2, 3, 4, 5, 6, -1}) {
            SCOPED_TRACE("stick " + std::to_string(stick) + " button " + std::to_string(button));
            ControlMap map;
            bindWith(map, 3, stick, button);
            Map expected = buttons.at(button >= 0 && button <= 5 ? button : 0);
            if (stick == 1)
                expected.insert({{4, {input::kChRightY}},
                                 {8, {input::kChRightX}},
                                 {5, {input::kChLeftY}},
                                 {9, {input::kChLeftX}}});
            else
                expected.insert({{4, {input::kChLeftY}},
                                 {8, {input::kChLeftX}},
                                 {5, {input::kChRightY}},
                                 {9, {input::kChRightX}}});
            expected.insert({{29, {input::kChWhite}}, {30, {input::kChBlack}}});
            for (int a = 0; a < ControlMap::kActionCount; ++a) {
                SCOPED_TRACE(a);
                const auto it = expected.find(a);
                const std::vector<int> want = it != expected.end() ? it->second : std::vector<int>{};
                EXPECT_EQ(channelsOf(map, a, *m_layer), want);
                EXPECT_EQ(map.action(a).flags, it != expected.end() ? 0xa111u : 0x111u);
                EXPECT_EQ(map.action(a).event.id, a);
                EXPECT_EQ(map.action(a).event.value, 0.0f);
                EXPECT_EQ(map.action(a).event.previousValue, 0.0f);
                EXPECT_TRUE(map.action(a).required.empty());
                EXPECT_TRUE(map.action(a).excluded.empty());
            }
        }
    }
}

// MA 0x00192da0 ControlMap::EvaluateAll, MA 0x00192d00 EvaluateAction, MA
// 0x00192a60 GetActionEvent: a bound action is active every frame, even at
// 0; an unbound one never; the stick's value goes through.
TEST_F(Fixture, ControlMapEvaluate) {
    ControlMap map;
    bindWith(map, 2, 0, 0);
    setChannel(input::kChLeftY, 2, 0.75f);
    engine::gameTimer().reset(2.0);
    map.evaluateAll();
    InputEvent e;
    ASSERT_TRUE(map.getActionEvent(action::Throttle, e));
    EXPECT_EQ(e.value, 0.75f);
    EXPECT_EQ(e.id, action::Throttle);
    EXPECT_EQ(e.lastEdgeMs, 2000u);
    EXPECT_TRUE(map.getActionEvent(action::CycleWeapon, e)) << "a bound action at 0 is still sent";
    EXPECT_EQ(e.value, 0.0f);
    EXPECT_FALSE(map.getActionEvent(0, e));
    EXPECT_FALSE(map.getActionEvent(action::AltMode, e));
    EXPECT_FALSE(map.getActionEvent(21, e));
}

// MA 0x00192da0: after action 1 (the shift) is non-zero, the bound actions
// (0x2000) are inactive; MA 0x00192c80 ModifiersSatisfied: required and
// excluded inputs.
TEST_F(Fixture, ControlMapShiftAndModifiers) {
    ControlMap map;
    bindWith(map, 1, 0, 0);
    const float on = 1.0f;
    const float off = 0.0f;
    map.action(action::AltMode).inputs.push_back(&on);
    map.evaluateAll();
    InputEvent e;
    EXPECT_TRUE(map.getActionEvent(action::AltMode, e));
    EXPECT_EQ(e.value, 1.0f);
    EXPECT_FALSE(map.getActionEvent(action::Throttle, e)) << "suppressed while shifted";
    EXPECT_FALSE(map.getActionEvent(action::FireSelected, e));

    map.action(action::AltMode).inputs.clear();
    map.action(action::AltMode).inputs.push_back(&off);
    map.evaluateAll();
    EXPECT_TRUE(map.getActionEvent(action::Throttle, e));

    InputAction& a = map.action(7);
    a.inputs.push_back(&on);
    a.flags = flag::Cleared;
    a.required.push_back(&off);
    EXPECT_FALSE(map.modifiersSatisfied(7));
    map.evaluateAction(7, false);
    EXPECT_FALSE(map.getActionEvent(7, e));
    a.required.clear();
    a.required.push_back(&on);
    EXPECT_TRUE(map.modifiersSatisfied(7));
    a.excluded.push_back(&on);
    EXPECT_FALSE(map.modifiersSatisfied(7));
    a.excluded.clear();
    a.flags |= flag::SuppressWithoutShift;
    map.evaluateAction(7, false);
    EXPECT_FALSE(map.getActionEvent(7, e)) << "0x1000: inactive without the shift";
    map.evaluateAction(7, true);
    EXPECT_TRUE(map.getActionEvent(7, e));
}

// MA 0x001424f0 MAInput::MAInput, 0x001423a0, 0x001422c0, 0x001429a0,
// 0x001428d0 / 0x00142a30: defaults, name, parents, validation and the
// CameraController key (0 by default, MAEntity's keys untouched).
TEST_F(Fixture, MAInputBasics) {
    MAInput input;
    EXPECT_EQ(input.device(), 0);
    EXPECT_FALSE(input.cameraOnly());
    EXPECT_TRUE(input.connected());
    EXPECT_TRUE(input.hasFlag(engine::moe_flag::Group));
    EXPECT_STREQ(input.typeName(), "Gamepad (user control)");
    EXPECT_EQ(input.classInfo()->name, "MAInput");

    MoeEntity* player = make("MAPlayer");
    MoeEntity* terrain = make("MATerrain");
    EXPECT_TRUE(input.isValidParent(player));
    EXPECT_FALSE(input.isValidParent(terrain));
    EXPECT_FALSE(input.isValidParent(nullptr));
    input.setCameraOnly(true);
    EXPECT_TRUE(input.isValidParent(terrain));

    std::string error;
    EXPECT_FALSE(input.validate(nullptr, error));
    EXPECT_EQ(error, "MAInput must have a parent");
    input.attachTo(terrain, true);
    error.clear();
    EXPECT_FALSE(input.validate(nullptr, error));
    EXPECT_EQ(error, "MAInput parent must be a player");
    input.unlink();

    moe::PropertyBag empty;
    input.setCameraOnly(true);
    input.setHitPoints(7);
    ASSERT_TRUE(input.loadProperties(empty));
    EXPECT_FALSE(input.cameraOnly()) << "the default is 0, not the current value";
    EXPECT_EQ(input.hitPoints(), 7) << "MAEntity's keys are not read";
    moe::PropertyBag bag;
    bag.set("CameraController", Variant::makeInt32(1));
    input.loadProperties(bag);
    EXPECT_TRUE(input.cameraOnly());
    moe::PropertyBag out;
    ASSERT_TRUE(input.saveProperties(out));
    EXPECT_EQ(out.size(), 1u);
    EXPECT_EQ(out.get("CameraController", Variant::makeInt32(0)).asInt32(), 1);
}

// MA 0x00142600 MAInput::Activate: under an MAPlayer the device is the
// port + 1 (4 when camera-only) and the player's input is active; under
// anything else activation fails.
TEST_F(Fixture, MAInputActivate) {
    auto* player = static_cast<MAPlayer*>(make("MAPlayer"));
    player->setPort(2);
    auto* input = static_cast<MAInput*>(make("MAInput", player));
    ASSERT_TRUE(input->activate());
    EXPECT_EQ(input->device(), 3);
    EXPECT_TRUE(player->inputActive());
    EXPECT_EQ(input->controlMap().device(), 3);

    auto* camera = static_cast<MAInput*>(make("MAInput", player));
    camera->setCameraOnly(true);
    ASSERT_TRUE(camera->activate());
    EXPECT_EQ(camera->device(), 4);

    auto* orphan = static_cast<MAInput*>(make("MAInput", make("MATerrain")));
    EXPECT_FALSE(orphan->activate());
}

// MA 0x001423b0 MAInput::SendActions, MA 0x00192960 MAInputMsg::Post, MA
// 0x00142740 MAInput::Tick: one message per active action in id order, then
// the end marker (31) carrying action 30's event; each with the device. A
// camera-only pad sends nothing.
TEST_F(Fixture, MAInputSendsTheActionStream) {
    auto* player = static_cast<MAPlayer*>(make("MAPlayer"));
    auto* input = static_cast<MAInput*>(make("MAInput", player));
    ASSERT_TRUE(input->activate());
    setChannel(input::kChLeftY, 1, -0.5f);
    setChannel(input::kChRightTrigger, 1, 1.0f);
    setChannel(input::kChBlack, 1, 1.0f);

    MessageLog log;
    log.setExecuteEnabled(true);
    input->sendActions(&log);
    EXPECT_EQ(engine::MoeMsgQueue::get().size(), 15u);
    ASSERT_TRUE(engine::MoeMsgQueue::get().dispatchAll());
    const std::vector<int> ids = {3, 4, 5, 8, 9, 12, 13, 15, 16, 17, 18, 20, 29, 30, 31};
    ASSERT_EQ(log.messages.size(), ids.size());
    for (std::size_t i = 0; i < ids.size(); ++i) {
        EXPECT_EQ(log.messages[i].event().id, ids[i]);
        EXPECT_EQ(log.messages[i].device(), 1);
        EXPECT_EQ(log.messages[i].type(), 0x67);
        EXPECT_EQ(log.messages[i].sender(), static_cast<engine::MoeMsgReceiver*>(input));
    }
    EXPECT_EQ(log.messages[1].event().value, -0.5f);
    EXPECT_EQ(log.messages[11].event().value, 1.0f);
    const InputEvent& black = log.messages[13].event();
    const InputEvent& end = log.messages[14].event();
    EXPECT_EQ(end.value, black.value) << "the marker is action 30's event renumbered";
    EXPECT_EQ(end.lastEdgeMs, black.lastEdgeMs);

    // Through Update (Tick) the messages go to the parent player.
    input->update(33);
    EXPECT_EQ(engine::MoeMsgQueue::get().size(), 15u);
    engine::MoeMsgQueue::get().clear();
    input->setCameraOnly(true);
    input->update(33);
    EXPECT_TRUE(engine::MoeMsgQueue::get().empty());
}

// MA 0x00142360 MAInput::IsConnected: a pad that is not plugged in is
// marked disconnected once and stays so.
TEST_F(Fixture, MAInputConnection) {
    MAInput input;
    input.setDevice(1);
    EXPECT_FALSE(input.isConnected()) << "no pad on port 0";
    EXPECT_FALSE(input.connected());
    MAInput camera;
    camera.setCameraOnly(true);
    EXPECT_TRUE(camera.isConnected()) << "a camera-only pad is not asked";
}
