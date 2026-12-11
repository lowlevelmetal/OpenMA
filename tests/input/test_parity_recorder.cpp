// Parity tests of the original's input recorder (the /So and /Si debug
// switches): the stream format and a record/playback round trip
// (docs/parity/input.md). Each test names the original function whose rule
// it checks.
#include "TestData.h"
#include "core/File.h"
#include "input/InputLayer.h"

#include <gtest/gtest.h>

#include <bit>
#include <cstdint>
#include <cstring>
#include <vector>

using namespace ma;
using namespace ma::input;

namespace {

// The channel values of device 1 (port 0) and the stamp after one frame.
struct FrameView {
    std::uint32_t stamp = 0;
    double clock = 0.0;
    std::array<float, kChannelCount> values{};
    std::array<std::uint32_t, kChannelCount> press{};
    std::array<std::uint32_t, kChannelCount> release{};
};

FrameView view(const InputLayer& layer, double clock) {
    FrameView v;
    v.stamp = layer.channels().stamp();
    v.clock = clock;
    for (int ch = 0; ch < kChannelCount; ++ch) {
        const ChannelState* c = layer.channels().get(ch, 1);
        v.values[static_cast<std::size_t>(ch)] = c->value;
        v.press[static_cast<std::size_t>(ch)] = c->pressStamp;
        v.release[static_cast<std::size_t>(ch)] = c->releaseStamp;
    }
    return v;
}

// Port 0's report on frame `i` of the recording: buttons, triggers and
// sticks that change from frame to frame.
XInputGamepad scripted(int i) {
    XInputGamepad g;
    if (i % 3 == 0)
        g.buttons |= xbutton::kStart;
    if (i >= 2 && i < 6)
        g.at(AnalogButton::A) = 255;
    g.at(AnalogButton::RightTrigger) = static_cast<std::uint8_t>(i * 25);
    g.thumbLX = static_cast<std::int16_t>(i * 3000 - 12000);
    g.thumbRY = static_cast<std::int16_t>(i % 2 ? 32767 : -20000);
    return g;
}

constexpr int kFrames = 10;

// Records kFrames frames of the scripted port 0 (and noise on port 1, which
// the recording leaves out) and returns what each frame left in device 1.
std::vector<FrameView> recordRun(InputLayer& layer, PortStates& ports) {
    std::vector<FrameView> frames;
    ports[0].connected = true;
    ports[1].connected = true;
    for (int i = 0; i < kFrames; ++i) {
        ports[0].gamepad = scripted(i);
        ports[1].gamepad.at(AnalogButton::B) = static_cast<std::uint8_t>(i % 2 ? 255 : 0);
        const double clock = layer.frameClock(1.25 + 0.0333 * i);
        layer.update(true);
        frames.push_back(view(layer, clock));
    }
    return frames;
}

} // namespace

// MA 0x0001cdf0 Input::ReadPlaybackRecords (record side): per frame the
// clock, then {channel, value} for each of port 0's channels that changed.
TEST(ParityRecorder, StreamFormat) {
    PortStates ports{};
    InputLayer layer;
    layer.pad().setSource(&ports);
    layer.recorder().startRecording();
    ports[0].connected = true;
    layer.frameClock(2.0);
    layer.update(true); // nothing pressed: the clock alone
    ports[0].gamepad.at(AnalogButton::X) = 255;
    ports[0].gamepad.thumbLY = 32767;
    layer.frameClock(2.5);
    layer.update(true);
    const auto bytes = layer.recorder().recorded();
    ASSERT_EQ(bytes.size(), 8u + 8u + 2u * 8u);
    auto u32 = [&bytes](std::size_t at) { return loadLE<std::uint32_t>(bytes.data() + at); };
    auto f64 = [&bytes](std::size_t at) { return loadLE<double>(bytes.data() + at); };
    // 2.0's low dword is 0: raised to 20, so the stored clock is a hair
    // above 2.0.
    EXPECT_EQ(u32(0), 20u);
    EXPECT_GT(f64(0), 2.0);
    EXPECT_LT(f64(0), 2.0 + 1e-14);
    EXPECT_EQ(u32(4), std::bit_cast<std::uint64_t>(2.0) >> 32);
    EXPECT_EQ(u32(8), 20u); // 2.5 also has a zero low dword
    EXPECT_EQ(u32(16), static_cast<std::uint32_t>(kChX));
    EXPECT_EQ(std::bit_cast<float>(u32(20)), 1.0f);
    EXPECT_EQ(u32(24), static_cast<std::uint32_t>(kChLeftY));
    EXPECT_EQ(std::bit_cast<float>(u32(28)), 1.0f);
    // The cached clock carries the raised dword too.
    EXPECT_EQ(std::bit_cast<std::uint64_t>(layer.recorder().frameTime()) & 0xffffffffu, 20u);

    InputRecorder::Summary sum;
    std::string error;
    ASSERT_TRUE(InputRecorder::inspect(bytes, sum, &error)) << error;
    EXPECT_EQ(sum.frames, 2u);
    EXPECT_EQ(sum.records, 2u);
}

