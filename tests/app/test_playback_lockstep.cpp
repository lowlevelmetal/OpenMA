// The game screen's GameClock while an input recording plays back
// (OPENMA_DEBUG_INPUT_PLAYBACK, the original's /Si; docs/architecture.md,
// "Frame rate"): it runs in lockstep, one game frame per drawn frame, from
// the first drawn frame on (timing::playbackLockstep). It used to wait for
// the recorder's first FrameClock::Now, which comes in the first game frame:
// with the frame cap off the drawn frames before it ran no game frame while
// the clock gathered a cadence step of real time (465 of them in the final
// audit's uncapped run, 8 in another), so OPENMA_DEBUG_SHOT_FRAMES' numbers
// moved by an amount that depended on the machine.
#include "TestData.h"
#include "app/FrameTiming.h"
#include "core/File.h"
#include "engine/core/GameClock.h"
#include "input/InputLayer.h"

#include <gtest/gtest.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <span>
#include <vector>

using namespace ma;

namespace {

// A recording of `frames` frames without a channel record: each frame's
// clock, its low dword raised to 20 as the recorder writes it.
std::vector<std::byte> recording(int frames) {
    std::vector<std::byte> out;
    for (int i = 0; i < frames; ++i) {
        std::uint64_t bits = std::bit_cast<std::uint64_t>(1.0 + i * engine::GameClock::kFrameSeconds);
        if ((bits & 0xffffffffu) < 20)
            bits = (bits & ~0xffffffffull) | 20;
        for (int b = 0; b < 8; ++b)
            out.push_back(static_cast<std::byte>((bits >> (8 * b)) & 0xffu));
    }
    return out;
}

} // namespace

// The recorder reads its playback file when it is set, before the first
// FrameClock::Now decides the mode: the first drawn frame already runs a game
// frame, however short it was, at every frame cap; the drawn frames run the
// game frames one by one until the recording ends.
TEST(PlaybackLockstep, FromTheFirstDrawnFrame) {
    test::TempDir dir("playback_lockstep");
    const auto path = dir.path() / "run.rec";
    constexpr int kFrames = 8;
    ASSERT_TRUE(file::writeAtomic(path, std::span<const std::byte>(recording(kFrames))));

    for (const auto mode : {engine::GameClock::Mode::Blended, engine::GameClock::Mode::Original}) {
        input::InputLayer layer;
        input::InputRecorder& recorder = layer.recorder();
        recorder.setFiles(path, {});
        ASSERT_EQ(recorder.mode(), input::RecordMode::Undecided);
        EXPECT_TRUE(app::timing::playbackLockstep(recorder, false));
        // A synthetic display schedule decides the game frames itself.
        EXPECT_FALSE(app::timing::playbackLockstep(recorder, true));

        // The game screen's drawn frames, each 1 ms of real time (a quick
        // start: far less than a cadence step).
        engine::GameClock clock(mode);
        for (int drawn = 1; drawn <= kFrames; ++drawn) {
            clock.setLockstep(app::timing::playbackLockstep(recorder, false));
            EXPECT_EQ(clock.advance(0.001), 1) << "drawn frame " << drawn;
            while (clock.pendingFrames() > 0) {
                clock.beginGameFrame();
                // The game frame: Timer::Tick's FrameClock::Now, Input::Update.
                layer.frameClock(clock.now());
                layer.update(true);
            }
            EXPECT_EQ(clock.gameFrames(), static_cast<std::uint64_t>(drawn));
            EXPECT_EQ(clock.alpha(), 1.0);
        }
        // The recording has ended: real time decides again.
        EXPECT_EQ(recorder.mode(), input::RecordMode::Off);
        EXPECT_FALSE(app::timing::playbackLockstep(recorder, false));
    }

    // Without the recording, such drawn frames run no game frame.
    engine::GameClock live;
    EXPECT_EQ(live.advance(0.001), 0);
}

TEST(PlaybackLockstep, OnlyWhileARecordingPlaysBack) {
    test::TempDir dir("playback_lockstep");
    {
        input::InputLayer live;
        EXPECT_FALSE(app::timing::playbackLockstep(live.recorder(), false));
        live.frameClock(1.0);
        EXPECT_FALSE(app::timing::playbackLockstep(live.recorder(), false));
    }
    {
        // A playback file that cannot be read: live input.
        input::InputLayer layer;
        layer.recorder().setFiles(dir.path() / "missing.rec", {});
        EXPECT_FALSE(app::timing::playbackLockstep(layer.recorder(), false));
    }
    {
        // Recording.
        input::InputLayer layer;
        layer.recorder().setFiles({}, dir.path() / "out.rec");
        layer.frameClock(1.0);
        EXPECT_EQ(layer.recorder().mode(), input::RecordMode::Recording);
        EXPECT_FALSE(app::timing::playbackLockstep(layer.recorder(), false));
    }
    {
        // A recording played back from memory (tests, tools).
        input::InputLayer layer;
        layer.recorder().startPlayback(recording(2));
        EXPECT_TRUE(app::timing::playbackLockstep(layer.recorder(), false));
        EXPECT_FALSE(app::timing::playbackLockstep(layer.recorder(), true));
    }
}
