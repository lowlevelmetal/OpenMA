// Unit G42: the AI states of the flyers, turrets, tanks and vehicles and the
// shared patrol, defend and follow bodies (MA 0x001a13a0-0x001a2dfe,
// 0x001a4fe0-0x001a884f; local/re/maps/ai.md 2; docs/parity/G42-ai-states-2.md).
// The brains (unit G11), weapon groups (G43) and units (G10) are pending, so
// the brain's fields are scripted through g42_pending::MAAIBrain_fields and
// the pending calls answer their neutral values. Each test names the
// original function whose rule it checks.
#include "core/Scalar.h"
#include "engine/ai/MoeAIStateMachine.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "game/ai/states/G42Pending.h"
#include "game/ai/states/MAFlyerStates.h"
#include "game/ai/states/MAStateCommon.h"
#include "game/ai/states/MATankStates.h"
#include "game/ai/states/MATurretStates.h"
#include "game/ai/states/MAVehicleStates.h"
#include "game/ai/states/UnpackVertex.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/mech/MAMover.h"

#include <gtest/gtest.h>

#include <memory>
#include <numbers>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::gameTimer;
using engine::MoeAIBrainRoot;
using g42_pending::MAAIBrain_fields;
using g42_pending::MAAIBrainFields;

namespace {

// A unit with a body, its ranges settable.
struct TestUnit : MAMover {
    TestUnit() { createPhysicsBody(); }
    void setPreferredRange(float range) { m_preferredRange = range; }
    void setPosition(const Vec3& p) { physicsBody()->state().position = p; }
};

// A brain owned by a unit, its MAAIBrain fields forgotten between tests.
struct Brain {
    MoeAIBrainRoot root;
    MAAIBrainFields& fields;

    explicit Brain(engine::MoeEntity* owner) : fields(MAAIBrain_fields(&root)) { root.attach(owner); }
    ~Brain() { g42_pending::forgetBrainFields(); }
    Brain(const Brain&) = delete;
    Brain& operator=(const Brain&) = delete;
};

// The classes registered (IsKindOf walks the registry's class infos).
class G42States : public ::testing::Test {
protected:
    void SetUp() override { registerAll(engine::registry()); }
};

} // namespace

// MA 0x001a13a0, 0x001a1480, 0x001a15c0, 0x001a1710, 0x001a1640,
// 0x001a4fe0, 0x001a52f0, 0x001a5ac0, 0x001a5240, 0x001a60b0, 0x001a6170,
// 0x001a62e0, 0x001a6490, 0x001a80c0, 0x001a80f0: the names; the attack
// states (and the spotlight's tracking) run first (priority 0), the others
// keep MoeAIState's 1.
TEST_F(G42States, Constructors) {
    struct Expect {
        std::unique_ptr<engine::MoeAIState> state;
        const char* name;
        std::int32_t priority;
    };
    Expect all[] = {
        {std::make_unique<MAFlyerPatrolState>(), "Flyer Patrol", 1},
        {std::make_unique<MAFlyerDefendState>(), "Flyer Defend", 1},
        {std::make_unique<MAFlyerFollowState>(), "Flyer Follow", 1},
        {std::make_unique<MAFlyerAttackState>(), "Flyer Attack", 0},
        {std::make_unique<MAFlyerDropshipLandingState>(), "Flyer Dropship Landing", 1},
        {std::make_unique<MATurretPatrolState>(), "Turret Patrol", 1},
        {std::make_unique<MATurretAttackState>(), "Turret Attack", 0},
        {std::make_unique<MATurretSpotlightState>(), "Turret Spotlight", 0},
        {std::make_unique<MATurretSpotlightPatrolState>(), "Turret Spotlight Patrol", 1},
        {std::make_unique<MATankPatrolState>(), "Tank Patrol", 1},
        {std::make_unique<MATankDefendState>(), "Tank Defend", 1},
        {std::make_unique<MATankFollowState>(), "Tank Follow", 1},
        {std::make_unique<MATankAttackState>(), "Tank Attack", 0},
        {std::make_unique<MAVehicleDrivingState>(), "Vehicle Driving", 1},
        {std::make_unique<MAVehicleFollowState>(), "Vehicle Follow", 1},
    };
    for (const Expect& e : all) {
        EXPECT_EQ(e.state->m_name, e.name);
        EXPECT_EQ(e.state->m_priority, e.priority) << e.name;
        EXPECT_TRUE(e.state->m_done) << e.name;
        EXPECT_EQ(e.state->m_key, 0u) << e.name;
    }
}

