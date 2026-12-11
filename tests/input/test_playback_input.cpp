// An input recording playing back (OPENMA_DEBUG_INPUT_PLAYBACK, the
// original's /Si) is isolated from the live devices: whatever the keyboard,
// the mouse and the gamepads do, the game reads the same channels, from the
// first Input::Update of the run to the end of the recording. The game polls
// the pads outside the recording (App::Init's Input::Update(1), MA
// 0x00012ba0, runs before the first FrameClock::Now decides the mode, and
// App::TryDirectMissionLaunch, MA 0x000143d0, calls Input::Update(0) twice);
// on a console those polls read an untouched controller, and so they do
// here. docs/architecture.md (Frame rate) and docs/parity/input.md.
#include "TestData.h"
#include "core/File.h"
#include "input/Pads.h"

#include <gtest/gtest.h>

#include <array>
#include <bit>
#include <cstdint>
#include <filesystem>
#include <vector>

using namespace ma;
using namespace ma::input;
using platform::GamepadAxis;
using platform::GamepadButton;
using platform::Key;

namespace {

// --- A recording, written as Input::ReadPlaybackRecords reads it ----------

void appendLE(std::vector<std::byte>& out, std::uint64_t v, int bytes) {
    for (int i = 0; i < bytes; ++i)
        out.push_back(static_cast<std::byte>((v >> (8 * i)) & 0xffu));
}

// A frame's clock, its low dword raised to 20 as the recorder writes it.
void appendClock(std::vector<std::byte>& out, double seconds) {
    std::uint64_t bits = std::bit_cast<std::uint64_t>(seconds);
    if ((bits & 0xffffffffu) < 20u)
        bits = (bits & 0xffffffff00000000ull) | 20u;
    appendLE(out, bits, 8);
}

void appendRecord(std::vector<std::byte>& out, int channel, float value) {
    appendLE(out, static_cast<std::uint32_t>(channel), 4);
    appendLE(out, std::bit_cast<std::uint32_t>(value), 4);
}

constexpr int kRecordedFrames = 8;

// Eight frames of port 0: A pressed and let go, the left stick pushed up for
// a while. The left stick's X and the right stick are never written.
std::vector<std::byte> recording() {
    std::vector<std::byte> out;
    for (int i = 0; i < kRecordedFrames; ++i) {
        appendClock(out, 1.0 + 0.0333667 * i);
        if (i == 1)
            appendRecord(out, kChA, 1.0f);
        if (i == 2)
            appendRecord(out, kChA, 0.0f);
        if (i == 3)
            appendRecord(out, kChLeftY, 1.0f);
        if (i == 6)
            appendRecord(out, kChLeftY, 0.0f);
    }
    return out;
}

// --- Live devices -----------------------------------------------------------

KeyboardMouseSample keys(std::initializer_list<Key> down) {
    KeyboardMouseSample s;
    for (Key k : down)
        s.keys.set(static_cast<std::size_t>(k));
    return s;
}

platform::GamepadState gamepad(std::uint32_t id) {
    platform::GamepadState g;
    g.id = id;
    g.name = "Test pad";
    g.guid = "03000000de280000ff11000001000000";
    g.hasRumble = true;
    return g;
}

// Someone at the keyboard and on a gamepad: D held (the left stick right),
// the mouse moving, the gamepad's right stick and right trigger pushed and
// its Start button held. Varies with the frame.
KeyboardMouseSample busyKeyboard(int frame) {
    KeyboardMouseSample s = keys({Key::D, Key::Num2});
    if (frame % 2 != 0)
        s.keys.set(static_cast<std::size_t>(Key::Space));
    s.mouseButtons = 1u << static_cast<int>(platform::MouseButton::Left);
    s.mouseDelta = {40.0f, -25.0f};
    return s;
}

std::vector<platform::GamepadState> busyPads(int frame) {
    platform::GamepadState g = gamepad(7);
    g.axes[static_cast<std::size_t>(GamepadAxis::RightX)] = frame % 2 != 0 ? 1.0f : -0.8f;
    g.axes[static_cast<std::size_t>(GamepadAxis::RightTrigger)] = 1.0f;
    g.buttons.set(static_cast<std::size_t>(GamepadButton::Start));
    return {g};
}

// --- What the game saw ------------------------------------------------------

struct Seen {
    std::uint32_t stamp = 0;
    std::array<std::array<ChannelState, kChannelCount>, kDeviceCount> channels{};
    std::array<bool, kDeviceCount> connected{};
    bool operator==(const Seen& o) const {
        if (stamp != o.stamp || connected != o.connected)
            return false;
        for (std::size_t d = 0; d < channels.size(); ++d)
            for (std::size_t c = 0; c < channels[d].size(); ++c) {
                const ChannelState& a = channels[d][c];
                const ChannelState& b = o.channels[d][c];
                if (std::bit_cast<std::uint32_t>(a.value) != std::bit_cast<std::uint32_t>(b.value) ||
                    a.pressStamp != b.pressStamp || a.releaseStamp != b.releaseStamp)
                    return false;
            }
        return true;
    }
};

Seen seen(const InputLayer& layer) {
    Seen s;
    s.stamp = layer.channels().stamp();
    for (int d = 0; d < kDeviceCount; ++d) {
        for (int c = 0; c < kChannelCount; ++c)
            s.channels[static_cast<std::size_t>(d)][static_cast<std::size_t>(c)] =
                *layer.channels().get(c, d);
        s.connected[static_cast<std::size_t>(d)] = layer.isDeviceConnected(static_cast<unsigned>(d));
    }
    return s;
}

// A run as the game makes it with a direct mission launch (-m): App::Init's
// Input::Update(1), App::TryDirectMissionLaunch's two Input::Update(0),
// then game frames of FrameClock::Now and Input::Update(1). Pads::sample runs
// before each drawn frame's game frame; `busy` drives the devices.
std::vector<Seen> playRun(const std::filesystem::path& playback, bool busy, int keyboardPort = 0) {
    Pads pads;
    pads.settings().keyboardPort = keyboardPort;
    pads.layer().recorder().setFiles(playback, {});
    std::vector<Seen> out;
    auto sample = [&](int frame) {
        if (busy)
            pads.sample(busyKeyboard(frame), busyPads(frame), 0.033);
        else
            pads.sample({}, {}, 0.033);
    };
    sample(0);
    pads.layer().update(true); // App::Init
    out.push_back(seen(pads.layer()));
    pads.layer().update(false); // App::TryDirectMissionLaunch
    sample(1);
    pads.layer().update(false);
    out.push_back(seen(pads.layer()));
    // The recording's frames (its last one finds the end of the file, after
    // which the game is live again).
    for (int i = 0; i < kRecordedFrames; ++i) {
        sample(i + 2);
        pads.layer().frameClock(100.0 + i); // the real clock, which a playback replaces
        pads.layer().update(true);
        out.push_back(seen(pads.layer()));
    }
    return out;
}

} // namespace

