// Parity tests of the original's input layer: the pad driver's translation,
// the channel table, the menu helpers and the rumble mixer
// (docs/parity/input.md). Each test names the original function whose rule
// it checks; the expected floats were computed independently with IEEE
// float32 rounding of the x87 results.
#include "input/Channels.h"
#include "input/Ftol.h"
#include "input/InputLayer.h"
#include "input/Rumble.h"
#include "input/XboxPad.h"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>

using namespace ma::input;

namespace {

float fromBits(std::uint32_t b) {
    return std::bit_cast<float>(b);
}
std::uint32_t bitsOf(float f) {
    return std::bit_cast<std::uint32_t>(f);
}

// An input layer reading `ports` as its four controllers.
struct Rig {
    PortStates ports{};
    InputLayer layer;
    Rig() { layer.pad().setSource(&ports); }
    // One Input::Update at frame clock `t` seconds.
    void frame(double t) {
        layer.frameClock(t);
        layer.update(true);
    }
};

} // namespace

// MA 0x001d0a50 _ftol2: truncation toward zero; NaN and out of range give
// INT64_MIN.
TEST(ParityInput, FtolTruncates) {
    using detail::ftol;
    EXPECT_EQ(ftol(1001.9999), 1001);
    EXPECT_EQ(ftol(-1.5), -1);
    EXPECT_EQ(ftol(-0.0), 0);
    EXPECT_EQ(ftol(3e9), 3000000000LL);
    EXPECT_EQ(static_cast<std::uint32_t>(ftol(3e9)), 3000000000u);
    EXPECT_EQ(ftol(std::numeric_limits<double>::quiet_NaN()), std::numeric_limits<std::int64_t>::min());
    EXPECT_EQ(ftol(1e19), std::numeric_limits<std::int64_t>::min());
}

// MA 0x000276c0 XboxPad::TranslateToChannels: analog buttons read 0 below
// 32 and byte/255 from 32 up, with no rescale.
TEST(ParityInput, AnalogButtonThreshold) {
    EXPECT_EQ(analogButtonValue(0), 0.0f);
    EXPECT_EQ(analogButtonValue(31), 0.0f);
    EXPECT_EQ(bitsOf(analogButtonValue(32)), 0x3e008081u); // 0.1254902
    EXPECT_EQ(bitsOf(analogButtonValue(33)), 0x3e048485u);
    EXPECT_EQ(bitsOf(analogButtonValue(128)), 0x3f008081u);
    EXPECT_EQ(analogButtonValue(255), 1.0f);
}

// MA 0x000276c0 XboxPad::TranslateToChannels: the per-axis square dead zone
// of 0.3 (inclusive) and the rescale (v -/+ 0.3)/0.7 from raw/32767.
TEST(ParityInput, StickDeadZoneAndRescale) {
    EXPECT_EQ(stickValue(0), 0.0f);
    EXPECT_EQ(stickValue(9830), 0.0f); // 0.2999969 is inside
    EXPECT_EQ(stickValue(-9830), 0.0f);
    EXPECT_EQ(bitsOf(stickValue(9831)), 0x382476dcu); // just outside: 3.92e-5
    EXPECT_EQ(bitsOf(stickValue(-9831)), 0xb82476dcu);
    EXPECT_EQ(bitsOf(stickValue(16384)), 0x3e924c00u);
    EXPECT_EQ(bitsOf(stickValue(20000)), 0x3ee3037bu);
    EXPECT_EQ(stickValue(32767), 1.0f);
    EXPECT_EQ(stickValue(-32767), -1.0f);
    // -32768 rescales slightly past -1; SetButtonValue clamps it.
    EXPECT_EQ(bitsOf(stickValue(-32768)), 0xbf80016eu);
}

