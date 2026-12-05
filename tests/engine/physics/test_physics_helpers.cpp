// The Moe physics helpers on inputs whose results were worked out by hand
// from the listing: MA 0x002170c0 MoePhysics::ApproachRate, 0x00217470
// StepAngleToward, 0x002171f0 (StepAngleTowardAtRate), 0x00217330
// (AngleDirection180), 0x002175c0 RemoveNormalComponent, 0x002180b0
// (InverseInertia), 0x00218080 (DampedSpring) and 0x0021b0d0
// MoeMotionState::SetAngularRates.
#include "core/X87.h"
#include "engine/core/GameTimer.h"
#include "engine/physics/MoeMotionState.h"
#include "engine/physics/MoePhysics.h"

#include <gtest/gtest.h>

#include <cmath>

using namespace ma;
using namespace ma::engine;

namespace {

// MA 0x002170c0: a step is dt * accel (dt = 100 ms * 0.001f, the product
// rounds to 0.5f); reversing (or slowing towards a target on the same side)
// triples it.
TEST(MoePhysicsHelpers, ApproachRateStepsTriplesAndSnaps) {
    EXPECT_EQ(MoePhysics::approachRate(0.0f, 10.0f, 5.0f, 100), 0.5);
    EXPECT_EQ(MoePhysics::approachRate(1.0f, 5.0f, 5.0f, 100), 1.5);
    EXPECT_EQ(MoePhysics::approachRate(-1.0f, -10.0f, 5.0f, 100), -1.5);
    // Opposite signs: three times the step.
    EXPECT_EQ(MoePhysics::approachRate(2.0f, -10.0f, 5.0f, 100), 0.5);
    EXPECT_EQ(MoePhysics::approachRate(-1.0f, 5.0f, 5.0f, 100), 0.5);
    // Slowing towards a positive target counts as reversing too.
    EXPECT_EQ(MoePhysics::approachRate(3.0f, 1.0f, 5.0f, 100), 1.5);
    // Within 0.005, or within one step: the target exactly.
    EXPECT_EQ(MoePhysics::approachRate(1.0f, 1.004f, 100.0f, 1000), static_cast<X87>(1.004f));
    EXPECT_EQ(MoePhysics::approachRate(9.8f, 10.0f, 5.0f, 100), 10.0);
    // The step is read as unsigned milliseconds.
    EXPECT_GT(MoePhysics::approachRate(0.0f, 1e9f, 1.0f, 0xffffffffu), 4.29e6);
    EXPECT_EQ(MoePhysics::msToSeconds(100), 100.0 * static_cast<X87>(0.001f));
}

// MA 0x00217470: both angles in [0, 360), the shortest way round; arrival
// zeroes the rate. dt = float(1000 * 0.001f) = 1.
TEST(MoePhysicsHelpers, StepAngleTowardTakesTheShortWayAndStopsOnArrival) {
    float rate = 30.0f;
    EXPECT_EQ(MoePhysics::stepAngleToward(350.0f, 10.0f, &rate, 1000), 10.0);
    EXPECT_EQ(rate, 0.0f);
    rate = 10.0f;
    EXPECT_EQ(MoePhysics::stepAngleToward(350.0f, 10.0f, &rate, 1000), 0.0) << "360 wraps to 0";
    EXPECT_EQ(rate, 10.0f);
    rate = -5.0f;
    EXPECT_EQ(MoePhysics::stepAngleToward(10.0f, 350.0f, &rate, 1000), 5.0);
    rate = 100.0f;
    EXPECT_EQ(MoePhysics::stepAngleToward(-30.0f, 30.0f, &rate, 1000), 30.0);
    EXPECT_EQ(rate, 0.0f);
    rate = 0.25f;
    EXPECT_EQ(MoePhysics::stepAngleToward(720.5f, 0.0f, &rate, 1000), 0.75)
        << "the rate's sign is taken as is";
}

// MA 0x002171f0: the step's sign comes from the difference; the rate is a
// magnitude (a negative one moves away).
TEST(MoePhysicsHelpers, StepAngleTowardAtRate) {
    EXPECT_EQ(MoePhysics::stepAngleTowardAtRate(10.0f, 350.0f, 5.0f, 1000), 5.0);
    EXPECT_EQ(MoePhysics::stepAngleTowardAtRate(350.0f, 10.0f, 5.0f, 1000), 355.0);
    EXPECT_EQ(MoePhysics::stepAngleTowardAtRate(350.0f, 10.0f, 30.0f, 1000), 10.0);
    EXPECT_EQ(MoePhysics::stepAngleTowardAtRate(0.0f, 10.0f, -5.0f, 1000), 355.0);
}

// MA 0x00217330: in (-180, 180] the way from 170 to -170 is down.
TEST(MoePhysicsHelpers, AngleDirectionWithinHalfTurns) {
    EXPECT_EQ(MoePhysics::angleDirection180(170.0f, -170.0f), -1);
    EXPECT_EQ(MoePhysics::angleDirection180(-170.0f, 170.0f), 1);
    EXPECT_EQ(MoePhysics::angleDirection180(10.0f, 20.0f), 1);
    EXPECT_EQ(MoePhysics::angleDirection180(20.0f, 10.0f), -1);
    EXPECT_EQ(MoePhysics::angleDirection180(10.0f, 10.004f), 0);
    EXPECT_EQ(MoePhysics::angleDirection180(190.0f, -170.0f), 0) << "both wrap to -170";
}

// MA 0x002175c0: a component goes when it points into the normal.
TEST(MoePhysicsHelpers, RemoveNormalComponent) {
    Vec3 out;
    MoePhysics::removeNormalComponent({3.0f, 2.0f, -4.0f}, out, {-1.0f, -1.0f, 1.0f});
    EXPECT_EQ(out, Vec3(0.0f, 0.0f, 0.0f));
    MoePhysics::removeNormalComponent({3.0f, -2.0f, 4.0f}, out, {1.0f, 1.0f, 1.0f});
    EXPECT_EQ(out, Vec3(3.0f, -2.0f, 4.0f)) << "moving away from the normal: kept";
    MoePhysics::removeNormalComponent({-3.0f, -2.0f, 4.0f}, out, {1.0f, -1.0f, 0.0f});
    EXPECT_EQ(out, Vec3(0.0f, -2.0f, 4.0f)) << "y only when moving up into a downward normal";
    Vec3 v{5.0f, 1.0f, -1.0f};
    MoePhysics::removeNormalComponent(v, v, {-0.5f, 0.0f, 0.5f});
    EXPECT_EQ(v, Vec3(0.0f, 1.0f, 0.0f)) << "in place";
}

// MA 0x002180b0: 12 / (mass * 200) on each axis.
TEST(MoePhysicsHelpers, InverseInertia) {
    Vec3 i;
    MoePhysics::inverseInertia(i, 30.0f);
    EXPECT_EQ(i, Vec3(0.002f, 0.002f, 0.002f));
    MoePhysics::inverseInertia(i, 0.0f);
    EXPECT_EQ(i, Vec3(0.0f, 0.0f, 0.0f));
}

// MA 0x00218080 over the game timer's 0.5 s frame step: v' = v + (-k x - c v)
// dt, x' = x + v' dt.
TEST(MoePhysicsHelpers, DampedSpringStepsOverTheFrame) {
    gameTimer().step(0.5, 0.0);
    ASSERT_EQ(gameTimer().frameDt(), 0.5);
    float x = 1.0f;
    float v = 0.0f;
    EXPECT_EQ(MoePhysics::dampedSpring(x, v, 2.0f, 1.0f), 0.5);
    EXPECT_EQ(v, -1.0f);
    EXPECT_EQ(x, 0.5f);
    EXPECT_EQ(MoePhysics::dampedSpring(x, v, 2.0f, 1.0f), 0.0);
    EXPECT_EQ(v, -1.0f);
    EXPECT_EQ(x, 0.0f);
    gameTimer().reset(0.0);
}

// MA 0x0021b0d0: clamped to +-360, stored pitch, yaw, roll; MA 0x0021b190.
TEST(MoeMotionStateTest, SetAngularRatesClampsAndClearZeroes) {
    MoeMotionState s;
    s.setAngularRates(400.0f, -500.0f, 10.0f);
    EXPECT_EQ(s.yawRate, 360.0f);
    EXPECT_EQ(s.pitchRate, -360.0f);
    EXPECT_EQ(s.rollRate, 10.0f);
    s.setAngularRates(std::nanf(""), 0.0f, 0.0f);
    EXPECT_TRUE(std::isnan(s.yawRate)) << "NaN passes";
    s.position = {1.0f, 2.0f, 3.0f};
    s.setSpeed(4.0f);
    EXPECT_EQ(s.getSpeed(), 4.0);
    s.clear();
    EXPECT_EQ(s.position, Vec3());
    EXPECT_EQ(s.speed, 0.0f);
    EXPECT_EQ(s.rollRate, 0.0f);
}

} // namespace