// Whatever the devices do, a playback reads the same channels and the same
// connected controllers in every Input::Update, the polls before the first
// FrameClock::Now and the Input::Update(0) calls included.
TEST(PlaybackInput, LiveDevicesNeverReachThePlayback) {
    test::TempDir dir("playback_input");
    const auto path = dir.path() / "play.rec";
    test::writeFile(path, recording());
    const std::vector<Seen> quiet = playRun(path, false);
    const std::vector<Seen> busy = playRun(path, true);
    ASSERT_EQ(quiet.size(), busy.size());
    // The reference: port 0 connected from App::Init on, the recording's
    // left stick up in its frames 3-5 (updates 5-7).
    EXPECT_TRUE(quiet[0].connected[1]);
    EXPECT_EQ(quiet[5].channels[1][kChLeftY].value, 1.0f);
    EXPECT_EQ(quiet[8].channels[1][kChLeftY].value, 0.0f);
    for (std::size_t i = 0; i < quiet.size(); ++i)
        EXPECT_TRUE(quiet[i] == busy[i]) << "update " << i;
    // The keyboard on another port, or on none, changes nothing either.
    const std::vector<Seen> port3 = playRun(path, true, 2);
    const std::vector<Seen> none = playRun(path, true, -1);
    for (std::size_t i = 0; i < quiet.size(); ++i) {
        EXPECT_TRUE(quiet[i] == port3[i]) << "update " << i;
        EXPECT_TRUE(quiet[i] == none[i]) << "update " << i;
    }
}