// MA 0x000276c0 XboxPad::TranslateToChannels: channel order (digital bits
// 0-7, analog 0-7, LX LY RX RY) and port p writing device p+1.
TEST(ParityInput, TranslatesAReportIntoItsDevice) {
    Rig rig;
    XInputPort& p = rig.ports[2];
    p.connected = true;
    p.gamepad.buttons = 0x0001 | 0x0010 | 0x0080; // up, Start, right stick click
    p.gamepad.at(AnalogButton::B) = 200;
    p.gamepad.at(AnalogButton::RightTrigger) = 20; // below the threshold
    p.gamepad.thumbLY = 32767;
    p.gamepad.thumbRX = -32768;
    rig.frame(1.0);
    const ChannelTable& t = rig.layer.channels();
    EXPECT_EQ(t.value(kChDpadUp, 3), 1.0f);
    EXPECT_EQ(t.value(kChDpadDown, 3), 0.0f);
    EXPECT_EQ(t.value(kChStart, 3), 1.0f);
    EXPECT_EQ(t.value(kChRightThumb, 3), 1.0f);
    EXPECT_EQ(t.value(kChB, 3), analogButtonValue(200));
    EXPECT_EQ(t.value(kChRightTrigger, 3), 0.0f);
    EXPECT_EQ(t.value(kChLeftY, 3), 1.0f);
    EXPECT_EQ(t.value(kChRightX, 3), -1.0f); // clamped
    // Other devices untouched, device 0 the sum.
    EXPECT_EQ(t.value(kChStart, 1), 0.0f);
    EXPECT_EQ(t.value(kChStart, 0), 1.0f);
    EXPECT_TRUE(rig.layer.isDeviceConnected(3));
    EXPECT_TRUE(rig.layer.isDeviceConnected(0));
    EXPECT_FALSE(rig.layer.isDeviceConnected(1));
    EXPECT_FALSE(rig.layer.isDeviceConnected(5));
}

// MA 0x0001cd50 Input::SetButtonValue: clamp to [-1, 1]; the press stamp
// when a zero channel becomes non-zero, the release stamp when a non-zero
// one becomes zero.
TEST(ParityInput, SetChannelClampsAndStamps) {
    ChannelTable t;
    t.advanceStamp(0.5); // stamp 500
    t.setChannel(2.0f, kChA, 1);
    EXPECT_EQ(t.live(kChA, 1)->value, 1.0f);
    EXPECT_EQ(t.live(kChA, 1)->pressStamp, 500u);
    t.advanceStamp(0.6);
    t.setChannel(0.5f, kChA, 1); // stays pressed: no stamp
    EXPECT_EQ(t.live(kChA, 1)->pressStamp, 500u);
    EXPECT_EQ(t.live(kChA, 1)->releaseStamp, 0u);
    t.advanceStamp(0.7);
    t.setChannel(-0.0f, kChA, 1); // -0 counts as zero
    EXPECT_EQ(t.live(kChA, 1)->releaseStamp, 700u);
    t.setChannel(-3.0f, kChLeftX, 2);
    EXPECT_EQ(t.live(kChLeftX, 2)->value, -1.0f);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    t.setChannel(nan, kChB, 1); // passes the clamp, and is non-zero
    EXPECT_TRUE(std::isnan(t.live(kChB, 1)->value));
    EXPECT_EQ(t.live(kChB, 1)->pressStamp, 700u);
}

// MA 0x0001cf20 Input::Update: the stamp is ftol(clock x 1000) and always
// advances.
TEST(ParityInput, StampsAdvanceStrictly) {
    ChannelTable t;
    t.advanceStamp(0.0); // 0 is not above the initial 0
    EXPECT_EQ(t.stamp(), 1u);
    t.advanceStamp(1.0019999);
    EXPECT_EQ(t.stamp(), 1001u);
    EXPECT_EQ(t.previousStamp(), 1u);
    t.advanceStamp(1.0019999); // the same clock: +1
    EXPECT_EQ(t.stamp(), 1002u);
    t.advanceStamp(0.5); // a clock going back: +1
    EXPECT_EQ(t.stamp(), 1003u);
    t.advanceStamp(5000000.0); // 5e9 ms: the low 32 bits
    EXPECT_EQ(t.stamp(), static_cast<std::uint32_t>(5000000000ULL));
}

