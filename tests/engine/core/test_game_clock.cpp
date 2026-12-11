// OpenMA's game clock (engine/core/GameClock.h): game frames on the original's
// cadence whatever the drawn rate, catch-up, the late rule, alpha, the
// Original mode and pause. The game frames feed the ported Timer::Tick
// (MA 0x0001f280), as the game screen does.
#include "core/Timer.h"
#include "engine/core/GameClock.h"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

constexpr double F = GameClock::kFrameSeconds;

struct Step {
    std::uint32_t frameDtMs;
    std::uint32_t gameTimeMs;
    bool operator==(const Step&) const = default;
};

// Draws for `seconds` of real time at `drawRate` drawn frames a second and
// returns what Timer::Tick handed the game on each game frame.
std::vector<Step> run(double drawRate, double seconds, GameClock::Mode mode = GameClock::Mode::Blended) {
    GameClock clock(mode);
    Timer timer;
    std::vector<Step> steps;
    const auto drawn = static_cast<int>(std::lround(seconds * drawRate));
    for (int i = 0; i < drawn; ++i) {
        clock.advance(1.0 / drawRate);
        while (clock.pendingFrames() > 0) {
            timer.tick(false, clock.beginGameFrame());
            steps.push_back({timer.frameDtMs(), timer.gameTimeMs()});
        }
    }
    return steps;
}

} // namespace

TEST(GameClock, CadenceIsTwoNtscFields) {
    EXPECT_EQ(GameClock::kFrameSeconds, 1001.0 / 30000.0);
    EXPECT_EQ(GameClock::kOriginalDrawRate, 30000.0 / 1001.0);
}

// The game sees the console's steps (33 ms each, ftol of 33.37) and the same
// game times at every drawn rate: 30 Hz with the Original mode, 60, 144, and
// far above 1000, where the original's own clock would hand the game 0 ms.
TEST(GameClock, GameFramesIndependentOfTheDrawnRate) {
    const std::vector<Step> reference = run(GameClock::kOriginalDrawRate, 10.0, GameClock::Mode::Original);
    ASSERT_GE(reference.size(), 299u);
    for (std::size_t i = 1; i < reference.size(); ++i)
        EXPECT_EQ(reference[i].frameDtMs, 33u) << i;
    for (const double rate : {60.0, 144.0, 2000.0}) {
        std::vector<Step> steps = run(rate, 10.0);
        // A faster draw may end before or after the last game frame is due.
        const std::size_t n = std::min(steps.size(), reference.size());
        ASSERT_GE(n + 1, reference.size()) << rate;
        steps.resize(n);
        EXPECT_EQ(steps,
                  std::vector<Step>(reference.begin(), reference.begin() + static_cast<std::ptrdiff_t>(n)))
            << rate;
    }
}

TEST(GameClock, ReadingsAdvanceByTheCadence) {
    GameClock clock;
    EXPECT_EQ(clock.advance(F), 1);
    const double first = clock.beginGameFrame();
    EXPECT_EQ(first, F); // never 0, which Timer::Tick takes for no earlier reading
    EXPECT_EQ(clock.advance(F), 1);
    EXPECT_EQ(clock.beginGameFrame(), F + F);
    EXPECT_EQ(clock.lastStep(), F);
    EXPECT_EQ(clock.gameFrames(), 2u);
    EXPECT_EQ(clock.pendingFrames(), 0);
}

// Alpha: the share of a game frame not run yet; the picture blends the last
// two game frames by it.
TEST(GameClock, AlphaBetweenGameFrames) {
    GameClock clock;
    EXPECT_EQ(clock.advance(F * 0.25), 0);
    EXPECT_DOUBLE_EQ(clock.alpha(), 0.25);
    EXPECT_EQ(clock.advance(F * 0.25), 0);
    EXPECT_DOUBLE_EQ(clock.alpha(), 0.5);
    EXPECT_EQ(clock.advance(F * 0.75), 1);
    EXPECT_NEAR(clock.alpha(), 0.25, 1e-12);
    clock.beginGameFrame();
    EXPECT_NEAR(clock.alpha(), 0.25, 1e-12); // running the frame does not change what is drawn
}

// Up to kMaxCatchUp game frames per drawn frame at the cadence step.
TEST(GameClock, CatchUp) {
    GameClock clock;
    EXPECT_EQ(clock.advance(F * 3.5), 3);
    EXPECT_EQ(clock.pendingFrames(), 3);
    EXPECT_NEAR(clock.alpha(), 0.5, 1e-12);
    for (int i = 0; i < 3; ++i) {
        clock.beginGameFrame();
        EXPECT_EQ(clock.lastStep(), F);
    }
    EXPECT_EQ(clock.advance(F * 3.6), GameClock::kMaxCatchUp); // 3.6 + the 0.5 left over
    EXPECT_EQ(clock.pendingFrames(), 4);
}

// Further behind: one game frame with all the real time, which Timer::Tick
// takes as the original took a long frame: the game time advances by it
// (the step handed to the game stays the four-frame average), and over 0.2 s
// it is a hitch (the game time advances by the last step instead).
TEST(GameClock, LateFrameTakesTheRealTime) {
    GameClock clock;
    Timer timer;
    for (int i = 0; i < 8; ++i) {
        clock.advance(F);
        timer.tick(false, clock.beginGameFrame());
    }
    EXPECT_EQ(timer.frameDtMs(), 33u);

    double before = timer.gameTime();
    EXPECT_EQ(clock.advance(F * 5.25), 1);
    EXPECT_EQ(clock.alpha(), 0.0);
    timer.tick(false, clock.beginGameFrame());
    EXPECT_DOUBLE_EQ(clock.lastStep(), F * 5.25);
    EXPECT_NEAR(timer.gameTime() - before, F * 5.25, 1e-12);
    EXPECT_EQ(timer.frameDtMs(), 33u);

    before = timer.gameTime();
    const double lastDt = timer.lastDt();
    EXPECT_EQ(clock.advance(0.5), 1);
    timer.tick(false, clock.beginGameFrame());
    EXPECT_EQ(clock.lastStep(), 0.5);
    EXPECT_NEAR(timer.gameTime() - before, lastDt, 1e-12); // a hitch: the previous step again
}