// MA 0x001a1460 MAPatrolStateCommon::CanRun: MoeAIState's (not finished).
TEST_F(G42States, PatrolCanRun) {
    TestUnit unit;
    Brain brain(&unit);
    MATankPatrolState patrol;
    EXPECT_TRUE(patrol.canRun(&brain.root));
    patrol.m_priority = 3;
    EXPECT_FALSE(patrol.canRun(&brain.root));
}

// MA 0x001a6290 MADefendStateCommon::CanRun and MA 0x001a63a0
// MAFollowStateCommon::CanRun: the brain must defend (follow) and its
// squad's behaviour be an MADefend (MAFollow); without a group neither runs.
// MA 0x001a15f0 MAFollowStateCommon::OnExit stops the following.
TEST_F(G42States, DefendAndFollowNeedOrders) {
    TestUnit unit;
    Brain brain(&unit);
    MATankDefendState defend;
    MATankFollowState follow;
    EXPECT_FALSE(defend.canRun(&brain.root));
    EXPECT_FALSE(follow.canRun(&brain.root));
    brain.fields.defending = true;
    brain.fields.following = true;
    EXPECT_FALSE(defend.canRun(&brain.root)) << "no squad behaviour";
    EXPECT_FALSE(follow.canRun(&brain.root)) << "no squad behaviour";
    follow.onExit(&brain.root, &brain.root);
    EXPECT_FALSE(brain.fields.following);
}