// MA 0x0001cf20 Input::Update: device 0 is the sum of the four ports,
// clamped; MA 0x0001ca90 / 0x00083180 the press and release edges against
// the previous stamp.
TEST(ParityInput, DeviceZeroSumsAndEdges) {
    Rig rig;
    for (auto& p : rig.ports)
        p.connected = true;
    rig.ports[0].gamepad.thumbLX = 20000;  // 0.44338593
    rig.ports[1].gamepad.thumbLX = 32767;  // 1
    rig.ports[3].gamepad.thumbLX = -16384; // -0.28573608
    rig.ports[1].gamepad.at(AnalogButton::A) = 255;
    rig.frame(1.0);
    const ChannelTable& t = rig.layer.channels();
    EXPECT_EQ(t.value(kChLeftX, 0), 1.0f); // 1.1576 clamped
    EXPECT_TRUE(t.wasPressed(kChA, 0));
    EXPECT_TRUE(t.wasPressed(kChA, 2));
    EXPECT_FALSE(t.wasPressed(kChA, 1));
    EXPECT_TRUE(t.anyButtonPressed(2));
    EXPECT_FALSE(t.anyButtonPressed(1));
    rig.ports[1].gamepad.thumbLX = 0;
    rig.frame(1.02);
    // 0.44338593 + 0 + 0 - 0.28573608, summed as doubles, stored as float.
    const double sum = static_cast<double>(stickValue(20000)) + static_cast<double>(stickValue(-16384));
    EXPECT_EQ(t.value(kChLeftX, 0), static_cast<float>(sum));
    EXPECT_FALSE(t.wasPressed(kChA, 0)); // held, no new edge
    EXPECT_NEAR(t.stateDuration(kChA, 0), 0.02, 1e-6);
    rig.ports[1].gamepad.at(AnalogButton::A) = 0;
    rig.frame(1.05);
    EXPECT_TRUE(t.wasReleased(kChA, 0));
    EXPECT_TRUE(t.anyButtonReleased(0));
    EXPECT_NEAR(t.stateDuration(kChA, 0), 0.05, 1e-6); // press to release
}

// MA 0x000b8b10 Input::GetChannelStateDuration: a release stamp below the
// press stamp wraps by 2^32 (times the float 0.001).
TEST(ParityInput, StateDurationWraps) {
    // Held: now - press. 1.0 s to 1.5 s is 500 ms, times the float 0.001.
    ChannelTable t;
    t.advanceStamp(1.0);
    t.setChannel(1.0f, kChX, 1);
    t.finishUpdate();
    t.advanceStamp(1.5);
    t.finishUpdate();
    EXPECT_EQ(t.stateDuration(kChX, 1), 500.0 * static_cast<double>(0.001f));
    // Released: release - press, whatever the time now.
    t.advanceStamp(1.75);
    t.setChannel(0.0f, kChX, 1);
    t.finishUpdate();
    t.advanceStamp(9.0);
    t.finishUpdate();
    EXPECT_EQ(t.stateDuration(kChX, 1), 750.0 * static_cast<double>(0.001f));

    // A difference of 2^31 ms or more reads negative as a signed 32-bit
    // value and gets 2^32 added, which gives the unsigned difference back.
    ChannelTable w;
    w.advanceStamp(0.25); // press at 250
    w.setChannel(1.0f, kChY, 1);
    w.finishUpdate();
    w.advanceStamp(2147484.0); // release at 2147484000 = 250 + 2147483750
    w.setChannel(0.0f, kChY, 1);
    w.finishUpdate();
    EXPECT_EQ(w.live(kChY, 1)->releaseStamp, 2147484000u);
    EXPECT_EQ(w.stateDuration(kChY, 1), 2147483750.0 * static_cast<double>(0.001f));
}

