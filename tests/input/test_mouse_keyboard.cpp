// OpenMA's keyboard and mouse beyond the virtual controller's bindings
// (docs/controls.md): the pointer lock's policy, the direct mouse aim's
// angles and their way through the input layer and the recorder, Escape in
// the menus, the menus' pointer and the [Controls] keys. None of this has an
// original counterpart.
#include "core/File.h"
#include "core/Ini.h"
#include "input/Bindings.h"
#include "input/InputLayer.h"
#include "input/MouseAim.h"
#include "input/Pads.h"
#include "input/PointerLock.h"
#include "input/VirtualPad.h"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <cstdint>
#include <vector>

using namespace ma;
using namespace ma::input;
using platform::Key;
using platform::MouseButton;

namespace {

constexpr double kGameFrame = 1001.0 / 30000.0;

std::uint32_t bit(MouseButton b) {
    return 1u << static_cast<int>(b);
}

PointerLock::Inputs playing(std::uint32_t buttons = 0, double dt = 1.0 / 60.0) {
    return {.enabled = true,
            .gameplay = true,
            .focused = true,
            .overlay = false,
            .menu = false,
            .buttons = buttons,
            .dt = dt};
}

// The game has had the mouse for a while (past the focus grace).
void capture(Pads& pads) {
    pads.pointerLock().update(playing());
    pads.pointerLock().update(playing(0, 1.0));
}

KeyboardMouseSample keys(std::initializer_list<Key> down) {
    KeyboardMouseSample s;
    for (Key k : down)
        s.keys.set(static_cast<std::size_t>(k));
    return s;
}

KeyboardMouseSample counts(float x, float y) {
    KeyboardMouseSample s;
    s.mouseCounts = {x, y};
    s.mouseDelta = {x, y};
    return s;
}

} // namespace

// --- The pointer lock --------------------------------------------------------------------------------

// Captured exactly while a mission is played in the focused window with the
// keyboard and mouse on a port and nothing of OpenMA's over it.
TEST(PointerLock, CapturedOnlyWhilePlaying) {
    PointerLock lock;
    EXPECT_FALSE(lock.captured());
    EXPECT_TRUE(lock.update(playing()));
    EXPECT_TRUE(lock.captured());
    EXPECT_TRUE(lock.gameplay());
    EXPECT_FALSE(lock.update(playing())) << "no change";

    // A menu, the pause or a loading screen: gameplay false.
    PointerLock::Inputs menu = playing();
    menu.gameplay = false;
    EXPECT_TRUE(lock.update(menu));
    EXPECT_FALSE(lock.captured());
    EXPECT_FALSE(lock.gameplay());
    EXPECT_TRUE(lock.update(playing()));

    // Alt-tab: the focus goes, and comes back.
    PointerLock::Inputs away = playing();
    away.focused = false;
    EXPECT_TRUE(lock.update(away));
    EXPECT_FALSE(lock.captured());
    EXPECT_TRUE(lock.gameplay()) << "the game still plays behind";
    EXPECT_TRUE(lock.update(playing()));
    EXPECT_TRUE(lock.captured());

    // OpenMA's own interface, a playback or no keyboard port.
    PointerLock::Inputs overlay = playing();
    overlay.overlay = true;
    lock.update(overlay);
    EXPECT_FALSE(lock.captured());
    lock.update(playing());
    PointerLock::Inputs disabled = playing();
    disabled.enabled = false;
    lock.update(disabled);
    EXPECT_FALSE(lock.captured());
}

// The click that brought the game back (held as the mouse is captured)
// stays the menu's until it is released; the next click is the game's.
TEST(PointerLock, ClickThatCapturesNeverReachesTheGame) {
    PointerLock lock;
    PointerLock::Inputs menu = playing();
    menu.gameplay = false;
    lock.update(menu);
    menu.dt = 1.0; // past the focus grace
    lock.update(menu);
    EXPECT_EQ(lock.filterButtons(bit(MouseButton::Left)), bit(MouseButton::Left)) << "free: not filtered";
    lock.update(playing(bit(MouseButton::Left))); // the menu closes under the held button
    ASSERT_TRUE(lock.captured());
    EXPECT_EQ(lock.filterButtons(bit(MouseButton::Left) | bit(MouseButton::Right)), bit(MouseButton::Right));
    EXPECT_EQ(lock.filterButtons(bit(MouseButton::Left)), 0u) << "still held";
    EXPECT_EQ(lock.filterButtons(0), 0u);
    EXPECT_EQ(lock.filterButtons(bit(MouseButton::Left)), bit(MouseButton::Left)) << "a new click";
}

