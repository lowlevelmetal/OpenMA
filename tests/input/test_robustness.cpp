// Malformed and hostile inputs to the input module: random playback
// streams through the recorder and the stream inspector, random [Controls]
// text through the settings loader and the source parser, random reports
// and NaN through the driver and the mixer. Nothing may crash, hang or
// leave a value the rest of the module cannot handle. The inputs come from
// a fixed seed, so a failure reproduces.
#include "core/Ini.h"
#include "input/Bindings.h"
#include "input/InputLayer.h"
#include "input/VirtualPad.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <random>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::input;

namespace {

std::vector<std::byte> randomBytes(std::mt19937& rng, std::size_t n) {
    std::vector<std::byte> out(n);
    for (std::byte& b : out)
        b = static_cast<std::byte>(rng() & 0xffu);
    return out;
}

std::string randomText(std::mt19937& rng, std::size_t n) {
    static constexpr char kChars[] = "abcXYZ019 .=[]#;\t-+_eEnaNifPadMouseWheelUpDown\x7f\xc3\xa9";
    std::string s;
    for (std::size_t i = 0; i < n; ++i)
        s.push_back(kChars[rng() % (sizeof(kChars) - 1)]);
    return s;
}

} // namespace

// The recorder plays back any byte stream to its end and stops; the
// inspector accepts or rejects it without failing otherwise.
TEST(InputRobustness, RandomPlaybackStreams) {
    std::mt19937 rng(0x5eed1234u);
    for (int run = 0; run < 300; ++run) {
        std::vector<std::byte> stream = randomBytes(rng, rng() % 200);
        // Make most entries channel records (low dword < 20), as a hostile
        // file would, so the playback loop is exercised.
        for (std::size_t at = 0; at + 4 <= stream.size(); at += 8)
            if (rng() % 4 != 0)
                for (std::size_t i = 0; i < 4; ++i)
                    stream[at + i] = i == 0 ? static_cast<std::byte>(rng() % 20) : std::byte{0};
        InputRecorder::Summary sum;
        std::string error;
        (void)InputRecorder::inspect(stream, sum, &error);

        PortStates ports{};
        InputLayer layer;
        layer.pad().setSource(&ports);
        layer.recorder().startPlayback(stream);
        int frames = 0;
        while (layer.recorder().isPlayback() && frames < 100) {
            layer.frameClock(1.0);
            layer.update(true);
            ++frames;
        }
        EXPECT_FALSE(layer.recorder().isPlayback()) << "run " << run;
        for (int ch = 0; ch < kChannelCount; ++ch) {
            const float v = layer.channels().value(ch, 1);
            EXPECT_TRUE(std::isnan(v) || (v >= -1.0f && v <= 1.0f)) << "run " << run;
        }
    }
}

// Random [Controls] text keeps every setting usable: bindings fit their
// columns, the port and the mouse settings stay in range, and saving it
// back loads the same.
TEST(InputRobustness, RandomControlsSection) {
    std::mt19937 rng(0xc0ffee11u);
    const std::vector<std::string> keys = {
        "Key.A",        "Key2.RightTrigger", "Pad.White",      "Pad.LeftStickUp",
        "KeyboardPort", "MouseSensitivity",  "MouseSmoothing", "MouseInvertY",
        "Vibration",    "PadPort.",          "PadPort.0300ab", "Key.LeftStickUp",
        "Key2.Start",   "Pad.Start",
    };
    const std::vector<std::string> values = {
        "nan",
        "-nan",
        "inf",
        "-inf",
        "1e308",
        "-1",
        "0",
        "5",
        "4294967296",
        "Pad South",
        "Mouse Left",
        "Wheel Up",
        "F11",
        "W",
        "None",
        "",
        "Pad Left Trigger",
        "Mouse X9",
        "Pad ",
        "Mouse ",
    };
    for (int run = 0; run < 300; ++run) {
        std::string text = "[Controls]\n";
        const int lines = static_cast<int>(rng() % 12);
        for (int i = 0; i < lines; ++i) {
            const std::string& k = keys[rng() % keys.size()];
            const std::string v =
                rng() % 3 == 0 ? randomText(rng, rng() % 16) : values[rng() % values.size()];
            text += k + (rng() % 5 == 0 ? randomText(rng, 3) : std::string()) + "=" + v + "\n";
        }
        IniFile ini;
        ini.parse(text);
        ControlSettings s;
        s.load(ini);
        EXPECT_GE(s.keyboardPort, -1);
        EXPECT_LT(s.keyboardPort, kPortCount);
        EXPECT_TRUE(s.mouse.sensitivity >= 0.1f && s.mouse.sensitivity <= 10.0f) << text;
        EXPECT_TRUE(s.mouse.smoothing >= 0.0f && s.mouse.smoothing <= 0.25f) << text;
        for (std::size_t c = 0; c < kControlCount; ++c) {
            for (const Source& src : s.keys[c])
                EXPECT_TRUE(src.none() || src.keyboardOrMouse()) << text;
            EXPECT_TRUE(s.pad[c].none() || s.pad[c].gamepad()) << text;
        }
        for (const PadPortAssignment& a : s.padPorts)
            EXPECT_TRUE(a.port >= -1 && a.port < kPortCount) << text;

        IniFile out;
        s.save(out);
        ControlSettings back;
        back.load(out);
        EXPECT_EQ(back.keys, s.keys) << text;
        EXPECT_EQ(back.pad, s.pad) << text;
        EXPECT_EQ(back.keyboardPort, s.keyboardPort) << text;

        // The mouse stick takes whatever the settings hold.
        MouseStick mouse;
        const auto raw = mouse.update({123.0f, -45.0f}, 1.0 / 60.0, s.mouse);
        EXPECT_NE(raw[0], 0) << text;
        EXPECT_NE(raw[1], 0) << text;
    }
    for (int run = 0; run < 2000; ++run)
        (void)parseSource(randomText(rng, rng() % 24));
}