// MA 0x0001cf20 Input::Update: past 2^32 ms the truncated stamp keeps its
// low 32 bits, which fall below the last stamp, so the stamps creep on by
// 1 ms per update instead of wrapping.
TEST(ParityInput, StampsPast32Bits) {
    ChannelTable t;
    t.advanceStamp(4294967.0); // 4294967000
    EXPECT_EQ(t.stamp(), 4294967000u);
    t.advanceStamp(4294967.5); // 4294967500 mod 2^32 = 204: below, so +1
    EXPECT_EQ(t.stamp(), 4294967001u);
    t.advanceStamp(4294967.6);
    EXPECT_EQ(t.stamp(), 4294967002u);
}

// MA 0x0001cac0 Input::UpdateStickDirections: +-0.5 exclusive, ports 4..1,
// device 0 taking each non-zero axis so the lowest port wins.
TEST(ParityInput, StickDirections) {
    Rig rig;
    for (auto& p : rig.ports)
        p.connected = true;
    rig.ports[0].gamepad.thumbLY = -32767; // port 0 (device 1) down
    rig.ports[2].gamepad.thumbLY = 32767;  // port 2 (device 3) up
    rig.ports[3].gamepad.thumbLX = 32767;  // port 3 (device 4) right
    rig.frame(1.0);
    const ChannelTable& t = rig.layer.channels();
    EXPECT_EQ(t.stickDirection(1), (StickDirection{0, -1}));
    EXPECT_EQ(t.stickDirection(3), (StickDirection{0, 1}));
    EXPECT_EQ(t.stickDirection(4), (StickDirection{1, 0}));
    EXPECT_EQ(t.stickDirection(0), (StickDirection{1, -1}));

    // Exactly 0.5 is not past the threshold.
    ChannelTable u;
    u.advanceStamp(1.0);
    u.setChannel(0.5f, kChLeftY, 2);
    u.setChannel(std::nextafter(0.5f, 1.0f), kChLeftX, 2);
    u.finishUpdate();
    EXPECT_EQ(u.stickDirection(2), (StickDirection{1, 0}));
}

// MA 0x0001cb90 .. 0x0001cd20 Input::Menu*: the D-pad's edge or the
// digitised stick entering the direction; held while either is on.
TEST(ParityInput, MenuHelpers) {
    Rig rig;
    rig.ports[0].connected = true;
    rig.frame(1.0);
    const ChannelTable& t = rig.layer.channels();
    EXPECT_FALSE(t.menuUpPressed(0));
    rig.ports[0].gamepad.thumbLY = 30000;
    rig.frame(1.1);
    EXPECT_TRUE(t.menuUpPressed(0));
    EXPECT_TRUE(t.menuUpHeld(1));
    rig.frame(1.2);
    EXPECT_FALSE(t.menuUpPressed(0)); // the stick stays up: no new edge
    EXPECT_TRUE(t.menuUpHeld(0));
    rig.ports[0].gamepad.thumbLY = -30000; // straight through to down
    rig.frame(1.3);
    EXPECT_TRUE(t.menuDownPressed(0));
    EXPECT_FALSE(t.menuUpHeld(0));
    rig.ports[0].gamepad.thumbLY = 0;
    rig.ports[0].gamepad.buttons = 0x0004 | 0x0008; // D-pad left and right
    rig.frame(1.4);
    EXPECT_TRUE(t.menuLeftPressed(0));
    EXPECT_TRUE(t.menuRightPressed(1));
    EXPECT_TRUE(t.menuLeftHeld(0));
    EXPECT_TRUE(t.menuRightHeld(0));
    EXPECT_FALSE(t.menuDownHeld(0));
}

