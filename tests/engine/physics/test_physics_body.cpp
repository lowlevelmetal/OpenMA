// MoePhysicsBody (MA 0x00216e70-0x00219dca) on scripted inputs, the expected
// values worked out from the listing with its x87 roundings (core/X87.h):
// the constructor 0x00217d90, the commands, Step 0x00219d60 with
// IntegrateRotation 0x00219410, IntegrateLinear 0x00219930, ApplyGravity
// 0x00218280, ClampToGround 0x00218120, ResolveContacts 0x00218d50,
// DecayImpulse 0x00218f60, DecayAngularOverride 0x00217b60,
// NetCorrectionBlend 0x00219ac0, CheckLanding 0x00219830, the impacts
// 0x00219710, 0x00218660, 0x002188e0, and TurnRateLimit 0x00218580.
#include "PhysicsReference.h"
#include "core/Matrix.h"
#include "core/Scalar.h"
#include "engine/physics/MoeImpactInfo.h"
#include "engine/physics/MoePhysics.h"
#include "engine/physics/MoePhysicsBody.h"

#include <gtest/gtest.h>

#include <cstdint>

using namespace ma;
using namespace ma::engine;

namespace {

constexpr std::uint32_t kStep = 100; // ms
const X87 kDt = MoePhysics::msToSeconds(kStep);
const auto kDtF = static_cast<float>(kDt);

constexpr X87 mul(float a, float b) {
    return static_cast<X87>(a) * b;
}

// MA 0x00217d90: the constructor's values.
TEST(MoePhysicsBodyTest, ConstructorDefaults) {
    MoePhysicsBody b;
    EXPECT_EQ(b.gravity(), Vec3(0.0f, -10.0f, 0.0f));
    EXPECT_EQ(b.collisionCoeff(), 0.5f);
    EXPECT_EQ(b.mass(), 0.0f);
    EXPECT_EQ(b.maxSpeed(), 0.0f);
    EXPECT_TRUE(b.steerToAngle());
    EXPECT_TRUE(b.collisionResponse());
    EXPECT_TRUE(b.terrainFollow());
    EXPECT_TRUE(b.driveEnabled());
    EXPECT_FALSE(b.gravityDisabled());
    EXPECT_FALSE(b.planarHeading());
    EXPECT_FALSE(b.kinematic());
    EXPECT_FALSE(b.frozen());
    EXPECT_FALSE(b.blocked());
    EXPECT_EQ(b.contactCount(), 0);
    EXPECT_EQ(b.netCorrectionTime(), 0.0f);
    for (int axis = 0; axis < 3; ++axis) {
        EXPECT_FALSE(b.angleLimited(axis));
        EXPECT_FALSE(b.axisLocked(axis));
    }
    Vec3 n;
    EXPECT_EQ(b.groundNormal(n, b.state()), Vec3(0.0f, 1.0f, 0.0f));
    EXPECT_EQ(b.groundHeight(Vec3(5.0f, 100.0f, 5.0f)), 0.0);
}

// MA 0x00216f10-0x00217000, 0x002191c0, 0x00217690, 0x00217710.
TEST(MoePhysicsBodyTest, CommandsAndLimits) {
    MoePhysicsBody b;
    b.setMaxSpeed(40.0f);
    EXPECT_EQ(b.speedCap(), 40.0f);
    b.setSpeedCap(-1.0f);
    EXPECT_EQ(b.speedCap(), 0.0f);
    b.setSpeedCap(100.0f);
    EXPECT_EQ(b.speedCap(), 40.0f);
    b.setSpeedCap(20.0f);
    EXPECT_EQ(b.speedCap(), 20.0f);

    b.setThrottlePercent(100, false);
    EXPECT_EQ(b.targetState().speed, static_cast<float>(100.0 * 40.0f * 0.01f));
    b.setThrottlePercent(100, true);
    EXPECT_EQ(b.targetState().speed, 20.0f);
    b.setThrottlePercent(-100, true);
    EXPECT_EQ(b.targetState().speed, -20.0f);
    b.setThrottlePercent(25, true);
    EXPECT_EQ(b.targetState().speed, static_cast<float>(25.0 * 40.0f * 0.01f));

    b.setMaxRotationSpeed(170.0f);
    b.setTurnPercent(50, -100, 200, false);
    EXPECT_EQ(b.targetState().yawRate, static_cast<float>(50.0 * 170.0f * 0.01f));
    EXPECT_EQ(b.targetState().pitchRate, static_cast<float>(-100.0 * 170.0f * 0.01f));
    EXPECT_EQ(b.targetState().rollRate, static_cast<float>(200.0 * 170.0f * 0.01f)) << "inside +-360";
    b.setTurnPercent(50, -100, 200, true);
    EXPECT_EQ(b.targetState().rollRate, 170.0f) << "clamped to the rotation clamp";
    EXPECT_EQ(b.targetState().pitchRate, -170.0f);

    b.setMass(30.0f);
    EXPECT_EQ(b.mass(), 30.0f);
    EXPECT_EQ(b.inverseInertia(), Vec3(0.002f, 0.002f, 0.002f));
}

// MA 0x00217080: above 0.05 over the ground, or rising.
TEST(MoePhysicsBodyTest, IsAirborne) {
    MoePhysicsBody b;
    MoeMotionState s;
    s.groundHeight = 1.0f;
    s.position.y = 1.05f;
    EXPECT_FALSE(b.isAirborne(s)) << "1.05f - 1 is not above 0.05f";
    s.position.y = 1.06f;
    EXPECT_TRUE(b.isAirborne(s));
    s.position.y = 0.0f;
    s.velocity.y = 0.1f;
    EXPECT_TRUE(b.isAirborne(s));
}

// MA 0x002191e0, 0x00219300: (sin h, 0, cos h) on the ground; the full
// rotation with gravity disabled.
TEST(MoePhysicsBodyTest, ForwardVectorAndSpeed) {
    MoePhysicsBody b;
    b.state().heading = 90.0f;
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(static_cast<float>(mul(90.0f, 0.017453292f)), &s, &c);
    Vec3 f;
    b.getForward(f);
    EXPECT_EQ(f, Vec3(s, 0.0f, c));

    b.setGravityDisabled(true);
    b.state().heading = 0.0f;
    b.state().pitch = 90.0f;
    b.getForward(f);
    EXPECT_NEAR(f.y, -1.0f, 1e-6f) << "pitch 90 looks down (D3DX's yaw-pitch-roll)";
    b.setPlanarHeading(true);
    b.getForward(f);
    EXPECT_EQ(f, Vec3(0.0f, 0.0f, 1.0f)) << "the planar flag keeps it level";

    MoePhysicsBody g;
    g.state().velocity = {3.0f, -7.0f, 4.0f};
    g.freeState().velocity = {1.0f, -7.0f, 0.0f};
    EXPECT_EQ(g.getForwardSpeed(), 4.0) << "the drive part along +Z";
}

// MA 0x00218580 (mech.md 3.4).
TEST(MoePhysicsBodyTest, TurnRateLimit) {
    MoePhysicsBody b;
    b.setMaxRotationSpeed(400.0f);
    const Vec3 v{10.0f, 0.0f, 0.0f};
    EXPECT_EQ(b.turnRateLimit(v, 0.0f), 400.0) << "no radius: the maximum";
    EXPECT_EQ(b.turnRateLimit(Vec3(), 2.0f), 400.0) << "standing: the maximum";
    // |v|^2 = 100, k = max(10, radius).
    const auto k10 = static_cast<float>(mul(100.0f, 0.1f));
    EXPECT_EQ(b.turnRateLimit(v, 2.0f), static_cast<float>(10.0 / k10 * 57.29578f * 3.0f));
    EXPECT_EQ(b.turnRateLimit(v, 20.0f), static_cast<float>(10.0 / 20.0f * 57.29578f * 3.0f));
    b.setPlanarHeading(true);
    const auto k5 = static_cast<float>(mul(100.0f, 0.1f) / 2.0f);
    EXPECT_EQ(b.turnRateLimit(v, 2.0f), static_cast<float>(10.0 / k5 * 57.29578f * 3.0f));
    b.setMaxRotationSpeed(-170.0f);
    EXPECT_EQ(b.turnRateLimit(v, 2.0f), 170.0) << "never above |max|";
}

// MA 0x00219d60 with drive from rest on flat ground: the speed ramps by
// max accel * dt, the position follows.
TEST(MoePhysicsBodyTest, DriveFromRest) {
    MoePhysicsBody b;
    b.setMaxSpeed(10.0f);
    b.setMaxAccel(5.0f);
    b.setThrottlePercent(100, true);
    b.step(kStep);
    EXPECT_EQ(b.state().speed, 0.5f);
    EXPECT_EQ(b.state().velocity, Vec3(0.0f, 0.0f, 0.5f));
    const auto z1 = static_cast<float>(kDt * 0.5f);
    EXPECT_EQ(b.state().position, Vec3(0.0f, 0.0f, z1));
    EXPECT_EQ(b.prevState().position, Vec3());
    EXPECT_EQ(b.netState().velocity, b.state().velocity) << "IntegrateLinear mirrors the velocity";
    b.step(kStep);
    EXPECT_EQ(b.state().speed, 1.0f);
    EXPECT_EQ(b.state().position.z, static_cast<float>(kDt * 1.0f) + z1);
    EXPECT_EQ(b.prevState().position.z, z1);
}

// Free fall onto the base body's flat ground, step by step against the
// listing's rules: the free velocity gains gravity * dt while airborne, the
// move adds dt * v (rounded first), the clamp stops at y = 0 and the free
// velocity is cleared on the step after landing.
TEST(MoePhysicsBodyTest, FallsAndLandsOnTheGround) {
    MoePhysicsBody b;
    b.state().position.y = 1.0f;
    test::ReferenceGroundBody ref;
    ref.y = 1.0f;
    // The first step by hand: free y = -10 * dt, y = 1 + float(dt * free y).
    b.step(kStep);
    ref.step(kStep);
    const auto free1 = static_cast<float>(-10.0 * kDtF + 0.0f);
    EXPECT_EQ(b.freeState().velocity.y, free1);
    EXPECT_EQ(b.state().position.y, static_cast<float>(kDt * free1) + 1.0f);
    for (int i = 1; i < 12; ++i) {
        b.step(kStep);
        ref.step(kStep);
        SCOPED_TRACE(i);
        ASSERT_EQ(b.state().position.y, ref.y);
        ASSERT_EQ(b.state().velocity.y, ref.vy);
        ASSERT_EQ(b.freeState().velocity.y, ref.freeY);
        ASSERT_GE(b.state().position.y, 0.0f);
    }
    EXPECT_FALSE(b.isAirborne(b.state())) << "at rest within 0.05 of the ground";
    EXPECT_EQ(b.state().velocity.y, 0.0f);
    EXPECT_EQ(b.freeState().velocity.y, 0.0f);
    EXPECT_EQ(b.prevState().position.y, b.state().position.y);
}

// A turning, accelerating ground body (steer-to-angle off) against the
// reference model for 60 steps of 33 ms.
TEST(MoePhysicsBodyTest, TurnsAndDrivesLikeTheReference) {
    MoePhysicsBody b;
    b.setSteerToAngle(false);
    b.setMaxSpeed(40.0f);
    b.setMaxAccel(50.0f);
    b.setMaxRotationSpeed(170.0f);
    b.setMaxRotationAccel(720.0f);
    b.setThrottlePercent(100, true);
    b.setTurnPercent(50, 0, 0, true);
    b.state().position.y = 3.0f;
    test::ReferenceGroundBody ref;
    ref.maxAccel = 50.0f;
    ref.maxRotAccel = 720.0f;
    ref.maxRot = 170.0f;
    ref.targetSpeed = b.targetState().speed;
    ref.targetYawRate = b.targetState().yawRate;
    ref.y = 3.0f;
    for (int i = 0; i < 60; ++i) {
        b.step(33);
        ref.step(33);
        SCOPED_TRACE(i);
        ASSERT_EQ(b.state().heading, ref.heading);
        ASSERT_EQ(b.state().yawRate, ref.yawRate);
        ASSERT_EQ(b.state().speed, ref.speed);
        ASSERT_EQ(b.state().position, Vec3(ref.x, ref.y, ref.z));
        ASSERT_EQ(b.state().velocity, Vec3(ref.vx, ref.vy, ref.vz));
    }
    EXPECT_EQ(b.state().yawRate, b.targetState().yawRate);
    EXPECT_NEAR(b.state().speed, 40.0f, 1e-4f);
}

// MA 0x00217810 then steer-to-angle: the rate ramps by the rotation accel,
// the heading steps towards the target and stops on it, spending the rate.
TEST(MoePhysicsBodyTest, SteersToATargetHeading) {
    MoePhysicsBody b;
    b.setMaxRotationSpeed(170.0f);
    b.setMaxRotationAccel(720.0f);
    b.setTargetAngles(90.0f, 0.0f, 0.0f, true, 1.0f);
    EXPECT_EQ(b.targetState().heading, 90.0f);
    EXPECT_EQ(b.targetState().yawRate, 170.0f);
    b.step(kStep);
    const auto rate1 = static_cast<float>(MoePhysics::approachRate(0.0f, 170.0f, 720.0f, kStep));
    EXPECT_EQ(b.state().yawRate, rate1);
    EXPECT_EQ(b.state().heading, kDtF * rate1);
    for (int i = 0; i < 20; ++i)
        b.step(kStep);
    EXPECT_EQ(b.state().heading, 90.0f);
    EXPECT_EQ(b.state().yawRate, 0.0f);
    EXPECT_EQ(b.targetState().yawRate, 0.0f) << "arrival spends the target rate";
}

// MA 0x00217010, 0x00217390, 0x00217ff0, 0x002179e0, 0x002183e0: limits and
// the direction of the shortest turn.
TEST(MoePhysicsBodyTest, AngleLimitsAndDirections) {
    MoePhysicsBody b;
    b.setMaxRotationSpeed(100.0f);
    EXPECT_EQ(b.angleDirection(0, 170.0f, -170.0f), 1) << "free: across 180";
    EXPECT_EQ(b.angleDirection(0, 0.0f, 180.0f), -1);
    EXPECT_EQ(b.angleDirection(0, 0.0f, 179.0f), 1);
    EXPECT_EQ(b.angleDirection(0, 10.0f, 10.004f), 0);
    b.state().heading = 50.0f;
    b.setAngleLimited(0, true);
    b.setAngleLimits(0, -30.0f, 390.0f + 0.0f);
    EXPECT_EQ(b.angleMin(0), -30.0f);
    EXPECT_EQ(b.angleMax(0), 30.0f) << "wrapped into (-180, 180]";
    EXPECT_EQ(b.state().heading, 30.0f) << "the current angle clamped";
    EXPECT_EQ(b.angleDirection(0, 170.0f, -170.0f), -1) << "limited: never through the gap";
    EXPECT_EQ(b.clampAngle(0, 300.0f), -30.0) << "300 wraps to -60";
    EXPECT_EQ(b.clampAngle(1, 300.0f), 300.0) << "axis 1 is free";
    EXPECT_EQ(b.clampAngle(3, 300.0f), 300.0);

    b.setTargetAngle(0, 20.0f, true, 0.5f);
    EXPECT_EQ(b.targetState().heading, 20.0f);
    EXPECT_EQ(b.targetState().yawRate, -50.0f) << "from 30 down to 20";
    b.setTargetFromDirection(1, Vec3(0.0f, -1.0f, 1.0f), true, 1.0f);
    const auto pitch =
        static_cast<float>(math::atan2(1.0f, static_cast<float>(math::sqrtClamped(1.0f))) * 57.29578f);
    EXPECT_EQ(b.targetState().pitch, pitch) << "pointing down is a positive pitch";
    EXPECT_EQ(b.targetState().pitchRate, 100.0f);
    b.setTargetFromDirection(0, Vec3(1.0f, 0.0f, 0.0f), false, 1.0f);
    EXPECT_EQ(b.targetState().heading, 30.0f) << "+X is heading 90, clamped to the limit";
}

// MA 0x00218d50: a contact normal is normalized in place and the velocity
// into it removed; the body is blocked when no horizontal speed is left.
TEST(MoePhysicsBodyTest, ContactsSlideAndBlock) {
    MoePhysicsBody b;
    b.setMaxSpeed(10.0f);
    b.setMaxAccel(5.0f);
    b.setThrottlePercent(100, true);
    MoeImpactInfo wall;
    wall.initFromBody(nullptr);
    wall.normal = {0.0f, 0.0f, -2.0f};
    b.applyImpact(wall, true);
    EXPECT_EQ(b.contactCount(), 1);
    Vec3 vel{0.0f, 0.0f, 0.5f};
    b.resolveContacts(b.state().position, vel);
    EXPECT_EQ(b.contactNormal(0), Vec3(0.0f, 0.0f, -1.0f));
    EXPECT_EQ(vel, Vec3(0.0f, 0.0f, 0.0f));
    EXPECT_TRUE(b.blocked());
    b.step(kStep);
    EXPECT_EQ(b.state().position, Vec3()) << "the drive went into the wall";
    EXPECT_EQ(b.contactCount(), 0) << "the step clears the contacts";
    EXPECT_TRUE(b.blocked());
    for (int i = 0; i < MoePhysicsBody::kMaxContacts + 2; ++i)
        b.applyImpact(wall, true);
    EXPECT_EQ(b.contactCount(), MoePhysicsBody::kMaxContacts);
}

// MA 0x00218d50 and 0x00218f60: a knockback impulse replaces the velocity and
// decays on the ground by 0.95 per second until it is below 5.
TEST(MoePhysicsBodyTest, KnockbackDecaysOnTheGround) {
    MoePhysicsBody b;
    b.impulseState().velocity = {20.0f, 0.0f, 0.0f};
    float ix = 20.0f;
    const X87 c = -static_cast<X87>(0.95f);
    int steps = 0;
    while (b.impulseState().velocity.x != 0.0f && steps < 100) {
        const float x0 = b.state().position.x;
        b.step(kStep);
        ++steps;
        SCOPED_TRACE(steps);
        ASSERT_EQ(b.state().position.x, static_cast<float>(kDt * ix + x0)) << "moved by the impulse";
        ix = static_cast<float>(ix * c * kDtF) + ix;
        if (ix < 5.0f)
            ix = 0.0f;
        ASSERT_EQ(b.impulseState().velocity.x, ix);
    }
    EXPECT_EQ(steps, 14);
    EXPECT_EQ(b.state().velocity, Vec3()) << "cleared with the impulse";
    EXPECT_EQ(b.freeState().velocity, Vec3());
}

// MA 0x00217b60, 0x00217b00, 0x00219150: an angular override drives the
// heading (even in steer mode), decays by 0.98 per second on the ground and
// snaps to 0 below 3, clearing every rate.
TEST(MoePhysicsBodyTest, AngularOverrideDrivesAndDecays) {
    MoePhysicsBody b;
    b.state().pitchRate = 5.0f;
    b.impulseState().setAngularRates(10.0f, 0.0f, 0.0f);
    EXPECT_TRUE(b.hasRateOverride());
    b.step(kStep);
    EXPECT_EQ(b.state().heading, static_cast<float>(mul(10.0f, kDtF) + 0.0f));
    EXPECT_EQ(b.state().yawRate, 10.0f);
    const auto o1 = static_cast<float>(10.0 - mul(0.98f, 10.0f) * kDtF);
    EXPECT_EQ(b.impulseState().yawRate, o1);
    for (int i = 0; i < 20; ++i)
        b.step(kStep);
    EXPECT_FALSE(b.hasRateOverride());
    EXPECT_EQ(b.impulseState().yawRate, 0.0f);
    EXPECT_EQ(b.state().yawRate, 0.0f) << "the snap clears the state's rates";
    EXPECT_EQ(b.state().pitchRate, 0.0f);
}

// MA 0x00219ac0: the blend moves from the previous position towards the
// network target at the speed that arrives when the time runs out, then
// takes the target and integrates the rest of the step.
TEST(MoePhysicsBodyTest, NetCorrectionBlend) {
    MoePhysicsBody b;
    EXPECT_FALSE(b.netCorrectionBlend(kStep)) << "no correction time";
    b.netState().position = {10.0f, 0.0f, 0.0f};
    b.setNetCorrectionTime(1.0f);
    b.step(kStep);
    EXPECT_EQ(b.state().position, Vec3(10.0f * kDtF, 0.0f, 0.0f));
    EXPECT_EQ(b.state().velocity, Vec3()) << "cleared after the move";
    EXPECT_EQ(b.netState().velocity, Vec3(10.0f, 0.0f, 0.0f));
    EXPECT_EQ(b.netCorrectionTime(), 1.0f - kDtF);
    const auto speed = static_cast<float>(math::fastLength3(10.0f, 0.0f, 0.0f));
    EXPECT_EQ(b.state().speed, speed);
    EXPECT_EQ(b.targetState().speed, speed) << "raised from 0";
    for (int i = 0; i < 12 && b.netCorrectionTime() != 0.0f; ++i)
        b.step(kStep);
    EXPECT_EQ(b.netCorrectionTime(), 0.0f);
    EXPECT_EQ(b.state().position, Vec3(10.0f, 0.0f, 0.0f));
    EXPECT_EQ(b.state().speed, 0.0f) << "the target's speed";
}

// MA 0x00219830 with 0x00219710, 0x00218660, 0x002188e0: landing with a
// pending landing impact undoes the step's move; an impact without mass
// changes no velocity.
TEST(MoePhysicsBodyTest, LandingImpactUndoesTheStep) {
    MoePhysicsBody b;
    b.setMass(30.0f);
    b.state().position.y = 0.06f;
    b.setLandImpactPending(true);
    b.step(kStep);
    EXPECT_FALSE(b.landImpactPending());
    EXPECT_EQ(b.state().position.y, 0.06f) << "back at the previous position";
    EXPECT_EQ(b.state().velocity.y, -1.0f);
    EXPECT_EQ(b.impulseState().velocity, Vec3()) << "an impulse of 1.25 is below 5";
}

// MA 0x00219710 and 0x00218660 against a static wall (no mass): j = -(1 + e)
// dv . n / ((n . n) / m) / m, e the mean restitution 0.5.
TEST(MoePhysicsBodyTest, ImpactBouncesOffAStaticWall) {
    MoePhysicsBody b;
    b.setMass(10.0f);
    b.prevState().position = {1.0f, 2.0f, 3.0f};
    b.state().position = {1.0f, 2.0f, 4.0f};
    b.state().velocity = {0.0f, 0.0f, 10.0f};
    MoeImpactInfo wall;
    wall.initFromBody(nullptr);
    wall.collisionCoeff = 0.5f;
    wall.normal = {0.0f, 0.0f, -1.0f};
    b.applyImpact(wall, false);
    EXPECT_EQ(b.state().position, Vec3(1.0f, 2.0f, 3.0f)) << "the step undone";
    const X87 j = ((-1.0f * (10.0f * -1.5)) / (1.0 * (0.0 + 1.0f / 10.0))) * (1.0f / 10.0);
    EXPECT_EQ(b.impulseState().velocity, Vec3(0.0f, 0.0f, static_cast<float>(-1.0f * j) + 10.0f));
    EXPECT_EQ(b.impulseState().yawRate, 0.0f) << "no lever arm, no spin";
    EXPECT_EQ(b.contactCount(), 0);
    // With the impulse active the next impact only adds a contact.
    b.applyImpact(wall, false);
    EXPECT_EQ(b.contactCount(), 1);
}

// MA 0x002188e0: an off-centre hit spins the body.
TEST(MoePhysicsBodyTest, OffCentreImpactSpins) {
    MoePhysicsBody b;
    b.setMass(10.0f);
    b.state().velocity = {0.0f, 0.0f, 10.0f};
    MoeImpactInfo hit;
    hit.initFromBody(nullptr);
    hit.collisionCoeff = 0.5f;
    hit.normal = {0.0f, 0.0f, -1.0f};
    hit.leverArm = {1.0f, 0.0f, 0.0f};
    b.applyImpact(hit, false);
    EXPECT_NE(b.impulseState().yawRate, 0.0f) << "a hit to the side turns about Y";
    EXPECT_EQ(b.impulseState().pitchRate, 0.0f);
    EXPECT_EQ(b.impulseState().rollRate, 0.0f);
}

// MA 0x00219d60: a frozen body turns but does not move.
TEST(MoePhysicsBodyTest, FrozenBodyOnlyTurns) {
    MoePhysicsBody b;
    b.setFrozen(true);
    b.setSteerToAngle(false);
    b.setMaxSpeed(10.0f);
    b.setMaxAccel(5.0f);
    b.setMaxRotationSpeed(100.0f);
    b.setMaxRotationAccel(1000.0f);
    b.setThrottlePercent(100, true);
    b.setTurnPercent(100, 0, 0, true);
    b.step(kStep);
    EXPECT_EQ(b.state().position, Vec3());
    EXPECT_EQ(b.state().yawRate, 100.0f);
    EXPECT_EQ(b.state().heading, kDtF * 100.0f);
}

// MA 0x002181e0 through IntegrateLinear (slot 6): a kinematic step stops the
// body.
TEST(MoePhysicsBodyTest, KinematicStepResets) {
    MoePhysicsBody b;
    b.state().velocity = {1.0f, 2.0f, 3.0f};
    b.state().speed = 4.0f;
    b.targetState().speed = 4.0f;
    b.setKinematic(true);
    b.step(kStep);
    EXPECT_FALSE(b.kinematic());
    EXPECT_EQ(b.state().velocity, Vec3());
    EXPECT_EQ(b.state().speed, 0.0f);
    EXPECT_EQ(b.targetState().speed, 0.0f);
}

} // namespace