// The first Input::Update of a playback (App::Init's, before the first
// FrameClock::Now) reads an untouched controller in port 0 instead of the
// keyboard and the gamepads, and the recording's clock still starts at the
// first FrameClock::Now.
TEST(PlaybackInput, FirstUpdateReadsAnUntouchedController) {
    test::TempDir dir("playback_input");
    const auto path = dir.path() / "play.rec";
    test::writeFile(path, recording());
    Pads pads;
    pads.layer().recorder().setFiles(path, {});
    pads.sample(busyKeyboard(0), busyPads(0), 0.033);
    EXPECT_TRUE(pads.port(0).connected);
    EXPECT_EQ(pads.port(0).gamepad, XInputGamepad{});
    for (int p = 1; p < kPortCount; ++p)
        EXPECT_FALSE(pads.port(p).connected) << "port " << p;
    EXPECT_EQ(pads.gamepadPorts(), std::vector<int>{-1}); // the gamepad feeds no port

    pads.layer().update(true); // App::Init's Input::Update(1)
    const ChannelTable& t = pads.layer().channels();
    for (int ch = 0; ch < kChannelCount; ++ch) {
        EXPECT_EQ(t.value(ch, 1), 0.0f) << "channel " << ch;
        EXPECT_EQ(t.value(ch, 0), 0.0f) << "channel " << ch;
    }
    EXPECT_TRUE(pads.layer().isDeviceConnected(1));
    EXPECT_FALSE(pads.layer().isDeviceConnected(2));
    // The mode is still the first FrameClock::Now's to decide; it then
    // returns the recording's first clock, the stream untouched so far.
    EXPECT_EQ(pads.layer().recorder().mode(), RecordMode::Undecided);
    const double firstClock = std::bit_cast<double>(std::bit_cast<std::uint64_t>(1.0) | 20u);
    EXPECT_EQ(pads.layer().frameClock(50.0), firstClock);
    EXPECT_TRUE(pads.layer().recorder().isPlayback());
}

// With the keyboard on no port and no gamepad, the game still finds a
// controller in port 0 while a recording plays back (the run would wait for
// one otherwise).
TEST(PlaybackInput, PortZeroIsConnectedWithoutDevices) {
    test::TempDir dir("playback_input");
    const auto path = dir.path() / "play.rec";
    test::writeFile(path, recording());
    Pads pads;
    pads.settings().keyboardPort = -1;
    pads.layer().recorder().setFiles(path, {});
    pads.sample({}, {}, 0.033);
    pads.layer().update(true);
    EXPECT_TRUE(pads.layer().isDeviceConnected(0));
    EXPECT_TRUE(pads.layer().isDeviceConnected(1));
    pads.layer().frameClock(1.0);
    pads.sample({}, {}, 0.033);
    pads.layer().update(true);
    EXPECT_TRUE(pads.layer().isDeviceConnected(1));
    EXPECT_FALSE(pads.layer().isDeviceConnected(3));
}

// An Input::Update(0) during the playback (LoadLog::ShowEntityInitErrors)
// polls the untouched controller, as the console's poll did, whatever the
// keyboard holds; the pads get none of the game's rumble.
TEST(PlaybackInput, PollsAndRumbleDuringThePlayback) {
    test::TempDir dir("playback_input");
    const auto path = dir.path() / "play.rec";
    test::writeFile(path, recording());
    Pads pads;
    pads.layer().recorder().setFiles(path, {});
    const std::vector<platform::GamepadState> list = busyPads(0);
    for (int i = 0; i < 4; ++i) {
        pads.sample(busyKeyboard(i), list, 0.033);
        pads.layer().frameClock(1.0);
        pads.layer().update(true);
    }
    ASSERT_TRUE(pads.layer().recorder().isPlayback());
    EXPECT_EQ(pads.layer().channels().value(kChLeftY, 1), 1.0f); // the recording's
    pads.layer().update(false);
    EXPECT_EQ(pads.layer().channels().value(kChLeftX, 1), 0.0f);
    EXPECT_EQ(pads.layer().channels().value(kChY, 1), 0.0f);
    EXPECT_EQ(pads.layer().channels().value(kChRightTrigger, 1), 0.0f);
    EXPECT_EQ(pads.layer().channels().value(kChStart, 1), 0.0f);

    ASSERT_TRUE(pads.layer().pad().setRumble(1.0f, 1.0f, 0));
    for (const RumbleRequest& r : pads.planRumble(list, true)) {
        EXPECT_EQ(r.low, 0.0f);
        EXPECT_EQ(r.high, 0.0f);
    }
}