// MA 0x000865a0 MAGoGui::HandleNavigation: a press fires at once, a hold
// fires on the first frame that finds 0.25 s gathered, even after the
// direction was let go.
TEST(ParityInput, MenuAutoRepeat) {
    MenuRepeat r;
    EXPECT_TRUE(r.step(true, true, 0.1f));   // press
    EXPECT_FALSE(r.step(false, true, 0.1f)); // 0.1
    EXPECT_FALSE(r.step(false, true, 0.1f)); // 0.2
    EXPECT_FALSE(r.step(false, true, 0.1f)); // 0.3 gathered, fires next frame
    EXPECT_TRUE(r.step(false, false, 0.1f)); // let go, still fires
    EXPECT_EQ(r.held, 0.0f);
    EXPECT_FALSE(r.step(false, false, 0.1f));
    // Letting go keeps what was gathered.
    EXPECT_FALSE(r.step(false, true, 0.2f));
    EXPECT_FALSE(r.step(false, false, 0.2f));
    EXPECT_EQ(r.held, 0.2f);
    EXPECT_FALSE(r.step(false, true, 0.04f)); // 0.24
    EXPECT_FALSE(r.step(false, true, 0.04f)); // 0.24 < 0.25: gathers 0.28
    EXPECT_TRUE(r.step(false, true, 0.04f));
}

// MA 0x00027980 XboxPad::PollDevices: insertions and removals, a closed
// port's channels keep their values; MA 0x0001c400 Input::GetDeviceChanges.
TEST(ParityInput, HotPlug) {
    Rig rig;
    rig.ports[1].connected = true;
    rig.ports[1].gamepad.at(AnalogButton::X) = 255;
    rig.frame(1.0);
    std::uint32_t ins = 9, rem = 9;
    EXPECT_FALSE(rig.layer.deviceChanges(&ins, &rem)); // there at Init: not an insertion
    EXPECT_EQ(ins, 0u);
    EXPECT_TRUE(rig.layer.pad().isConnected(1));
    rig.ports[1].connected = false;
    rig.ports[1].gamepad = {};
    rig.ports[3].connected = true;
    rig.frame(1.1);
    EXPECT_TRUE(rig.layer.deviceChanges(&ins, &rem));
    EXPECT_EQ(ins, 0x8u);
    EXPECT_EQ(rem, 0x2u);
    EXPECT_FALSE(rig.layer.pad().isConnected(1));
    EXPECT_EQ(rig.layer.channels().value(kChX, 2), 1.0f); // stuck at its last value
    rig.ports[1].connected = true;
    rig.frame(1.2);
    EXPECT_TRUE(rig.layer.deviceChanges(&ins, nullptr));
    EXPECT_EQ(ins, 0x2u);
    EXPECT_EQ(rig.layer.channels().value(kChX, 2), 0.0f);
    rig.frame(1.3);
    EXPECT_FALSE(rig.layer.deviceChanges(nullptr, nullptr));
}

// MA 0x00027830 XboxPad::SetRumble: min(x, 1) x 65535 truncated by _ftol2
// from the exact x87 product (a float product would round 32815.9993 up),
// negative arguments keep the motor, a pending request drops the next.
TEST(ParityInput, SetRumbleTruncates) {
    Rig rig;
    rig.ports[0].connected = true;
    rig.frame(1.0);
    XboxPad& pad = rig.layer.pad();
    EXPECT_TRUE(pad.setRumble(0.5f, 0.25f, 0));
    EXPECT_EQ(pad.motors(0), (XboxPad::Motors{32767, 16383}));
    EXPECT_FALSE(pad.setRumble(1.0f, 1.0f, 0)); // pending until the next poll
    EXPECT_EQ(pad.motors(0), (XboxPad::Motors{32767, 16383}));
    pad.pollDevices();
    EXPECT_TRUE(pad.setRumble(fromBits(0x3f003080), -1.0f, 0));
    EXPECT_EQ(pad.motors(0), (XboxPad::Motors{32815, 16383}));
    pad.pollDevices();
    EXPECT_TRUE(pad.setRumble(1.5f, 0.0f, 0));
    EXPECT_EQ(pad.motors(0), (XboxPad::Motors{65535, 0}));
    EXPECT_FALSE(pad.setRumble(1.0f, 1.0f, 1)); // nothing in port 1
    EXPECT_FALSE(pad.setRumble(1.0f, 1.0f, 7));
}

