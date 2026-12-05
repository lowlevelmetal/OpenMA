// The branch polarities of the Moe physics that NaNs, ties and boundary
// values expose, each as the listing's FCOMP/TEST AH/Jcc pair decides it:
// MoePhysicsBody::Step 0x00219d60 (only a correction time equal to 0
// integrates), NetCorrectionBlend 0x00219ac0 (a time <= 0 does nothing, a
// time not above the step, NaN included, ends the blend with ftol's 0 for
// NaN), HasRateOverride 0x00219150 (the overrides' sum, so opposite
// overrides cancel), ApproachRate 0x002170c0 (a difference of exactly 0.005
// snaps), AngleDirection180 0x00217330 (NaN turns up), IsAirborne 0x00217080
// (strictly above 0.05) and ResolveContacts 0x00218d50 (blocked at a
// horizontal speed of exactly 1).
#include "engine/physics/MoeImpactInfo.h"
#include "engine/physics/MoePhysics.h"
#include "engine/physics/MoePhysicsBody.h"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

using namespace ma;
using namespace ma::engine;

namespace {

constexpr float kNaN = std::numeric_limits<float>::quiet_NaN();

// A body that would drive forwards at 10 per second if it integrated.
void setUpDrive(MoePhysicsBody& b) {
    b.setMaxSpeed(10.0f);
    b.setMaxAccel(1000.0f);
    b.setThrottlePercent(100, true);
}

// MA 0x00219d60, 0x00219ac0: a negative correction time is not 0, so Step
// takes the blend, which does nothing for a time <= 0: the body does not move
// and the time stays.
TEST(MoePhysicsPolarity, NegativeCorrectionTimeHoldsTheBody) {
    MoePhysicsBody b;
    setUpDrive(b);
    b.setNetCorrectionTime(-1.0f);
    b.step(100);
    EXPECT_EQ(b.state().position, Vec3());
    EXPECT_EQ(b.netCorrectionTime(), -1.0f);
    b.setNetCorrectionTime(0.0f);
    b.step(100);
    EXPECT_GT(b.state().position.z, 0.0f) << "a time of 0 integrates";
}

// MA 0x00219d60, 0x00219ac0: a NaN correction time is not 0 (Step blends),
// not <= 0 and not above the step: the body takes the network target's
// position, integrates dtMs - ftol(NaN * 1000) (ftol's 0x80000000 00000000,
// low dword 0, so the whole step) and the time becomes 0.
TEST(MoePhysicsPolarity, NaNCorrectionTimeEndsTheBlend) {
    MoePhysicsBody b;
    b.netState().position = {3.0f, 0.0f, 4.0f};
    b.setNetCorrectionTime(kNaN);
    b.step(100);
    EXPECT_EQ(b.state().position, Vec3(3.0f, 0.0f, 4.0f));
    EXPECT_EQ(b.netCorrectionTime(), 0.0f);
}

// MA 0x00219150: the overrides are tested by their sum (roll + yaw) + pitch,
// so a yaw and a pitch override of opposite sign count as none; a NaN counts.
TEST(MoePhysicsPolarity, RateOverridesAreTestedByTheirSum) {
    MoePhysicsBody b;
    b.impulseState().setAngularRates(1.0f, -1.0f, 0.0f);
    EXPECT_FALSE(b.hasRateOverride());
    b.impulseState().setAngularRates(kNaN, 0.0f, 0.0f);
    EXPECT_TRUE(b.hasRateOverride());
}

// MA 0x002170c0: |target - current| <= 0.005f snaps (a step of 0.0001 would
// not reach it).
TEST(MoePhysicsPolarity, ApproachRateSnapsAtExactlyTheThreshold) {
    EXPECT_EQ(MoePhysics::approachRate(0.0f, 0.005f, 0.001f, 100), static_cast<X87>(0.005f));
    EXPECT_LT(MoePhysics::approachRate(0.0f, 0.0051f, 0.001f, 100), 0.005);
}

// MA 0x00217330: a NaN target is neither within 0.005 nor below: 1.
TEST(MoePhysicsPolarity, AngleDirectionOfNaNIsUp) {
    EXPECT_EQ(MoePhysics::angleDirection180(0.0f, kNaN), 1);
}

// MA 0x00217080: airborne strictly above 0.05 over the ground.
TEST(MoePhysicsPolarity, AirborneStrictlyAboveTheThreshold) {
    MoePhysicsBody b;
    MoeMotionState s;
    s.position.y = 0.05f;
    EXPECT_FALSE(b.isAirborne(s));
    s.position.y = std::nextafter(0.05f, 1.0f);
    EXPECT_TRUE(b.isAirborne(s));
}

// MA 0x00218d50: a moving body is blocked when a contact leaves it a
// horizontal z*z + x*x of at most 1.
TEST(MoePhysicsPolarity, BlockedAtAHorizontalSpeedOfOne) {
    MoePhysicsBody b;
    MoeImpactInfo floor;
    floor.initFromBody(nullptr);
    floor.normal = {0.0f, 1.0f, 0.0f};
    b.applyImpact(floor, true);
    Vec3 vel{1.0f, 0.0f, 0.0f};
    b.resolveContacts(b.state().position, vel);
    EXPECT_TRUE(b.blocked());
    vel = {1.0001f, 0.0f, 0.0f};
    b.resolveContacts(b.state().position, vel);
    EXPECT_FALSE(b.blocked());
}

} // namespace
