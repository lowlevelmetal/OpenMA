// Unit G12: the AI's steering (MA 0x0019e3c0-0x0019fcf8; ai.md 2.1;
// docs/parity/G12-ai-states-1.md) on a real MoePhysicsBody (unit E16), the
// expected values worked out from the listing with its x87 roundings. The
// weapon groups' sweep (MA 0x00115300, unit G43) finds nothing without a
// scene or a terrain, so the steering sees a clear way.
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/ai/MoeAIStateMachine.h"
#include "engine/core/GameTimer.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneNode.h"
#include "game/ai/MAMechAIBrain.h"
#include "game/ai/states/AISteering.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/mech/MAMech.h"

#include <gtest/gtest.h>

#include <cstdint>

using namespace ma;
using namespace ma::game;

namespace {

// A steering on a body of its own, with no owner (no class flags) and no
// brain: what the steer functions need.
struct Rig {
    engine::MoePhysicsBody body;
    AISteering steering;

    Rig() {
        body.setMaxSpeed(20.0f);
        steering.m_body = &body;
    }
};

// A 'Mech with a body and a scene node the test owns.
struct TestMech : MAMech {
    TestMech() {
        m_parentNode.addChild(&m_testNode);
        m_node = &m_testNode;
        createPhysicsBody();
    }
    ~TestMech() override {
        m_node = nullptr;
        m_testNode.detach();
    }

    engine::SceneNode m_parentNode;
    engine::SceneNode m_testNode;
};

X87 mul(float a, float b) {
    return static_cast<X87>(a) * b;
}

} // namespace

// MA 0x0019e450: the constructor's values.
TEST(G12Steering, ConstructedAsTheOriginal) {
    AISteering s;
    EXPECT_EQ(s.m_mode, AISteering::Idle);
    EXPECT_EQ(s.m_mode, 3);
    EXPECT_EQ(s.m_force, Vec3{});
    EXPECT_EQ(s.m_goal, Vec3{});
    EXPECT_EQ(s.m_prevGoal, Vec3{});
    EXPECT_EQ(s.m_speedPercent, 0.0f);
    EXPECT_EQ(s.m_minSpeedPercent, 0.0f);
    EXPECT_EQ(s.m_arriveRadius, 1.0f);
    EXPECT_EQ(s.m_probeLength, 0.0f);
    EXPECT_EQ(s.m_halfDepth, 0.0f);
    EXPECT_EQ(s.m_halfWidth, 0.0f);
    EXPECT_FALSE(s.m_reverse || s.m_isHelicopter || s.m_isFlyer || s.m_isMech || s.m_isPlane || s.m_isTank);
    EXPECT_EQ(s.m_brain, nullptr);
    EXPECT_EQ(s.m_body, nullptr);
    EXPECT_EQ(s.m_lastHit, nullptr);
    s.setMode(AISteering::FollowLine);
    EXPECT_EQ(s.m_mode, 2); // MA 0x0019e440
}

// MA 0x0019e3c0: a new goal is taken only when |dx| + |dz| from the current
// one exceeds 1; y does not count.
TEST(G12Steering, SetGoalNeedsAMoveAboveOne) {
    AISteering s;
    s.setGoal(Vec3{0.5f, 100.0f, 0.5f});
    EXPECT_EQ(s.m_goal, Vec3{}) << "exactly 1 is not above 1";
    s.setGoal(Vec3{0.75f, 0.0f, 0.5f});
    EXPECT_EQ(s.m_goal, (Vec3{0.75f, 0.0f, 0.5f}));
    EXPECT_EQ(s.m_prevGoal, Vec3{});
    s.setGoal(Vec3{10.0f, 3.0f, 0.5f});
    EXPECT_EQ(s.m_goal, (Vec3{10.0f, 3.0f, 0.5f}));
    EXPECT_EQ(s.m_prevGoal, (Vec3{0.75f, 0.0f, 0.5f}));
}

// MA 0x0019e8a0: braking distance speed^2 / (2 * (3 * max accel)), plus 1
// and the half depth (no acceleration: none).
TEST(G12Steering, ArriveRadiusFromTheBrakingDistance) {
    Rig r;
    r.steering.m_halfDepth = 2.5f;
    r.steering.updateArriveRadius(12.0f);
    EXPECT_EQ(r.steering.m_arriveRadius, 3.5f);
    r.body.setMaxAccel(7.0f);
    r.steering.updateArriveRadius(12.0f);
    const X87 a3 = mul(7.0f, 3.0f);
    EXPECT_EQ(r.steering.m_arriveRadius, static_cast<float>(((mul(12.0f, 12.0f) / (a3 + a3)) + 1.0f) + 2.5f));
}