// MA 0x001a7c70 MATankFollowState::OnUpdate (ai_state::followUpdate): the
// followed entity gone, the brain stops following; there, unseen (no line
// of fire while pending), the goal is left alone and the last seen point
// not taken.
TEST_F(G42States, FollowLosesItsEntity) {
    engine::MoeEntityLibrary lib;
    TestUnit owner;
    owner.setLibrary(&lib);
    TestUnit followed;
    followed.setLibrary(&lib);
    followed.setUid(lib.allocateUid());
    lib.registerUid(followed);
    followed.setPosition({30.0f, 0.0f, 0.0f});

    Brain brain(&owner);
    brain.fields.body = owner.physicsBody();
    brain.fields.following = true;
    brain.fields.followUid = followed.uid();
    brain.fields.followRadius = 10.0f;
    brain.fields.moveGoal = {1.0f, 2.0f, 3.0f};
    MATankFollowState state;
    state.onUpdate(&brain.root, &brain.root);
    EXPECT_TRUE(brain.fields.following);
    EXPECT_EQ(brain.fields.moveGoal, (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(brain.fields.lastSeen, Vec3{});

    brain.fields.followUid = followed.uid() + 1;
    state.onUpdate(&brain.root, &brain.root);
    EXPECT_FALSE(brain.fields.following);
}

// MA 0x001a1750 MAFlyerAttackState::OnUpdate: out of the pass range (0.8 of
// the engage radius; pending: never within) a pass starts: towards a point
// beyond the target, engage * 0.7 farther, level; in the same update the
// pass is under way (the pass and the start-to-target directions within
// 0.85), so the goal moves on to that far beyond the target.
TEST_F(G42States, FlyerAttackStartsAPass) {
    gameTimer().reset(0.0);
    gameTimer().step(0.5, 1.0);
    TestUnit owner;
    owner.setEngageRadius(50.0f);
    TestUnit target;
    target.setPosition({100.0f, 50.0f, 0.0f});
    Brain brain(&owner);
    brain.fields.body = owner.physicsBody();
    brain.fields.target = &target;

    MAFlyerAttackState attack;
    attack.onUpdate(&brain.root, &brain.root);
    EXPECT_EQ(brain.fields.attackMode, 1);
    EXPECT_EQ(brain.fields.passStart, Vec3{});
    EXPECT_EQ(brain.fields.passTarget, (Vec3{100.0f, 50.0f, 0.0f}));
    EXPECT_EQ(brain.fields.modeTime, static_cast<float>(gameTimer().gameTime()));
    // |level(T - O)| + 50 * 0.7 = 135 beyond the target along +x.
    EXPECT_EQ(brain.fields.moveGoal, (Vec3{235.0f, 50.0f, 0.0f}));
    EXPECT_TRUE(brain.fields.slow) << "standing still is slow enough to fire";
    EXPECT_EQ(brain.fields.slowSince, static_cast<float>(gameTimer().gameTime()));
}

// MA 0x001a2660 MAFlyerAttackState::CanRun: never while following, never
// without a target, and (pending: no target is within range) not otherwise.
TEST_F(G42States, FlyerAttackCanRun) {
    TestUnit owner;
    TestUnit target;
    Brain brain(&owner);
    MAFlyerAttackState attack;
    EXPECT_FALSE(attack.canRun(&brain.root)) << "no body";
    brain.fields.body = owner.physicsBody();
    EXPECT_FALSE(attack.canRun(&brain.root)) << "no target";
    brain.fields.target = &target;
    EXPECT_FALSE(attack.canRun(&brain.root));
    brain.fields.following = true;
    EXPECT_FALSE(attack.canRun(&brain.root));
}

// MA 0x001a27a0 MAFlyerDropshipLandingState::OnEnter: no route or road to
// take (pending), the dropship holds where it is.
TEST_F(G42States, DropshipHoldsWhereItIs) {
    TestUnit owner;
    owner.setPosition({5.0f, 6.0f, 7.0f});
    Brain brain(&owner);
    brain.fields.body = owner.physicsBody();
    MAFlyerDropshipLandingState landing;
    landing.onEnter(&brain.root, &brain.root);
    EXPECT_EQ(brain.fields.moveGoal, (Vec3{5.0f, 6.0f, 7.0f}));
    EXPECT_FALSE(landing.canRun(&brain.root)) << "not a dropship (pending)";
}

// MA 0x001a5030 MATurretAttackState::OnEnter and MA 0x001a5330 OnUpdate:
// the tracking restarts (acquired now, in range, the rest pitch to read,
// the first shot's delay to draw); a target out of range (pending: always)
// stops the aim at once and ends the attack once the Disengage Time
// (pending: 0 ms) has passed; without a target the attack ends.
TEST_F(G42States, TurretTrackingGivesUp) {
    TestUnit owner;
    TestUnit target;
    Brain brain(&owner);
    brain.fields.body = owner.physicsBody();
    brain.fields.timeMs = 1000;
    brain.fields.reacted = true;
    brain.fields.reactionTime = 3.0f;
    MATurretAttackState attack;
    attack.onEnter(&brain.root, &brain.root);
    EXPECT_TRUE(brain.fields.engaged);
    EXPECT_TRUE(brain.fields.inRange);
    EXPECT_TRUE(brain.fields.restPitchUnset);
    EXPECT_FALSE(brain.fields.aiming);
    EXPECT_FALSE(brain.fields.locked);
    EXPECT_EQ(brain.fields.acquiredAtMs, 1000u);
    EXPECT_EQ(brain.fields.lostAtMs, 0u);
    EXPECT_FALSE(brain.fields.reacted);
    EXPECT_EQ(brain.fields.reactionTime, 0.0f);

    brain.fields.target = &target;
    brain.fields.timeMs = 1100;
    attack.onUpdate(&brain.root, &brain.root);
    EXPECT_FALSE(brain.fields.restPitchUnset) << "read once the respond state settles";
    EXPECT_TRUE(brain.fields.engaged) << "lost this update: within the Disengage Time";
    EXPECT_FALSE(brain.fields.inRange);
    EXPECT_EQ(brain.fields.lostAtMs, 1100u);
    EXPECT_EQ(brain.fields.acquiredAtMs, 1100u);
    EXPECT_TRUE(attack.canRun(&brain.root)) << "the attack goes on";

    brain.fields.timeMs = 1101;
    attack.onUpdate(&brain.root, &brain.root);
    EXPECT_FALSE(brain.fields.engaged);
    EXPECT_FALSE(attack.canRun(&brain.root));

    brain.fields.engaged = true;
    brain.fields.target = nullptr;
    attack.onUpdate(&brain.root, &brain.root);
    EXPECT_FALSE(brain.fields.engaged);
}

// MA 0x001a5120 MATurretSpotlightState::OnEnter, MA 0x001a51d0 CanRun and
// MA 0x001a5190 OnExit: the tracking starts engaged and keeps the state
// runnable until it ends.
TEST_F(G42States, SpotlightEngagement) {
    TestUnit owner;
    Brain brain(&owner);
    brain.fields.timeMs = 42;
    MATurretSpotlightState spotlight;
    EXPECT_FALSE(spotlight.canRun(&brain.root));
    spotlight.onEnter(&brain.root, &brain.root);
    EXPECT_TRUE(brain.fields.engaged);
    EXPECT_EQ(brain.fields.acquiredAtMs, 42u);
    EXPECT_TRUE(spotlight.canRun(&brain.root));
    spotlight.onExit(&brain.root, &brain.root);
    EXPECT_FALSE(brain.fields.engaged);
    EXPECT_FALSE(spotlight.canRun(&brain.root));
}

// MA 0x001a64d0 MATankAttackState::OnUpdate: a target beyond the preferred
// range (pending: never within), with a clear way, makes the tank close in
// (mode 0); not facing the target (broadside), it heads for 0.7 of the
// preferred range from the target on its own side.
TEST_F(G42States, TankAttackClosesIn) {
    gameTimer().reset(0.0);
    gameTimer().step(0.5, 1.0);
    TestUnit owner;
    owner.setPreferredRange(50.0f);
    TestUnit target;
    target.setPosition({100.0f, 0.0f, 0.0f});
    Brain brain(&owner);
    brain.fields.body = owner.physicsBody();
    brain.fields.target = &target;
    MATankAttackState attack;
    attack.onEnter(&brain.root, &brain.root);
    attack.onUpdate(&brain.root, &brain.root);
    EXPECT_EQ(brain.fields.tankMode, 0);
    // From the target towards the tank, 50 * 0.7 = 35 (rounded to float).
    EXPECT_EQ(brain.fields.moveGoal, (Vec3{65.0f, 0.0f, 0.0f}));
}

// MA 0x001a83b0 MAVehicleDrivingState::CanRun: not before the time the
// brain holds (+0x1a4, game ms) has passed.
TEST_F(G42States, VehicleDrivingWaits) {
    TestUnit vehicle;
    Brain brain(&vehicle);
    MAVehicleDrivingState driving;
    gameTimer().reset(0.0);
    gameTimer().step(1.0, 1.0);
    ASSERT_GT(gameTimer().gameTimeMs(), 0u);
    brain.fields.fleeUntilMs = gameTimer().gameTimeMs();
    EXPECT_FALSE(driving.canRun(&brain.root));
    brain.fields.fleeUntilMs = gameTimer().gameTimeMs() - 1;
    EXPECT_TRUE(driving.canRun(&brain.root));
}

// MA 0x001a2d90 (UnpackVertex): the position always; the normal, the first
// and the second texture pair as the flags give them, in that order.
TEST_F(G42States, UnpackVertex) {
    const float packed[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
    UnpackedVertex v;
    unpackVertex(packed, 0x2u | 0x2000u, v);
    EXPECT_EQ(v.position, (Vec3{1, 2, 3}));
    EXPECT_EQ(v.normal, (Vec3{4, 5, 6}));
    EXPECT_EQ(v.uv0, (Vec2{7, 8}));
    EXPECT_EQ(v.uv1, (Vec2{9, 10}));
    UnpackedVertex w;
    unpackVertex(packed, 0x1000u, w);
    EXPECT_EQ(w.position, (Vec3{1, 2, 3}));
    EXPECT_EQ(w.normal, Vec3{});
    EXPECT_EQ(w.uv0, (Vec2{4, 5}));
    EXPECT_EQ(w.uv1, Vec2{});
}

// MA 0x00037d00 Vec3::RotateY (added for the flyer and tank states): out =
// (s*z + c*x, y, c*z - s*x) with Math::SinCos's rounded s and c; out may be
// in.
TEST_F(G42States, RotateY) {
    Vec3 v{1.0f, 2.0f, 0.0f};
    engine::vec3RotateY(v, static_cast<float>(std::numbers::pi / 2.0), v);
    float s = 0.0f;
    float c = 0.0f;
    math::sinCos(static_cast<float>(std::numbers::pi / 2.0), &s, &c);
    EXPECT_EQ(v.x, c);
    EXPECT_EQ(v.y, 2.0f);
    EXPECT_EQ(v.z, -s);
}
