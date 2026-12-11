// OpenMA's virtual Xbox controllers: the keyboard and mouse mapping, the
// gamepad mapping, which device feeds which port, the mouse as the right
// stick, and the rumble sent back to the gamepads. None of this has an
// original counterpart; the tests pin the documented behaviour
// (docs/controls.md).
#include "input/Pads.h"
#include "input/VirtualPad.h"
#include "input/XboxPad.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <vector>

using namespace ma;
using namespace ma::input;
using platform::GamepadAxis;
using platform::GamepadButton;
using platform::Key;
using platform::MouseButton;

namespace {

KeyboardMouseSample keys(std::initializer_list<Key> down) {
    KeyboardMouseSample s;
    for (Key k : down)
        s.keys.set(static_cast<std::size_t>(k));
    return s;
}

std::uint32_t mouseBit(MouseButton b) {
    return 1u << static_cast<int>(b);
}

XInputGamepad report(const KeyboardMouseSample& s, double dt = 0.016) {
    MouseStick mouse;
    return keyboardMouseReport(s, defaultKeyBindings(), mouse, dt, MouseSettings{}, true);
}

platform::GamepadState pad(std::uint32_t id, std::string guid = "03000000de280000ff11000001000000") {
    platform::GamepadState g;
    g.id = id;
    g.name = "Test pad";
    g.guid = std::move(guid);
    g.hasRumble = true;
    return g;
}

void setAxis(platform::GamepadState& g, GamepadAxis a, float v) {
    g.axes[static_cast<std::size_t>(a)] = v;
}
void press(platform::GamepadState& g, GamepadButton b) {
    g.buttons.set(static_cast<std::size_t>(b));
}

} // namespace

// The default keyboard layout (docs/controls.md): WASD the left stick, the
// number keys the weapon groups, Space the jump jets, Escape Start.
TEST(VirtualPad, DefaultKeyboardLayout) {
    const XInputGamepad none = report({});
    EXPECT_EQ(none, XInputGamepad{});

    XInputGamepad g = report(keys({Key::W}));
    EXPECT_EQ(g.thumbLY, 32767);
    EXPECT_EQ(g.thumbLX, 0);
    g = report(keys({Key::A}));
    EXPECT_EQ(g.thumbLX, -32767);
    // A diagonal is a full deflection in all (OpenMA): each axis at 1/sqrt(2)
    // past the dead zone, so the stick's vector the walk and the jump jets
    // read has length 1, not sqrt(2).
    g = report(keys({Key::W, Key::D}));
    EXPECT_EQ(g.thumbLY, stickRawFor(kKeyDiagonal));
    EXPECT_EQ(g.thumbLX, stickRawFor(kKeyDiagonal));
    EXPECT_NEAR(std::hypot(stickValue(g.thumbLX), stickValue(g.thumbLY)), 1.0, 1e-4);
    g = report(keys({Key::S, Key::A}));
    EXPECT_EQ(g.thumbLY, stickRawFor(-kKeyDiagonal));
    EXPECT_EQ(g.thumbLX, stickRawFor(-kKeyDiagonal));
    // The right stick's keys aim each axis on its own.
    g = report(keys({Key::I, Key::L}));
    EXPECT_EQ(g.thumbRY, 32767);
    EXPECT_EQ(g.thumbRX, 32767);
    // Opposite directions cancel.
    g = report(keys({Key::W, Key::S}));
    EXPECT_EQ(g.thumbLY, 0);

    g = report(keys({Key::Num1, Key::Num2, Key::Num3}));
    EXPECT_EQ(g.at(AnalogButton::X), 255); // Energy
    EXPECT_EQ(g.at(AnalogButton::Y), 255); // Ballistic
    EXPECT_EQ(g.at(AnalogButton::B), 255); // Missile
    EXPECT_EQ(g.at(AnalogButton::A), 0);

    g = report(keys({Key::Space, Key::Escape, Key::Tab, Key::Up, Key::Right}));
    EXPECT_EQ(g.buttons, xbutton::kLeftThumb | xbutton::kStart | xbutton::kBack | xbutton::kDpadUp |
                             xbutton::kDpadRight);

    g = report(keys({Key::Q, Key::Return, Key::Z, Key::C, Key::I, Key::L}));
    EXPECT_EQ(g.at(AnalogButton::LeftTrigger), 255);
    EXPECT_EQ(g.at(AnalogButton::A), 255);
    EXPECT_EQ(g.at(AnalogButton::White), 255);
    EXPECT_EQ(g.at(AnalogButton::Black), 255);
    EXPECT_EQ(g.thumbRY, 32767);
    EXPECT_EQ(g.thumbRX, 32767);
}