// The window focused again: a click within the grace (which may come in the
// frame after the focus) is the focusing click; one after it fires.
TEST(PointerLock, FocusClickIsKeptFromTheGame) {
    PointerLock lock;
    lock.update(playing());
    PointerLock::Inputs away = playing();
    away.focused = false;
    lock.update(away);
    lock.update(playing(0, 1.0 / 60.0)); // focus back, nothing held yet
    ASSERT_TRUE(lock.captured());
    EXPECT_EQ(lock.filterButtons(bit(MouseButton::Left)), 0u) << "the click arrives a frame late";
    lock.update(playing(bit(MouseButton::Left)));
    EXPECT_EQ(lock.filterButtons(bit(MouseButton::Left)), 0u) << "held";
    EXPECT_EQ(lock.filterButtons(0), 0u);
    for (int i = 0; i < 20; ++i)
        lock.update(playing(0, 1.0 / 60.0)); // the grace runs out
    EXPECT_EQ(lock.filterButtons(bit(MouseButton::Left)), bit(MouseButton::Left));
}

// --- The mouse in Pads --------------------------------------------------------------------------------

// While the mouse is free (menus), neither its buttons, its wheel nor its
// motion reach the controller; captured, they do.
TEST(MouseKeyboard, MouseReachesTheGameOnlyWhileCaptured) {
    Pads pads;
    pads.layer().frameClock(1.0);
    KeyboardMouseSample s = counts(100.0f, 0.0f);
    s.mouseButtons = bit(MouseButton::Left);
    s.wheel = -1.0f;
    pads.sample(s, {}, kGameFrame);
    EXPECT_EQ(pads.port(0).gamepad.at(AnalogButton::RightTrigger), 0);
    EXPECT_EQ(pads.port(0).gamepad.at(AnalogButton::LeftTrigger), 0);
    EXPECT_TRUE(pads.aims()[0].empty());
    pads.layer().update(true);

    capture(pads);
    s.mouseButtons = 0;
    pads.sample(s, {}, kGameFrame);
    EXPECT_EQ(pads.port(0).gamepad.at(AnalogButton::LeftTrigger), 255);
    EXPECT_FLOAT_EQ(pads.aims()[0].yaw, 100.0f * kDegreesPerCount);
    pads.layer().update(true);
    EXPECT_FLOAT_EQ(pads.layer().aim(1).yaw, 100.0f * kDegreesPerCount);
    EXPECT_TRUE(pads.layer().aim(2).empty());
    s.mouseButtons = bit(MouseButton::Left);
    pads.sample(s, {}, kGameFrame);
    EXPECT_EQ(pads.port(0).gamepad.at(AnalogButton::RightTrigger), 255);
}

// Direct aim (the default): the mouse does not move the right stick; its
// counts become degrees: x 0.05 x sensitivity x the axis's scale, mouse
// forward (-y) looking up.
TEST(MouseKeyboard, DirectAimAnglesFromCounts) {
    MouseSettings m;
    AimDelta d = aimDeltaFor({200.0f, -100.0f}, m);
    EXPECT_FLOAT_EQ(d.yaw, 10.0f);
    EXPECT_FLOAT_EQ(d.pitch, 5.0f) << "forward looks up";
    EXPECT_EQ(d.flags, 0u);
    m.sensitivity = 2.0f;
    m.scaleX = 0.5f;
    m.scaleY = 3.0f;
    d = aimDeltaFor({200.0f, -100.0f}, m);
    EXPECT_FLOAT_EQ(d.yaw, 10.0f);
    EXPECT_FLOAT_EQ(d.pitch, 30.0f);
    m = {};
    m.lookY = MouseLookY::Inverted;
    EXPECT_FLOAT_EQ(aimDeltaFor({0.0f, -100.0f}, m).pitch, -5.0f) << "forward looks down";
    m.lookY = MouseLookY::Game;
    d = aimDeltaFor({0.0f, -100.0f}, m);
    EXPECT_FLOAT_EQ(d.pitch, 5.0f) << "forward is the stick's up";
    EXPECT_EQ(d.flags, kAimPitchAsStick);
    m.slowDown = true;
    EXPECT_EQ(aimDeltaFor({1.0f, 0.0f}, m).flags, kAimPitchAsStick | kAimSlowDown);
    EXPECT_TRUE(aimDeltaFor({NAN, 3.0f}, m).empty());
    EXPECT_TRUE(aimDeltaFor({0.0f, 0.0f}, MouseSettings{}).empty());

    Pads pads;
    pads.layer().frameClock(1.0);
    pads.pointerLock().update(playing());
    pads.sample(counts(400.0f, 300.0f), {}, kGameFrame);
    EXPECT_EQ(pads.port(0).gamepad.thumbRX, 0) << "no stick in direct aim";
    EXPECT_EQ(pads.port(0).gamepad.thumbRY, 0);
    pads.settings().mouse.aim = MouseAimMode::Stick;
    pads.layer().update(true);
    pads.sample(counts(400.0f, 300.0f), {}, kGameFrame);
    EXPECT_GT(pads.port(0).gamepad.thumbRX, 0) << "the mouse as the right stick";
    EXPECT_TRUE(pads.aims()[0].empty());
}

