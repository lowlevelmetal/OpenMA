// Tests of the game clock and the stopwatch (core/Timer.h). The frame
// clock's readings are given to Timer::tick, so the scenarios are exact:
// intervals of 1/64 s are binary fractions.
#include "core/Timer.h"

#include <gtest/gtest.h>

#include <cstdint>

using namespace ma;

namespace {

constexpr double kStep = 1.0 / 64.0;
constexpr double kStart = 100.0;

// Ticks `count` frames of kStep after `now`, returning the last reading.
double tickSteady(Timer& t, double now, int count) {
    for (int i = 0; i < count; ++i) {
        now += kStep;
        t.tick(false, now);
    }
    return now;
}

} // namespace

// MA 0x0001f280 Timer::Tick: a steady frame rate.
TEST(Timer, SteadyFramesAverageFourIntervals) {
    Timer t;
    t.tick(false, kStart); // first tick: no interval yet
    EXPECT_EQ(t.frameDt(), 0.0);
    EXPECT_EQ(t.lastDt(), 0.0);
    EXPECT_EQ(t.gameTime(), 0.0);
    EXPECT_EQ(t.validSamples(), 1u);

    double now = tickSteady(t, kStart, 4); // samples 2..5: the raw interval
    EXPECT_EQ(t.frameDt(), kStep);
    EXPECT_EQ(t.validSamples(), 5u);
    now = tickSteady(t, now, 1); // more than four samples: the history average
    EXPECT_EQ(t.frameDt(), kStep);
    EXPECT_EQ(t.gameTime(), 6.0 * kStep - kStep);
    EXPECT_EQ(t.gameTimeMs(), 78u); // 78.125 ms truncated
    EXPECT_EQ(t.frameDtMs(), 15u);  // 15.625 ms truncated
    EXPECT_EQ(t.totalFrames(), 6u);
    EXPECT_EQ(t.historyIndex(), 6u);

    // The history wraps at 64.
    tickSteady(t, now, 64);
    EXPECT_EQ(t.historyIndex(), 6u);
    EXPECT_EQ(t.frameDt(), kStep);
    EXPECT_EQ(t.totalFrames(), 70u);
}

// The smoothed frameDt lags behind a change while gameTime follows the raw
// interval.
TEST(Timer, SmoothedDtLagsAndGameTimeDoesNot) {
    Timer t;
    t.tick(false, kStart);
    double now = tickSteady(t, kStart, 8);
    const double before = t.gameTime();
    now += 2.0 * kStep; // one long frame (still below 0.2 s)
    t.tick(false, now);
    // The average of the four intervals before this frame: still kStep.
    EXPECT_EQ(t.frameDt(), kStep);
    EXPECT_EQ(t.gameTime(), before + 2.0 * kStep);
    now += kStep;
    t.tick(false, now);
    // Now the long frame is in the window: (2 + 1 + 1 + 1) / 4 steps.
    EXPECT_EQ(t.frameDt(), 5.0 * kStep / 4.0);
}

// The 0.2 s hitch rule.
TEST(Timer, HitchKeepsTheLastDt) {
    Timer t;
    t.tick(false, kStart);
    double now = tickSteady(t, kStart, 10);
    const double before = t.gameTime();
    now += 0.5; // a hitch
    t.tick(false, now);
    EXPECT_EQ(t.frameDt(), kStep); // lastDt
    EXPECT_EQ(t.gameTime(), before + kStep);
    EXPECT_EQ(t.validSamples(), 1u); // restarted, then counted
    // The next frames use the raw interval until five samples exist again.
    now += 2.0 * kStep;
    t.tick(false, now);
    EXPECT_EQ(t.frameDt(), 2.0 * kStep);
    // Below 0.2 s is a frame, above it a hitch.
    Timer u;
    u.tick(false, 1.0);
    u.tick(false, 1.1875);
    EXPECT_EQ(u.frameDt(), 0.1875);
    u.tick(false, 1.4375);
    EXPECT_EQ(u.frameDt(), 0.1875);
    EXPECT_EQ(u.validSamples(), 1u);
}

// The hitch fallback: a last dt below 0.0002 s becomes 0.03 s.
TEST(Timer, HitchFallsBackTo30Ms) {
    Timer t;
    EXPECT_EQ(t.lastDt(), 0.2); // the initial value
    t.tick(false, kStart);      // frameDt 0, so lastDt 0
    t.tick(false, kStart + 1.0);
    EXPECT_EQ(t.frameDt(), 0.03);
    EXPECT_EQ(t.gameTime(), 0.03);
    EXPECT_EQ(t.frameDtMs(), 30u);
    // A hitch before any running frame takes the initial 0.2.
    Timer f;
    f.tick(true, 5.0); // paused: lastDt untouched
    f.tick(false, 6.0);
    EXPECT_EQ(f.frameDt(), 0.2);
    f.reset(0.0); // lastNow 0 again, lastDt kept
    EXPECT_EQ(f.lastDt(), 0.2);
}