// The mouse buttons and the wheel: left = right trigger (fire), right =
// right stick click (special), wheel down = left trigger (cycle groups).
TEST(VirtualPad, MouseButtonsAndWheel) {
    KeyboardMouseSample s;
    s.mouseButtons = mouseBit(MouseButton::Left) | mouseBit(MouseButton::Right);
    XInputGamepad g = report(s);
    EXPECT_EQ(g.at(AnalogButton::RightTrigger), 255);
    EXPECT_EQ(g.buttons, xbutton::kRightThumb);
    s = {};
    s.wheel = -1.0f;
    g = report(s);
    EXPECT_EQ(g.at(AnalogButton::LeftTrigger), 255);
    s.wheel = 1.0f;
    g = report(s);
    EXPECT_EQ(g.at(AnalogButton::LeftTrigger), 0);
}

// Through the ported driver, a bound key reads as the channel's full value
// and a mouse button as the right trigger's.
TEST(VirtualPad, KeysReachTheChannels) {
    Pads pads;
    pads.sample(keys({Key::W, Key::Num2}), {}, 0.016);
    pads.layer().frameClock(1.0);
    pads.layer().update(true);
    const ChannelTable& t = pads.layer().channels();
    EXPECT_EQ(t.value(kChLeftY, 1), 1.0f);
    EXPECT_EQ(t.value(kChY, 1), 1.0f);
    EXPECT_TRUE(t.wasPressed(kChY, 0));
    EXPECT_TRUE(t.menuUpPressed(0)); // the digitised stick
    EXPECT_TRUE(pads.layer().isDeviceConnected(1));
    EXPECT_FALSE(pads.layer().isDeviceConnected(2));
}

// stickRawFor undoes the driver's dead zone and rescale: the channel reads
// the deflection asked for (to float precision), and the smallest one still
// clears the dead zone.
TEST(VirtualPad, StickRawForInvertsTheDeadZone) {
    EXPECT_EQ(stickRawFor(0.0f), 0);
    EXPECT_EQ(stickRawFor(1.0f), 32767);
    EXPECT_EQ(stickRawFor(-1.0f), -32767);
    EXPECT_EQ(stickRawFor(2.0f), 32767);
    EXPECT_EQ(stickRawFor(std::nanf("")), 0);
    for (int i = 1; i <= 1000; ++i) {
        const float d = static_cast<float>(i) / 1000.0f;
        EXPECT_NEAR(stickValue(stickRawFor(d)), d, 5e-5f) << d;
        EXPECT_NEAR(stickValue(stickRawFor(-d)), -d, 5e-5f) << d;
    }
    EXPECT_GT(stickValue(stickRawFor(1e-6f)), 0.0f);
    EXPECT_LT(stickValue(stickRawFor(-1e-6f)), 0.0f);
}