// MA 0x0019e4b0: the force is the change from the velocity to full speed
// (max speed x percent) at the goal; it accumulates.
TEST(G12Steering, SeekAccumulatesTheVelocityChange) {
    Rig r;
    r.steering.m_speedPercent = 50.0f; // 10 a second
    r.steering.m_goal = Vec3{30.0f, 0.0f, 40.0f};
    r.body.state().velocity = Vec3{1.0f, 0.5f, 2.0f};
    r.steering.seek();
    // d = (0.6, 0, 0.8) normalized as Vector3::Normalize does it.
    Vec3 d{30.0f, 0.0f, 40.0f};
    d.normalize();
    const float max = static_cast<float>(mul(20.0f, 50.0f) * 0.01f);
    EXPECT_EQ(max, 10.0f);
    EXPECT_EQ(r.steering.m_force.x,
              static_cast<float>(static_cast<X87>(static_cast<float>(mul(d.x, max) - 1.0f)) + 0.0f));
    EXPECT_EQ(r.steering.m_force.y, static_cast<float>(mul(d.y, max) - 0.5f));
    EXPECT_EQ(r.steering.m_force.z,
              static_cast<float>(static_cast<X87>(static_cast<float>(mul(d.z, max))) - 2.0f));
    const Vec3 once = r.steering.m_force;
    r.steering.seek();
    EXPECT_EQ(r.steering.m_force.x, static_cast<float>(static_cast<X87>(once.x) + once.x));
}

// MA 0x0019e560: horizontal only; full speed outside the arrival radius,
// proportional inside, nothing within 1 unit; a 'Mech stops inside the
// radius.
TEST(G12Steering, ArriveSlowsInsideTheRadius) {
    Rig r;
    r.steering.m_speedPercent = 100.0f; // 20 a second
    r.steering.m_arriveRadius = 10.0f;
    r.steering.m_goal = Vec3{0.0f, 50.0f, 5.0f};
    r.steering.arrive();
    // dist 5 of radius 10: half of 20, straight along +z, no y.
    EXPECT_EQ(r.steering.m_force, (Vec3{0.0f, 0.0f, 10.0f}));

    Rig far;
    far.steering.m_speedPercent = 100.0f;
    far.steering.m_arriveRadius = 10.0f;
    far.steering.m_goal = Vec3{0.0f, 0.0f, 50.0f};
    far.steering.arrive();
    EXPECT_EQ(far.steering.m_force, (Vec3{0.0f, 0.0f, 20.0f})) << "capped at the speed limit";

    Rig close;
    close.steering.m_speedPercent = 100.0f;
    close.steering.m_goal = Vec3{0.5f, 0.0f, 0.5f};
    close.body.state().velocity = Vec3{1.0f, 1.0f, 1.0f};
    close.steering.arrive();
    EXPECT_EQ(close.steering.m_force, (Vec3{-1.0f, -1.0f, -1.0f})) << "inside 1 unit: stop";

    Rig mech;
    mech.steering.m_isMech = true;
    mech.steering.m_speedPercent = 100.0f;
    mech.steering.m_arriveRadius = 10.0f;
    mech.steering.m_goal = Vec3{0.0f, 0.0f, 5.0f};
    mech.steering.arrive();
    EXPECT_EQ(mech.steering.m_force, Vec3{});
}

// MA 0x0019e6c0: near the line through the goal square to the last leg the
// unit heads for its nearest point; further off, for the goal itself.
TEST(G12Steering, FollowLineCrossesSquareToTheLastLeg) {
    Rig r;
    r.steering.m_speedPercent = 50.0f;
    r.steering.m_arriveRadius = 50.0f; // 0.2 x radius = 10
    r.steering.m_prevGoal = Vec3{0.0f, 0.0f, -100.0f};
    r.steering.m_goal = Vec3{0.0f, 0.0f, 100.0f};
    r.body.state().position = Vec3{4.0f, 0.0f, 0.0f};
    r.steering.followLine();
    // The line through (0,0,100) along x: the nearest point is (4,0,100),
    // straight ahead.
    EXPECT_EQ(r.steering.m_force.x, 0.0f);
    EXPECT_EQ(r.steering.m_force.z, 10.0f);

    Rig off;
    off.steering.m_speedPercent = 50.0f;
    off.steering.m_arriveRadius = 50.0f;
    off.steering.m_prevGoal = Vec3{-100.0f, 0.0f, 100.0f}; // the line through the goal runs along z
    off.steering.m_goal = Vec3{0.0f, 0.0f, 100.0f};
    off.body.state().position = Vec3{0.0f, 0.0f, 80.0f}; // 20 off it
    off.steering.followLine();
    EXPECT_EQ(off.steering.m_force.x, 0.0f);
    EXPECT_EQ(off.steering.m_force.z, 10.0f) << "the goal itself";
}