// At the end of the recording the game is live again (mode 1, as
// Input::ReadPlaybackRecords leaves it at the end of the file), and so are
// the devices.
TEST(PlaybackInput, DevicesAreLiveAgainAfterTheRecording) {
    test::TempDir dir("playback_input");
    const auto path = dir.path() / "play.rec";
    test::writeFile(path, recording());
    Pads pads;
    pads.layer().recorder().setFiles(path, {});
    for (int i = 0; i < kRecordedFrames; ++i) {
        pads.sample(keys({Key::D}), {}, 0.033);
        pads.layer().frameClock(1.0);
        pads.layer().update(true);
        EXPECT_EQ(pads.layer().channels().value(kChLeftX, 1), 0.0f) << "frame " << i;
    }
    EXPECT_EQ(pads.layer().recorder().mode(), RecordMode::Off);
    pads.sample(keys({Key::D}), {}, 0.033);
    EXPECT_EQ(pads.port(0).gamepad.thumbLX, 32767);
    pads.layer().frameClock(9.0);
    pads.layer().update(true);
    EXPECT_EQ(pads.layer().channels().value(kChLeftX, 1), 1.0f);
}

// A playback file that cannot be read leaves the devices live; so does
// recording (OPENMA_DEBUG_INPUT_RECORD), and what it records plays back the
// same whatever the devices do then.
TEST(PlaybackInput, RecordingTakesTheDevicesAndPlaysBackTheSame) {
    test::TempDir dir("playback_input");
    {
        Pads pads;
        pads.layer().recorder().setFiles(dir.path() / "missing.rec", {});
        pads.sample(keys({Key::D}), {}, 0.033);
        EXPECT_EQ(pads.port(0).gamepad.thumbLX, 32767);
    }
    const auto path = dir.path() / "made.rec";
    std::vector<std::array<float, kChannelCount>> recorded;
    {
        Pads pads;
        pads.layer().recorder().setFiles({}, path);
        pads.sample({}, {}, 0.033);
        pads.layer().update(true); // App::Init, nothing held
        pads.layer().update(false);
        pads.layer().update(false);
        for (int i = 0; i < 10; ++i) {
            if (i >= 2 && i < 6)
                pads.sample(keys({Key::D, Key::W}), {}, 0.033);
            else if (i >= 6)
                pads.sample({}, busyPads(i), 0.033);
            else
                pads.sample({}, {}, 0.033);
            pads.layer().frameClock(3.0 + 0.0333667 * i);
            pads.layer().update(true);
            std::array<float, kChannelCount> v{};
            for (int ch = 0; ch < kChannelCount; ++ch)
                v[static_cast<std::size_t>(ch)] = pads.layer().channels().value(ch, 1);
            recorded.push_back(v);
        }
        EXPECT_EQ(pads.layer().recorder().mode(), RecordMode::Recording);
        EXPECT_NEAR(recorded[3][kChLeftX], kKeyDiagonal, 1e-4f) << "D and W: a diagonal";
    }
    Pads pads;
    pads.layer().recorder().setFiles(path, {});
    pads.sample(busyKeyboard(0), busyPads(0), 0.033);
    pads.layer().update(true);
    pads.layer().update(false);
    pads.layer().update(false);
    for (int i = 0; i < 10; ++i) {
        pads.sample(busyKeyboard(i), busyPads(i), 0.033);
        pads.layer().frameClock(0.0);
        pads.layer().update(true);
        for (int ch = 0; ch < kChannelCount; ++ch)
            EXPECT_EQ(pads.layer().channels().value(ch, 1),
                      recorded[static_cast<std::size_t>(i)][static_cast<std::size_t>(ch)])
                << "frame " << i << " channel " << ch;
    }
}