// OpenMA: the mouse's speed is the right stick's deflection, with
// sensitivity and smoothing; at rest it decays to zero.
TEST(VirtualPad, MouseStick) {
    MouseSettings direct;
    direct.smoothing = 0.0f;
    MouseStick m;
    // 10 px in 10 ms is 1000 px/s: full deflection at sensitivity 1.
    auto raw = m.update({10.0f, 0.0f}, 0.01, direct);
    EXPECT_EQ(raw[0], 32767);
    EXPECT_EQ(raw[1], 0);
    raw = m.update({5.0f, 0.0f}, 0.01, direct);
    EXPECT_FLOAT_EQ(m.x(), 0.5f);
    EXPECT_NEAR(stickValue(raw[0]), 0.5f, 5e-5f);
    // Forward (up the screen) pushes the stick up; invertY reverses it.
    raw = m.update({0.0f, -2.0f}, 0.01, direct);
    EXPECT_FLOAT_EQ(m.y(), 0.2f);
    MouseSettings inverted = direct;
    inverted.invertY = true;
    raw = m.update({0.0f, -2.0f}, 0.01, inverted);
    EXPECT_FLOAT_EQ(m.y(), -0.2f);
    // Sensitivity scales the speed.
    MouseSettings fast = direct;
    fast.sensitivity = 4.0f;
    m.update({1.0f, 0.0f}, 0.01, fast);
    EXPECT_FLOAT_EQ(m.x(), 0.4f);

    // Smoothing: the stick moves toward the target by 1 - exp(-dt / s).
    MouseSettings smooth;
    smooth.smoothing = 0.05f;
    MouseStick s;
    s.update({10.0f, 0.0f}, 0.01, smooth);
    EXPECT_NEAR(s.x(), 1.0f - std::exp(-0.2f), 1e-6f);
    for (int i = 0; i < 200 && s.x() != 0.0f; ++i)
        s.update({}, 0.01, smooth);
    EXPECT_EQ(s.x(), 0.0f);
    // No time, no change.
    s.update({100.0f, 0.0f}, 0.0, smooth);
    EXPECT_EQ(s.x(), 0.0f);
}

// The mouse and the keys on the right stick: the larger deflection wins
// per axis; with mouse look off the mouse is ignored.
TEST(VirtualPad, MouseAndKeysShareTheRightStick) {
    KeyboardMouseSample s = keys({Key::J});
    s.mouseDelta = {4.0f, 0.0f};
    MouseStick mouse;
    MouseSettings ms;
    ms.smoothing = 0.0f;
    XInputGamepad g = keyboardMouseReport(s, defaultKeyBindings(), mouse, 0.01, ms, true);
    EXPECT_EQ(g.thumbRX, -32767); // the key's full deflection beats 0.4
    s = {};
    s.mouseDelta = {4.0f, -4.0f};
    g = keyboardMouseReport(s, defaultKeyBindings(), mouse, 0.01, ms, true);
    EXPECT_EQ(g.thumbRX, stickRawFor(0.4f));
    EXPECT_EQ(g.thumbRY, stickRawFor(0.4f));
    g = keyboardMouseReport(s, defaultKeyBindings(), mouse, 0.01, ms, false);
    EXPECT_EQ(g.thumbRX, 0);
    EXPECT_EQ(g.thumbRY, 0);
}