// The motion a game frame gets is all the motion since the game frame
// before, however many frames were drawn in between: the same angles at
// every display rate, once.
TEST(MouseKeyboard, DirectAimIsPerGameFrameAtAnyDisplayRate) {
    auto run = [](double rate) {
        Pads pads;
        pads.layer().frameClock(1.0);
        pads.pointerLock().update(playing());
        std::vector<float> yaw;
        double t = 0.0, next = kGameFrame, sent = 0.0;
        while (yaw.size() < 60) {
            t += 1.0 / rate;
            // 3000 counts a second, in whole counts as the device reports.
            const double now = std::floor(3000.0 * t);
            pads.sample(counts(static_cast<float>(now - sent), 0.0f), {}, 1.0 / rate);
            sent = now;
            while (t >= next && yaw.size() < 60) {
                pads.layer().update(true);
                yaw.push_back(pads.layer().aim(1).yaw);
                next += kGameFrame;
            }
        }
        return yaw;
    };
    for (const double rate : {30000.0 / 1001.0, 60.0, 144.0, 1000.0}) {
        const std::vector<float> yaw = run(rate);
        double sum = 0.0;
        for (std::size_t i = 1; i < yaw.size(); ++i) {
            // 100 counts a game frame, within the drawn frame and the whole
            // counts of its edges.
            EXPECT_NEAR(yaw[i], 3000.0 * kGameFrame * kDegreesPerCount,
                        3000.0 / rate * kDegreesPerCount + 0.06)
                << "rate " << rate << " frame " << i;
            sum += yaw[i];
        }
        EXPECT_NEAR(sum / static_cast<double>(yaw.size() - 1), 3000.0 * kGameFrame * kDegreesPerCount, 0.05)
            << "rate " << rate;
    }
    // A game frame that sees no new motion gets none (the last one's is not
    // repeated).
    Pads pads;
    pads.layer().frameClock(1.0);
    pads.pointerLock().update(playing());
    pads.sample(counts(50.0f, 0.0f), {}, kGameFrame);
    pads.layer().update(true);
    EXPECT_FLOAT_EQ(pads.layer().aim(1).yaw, 2.5f);
    pads.sample({}, {}, kGameFrame);
    pads.layer().update(true);
    EXPECT_TRUE(pads.layer().aim(1).empty());
    // Two game frames between two drawn frames (a display below 30 Hz, the
    // catch-up after a hitch): the first gets the motion, the second none.
    pads.sample(counts(50.0f, 0.0f), {}, 2.0 * kGameFrame);
    pads.layer().update(true);
    EXPECT_FLOAT_EQ(pads.layer().aim(1).yaw, 2.5f);
    pads.layer().update(true);
    EXPECT_TRUE(pads.layer().aim(1).empty()) << "the motion is not turned twice";
}

// The same below the game's rate: every count reaches the game once, at
// 20 Hz and 12 Hz as at 60 Hz.
TEST(MouseKeyboard, DirectAimSumsToTheMotionBelowTheGameRate) {
    for (const double rate : {12.0, 20.0, 60.0}) {
        Pads pads;
        pads.layer().frameClock(1.0);
        pads.pointerLock().update(playing());
        double t = 0.0, next = kGameFrame, yaw = 0.0;
        for (int drawn = 0; drawn < 120; ++drawn) {
            t += 1.0 / rate;
            pads.sample(counts(20.0f, 0.0f), {}, 1.0 / rate);
            while (t >= next) {
                pads.layer().update(true);
                yaw += pads.layer().aim(1).yaw;
                next += kGameFrame;
            }
        }
        EXPECT_NEAR(yaw, 120.0 * 20.0 * kDegreesPerCount, 1.0 + 1e-3) << "rate " << rate;
    }
}

