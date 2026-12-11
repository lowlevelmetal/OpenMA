// OpenMA (frame rate, docs/framerate.md): the frame time a blending clock is
// given while the presentation waits for vertical blanks.
#include "platform/Clock.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <vector>

using namespace ma::platform;

namespace {

// The frames' start times on a display refreshing every `period`: each
// frame is shown `periods[i % size]` refreshes after the one before; the
// loop wakes after the blocking present a pseudo-random time into the
// refresh (0 .. 0.9 periods), as measured at 180 Hz (1 to 13 ms apart).
std::vector<double> rawFrameTimes(double period, const std::vector<int>& periods, int frames) {
    std::vector<double> raw;
    std::uint32_t state = 12345u;
    double vblank = 0.0, lastStart = 0.0;
    for (int i = 0; i < frames; ++i) {
        vblank += period * periods[static_cast<std::size_t>(i) % periods.size()];
        state = state * 1664525u + 1013904223u;
        const double start = vblank + period * 0.9 * static_cast<double>(state >> 8) / 16777216.0;
        if (i > 0)
            raw.push_back(start - lastStart);
        lastStart = start;
    }
    return raw;
}

} // namespace

TEST(VsyncPacer, GivesOutWholeRefreshPeriods) {
    const double period = 1.0 / 180.0;
    const std::vector<double> raw = rawFrameTimes(period, {1}, 2000);
    VsyncPacer pacer;
    double realTotal = 0.0, givenTotal = 0.0, worst = 0.0;
    for (std::size_t i = 0; i < raw.size(); ++i) {
        const double out = pacer.frame(raw[i], period);
        realTotal += raw[i];
        givenTotal += out;
        if (i >= 200) { // once the average has settled
            EXPECT_TRUE(pacer.pacing());
            worst = std::max(worst, std::fabs(out - period));
        }
    }
    // The raw times wander by most of a period; what is given out by 1%.
    EXPECT_LT(worst, 0.02 * period);
    EXPECT_NEAR(givenTotal, realTotal, 2.0 * period);
}

// A display that shows every frame for three refreshes (a 60 fps cap on 180
// Hz), and a frame that missed one: whole periods, the missed one counted.
TEST(VsyncPacer, CountsTheRefreshesEachFrameWasShown) {
    const double period = 1.0 / 180.0;
    std::vector<int> periods(400, 3);
    periods[300] = 4;
    const std::vector<double> raw = rawFrameTimes(period, periods, 400);
    VsyncPacer pacer;
    double realTotal = 0.0, givenTotal = 0.0;
    for (std::size_t i = 0; i < raw.size(); ++i) {
        const double out = pacer.frame(raw[i], period);
        realTotal += raw[i];
        givenTotal += out;
        if (i >= 200 && i != 298 && i != 299 && i != 300) {
            EXPECT_NEAR(out, 3.0 * period, 0.03 * period) << i;
        }
    }
    EXPECT_NEAR(givenTotal, realTotal, 2.0 * period);
}

// Frames that do not keep to whole periods (a variable refresh display at
// 100 fps, or vsync off running far faster than the display) and long
// frames pass through unchanged.
TEST(VsyncPacer, PassesThroughWhatIsNotPacedByTheDisplay) {
    const double period = 1.0 / 180.0;
    VsyncPacer pacer;
    for (int i = 0; i < 300; ++i)
        EXPECT_EQ(pacer.frame(0.010, period), 0.010);
    EXPECT_FALSE(pacer.pacing());
    VsyncPacer fast;
    for (int i = 0; i < 300; ++i)
        EXPECT_EQ(fast.frame(0.0008, period), 0.0008);
    EXPECT_FALSE(fast.pacing());
    EXPECT_EQ(pacer.frame(0.5, period), 0.5);
    EXPECT_EQ(pacer.frame(0.004, 0.0), 0.004);
    EXPECT_EQ(pacer.frame(0.004, period, false), 0.004);
}
