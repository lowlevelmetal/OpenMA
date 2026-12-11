// OpenMA (frame rate, docs/framerate.md): the virtual controllers are sampled
// once per drawn frame and read once per game frame. Whatever the display
// rate, a game frame must see the mouse's speed over its own interval and
// every button pressed since the game frame before.
#include "input/Pads.h"
#include "input/VirtualPad.h"
#include "input/XboxPad.h"

#include <gtest/gtest.h>

#include <cmath>
#include <vector>

using namespace ma;
using namespace ma::input;

namespace {

constexpr double kGameFrame = 1001.0 / 30000.0;

// The mouse moving right at `speed` pixels a second, its motion reported in
// whole pixels (as a 1000 Hz mouse does); drawn frames at `rate` a second;
// a game frame reads the pads in the first drawn frame at or after each
// cadence step (as GameClock runs them). Returns the right stick's channel
// each game frame read.
// The game has captured the mouse (a mission is played, for a while: the
// grace after the window got the focus is over), which the mouse needs to
// reach the controller.
void captureMouse(Pads& pads) {
    pads.pointerLock().update({.enabled = true, .gameplay = true, .focused = true});
    pads.pointerLock().update({.enabled = true, .gameplay = true, .focused = true, .dt = 1.0});
}

std::vector<float> stickPerGameFrame(double rate, double speed, float smoothing, int gameFrames) {
    Pads pads;
    captureMouse(pads);
    pads.settings().mouse.aim = MouseAimMode::Stick;
    pads.settings().mouse.smoothing = smoothing;
    pads.layer().frameClock(1.0); // the recorder off: live pads
    std::vector<float> read;
    double t = 0.0, nextGameFrame = kGameFrame;
    double pixels = 0.0;
    while (static_cast<int>(read.size()) < gameFrames) {
        const double dt = 1.0 / rate;
        t += dt;
        const double now = std::floor(speed * t);
        KeyboardMouseSample s;
        s.mouseDelta = {static_cast<float>(now - pixels), 0.0f};
        pixels = now;
        pads.sample(s, {}, dt);
        while (t >= nextGameFrame) {
            pads.layer().update(true);
            read.push_back(pads.layer().channels().value(kChRightX, 1));
            nextGameFrame += kGameFrame;
        }
    }
    return read;
}

} // namespace

// 600 pixels a second at sensitivity 1 is a 0.6 deflection. Drawn once per
// game frame or many times, a game frame sees 0.6 within the whole pixels of
// its own 33 ms (20 pixels, so 5%): not the speed of the last drawn frame
// (at 240 Hz 2 or 3 pixels in 4 ms, 0.48 or 0.72), and not less at very high
// rates where each frame's speed would be clamped (at 2000 Hz 0 or 2000
// pixels a second, which clamped to 1 averages 0.3).
TEST(PadsFrameRate, MouseSpeedIsTheGameFrameIntervalsAtAnyDisplayRate) {
    for (const double rate : {30000.0 / 1001.0, 60.0, 144.0, 240.0, 1000.0, 2000.0}) {
        const std::vector<float> read = stickPerGameFrame(rate, 600.0, 0.0f, 90);
        double sum = 0.0;
        for (std::size_t i = 2; i < read.size(); ++i) {
            EXPECT_NEAR(read[i], 0.6f, 0.04f) << "rate " << rate << " game frame " << i;
            sum += read[i];
        }
        EXPECT_NEAR(sum / static_cast<double>(read.size() - 2), 0.6, 0.01) << "rate " << rate;
    }
}

// With smoothing the stick follows the speed by 1 - exp(-t / smoothing) over
// the game frame's interval, so it rises the same at every display rate.
TEST(PadsFrameRate, MouseSmoothingFollowsGameFrameTime) {
    const std::vector<float> reference = stickPerGameFrame(30000.0 / 1001.0, 600.0, 0.05f, 30);
    for (const double rate : {60.0, 144.0, 240.0}) {
        const std::vector<float> read = stickPerGameFrame(rate, 600.0, 0.05f, 30);
        for (std::size_t i = 3; i < read.size(); ++i)
            EXPECT_NEAR(read[i], reference[i], 0.04f) << "rate " << rate << " game frame " << i;
    }
}

// A click shorter than the time between two game frames (pressed and
// released between them at 240 Hz) reaches the next game frame, once.
TEST(PadsFrameRate, ShortPressReachesTheNextGameFrame) {
    Pads pads;
    captureMouse(pads);
    pads.layer().frameClock(1.0);
    KeyboardMouseSample click;
    click.mouseButtons = 1u << static_cast<int>(platform::MouseButton::Left);
    const KeyboardMouseSample none;
    pads.sample(none, {}, 1.0 / 240.0);
    pads.layer().update(true);
    pads.sample(click, {}, 1.0 / 240.0); // down for one drawn frame
    pads.sample(none, {}, 1.0 / 240.0);  // released before the game frame
    pads.sample(none, {}, 1.0 / 240.0);
    pads.layer().update(true);
    EXPECT_EQ(pads.layer().channels().value(kChRightTrigger, 1), 1.0f);
    pads.sample(none, {}, 1.0 / 240.0);
    pads.layer().update(true);
    EXPECT_EQ(pads.layer().channels().value(kChRightTrigger, 1), 0.0f);
}

// While OpenMA's pause holds no game frame runs: a click then (the settings
// page's) is not kept for the first game frame after it, which reads the
// devices as they are.
TEST(PadsFrameRate, PressWhileOpenMAIsPausedDoesNotReachTheGame) {
    Pads pads;
    captureMouse(pads);
    pads.layer().frameClock(1.0);
    KeyboardMouseSample click;
    click.mouseButtons = 1u << static_cast<int>(platform::MouseButton::Left);
    const KeyboardMouseSample none;
    pads.sample(none, {}, 1.0 / 240.0);
    pads.layer().update(true);
    InputFocus paused;
    paused.gameRuns = false;
    pads.sample(click, {}, 1.0 / 240.0, paused);
    pads.sample(none, {}, 1.0 / 240.0, paused);
    pads.sample(none, {}, 1.0 / 240.0); // the pause ends
    pads.layer().update(true);
    EXPECT_EQ(pads.layer().channels().value(kChRightTrigger, 1), 0.0f);
}