// MA 0x0001c5f0 FrameClock::Now and 0x0001cdf0 Input::ReadPlaybackRecords
// (playback side): the recorded clock replaces the real one, port 0's
// channels come from the file whatever the pads do, and at the end of the
// file the game goes live again.
TEST(ParityRecorder, RoundTrip) {
    PortStates ports{};
    InputLayer recording;
    recording.pad().setSource(&ports);
    recording.recorder().startRecording();
    const std::vector<FrameView> expected = recordRun(recording, ports);
    const std::vector<std::byte> stream(recording.recorder().recorded().begin(),
                                        recording.recorder().recorded().end());
    InputRecorder::Summary sum;
    ASSERT_TRUE(InputRecorder::inspect(stream, sum));
    EXPECT_EQ(sum.frames, static_cast<std::size_t>(kFrames));

    PortStates other{};
    other[0].connected = true;
    other[0].gamepad.at(AnalogButton::Y) = 255; // ignored while playing back
    InputLayer playing;
    playing.pad().setSource(&other);
    playing.recorder().startPlayback(stream);
    for (int i = 0; i < kFrames; ++i) {
        const double clock = playing.frameClock(1000.0 + i); // the real clock is ignored
        playing.update(true);
        const FrameView got = view(playing, clock);
        const FrameView& want = expected[static_cast<std::size_t>(i)];
        EXPECT_EQ(std::bit_cast<std::uint64_t>(got.clock) >> 32,
                  std::bit_cast<std::uint64_t>(want.clock) >> 32)
            << "frame " << i;
        EXPECT_EQ(got.stamp, want.stamp) << "frame " << i;
        EXPECT_EQ(got.values, want.values) << "frame " << i;
        EXPECT_EQ(got.press, want.press) << "frame " << i;
        EXPECT_EQ(got.release, want.release) << "frame " << i;
    }
    // The last frame's read found the end of the stream: live again (where
    // the original, whose last frame changed a channel, would hang).
    EXPECT_EQ(playing.recorder().mode(), RecordMode::Off);
    EXPECT_EQ(playing.frameClock(2000.0), 2000.0);
    playing.update(true);
    EXPECT_EQ(playing.channels().value(kChY, 1), 1.0f); // the pads again
}

// The same through files, as OPENMA_DEBUG_INPUT_RECORD and
// OPENMA_DEBUG_INPUT_PLAYBACK use them (FrameClock::OpenRecordFile's /So
// and /Si).
TEST(ParityRecorder, FileRoundTrip) {
    test::TempDir dir("input_recorder");
    const auto path = dir.path() / "run.rec";
    PortStates ports{};
    std::vector<FrameView> expected;
    std::vector<std::byte> inMemory;
    {
        InputLayer layer;
        layer.pad().setSource(&ports);
        layer.recorder().setFiles({}, path);
        expected = recordRun(layer, ports);
        EXPECT_EQ(layer.recorder().mode(), RecordMode::Recording);
    }
    {
        PortStates again{};
        InputLayer layer;
        layer.pad().setSource(&again);
        layer.recorder().startRecording();
        recordRun(layer, again);
        inMemory.assign(layer.recorder().recorded().begin(), layer.recorder().recorded().end());
    }
    const auto onDisk = file::readBinary(path);
    ASSERT_TRUE(onDisk.has_value());
    EXPECT_EQ(*onDisk, inMemory);

    PortStates none{};
    InputLayer layer;
    layer.pad().setSource(&none);
    layer.recorder().setFiles(path, dir.path() / "unused.rec");
    for (int i = 0; i < kFrames; ++i) {
        layer.frameClock(0.0);
        layer.update(true);
        EXPECT_EQ(view(layer, 0.0).values, expected[static_cast<std::size_t>(i)].values) << "frame " << i;
    }
    EXPECT_EQ(layer.recorder().mode(), RecordMode::Off);
    EXPECT_FALSE(std::filesystem::exists(dir.path() / "unused.rec"));

    // Neither file usable: live.
    InputLayer live;
    live.recorder().setFiles(dir.path() / "missing.rec", {});
    EXPECT_FALSE(live.recorder().playbackActive());
    EXPECT_EQ(live.frameClock(3.0), 3.0);
    EXPECT_EQ(live.recorder().mode(), RecordMode::Off);
}