// A playback (OPENMA_DEBUG_INPUT_PLAYBACK) keeps the live mouse out: the
// aim is the recording's.
TEST(MouseKeyboard, RecordedAimPlaysBack) {
    std::vector<AimDelta> recorded;
    std::vector<std::byte> stream;
    {
        Pads pads;
        pads.pointerLock().update(playing());
        pads.settings().mouse.lookY = MouseLookY::Game;
        pads.layer().recorder().startRecording();
        for (int i = 0; i < 8; ++i) {
            KeyboardMouseSample s =
                i >= 2 && i < 6 ? counts(10.0f * static_cast<float>(i), -4.0f) : keys({Key::W});
            pads.sample(s, {}, kGameFrame);
            pads.layer().frameClock(5.0 + kGameFrame * i);
            pads.layer().update(true);
            recorded.push_back(pads.layer().aim(1));
        }
        const auto bytes = pads.layer().recorder().recorded();
        stream.assign(bytes.begin(), bytes.end());
        EXPECT_TRUE(pads.layer().recorder().extended());
    }
    InputRecorder::Summary sum;
    std::string error;
    ASSERT_TRUE(InputRecorder::inspect(stream, sum, &error)) << error;
    EXPECT_EQ(sum.frames, 8u);
    EXPECT_TRUE(sum.extended);
    EXPECT_EQ(sum.aimRecords, 4u * 3u) << "yaw, pitch and flags in frames 2-5";

    Pads pads;
    pads.pointerLock().update(playing());
    pads.layer().recorder().startPlayback(stream);
    for (int i = 0; i < 8; ++i) {
        pads.sample(counts(999.0f, 999.0f), {}, kGameFrame); // ignored
        pads.layer().frameClock(0.0);
        pads.layer().update(true);
        EXPECT_EQ(pads.layer().aim(1), recorded[static_cast<std::size_t>(i)]) << "frame " << i;
        EXPECT_EQ(pads.layer().channels().value(kChLeftY, 1), i >= 2 && i < 6 ? 0.0f : 1.0f) << "frame " << i;
    }
    EXPECT_FLOAT_EQ(recorded[3].yaw, 30.0f * kDegreesPerCount);
    EXPECT_FLOAT_EQ(recorded[3].pitch, 4.0f * kDegreesPerCount);
    EXPECT_EQ(recorded[3].flags, kAimPitchAsStick);
}

// The extension starts at the first frame with aim: before it the bytes are
// the original's format (a clock with its low dword raised to 20), after its
// tag a clock is raised to 32, and the original's records still read the
// same. A recording without mouse aim is the original's format.
TEST(MouseKeyboard, RecorderExtensionStartsAtTheFirstAim) {
    PortStates ports{};
    AimStates aims{};
    InputLayer layer;
    layer.pad().setSource(&ports);
    layer.setAimSource(&aims);
    ports[0].connected = true;
    layer.recorder().startRecording();
    layer.frameClock(2.0); // low dword 0
    layer.update(true);
    aims[0] = {1.5f, 0.0f, 0};
    ports[0].gamepad.at(AnalogButton::X) = 255;
    layer.frameClock(4.0); // low dword 0 again
    layer.update(true);
    aims[0] = {};
    ports[0].gamepad.at(AnalogButton::X) = 0;
    layer.frameClock(8.0);
    layer.update(true);
    const auto bytes = layer.recorder().recorded();
    auto u32 = [&bytes](std::size_t at) { return loadLE<std::uint32_t>(bytes.data() + at); };
    auto u64 = [&bytes](std::size_t at) { return loadLE<std::uint64_t>(bytes.data() + at); };
    ASSERT_EQ(bytes.size(), 8u * 7u);
    EXPECT_EQ(u32(0), 20u) << "the original's raise";
    EXPECT_EQ(u64(8), InputRecorder::kExtensionTag);
    EXPECT_EQ(u32(16), 32u) << "the extension's raise";
    EXPECT_EQ(u32(24), static_cast<std::uint32_t>(kChX));
    EXPECT_EQ(u32(32), InputRecorder::kAimYawRecord);
    EXPECT_EQ(std::bit_cast<float>(u32(36)), 1.5f);
    EXPECT_EQ(u32(40), 32u);
    EXPECT_EQ(u32(48), static_cast<std::uint32_t>(kChX)) << "X released";

    // Played back: the same channels and aim.
    InputLayer back;
    back.recorder().startPlayback(std::vector<std::byte>(bytes.begin(), bytes.end()));
    back.frameClock(0.0);
    back.update(true);
    EXPECT_TRUE(back.aim(1).empty());
    back.frameClock(0.0);
    back.update(true);
    EXPECT_EQ(back.aim(1).yaw, 1.5f);
    EXPECT_EQ(back.channels().value(kChX, 1), 1.0f);
    back.frameClock(0.0);
    back.update(true);
    EXPECT_TRUE(back.aim(1).empty());
    EXPECT_EQ(back.channels().value(kChX, 1), 0.0f);

    // No aim: the original's bytes.
    InputLayer plain;
    PortStates p2{};
    p2[0].connected = true;
    plain.pad().setSource(&p2);
    plain.recorder().startRecording();
    plain.frameClock(2.0);
    plain.update(true);
    EXPECT_FALSE(plain.recorder().extended());
    EXPECT_EQ(plain.recorder().recorded().size(), 8u);
}