// Original: one game frame per drawn frame at the cadence, jitter and all,
// and the latest game frame drawn as it is.
TEST(GameClock, OriginalModeDrawsEachGameFrame) {
    GameClock clock(GameClock::Mode::Original);
    for (int i = 0; i < 200; ++i) {
        const double jitter = (i % 2 == 0 ? 0.003 : -0.003);
        EXPECT_EQ(clock.advance(F + jitter), 1) << i;
        EXPECT_EQ(clock.alpha(), 1.0);
        clock.beginGameFrame();
        EXPECT_EQ(clock.lastStep(), F);
    }
    // Drawn at a flat 30 Hz instead, it still runs one game frame a picture
    // for the first seconds (the 0.1% drift adds up to half a frame after 500).
    GameClock flat(GameClock::Mode::Original);
    for (int i = 0; i < 400; ++i) {
        ASSERT_EQ(flat.advance(1.0 / 30.0), 1) << i;
        flat.beginGameFrame();
    }
    // Twice the cadence: one game frame every other picture.
    GameClock fast(GameClock::Mode::Original);
    int frames = 0;
    for (int i = 0; i < 100; ++i)
        frames += fast.advance(F / 2.0);
    EXPECT_EQ(frames, 50);
}

TEST(GameClock, PauseStopsTheClock) {
    GameClock clock;
    clock.advance(F * 1.5);
    clock.beginGameFrame();
    const double alpha = clock.alpha();
    const double now = clock.now();
    clock.setPaused(true);
    EXPECT_EQ(clock.advance(10.0), 0);
    EXPECT_EQ(clock.pendingFrames(), 0);
    EXPECT_EQ(clock.alpha(), alpha);
    clock.setPaused(false);
    EXPECT_EQ(clock.advance(F * 0.6), 1); // the half frame from before the pause, and this one
    clock.beginGameFrame();
    EXPECT_EQ(clock.lastStep(), F);
    EXPECT_EQ(clock.now(), now + F);
}

TEST(GameClock, BadIntervalsCountAsNothing) {
    GameClock clock;
    EXPECT_EQ(clock.advance(-1.0), 0);
    EXPECT_EQ(clock.advance(std::numeric_limits<double>::quiet_NaN()), 0);
    EXPECT_EQ(clock.advance(std::numeric_limits<double>::infinity()), 0);
    EXPECT_EQ(clock.accumulated(), 0.0);
    // Single-stepping with nothing due runs a whole cadence step.
    EXPECT_EQ(clock.beginGameFrame(), F);
    clock.reset();
    EXPECT_EQ(clock.now(), 0.0);
    EXPECT_EQ(clock.gameFrames(), 0u);
}

// Lockstep, while an input recording plays back: the recording is the clock,
// so every drawn frame runs exactly one game frame whatever real time it took
// (a slow backend, a screenshot being saved: drawn frames of 0.12 s ran four
// game frames each before, those of 0.17 s one late frame, an early one none),
// and the n-th drawn frame shows the same game frame on every machine.
TEST(GameClock, LockstepRunsOneGameFramePerDrawnFrame) {
    for (const GameClock::Mode mode : {GameClock::Mode::Original, GameClock::Mode::Blended}) {
        GameClock clock(mode);
        EXPECT_EQ(clock.advance(F * 1.25), 1);
        clock.setLockstep(true);
        EXPECT_TRUE(clock.lockstep());
        EXPECT_EQ(clock.pendingFrames(), 0); // what real time made due is dropped
        int drawn = 0;
        for (const double real : {0.0, 0.001, F, 0.05, 0.12, 0.17, 5.0}) {
            EXPECT_EQ(clock.advance(real), 1) << real;
            EXPECT_EQ(clock.pendingFrames(), 1) << real;
            EXPECT_EQ(clock.alpha(), 1.0) << real;
            clock.beginGameFrame();
            EXPECT_EQ(clock.lastStep(), F) << real;
            EXPECT_EQ(clock.pendingFrames(), 0) << real;
            ++drawn;
        }
        EXPECT_EQ(clock.gameFrames(), static_cast<std::uint64_t>(drawn));
        EXPECT_EQ(clock.accumulated(), 0.0);
        // OpenMA's own pause still stops it.
        clock.setPaused(true);
        EXPECT_EQ(clock.advance(1.0), 0);
        clock.setPaused(false);
        // The recording ends: real time counts afresh.
        clock.setLockstep(false);
        EXPECT_EQ(clock.advance(F * 0.4), 0);
        EXPECT_EQ(clock.advance(F * 0.7), 1);
    }
}

// Blocking work inside a game frame (a modal dialog's own frames) read the
// clock past the virtual one: the next game frame goes on from that reading,
// one cadence step later, never back; a reading behind it changes nothing.
TEST(GameClock, ResumesAfterBlockingWork) {
    GameClock clock;
    clock.advance(F);
    const double first = clock.beginGameFrame();
    clock.resumeAt(first + 5.0);
    EXPECT_EQ(clock.now(), first + 5.0);
    clock.advance(F);
    EXPECT_EQ(clock.beginGameFrame(), first + 5.0 + F);
    clock.resumeAt(1.0);
    EXPECT_EQ(clock.now(), first + 5.0 + F);
}