// MA 0x0001c5f0 FrameClock::Now decides the mode on its first call, and an
// Input::Update before it (App::Init's) leaves the stream alone, as the
// original's mode 0 does: the recording's first clock and records go to the
// first game frame. OpenMA reads the file when it is set, so the playback is
// known (playbackActive) before then.
TEST(ParityRecorder, ModeIsDecidedByTheFirstFrameClock) {
    test::TempDir dir("input_recorder");
    const auto path = dir.path() / "run.rec";
    PortStates ports{};
    std::vector<FrameView> expected;
    {
        InputLayer layer;
        layer.pad().setSource(&ports);
        layer.recorder().setFiles({}, path);
        EXPECT_FALSE(layer.recorder().playbackActive());
        expected = recordRun(layer, ports);
    }
    PortStates none{};
    none[0].connected = true;
    InputLayer layer;
    layer.pad().setSource(&none);
    layer.recorder().setFiles(path, {});
    EXPECT_EQ(layer.recorder().mode(), RecordMode::Undecided);
    EXPECT_TRUE(layer.recorder().playbackActive());
    EXPECT_FALSE(layer.recorder().isPlayback());
    layer.update(true); // App::Init's Input::Update(1): the pads, no stream
    layer.update(false);
    EXPECT_EQ(layer.recorder().mode(), RecordMode::Undecided);
    for (int i = 0; i < kFrames; ++i) {
        const double clock = layer.frameClock(50.0 + i); // the recording's, its low dword raised
        EXPECT_EQ(std::bit_cast<std::uint64_t>(clock) >> 32,
                  std::bit_cast<std::uint64_t>(expected[static_cast<std::size_t>(i)].clock) >> 32)
            << "frame " << i;
        layer.update(true);
        EXPECT_EQ(view(layer, clock).values, expected[static_cast<std::size_t>(i)].values) << "frame " << i;
    }
    EXPECT_EQ(layer.recorder().mode(), RecordMode::Off);
    EXPECT_FALSE(layer.recorder().playbackActive());
}

// A malformed recording is reported, never trusted: a channel record before
// the first clock, or a file that ends inside an entry.
TEST(ParityRecorder, InspectRejectsMalformedStreams) {
    InputRecorder::Summary sum;
    std::string error;
    std::vector<std::byte> record(8);
    record[0] = std::byte{5}; // channel 5, value 0
    EXPECT_FALSE(InputRecorder::inspect(record, sum, &error));
    EXPECT_FALSE(error.empty());
    std::vector<std::byte> clock(8);
    const std::uint64_t bits = std::bit_cast<std::uint64_t>(1.5) | 20u;
    std::memcpy(clock.data(), &bits, 8);
    std::vector<std::byte> truncated = clock;
    truncated.resize(12);
    EXPECT_FALSE(InputRecorder::inspect(truncated, sum, &error));
    std::vector<std::byte> fine = clock;
    fine.insert(fine.end(), record.begin(), record.end());
    EXPECT_TRUE(InputRecorder::inspect(fine, sum, &error));
    EXPECT_EQ(sum.frames, 1u);
    EXPECT_EQ(sum.records, 1u);
    EXPECT_TRUE(InputRecorder::inspect({}, sum));
    EXPECT_EQ(sum.frames, 0u);

    // Playing back a truncated stream applies what is whole and stops.
    PortStates none{};
    InputLayer layer;
    layer.pad().setSource(&none);
    std::vector<std::byte> stream = fine;
    stream.resize(stream.size() + 3);
    layer.recorder().startPlayback(stream);
    layer.frameClock(0.0);
    layer.update(true);
    EXPECT_EQ(layer.recorder().mode(), RecordMode::Off);
}