namespace {

// A rumble rig: four connected ports, the driver initialised, and one
// "frame" = the poll that completes pending requests.
struct RumbleRig {
    PortStates ports{};
    XboxPad pad;
    Rumble rumble{pad};
    ChannelTable table;
    RumbleRig() {
        for (auto& p : ports)
            p.connected = true;
        pad.setSource(&ports);
        pad.update(table);
    }
    void frame(bool paused, std::uint32_t now) {
        pad.pollDevices();
        rumble.update(paused, now);
    }
};

} // namespace

// MA 0x0001c920 Rumble::Update: one running maximum over all slots in index
// order, not one per port.
TEST(ParityInput, RumbleRunningMaximumCrossesPorts) {
    RumbleRig r;
    EXPECT_EQ(r.rumble.start(0, Rumble::kBoth, 1.0f, 1000, false, 0), 0);
    EXPECT_EQ(r.rumble.start(1, Rumble::kLeft, 0.2f, 2000, false, 0), 1);
    r.frame(false, 10);
    EXPECT_EQ(r.pad.motors(0), (XboxPad::Motors{65535, 65535}));
    // Port 1's own effect is a weak left motor; it gets port 0's maximum.
    EXPECT_EQ(r.pad.motors(1), (XboxPad::Motors{65535, 65535}));
    // Slot 0 expires (1000 ms elapsed): (0, 0) to port 0 and the maximum
    // starts again, so slot 1 now sends its own strength.
    r.frame(false, 1000);
    EXPECT_EQ(r.pad.motors(0), (XboxPad::Motors{0, 0}));
    EXPECT_EQ(r.pad.motors(1), (XboxPad::Motors{13107, 0}));
    EXPECT_EQ(r.rumble.slot(0).durationMs, 0u);
    EXPECT_EQ(r.rumble.slot(0).port, -1);
    r.frame(false, 2000);
    EXPECT_EQ(r.pad.motors(1), (XboxPad::Motors{0, 0}));
}

// MA 0x0001c920 Rumble::Update with MA 0x00027830's pending request: a
// second slot on the same port in one frame is dropped (inferred timing).
TEST(ParityInput, RumbleSamePortSecondSendIsDropped) {
    RumbleRig r;
    r.rumble.start(0, Rumble::kLeft, 0.3f, 1000, false, 0);
    r.rumble.start(0, Rumble::kRight, 0.9f, 1000, false, 0);
    r.frame(false, 1);
    EXPECT_EQ(r.pad.motors(0), (XboxPad::Motors{19660, 0}));
}

// MA 0x0001c6c0 Rumble::StopAll right after a frame's MA 0x0001c920
// Rumble::Update, with no poll between (App::GameSession ending a
// session): the update's requests have completed, so the stop goes out and
// no motor is left running (inferred timing).
TEST(ParityInput, RumbleStopAllAfterTheLastUpdateStops) {
    RumbleRig r;
    r.rumble.start(1, Rumble::kBoth, 0.8f, 3000, false, 0);
    r.frame(false, 5);
    EXPECT_EQ(r.pad.motors(1), (XboxPad::Motors{52428, 52428}));
    EXPECT_TRUE(r.pad.rumblePending(1));
    r.rumble.stopAll();
    EXPECT_EQ(r.pad.motors(1), (XboxPad::Motors{0, 0}));
    // The same for StopPort.
    r.rumble.start(2, Rumble::kLeft, 1.0f, 3000, false, 5);
    r.frame(false, 10);
    EXPECT_EQ(r.pad.motors(2), (XboxPad::Motors{65535, 0}));
    r.rumble.stopPort(2);
    EXPECT_EQ(r.pad.motors(2), (XboxPad::Motors{0, 0}));
}