// Any SDL gamepad laid out as the Xbox controller: the face buttons by
// position, the triggers by travel, LB = White, RB = Black, Y up.
TEST(VirtualPad, GamepadReport) {
    platform::GamepadState g = pad(1);
    press(g, GamepadButton::South);
    press(g, GamepadButton::North);
    press(g, GamepadButton::LeftShoulder);
    press(g, GamepadButton::RightShoulder);
    press(g, GamepadButton::Back);
    press(g, GamepadButton::LeftStick);
    press(g, GamepadButton::DpadLeft);
    setAxis(g, GamepadAxis::LeftTrigger, 0.5f);
    setAxis(g, GamepadAxis::RightTrigger, 1.0f);
    setAxis(g, GamepadAxis::LeftX, -1.0f);
    setAxis(g, GamepadAxis::LeftY, -1.0f); // SDL: up is negative
    setAxis(g, GamepadAxis::RightX, 0.25f);
    setAxis(g, GamepadAxis::RightY, 0.5f);
    const XInputGamepad r = gamepadReport(g, defaultPadBindings());
    EXPECT_EQ(r.at(AnalogButton::A), 255);
    EXPECT_EQ(r.at(AnalogButton::Y), 255);
    EXPECT_EQ(r.at(AnalogButton::B), 0);
    EXPECT_EQ(r.at(AnalogButton::White), 255);
    EXPECT_EQ(r.at(AnalogButton::Black), 255);
    EXPECT_EQ(r.at(AnalogButton::LeftTrigger), 128); // 127.5 rounded
    EXPECT_EQ(r.at(AnalogButton::RightTrigger), 255);
    EXPECT_EQ(r.buttons, xbutton::kBack | xbutton::kLeftThumb | xbutton::kDpadLeft);
    EXPECT_EQ(r.thumbLX, -32767);
    EXPECT_EQ(r.thumbLY, 32767);
    EXPECT_EQ(r.thumbRX, 8192); // 0.25 x 32767 = 8191.75
    EXPECT_EQ(r.thumbRY, -16384);

    // White and Black move to other buttons; a trigger bound to a digital
    // control counts from half travel.
    PadBindings b = defaultPadBindings();
    b[index(Control::White)] = Source::padButton(GamepadButton::Misc1);
    b[index(Control::Start)] = Source::padAxis(GamepadAxis::LeftTrigger, 1);
    const XInputGamepad r2 = gamepadReport(g, b);
    EXPECT_EQ(r2.at(AnalogButton::White), 0);
    EXPECT_NE(r2.buttons & xbutton::kStart, 0);
    setAxis(g, GamepadAxis::LeftTrigger, 0.49f);
    EXPECT_EQ(gamepadReport(g, b).buttons & xbutton::kStart, 0);
}

// Several devices on one port: buttons OR-ed, analog buttons and stick
// axes by the larger.
TEST(VirtualPad, MergeReports) {
    XInputGamepad a;
    a.buttons = xbutton::kStart;
    a.at(AnalogButton::A) = 40;
    a.thumbLX = 1000;
    a.thumbRY = -20000;
    XInputGamepad b;
    b.buttons = xbutton::kBack;
    b.at(AnalogButton::A) = 200;
    b.thumbLX = -3000;
    b.thumbRY = 10000;
    mergeReport(a, b);
    EXPECT_EQ(a.buttons, xbutton::kStart | xbutton::kBack);
    EXPECT_EQ(a.at(AnalogButton::A), 200);
    EXPECT_EQ(a.thumbLX, -3000);
    EXPECT_EQ(a.thumbRY, -20000);
}