// MA 0x0019ebf0 with nothing in the way: the velocity's own direction at its
// length, false (no obstacle shaped it); the probe reaches (dt + 0.3) x the
// speed plus the arrival radius.
TEST(G12Steering, AvoidObstaclesClearWay) {
    engine::gameTimer().reset(0.0);
    engine::gameTimer().step(0.1, 1.0);
    Rig r;
    Vec3 out;
    EXPECT_FALSE(r.steering.avoidObstacles(Vec3{3.0f, 4.0f, 0.0f}, out));
    EXPECT_EQ(out, (Vec3{5.0f, 0.0f, 0.0f})) << "level, at the velocity's length";
    const X87 dt = engine::gameTimer().frameDt();
    const auto look = static_cast<float>((dt + 0.3f) * 5.0f);
    EXPECT_EQ(r.steering.m_arriveRadius, 1.0f) << "no acceleration: 1 + the half depth";
    EXPECT_EQ(r.steering.m_probeLength, static_cast<float>(static_cast<X87>(look) + 1.0f));

    Rig still;
    EXPECT_FALSE(still.steering.avoidObstacles(Vec3{}, out));
    EXPECT_EQ(still.steering.m_probeLength, 0.0f) << "no speed, no probe";
    EXPECT_EQ(out, Vec3{});
}

// MA 0x0019fbf0 + 0x0019f560: a ground unit seeking +x while facing +x runs
// at the speed limit's percent of its maximum and turns to 90 degrees.
TEST(G12Steering, SteerGroundSetsThrottleAndHeading) {
    engine::gameTimer().reset(0.0);
    engine::gameTimer().step(0.1, 1.0);
    Rig r;
    r.body.state().heading = 90.0f;
    r.steering.setMode(AISteering::Seek);
    r.steering.m_goal = Vec3{100.0f, 0.0f, 0.0f};
    AISteering::Request request;
    request.speedPercent = 50.0f;
    const Vec3 force = r.steering.steer(request);
    EXPECT_EQ(force, (Vec3{10.0f, 0.0f, 0.0f}));
    EXPECT_EQ(r.steering.m_speedPercent, 50.0f);
    EXPECT_EQ(r.body.turnRadius(), 5.0f);
    // Forward (sin 90, 0, cos 90) . (10, 0, 0) is 10 (to float), the limit:
    // ftol(10 / 20 * 100) = 50 percent, 10 a second.
    Vec3 fwd;
    r.body.getForward(fwd);
    const auto along = static_cast<float>(mul(fwd.x, 10.0f));
    const std::int32_t pct = ftol32((static_cast<X87>(along < 10.0f ? along : 10.0f) / 20.0f) * 100.0f);
    EXPECT_EQ(r.body.targetState().speed, static_cast<float>(static_cast<X87>(pct) * 20.0f * 0.01f));
    EXPECT_FLOAT_EQ(r.body.targetState().heading, 90.0f);
}

// MA 0x0019f560: backing up is allowed only when asked; a tank backs up at
// half its maximum speed at most.
TEST(G12Steering, SteerGroundReverse) {
    engine::gameTimer().reset(0.0);
    engine::gameTimer().step(0.1, 1.0);
    Rig r;
    r.body.state().heading = 0.0f; // facing +z
    r.steering.m_isTank = true;
    r.steering.setMode(AISteering::Seek);
    r.steering.m_goal = Vec3{0.0f, 0.0f, -100.0f};
    AISteering::Request request;
    request.speedPercent = 100.0f;
    request.reverse = true;
    r.steering.steer(request);
    EXPECT_EQ(r.body.targetState().speed, -10.0f) << "half the maximum, backwards";
    EXPECT_FLOAT_EQ(r.body.targetState().heading, 0.0f) << "the direction reversed: keep facing +z";
}