// --- The keyboard ----------------------------------------------------------------------------------------

// Escape is Start while a mission is played (it pauses, as Start does) and
// B in the menus (it backs out instead of accepting the highlight); a held
// key keeps the meaning it had when it went down.
TEST(MouseKeyboard, EscapeIsStartInPlayAndBInMenus) {
    Pads pads;
    pads.layer().frameClock(1.0);
    pads.sample(keys({Key::Escape}), {}, kGameFrame); // the front end
    EXPECT_EQ(pads.port(0).gamepad.buttons & xbutton::kStart, 0);
    EXPECT_EQ(pads.port(0).gamepad.at(AnalogButton::B), 255);
    pads.layer().update(true);
    pads.pointerLock().update(playing()); // the menu closes under the held key
    pads.sample(keys({Key::Escape}), {}, kGameFrame);
    EXPECT_EQ(pads.port(0).gamepad.buttons & xbutton::kStart, 0) << "still the menu's B";
    pads.layer().update(true);
    pads.sample({}, {}, kGameFrame);
    pads.layer().update(true);
    pads.sample(keys({Key::Escape}), {}, kGameFrame);
    EXPECT_EQ(pads.port(0).gamepad.buttons & xbutton::kStart, xbutton::kStart) << "pauses";
    EXPECT_EQ(pads.port(0).gamepad.at(AnalogButton::B), 0);
    pads.layer().update(true);
    pads.sample({}, {}, kGameFrame);
    pads.layer().update(true);
    // The pause menu: B, which closes it.
    PointerLock::Inputs pause = playing();
    pause.gameplay = false;
    pause.menu = true;
    pads.pointerLock().update(pause);
    pads.sample(keys({Key::Escape}), {}, kGameFrame);
    EXPECT_EQ(pads.port(0).gamepad.buttons & xbutton::kStart, 0) << "the pause menu's B";
    EXPECT_EQ(pads.port(0).gamepad.at(AnalogButton::B), 255);
    pads.layer().update(true);
    pads.sample({}, {}, kGameFrame);
    pads.layer().update(true);
    // A message over the HUD (the game does not want the mouse, no menu has
    // the screen): Start, which answers it as on the console.
    PointerLock::Inputs message = playing();
    message.gameplay = false;
    pads.pointerLock().update(message);
    pads.sample(keys({Key::Escape}), {}, kGameFrame);
    EXPECT_EQ(pads.port(0).gamepad.buttons & xbutton::kStart, xbutton::kStart) << "the HUD's Start";
    EXPECT_EQ(pads.port(0).gamepad.at(AnalogButton::B), 0);
    // Enter is A, Backspace B, the arrows the D-pad: the menus' keys.
    pads.layer().update(true);
    pads.sample(keys({Key::Return, Key::Backspace, Key::Up}), {}, kGameFrame);
    EXPECT_EQ(pads.port(0).gamepad.at(AnalogButton::A), 255);
    EXPECT_EQ(pads.port(0).gamepad.at(AnalogButton::B), 255);
    EXPECT_EQ(pads.port(0).gamepad.buttons, xbutton::kDpadUp);
}

// --- The menus' pointer ----------------------------------------------------------------------------------