// Ports: by default the keyboard and the first pad feed port 1, further
// pads ports 2-4; an assigned pad takes its port and the automatic ones
// skip it. Two pads of one model are told apart by their order.
TEST(VirtualPad, PortAssignment) {
    std::vector<platform::GamepadState> list = {pad(10), pad(11), pad(12, "another")};
    ControlSettings s;
    EXPECT_EQ(assignPadPorts(list, s), (std::vector<int>{0, 1, 2}));
    EXPECT_EQ(padKey(list, 0), list[0].guid);
    EXPECT_EQ(padKey(list, 1), list[0].guid + ".2");
    EXPECT_EQ(padKey(list, 2), "another");
    s.assignPort(padKey(list, 1), 0);
    s.assignPort("another", -1);
    EXPECT_EQ(assignPadPorts(list, s), (std::vector<int>{1, 0, -1}));

    Pads pads;
    pads.settings().assignPort(padKey(list, 1), 0);
    press(list[0], GamepadButton::Start);
    press(list[1], GamepadButton::South);
    pads.sample(keys({Key::W}), list, 0.016);
    EXPECT_EQ(pads.gamepadPorts(), (std::vector<int>{1, 0, 2}));
    // Port 1: the keyboard and the second pad.
    EXPECT_TRUE(pads.port(0).connected);
    EXPECT_EQ(pads.port(0).gamepad.thumbLY, 32767);
    EXPECT_EQ(pads.port(0).gamepad.at(AnalogButton::A), 255);
    EXPECT_EQ(pads.port(1).gamepad.buttons, xbutton::kStart);
    EXPECT_TRUE(pads.port(2).connected);
    EXPECT_FALSE(pads.port(3).connected);

    // The keyboard on no port; focus rules.
    pads.settings().keyboardPort = -1;
    pads.sample(keys({Key::W}), {}, 0.016);
    EXPECT_FALSE(pads.port(0).connected);
    pads.settings().keyboardPort = 3;
    pads.sample(keys({Key::W}), {}, 0.016, {.keyboard = false});
    EXPECT_TRUE(pads.port(3).connected);
    EXPECT_EQ(pads.port(3).gamepad.thumbLY, 0);
    KeyboardMouseSample click;
    click.mouseButtons = mouseBit(MouseButton::Left);
    pads.pointerLock().update({.enabled = true, .gameplay = true, .focused = true});
    pads.pointerLock().update({.enabled = true, .gameplay = true, .focused = true, .dt = 1.0});
    pads.sample(click, {}, 0.016, {.mouse = false});
    EXPECT_EQ(pads.port(3).gamepad.at(AnalogButton::RightTrigger), 0);
    pads.sample(click, {}, 0.016, {.active = false});
    EXPECT_EQ(pads.port(3).gamepad.at(AnalogButton::RightTrigger), 0);
    pads.sample(click, {}, 0.016);
    EXPECT_EQ(pads.port(3).gamepad.at(AnalogButton::RightTrigger), 255);
}

// The motor speeds a port's rumble requests set go to the SDL pads that
// feed the port: when they change, again every second while they run, and
// nothing with vibration off or the window inactive.
TEST(VirtualPad, RumbleReachesThePadsOfThePort) {
    std::vector<platform::GamepadState> list = {pad(10), pad(11)};
    list[1].hasRumble = false;
    Pads pads;
    pads.sample({}, list, 0.016);
    pads.layer().frameClock(1.0);
    pads.layer().update(true);
    ASSERT_TRUE(pads.layer().pad().setRumble(0.5f, 1.0f, 0));
    std::vector<RumbleRequest> sent = pads.planRumble(list, true);
    ASSERT_EQ(sent.size(), 1u);
    EXPECT_EQ(sent[0].pad, 0u);
    EXPECT_FLOAT_EQ(sent[0].low, 32767.0f / 65535.0f);
    EXPECT_FLOAT_EQ(sent[0].high, 1.0f);
    EXPECT_EQ(sent[0].durationMs, Pads::kRumbleRequestMs);
    EXPECT_TRUE(pads.planRumble(list, true).empty()); // unchanged
    for (int i = 0; i < 70; ++i)
        pads.sample({}, list, 0.016);
    EXPECT_EQ(pads.planRumble(list, true).size(), 1u); // renewed after a second

    // Inactive: stop.
    sent = pads.planRumble(list, false);
    ASSERT_EQ(sent.size(), 1u);
    EXPECT_EQ(sent[0].low, 0.0f);
    EXPECT_EQ(sent[0].high, 0.0f);
    EXPECT_EQ(sent[0].durationMs, 0u);
    EXPECT_EQ(pads.planRumble(list, true).size(), 1u); // back on
    pads.settings().vibration = false;
    sent = pads.planRumble(list, true);
    ASSERT_EQ(sent.size(), 1u);
    EXPECT_EQ(sent[0].high, 0.0f);

    // A pad that feeds no port gets nothing.
    pads.settings().vibration = true;
    pads.settings().assignPort(padKey(list, 0), -1);
    pads.sample({}, list, 0.016);
    EXPECT_TRUE(pads.planRumble(list, true).empty());
}