// MA 0x0019f760: a plane in the air never throttles below 30; with a
// minimum speed and no obstacle the speed is the desired velocity's length.
TEST(G12Steering, SteerFlyingKeepsAPlaneFlying) {
    engine::gameTimer().reset(0.0);
    engine::gameTimer().step(0.1, 1.0);
    Rig r;
    r.body.setMaxSpeed(100.0f);
    r.body.setGravityDisabled(false);
    r.body.state().position.y = 500.0f; // airborne
    r.steering.m_isPlane = true;
    r.steering.setMode(AISteering::Seek);
    r.steering.m_goal = Vec3{0.0f, 500.0f, -100.0f}; // behind: the forward projection is negative
    AISteering::Request request;
    request.speedPercent = 10.0f;
    r.steering.steer(request);
    ASSERT_TRUE(r.body.isAirborne(r.body.state()));
    EXPECT_EQ(r.body.targetState().speed, 30.0f);
    EXPECT_EQ(r.body.turnRadius(), 0.0f) << "projected on the forward: no turn radius";

    Rig cruise;
    cruise.body.setMaxSpeed(100.0f);
    cruise.steering.m_isHelicopter = true;
    cruise.steering.setMode(AISteering::Seek);
    cruise.steering.m_goal = Vec3{0.0f, 0.0f, -100.0f};
    AISteering::Request hold;
    hold.speedPercent = 10.0f;
    hold.minSpeedPercent = 10.0f;
    cruise.steering.steer(hold);
    EXPECT_EQ(cruise.body.turnRadius(), 5.0f);
    EXPECT_EQ(cruise.body.targetState().speed, 10.0f) << "the full desired speed";
}

// MA 0x0019f950, 0x0019e910: the jump steering is the 'Mech's alone; with a
// clear probe the body is lowered 5 for the sweep and put back with the
// float rounding of the -5 and +5, and the throttle is cut.
TEST(G12Steering, SteerJumpOnlyForMechs) {
    engine::gameTimer().reset(0.0);
    engine::gameTimer().step(0.1, 1.0);
    Rig r;
    r.body.state().velocity = Vec3{0.0f, 0.0f, 3.0f};
    r.body.targetState().speed = 7.0f;
    r.steering.steerJump(Vec3{});
    EXPECT_EQ(r.body.targetState().speed, 7.0f) << "not a 'Mech: nothing";

    // The jump steering is a 'Mech brain's: it refills the mech's jump fuel
    // (+0x50c from +0x514) and sets the brain's jump end (+0x1c8) 5 s ahead;
    // airborne (100.3 above the ground), it then starts the jump jet (MA
    // 0x001898c0), whose end is the fuel's duration ahead.
    registerAll(engine::registry());
    TestMech mech;
    MAMechAIBrain brain;
    ASSERT_TRUE(brain.attach(&mech));
    AISteering& s = brain.m_steering;
    ASSERT_TRUE(s.m_isMech);
    engine::MoePhysicsBody& body = *mech.physicsBody();
    body.setMaxSpeed(20.0f);
    body.state().position = Vec3{1.0f, 100.3f, 2.0f};
    body.state().velocity = Vec3{0.0f, 0.0f, 3.0f};
    body.targetState().speed = 7.0f;
    s.steerJump(Vec3{4.0f, 0.0f, 0.0f});
    const auto lowered = static_cast<float>(static_cast<X87>(100.3f) - 5.0f);
    EXPECT_EQ(body.state().position.y, static_cast<float>(static_cast<X87>(lowered) + 5.0f));
    EXPECT_EQ(s.m_probeLength, 60.0f);
    EXPECT_EQ(body.targetState().speed, 0.0f);
    EXPECT_FLOAT_EQ(body.targetState().heading, static_cast<float>(math::atan2(4.0f, 3.0f) * 57.29578f));
    EXPECT_EQ(mech.fuel(), mech.jumpDuration());
    EXPECT_TRUE(brain.m_jumping);
    EXPECT_EQ(brain.m_jumpEnd, static_cast<float>(engine::gameTimer().gameTime() + mech.jumpDuration()));

    Vec3 out;
    float hit = -1.0f;
    EXPECT_FALSE(s.probeJump(Vec3{0.0f, 9.0f, 5.0f}, out, hit));
    EXPECT_EQ(hit, 0.0f);
    const auto len = static_cast<float>(math::sqrtClamped(106.0f));
    EXPECT_EQ(out, (Vec3{0.0f, 0.0f, static_cast<float>(mul(1.0f, len))})) << "level, at the input's length";
}