// NaN, infinities and extremes through the driver, the channel table, the
// mixer and the virtual controllers.
TEST(InputRobustness, ExtremeValues) {
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    PortStates ports{};
    InputLayer layer;
    layer.pad().setSource(&ports);
    std::mt19937 rng(0xabcdef01u);
    for (int frame = 0; frame < 200; ++frame) {
        for (XInputPort& p : ports) {
            p.connected = rng() % 5 != 0;
            p.gamepad.buttons = static_cast<std::uint16_t>(rng());
            for (std::uint8_t& a : p.gamepad.analog)
                a = static_cast<std::uint8_t>(rng());
            p.gamepad.thumbLX = static_cast<std::int16_t>(rng());
            p.gamepad.thumbLY = static_cast<std::int16_t>(rng());
            p.gamepad.thumbRX = static_cast<std::int16_t>(rng());
            p.gamepad.thumbRY = static_cast<std::int16_t>(rng());
        }
        const double clocks[] = {frame * 0.016, -1.0, 1e300, std::nan(""), 5e6};
        layer.frameClock(clocks[rng() % 5]);
        layer.update(true);
        Rumble& r = layer.rumble();
        const float strengths[] = {nan, inf, -inf, 0.5f, -0.25f, 2.0f};
        const int slot = r.start(static_cast<int>(rng() % 6) - 1, static_cast<int>(rng() % 4),
                                 strengths[rng() % 6], rng(), rng() % 2 == 0, rng());
        r.modify(static_cast<int>(rng() % 14) - 2, static_cast<int>(rng() % 4), strengths[rng() % 6], rng());
        r.update(rng() % 7 == 0, rng());
        if (rng() % 30 == 0)
            r.stopPort(static_cast<int>(rng() % 6) - 1);
        (void)slot;
        for (int ch = 0; ch < kChannelCount; ++ch)
            for (int dev = 0; dev < kDeviceCount; ++dev) {
                const float v = layer.channels().value(ch, dev);
                EXPECT_TRUE(v >= -1.0f && v <= 1.0f);
                (void)layer.channels().stateDuration(ch, dev);
            }
    }
    EXPECT_EQ(layer.channels().get(kChannelCount, 0), nullptr);
    EXPECT_EQ(layer.channels().get(0, kDeviceCount), nullptr);
    EXPECT_EQ(layer.channels().get(-1, 0), nullptr);
    EXPECT_FALSE(layer.pad().setRumble(1.0f, 1.0f, 4));
    EXPECT_FALSE(layer.pad().setRumble(1.0f, 1.0f, -1));
    EXPECT_EQ(stickRawFor(nan), 0);
    EXPECT_EQ(stickRawFor(inf), 32767);
    EXPECT_EQ(stickRawFor(-inf), -32767);

    MouseStick mouse;
    const MouseSettings settings;
    for (const float d : {nan, inf, -inf, 1e30f}) {
        (void)mouse.update({d, d}, 1.0 / 60.0, settings);
        (void)mouse.update({d, d}, 0.0, settings);
        (void)mouse.update({d, d}, std::nan(""), settings);
    }
    (void)mouse.update({0.0f, 0.0f}, 1e-300, settings); // dt below the float range
    // At rest again, the stick returns to the centre: nothing stuck in it.
    for (int i = 0; i < 120; ++i)
        (void)mouse.update({0.0f, 0.0f}, 1.0 / 60.0, settings);
    EXPECT_EQ(mouse.x(), 0.0f);
    EXPECT_EQ(mouse.y(), 0.0f);
    const auto moving = mouse.update({200.0f, 0.0f}, 1.0 / 60.0, settings);
    EXPECT_GT(moving[0], 0);
}