// MA 0x0001c920 Rumble::Update: the first paused frame stops all four
// ports once; MA 0x0001c7e0 Rumble::Start: a sustained slot with duration 0
// plays one frame.
TEST(ParityInput, RumblePauseLatchAndSustain) {
    RumbleRig r;
    r.rumble.start(2, Rumble::kRight, 0.35f, 60, false, 0);
    r.frame(false, 10);
    EXPECT_EQ(r.pad.motors(2), (XboxPad::Motors{0, 22937}));
    r.frame(true, 20);
    EXPECT_TRUE(r.rumble.pauseLatched());
    EXPECT_EQ(r.pad.motors(2), (XboxPad::Motors{0, 0}));
    r.pad.pollDevices();
    r.pad.setRumble(1.0f, 1.0f, 2);
    r.frame(true, 30); // latched: nothing sent
    EXPECT_EQ(r.pad.motors(2), (XboxPad::Motors{65535, 65535}));
    // Unpaused past the slot's 60 ms: it expires and stops the port.
    r.frame(false, 100);
    EXPECT_FALSE(r.rumble.pauseLatched());
    EXPECT_EQ(r.pad.motors(2), (XboxPad::Motors{0, 0}));

    const int s = r.rumble.start(3, Rumble::kLeft, 0.5f, 0, true, 100);
    EXPECT_EQ(s, 0);
    r.frame(false, 110);
    EXPECT_EQ(r.pad.motors(3), (XboxPad::Motors{32767, 0}));
    EXPECT_FALSE(r.rumble.slot(s).sustain); // freed after its send
}

// MA 0x0001c7e0 Rumble::Start / MA 0x0001c720 Rumble::Modify: slots,
// clamps and the motor argument.
TEST(ParityInput, RumbleStartAndModify) {
    RumbleRig r;
    // Strength at or below 0 stores nothing but returns the free slot.
    EXPECT_EQ(r.rumble.start(0, Rumble::kLeft, 0.0f, 100, false, 0), 0);
    EXPECT_EQ(r.rumble.slot(0).durationMs, 0u);
    EXPECT_EQ(r.rumble.start(0, Rumble::kLeft, -1.0f, 100, false, 0), 0);
    // Duration clamped to 5000 ms, strength to 1.
    EXPECT_EQ(r.rumble.start(0, Rumble::kRight, 5.0f, 9000, true, 7), 0);
    EXPECT_EQ(r.rumble.slot(0).durationMs, 5000u);
    EXPECT_EQ(r.rumble.slot(0).right, 1.0f);
    EXPECT_EQ(r.rumble.slot(0).left, 0.0f);
    EXPECT_EQ(r.rumble.slot(0).startMs, 7u);
    for (int i = 1; i < Rumble::kSlotCount; ++i)
        EXPECT_EQ(r.rumble.start(1, Rumble::kLeft, 0.1f, 100, false, 0), i);
    EXPECT_EQ(r.rumble.start(1, Rumble::kLeft, 0.1f, 100, false, 0), -1); // full

    // Modify: motor 1 writes the right motor only.
    r.rumble.modify(0, Rumble::kRight, 0.25f, 5000);
    EXPECT_EQ(r.rumble.slot(0).right, 0.25f);
    EXPECT_EQ(r.rumble.slot(0).left, 0.0f);
    r.rumble.modify(0, Rumble::kBoth, -2.0f, 5000);
    EXPECT_EQ(r.rumble.slot(0).left, 0.0f);
    r.rumble.modify(0, Rumble::kLeft, 0.75f, 5000);
    EXPECT_EQ(r.rumble.slot(0).left, 0.75f);
    // Only sustained slots change.
    r.rumble.modify(1, Rumble::kLeft, 0.9f, 100);
    EXPECT_EQ(r.rumble.slot(1).left, 0.1f);
    // Duration 0 zeroes both strengths (the slot is freed by the next update).
    r.rumble.modify(0, Rumble::kLeft, 0.75f, 0);
    EXPECT_EQ(r.rumble.slot(0).left, 0.0f);
    EXPECT_EQ(r.rumble.slot(0).right, 0.0f);

    // StopPort frees the port's slots; ClearEffects all of them.
    r.rumble.stopPort(1);
    for (int i = 1; i < Rumble::kSlotCount; ++i)
        EXPECT_EQ(r.rumble.slot(i).port, -1);
    r.rumble.clearEffects();
    EXPECT_EQ(r.rumble.slot(0).port, -1);
    EXPECT_FALSE(r.rumble.slot(0).sustain);
}