// Free while the game does not have the mouse: its position, buttons and
// the presses since the last game frame, latched by Input::Update.
TEST(MouseKeyboard, PointerForTheMenus) {
    Pads pads;
    pads.layer().frameClock(1.0);
    pads.setPointerArea({1280.0f, 720.0f});
    KeyboardMouseSample s;
    s.position = {320.0f, 200.0f};
    s.inside = true;
    s.mouseButtons = bit(MouseButton::Left);
    pads.sample(s, {}, 1.0 / 240.0);
    s.mouseButtons = 0;
    pads.sample(s, {}, 1.0 / 240.0); // a click between two game frames
    pads.layer().update(true);
    PointerState p = pads.layer().pointer();
    EXPECT_TRUE(p.free);
    EXPECT_TRUE(p.inside);
    EXPECT_EQ(p.position, (Vec2{320.0f, 200.0f}));
    EXPECT_EQ(p.area, (Vec2{1280.0f, 720.0f}));
    EXPECT_EQ(p.pressed, bit(MouseButton::Left));
    EXPECT_EQ(p.released, bit(MouseButton::Left));
    EXPECT_EQ(p.buttons, 0u);
    pads.sample(s, {}, 1.0 / 240.0);
    pads.layer().update(true);
    EXPECT_EQ(pads.layer().pointer().pressed, 0u) << "once";
    // Two game frames after one drawn frame: the click is the first's only.
    s.mouseButtons = bit(MouseButton::Left);
    s.wheel = 1.0f;
    pads.sample(s, {}, 1.0 / 20.0);
    pads.layer().update(true);
    EXPECT_EQ(pads.layer().pointer().pressed, bit(MouseButton::Left));
    EXPECT_EQ(pads.layer().pointer().wheel, 1.0f);
    pads.layer().update(true);
    EXPECT_EQ(pads.layer().pointer().pressed, 0u) << "not pressed again";
    EXPECT_EQ(pads.layer().pointer().wheel, 0.0f);
    EXPECT_EQ(pads.layer().pointer().buttons, bit(MouseButton::Left)) << "still held";
    s.mouseButtons = 0;
    s.wheel = 0.0f;
    pads.sample(s, {}, 1.0 / 240.0);
    pads.layer().update(true);
    pads.pointerLock().update(playing());
    s.mouseButtons = bit(MouseButton::Left);
    pads.sample(s, {}, 1.0 / 240.0);
    pads.layer().update(true);
    EXPECT_FALSE(pads.layer().pointer().free);
    EXPECT_EQ(pads.layer().pointer().buttons, 0u) << "the game's";
}

// --- [Controls] --------------------------------------------------------------------------------------------

TEST(MouseKeyboard, ControlsSectionKeys) {
    IniFile ini;
    ControlSettings s;
    s.mouse.aim = MouseAimMode::Stick;
    s.mouse.sensitivity = 2.5f;
    s.mouse.scaleX = 0.5f;
    s.mouse.scaleY = 1.5f;
    s.mouse.lookY = MouseLookY::Game;
    s.mouse.slowDown = true;
    s.mouse.rawInput = false;
    s.save(ini);
    EXPECT_EQ(ini.get("Controls", "MouseAim"), "Stick");
    EXPECT_EQ(ini.get("Controls", "MouseLookY"), "Game");
    ControlSettings back;
    back.load(ini);
    EXPECT_EQ(back.mouse.aim, MouseAimMode::Stick);
    EXPECT_FLOAT_EQ(back.mouse.sensitivity, 2.5f);
    EXPECT_FLOAT_EQ(back.mouse.scaleX, 0.5f);
    EXPECT_FLOAT_EQ(back.mouse.scaleY, 1.5f);
    EXPECT_EQ(back.mouse.lookY, MouseLookY::Game);
    EXPECT_TRUE(back.mouse.slowDown);
    EXPECT_FALSE(back.mouse.rawInput);

    // Unknown or out-of-range values keep the defaults (or the range).
    IniFile bad;
    bad.set("Controls", "MouseAim", "Joystick");
    bad.set("Controls", "MouseLookY", "Sideways");
    bad.set("Controls", "MouseScaleX", "nan");
    bad.set("Controls", "MouseScaleY", "100");
    ControlSettings d;
    d.load(bad);
    EXPECT_EQ(d.mouse.aim, MouseAimMode::Direct);
    EXPECT_EQ(d.mouse.lookY, MouseLookY::Normal);
    EXPECT_FLOAT_EQ(d.mouse.scaleX, 1.0f);
    EXPECT_FLOAT_EQ(d.mouse.scaleY, 4.0f);
    EXPECT_TRUE(d.mouse.rawInput);
    EXPECT_FALSE(d.mouse.slowDown);
}