// Pause: frameDt 0, the game time stands still, lastDt is kept.
TEST(Timer, PauseStopsGameTime) {
    Timer t;
    t.tick(false, kStart);
    double now = tickSteady(t, kStart, 8);
    const double before = t.gameTime();
    now += kStep;
    t.tick(true, now);
    EXPECT_EQ(t.frameDt(), 0.0);
    EXPECT_EQ(t.frameDtMs(), 0u);
    EXPECT_EQ(t.gameTime(), before);
    EXPECT_EQ(t.lastDt(), kStep);
    EXPECT_EQ(t.totalFrames(), 10u); // still counted and stored
    now += kStep;
    t.tick(false, now);
    EXPECT_EQ(t.frameDt(), kStep);
    EXPECT_EQ(t.gameTime(), before + kStep);
}

// MA 0x0001f180 Timer::SetTimeScale
TEST(Timer, TimeScale) {
    Timer t;
    EXPECT_EQ(t.setTimeScale(2.0), 1.0);
    EXPECT_EQ(t.setTimeScale(0.0), 2.0); // ignored
    EXPECT_EQ(t.setTimeScale(-1.0), 2.0);
    EXPECT_EQ(t.timeScale(), 2.0);
    t.tick(false, kStart);
    double now = tickSteady(t, kStart, 3);
    EXPECT_EQ(t.frameDt(), 2.0 * kStep);
    EXPECT_EQ(t.gameTime(), 6.0 * kStep);
    now = tickSteady(t, now, 3); // averaged, then scaled
    EXPECT_EQ(t.frameDt(), 2.0 * kStep);
    EXPECT_EQ(t.gameTime(), 12.0 * kStep);
    // A hitch takes lastDt as it is (already scaled), without scaling it again.
    t.tick(false, now + 1.0);
    EXPECT_EQ(t.frameDt(), 2.0 * kStep);
}

// MA 0x0001f1b0 Timer::Step, 0x0001f0e0 Timer::Reset
TEST(Timer, StepAndReset) {
    Timer t;
    t.setTimeScale(0.5);
    t.step(0.2, 7.0);
    EXPECT_EQ(t.frameDt(), 0.1);
    EXPECT_EQ(t.lastDt(), 0.2);
    EXPECT_EQ(t.gameTime(), 0.1);
    EXPECT_EQ(t.lastNow(), 7.0);
    EXPECT_EQ(t.frameCounter(), 1u);
    t.reset(12.3456);
    EXPECT_TRUE(t.started());
    EXPECT_EQ(t.gameTime(), 12.3456);
    EXPECT_EQ(t.gameTimeMs(), 12345u);
    EXPECT_EQ(t.timeScale(), 1.0);
    EXPECT_EQ(t.frameCounter(), 0u);
    EXPECT_EQ(t.validSamples(), 0u);
    EXPECT_EQ(t.lastNow(), 0.0);
    EXPECT_EQ(t.lastDt(), 0.2);       // kept
    EXPECT_EQ(t.historyIndex(), 1u); // kept
}

// MA 0x0001eff0 Timer::GetFPS
TEST(Timer, Fps) {
    Timer t;
    EXPECT_EQ(t.fps(4), 30.0);
    t.tick(false, kStart);
    double now = tickSteady(t, kStart, 3);
    EXPECT_EQ(t.fps(4), 30.0); // four samples
    now = tickSteady(t, now, 1);
    EXPECT_EQ(t.fps(4), 64.0);
    EXPECT_EQ(t.fps(1), 64.0);   // at least 4 frames
    EXPECT_EQ(t.fps(100), 64.0); // clamped to the frames there are
    tickSteady(t, now, 100);
    EXPECT_EQ(t.fps(100), 64.0); // 63 frames
}

namespace {

std::int64_t g_ticks = 0;
std::int64_t fakeNow() {
    return g_ticks;
}

} // namespace

// MA 0x000241c0 mgTimer::mgTimer and the stopwatch methods
TEST(Stopwatch, LapsAndTotals) {
    const Stopwatch::TickSource src{&fakeNow, 0.001};
    g_ticks = 1000;
    Stopwatch w(true, src);
    EXPECT_TRUE(w.isRunning());
    g_ticks = 1250;
    EXPECT_DOUBLE_EQ(w.elapsedSeconds(), 0.25);
    EXPECT_DOUBLE_EQ(w.lapSeconds(), 0.25);
    g_ticks = 1300;
    EXPECT_DOUBLE_EQ(w.lapSeconds(), 0.05);
    EXPECT_EQ(w.stop(), 300);
    EXPECT_FALSE(w.isRunning());
    EXPECT_EQ(w.elapsedSeconds(), 0.0);
    EXPECT_EQ(w.lapSeconds(), 0.0);
    w.start(false);
    g_ticks = 1400;
    EXPECT_EQ(w.stop(), 100);
    EXPECT_DOUBLE_EQ(w.totalSeconds(), 0.4);
    EXPECT_DOUBLE_EQ(w.lastSeconds(), 0.1);
    EXPECT_EQ(w.laps(), 2u);
    w.reset();
    EXPECT_EQ(w.laps(), 0u);
    EXPECT_EQ(w.totalSeconds(), 0.0);
}

TEST(Stopwatch, SteadyClockRuns) {
    const double a = realClockSeconds();
    const double b = realClockSeconds();
    EXPECT_GE(b, a);
}
