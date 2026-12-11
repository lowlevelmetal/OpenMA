// Unit G42: the AI states of the flyers, turrets, tanks and vehicles and the
// shared patrol, defend and follow bodies (MA 0x001a13a0-0x001a2dfe,
// 0x001a4fe0-0x001a884f; local/re/maps/ai.md 2; docs/parity/G42-ai-states-2.md),
// run by the real brains (unit G11) of the real units (unit G10) without a
// scene, a terrain or a loadout. Each test names the original function whose
// rule it checks.
#include "core/Scalar.h"
#include "engine/ai/MoeAIStateMachine.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneNode.h"
#include "game/ai/MAFlyerAIBrain.h"
#include "game/ai/MATankAIBrain.h"
#include "game/ai/MATurretAIBrain.h"
#include "game/ai/MAVehicleAIBrain.h"
#include "game/ai/states/MAFlyerStates.h"
#include "game/ai/states/MAStateCommon.h"
#include "game/ai/states/MATankStates.h"
#include "game/ai/states/MATurretStates.h"
#include "game/ai/states/MAVehicleStates.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/mech/MAMover.h"
#include "game/units/MAFlyer.h"
#include "game/units/MATank.h"
#include "game/units/MATurret.h"

#include <gtest/gtest.h>

#include <memory>
#include <numbers>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::gameTimer;

namespace {

// A unit of class Unit with a body and a scene node the test owns (under a
// parent, as a unit's node is in a scene), its ranges settable.
template <class Unit>
struct TestUnitOf : Unit {
    TestUnitOf() {
        m_parentNode.addChild(&m_testNode);
        this->m_node = &m_testNode;
        this->createPhysicsBody();
    }
    ~TestUnitOf() override {
        this->m_node = nullptr;
        m_testNode.detach();
    }
    void setPreferredRange(float range) { this->m_preferredRange = range; }
    void setPosition(const Vec3& p) { this->physicsBody()->state().position = p; }

    engine::SceneNode m_parentNode;
    engine::SceneNode m_testNode;
};
using TestUnit = TestUnitOf<MAMover>;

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
    TestUnitOf<MATank> unit;
    MATankAIBrain brain;
    ASSERT_TRUE(brain.attach(&unit));
    MATankPatrolState patrol;
    EXPECT_TRUE(patrol.canRun(&brain));
    patrol.m_priority = 3;
    EXPECT_FALSE(patrol.canRun(&brain));
}

// MA 0x001a6290 MADefendStateCommon::CanRun and MA 0x001a63a0
// MAFollowStateCommon::CanRun: the brain must defend (follow) and its
// squad's behaviour be an MADefend (MAFollow); without a group neither runs.
// MA 0x001a15f0 MAFollowStateCommon::OnExit stops the following.
TEST_F(G42States, DefendAndFollowNeedOrders) {
    TestUnitOf<MATank> unit;
    MATankAIBrain brain;
    ASSERT_TRUE(brain.attach(&unit));
    MATankDefendState defend;
    MATankFollowState follow;
    EXPECT_FALSE(defend.canRun(&brain));
    EXPECT_FALSE(follow.canRun(&brain));
    brain.m_defending = true;
    brain.m_following = true;
    EXPECT_FALSE(defend.canRun(&brain)) << "no squad behaviour";
    EXPECT_FALSE(follow.canRun(&brain)) << "no squad behaviour";
    follow.onExit(&brain, &brain);
    EXPECT_FALSE(brain.m_following);
}

// MA 0x001a7c70 MATankFollowState::OnUpdate (ai_state::followUpdate): the
// followed entity gone, the brain stops following; there and seen (nothing
// in a scene blocks the line of fire), the last seen point is taken.
TEST_F(G42States, FollowLosesItsEntity) {
    engine::MoeEntityLibrary lib;
    TestUnitOf<MATank> owner;
    owner.setLibrary(&lib);
    TestUnit followed;
    followed.setLibrary(&lib);
    followed.setUid(lib.allocateUid());
    lib.registerUid(followed);
    followed.setPosition({30.0f, 0.0f, 0.0f});

    MATankAIBrain brain;
    ASSERT_TRUE(brain.attach(&owner));
    brain.m_following = true;
    brain.m_followUid = followed.uid();
    brain.m_followRadius = 10.0f;
    MATankFollowState state;
    state.onUpdate(&brain, &brain);
    EXPECT_TRUE(brain.m_following);
    EXPECT_EQ(brain.m_lastSeen, (Vec3{30.0f, 0.0f, 0.0f}));

    brain.m_followUid = followed.uid() + 1;
    state.onUpdate(&brain, &brain);
    EXPECT_FALSE(brain.m_following);
}

// MA 0x001a1750 MAFlyerAttackState::OnUpdate: after a pass (mode 0), out of
// the pass range (0.8 of the engage radius) a new pass starts: towards a point beyond the target,
// engage * 0.7 farther, level; in the same update the pass is under way
// (the pass and the start-to-target directions within 0.85), so the goal
// moves on to that far beyond the target.
TEST_F(G42States, FlyerAttackStartsAPass) {
    gameTimer().reset(0.0);
    gameTimer().step(0.5, 1.0);
    TestUnitOf<MAFlyer> owner;
    owner.setEngageRadius(50.0f);
    TestUnit target;
    target.setPosition({100.0f, 50.0f, 0.0f});
    MAFlyerAIBrain brain;
    ASSERT_TRUE(brain.attach(&owner));
    brain.m_target = &target;
    EXPECT_EQ(brain.m_attackMode, 3) << "MA 0x0018ca70: a new brain circles first";
    brain.m_attackMode = 0; // as after a pass

    MAFlyerAttackState attack;
    attack.onUpdate(&brain, &brain);
    EXPECT_EQ(brain.m_attackMode, 1);
    EXPECT_EQ(brain.m_passStart, Vec3{});
    EXPECT_EQ(brain.m_passTarget, (Vec3{100.0f, 50.0f, 0.0f}));
    EXPECT_EQ(brain.m_modeTime, static_cast<float>(gameTimer().gameTime()));
    // |level(T - O)| + 50 * 0.7 = 135 beyond the target along +x.
    EXPECT_EQ(brain.m_moveTarget, (Vec3{235.0f, 50.0f, 0.0f}));
    EXPECT_TRUE(brain.m_wasSlow) << "standing still is slow enough to fire";
    EXPECT_EQ(brain.m_slowSinceTime, static_cast<float>(gameTimer().gameTime()));
}

// MA 0x001a2660 MAFlyerAttackState::CanRun: never without a body or a
// target, never while following, and not with the target beyond the engage
// radius; within it, and with a weapon group to fire (none here), it would.
TEST_F(G42States, FlyerAttackCanRun) {
    TestUnitOf<MAFlyer> owner;
    owner.setEngageRadius(50.0f);
    TestUnit target;
    target.setPosition({100.0f, 0.0f, 0.0f});
    MAFlyerAIBrain brain;
    ASSERT_TRUE(brain.attach(&owner));
    MAFlyerAttackState attack;
    engine::MoePhysicsBody* body = brain.m_body;
    brain.m_body = nullptr;
    EXPECT_FALSE(attack.canRun(&brain)) << "no body";
    brain.m_body = body;
    EXPECT_FALSE(attack.canRun(&brain)) << "no target";
    brain.m_target = &target;
    EXPECT_FALSE(attack.canRun(&brain)) << "beyond the engage radius";
    target.setPosition({10.0f, 0.0f, 0.0f});
    EXPECT_FALSE(attack.canRun(&brain)) << "no weapon group";
    brain.m_following = true;
    EXPECT_FALSE(attack.canRun(&brain));
}

// MA 0x001a27a0 MAFlyerDropshipLandingState::OnEnter: no route or road to
// take (no waypoints, no path database), the dropship holds where it is.
TEST_F(G42States, DropshipHoldsWhereItIs) {
    TestUnitOf<MAFlyer> owner;
    owner.setPosition({5.0f, 6.0f, 7.0f});
    MAFlyerAIBrain brain;
    ASSERT_TRUE(brain.attach(&owner));
    MAFlyerDropshipLandingState landing;
    landing.onEnter(&brain, &brain);
    EXPECT_EQ(brain.m_moveTarget, (Vec3{5.0f, 6.0f, 7.0f}));
    EXPECT_FALSE(landing.canRun(&brain)) << "not a dropship (MAFlyer +0x3cc)";
}

// MA 0x001a5030 MATurretAttackState::OnEnter and MA 0x001a5330 OnUpdate:
// the tracking restarts (acquired now, in range, the rest pitch to read,
// the first shot's delay to draw); a target beyond the turret's radius
// stops the aim at once and ends the attack once the Disengage Time
// (MATurret's 1000 ms) has passed; without a target the attack ends.
TEST_F(G42States, TurretTrackingGivesUp) {
    TestUnitOf<MATurret> owner;
    TestUnit target;
    target.setPosition({100.0f, 0.0f, 0.0f}); // beyond the Turret Radius (0)
    MATurretAIBrain brain;
    ASSERT_TRUE(brain.attach(&owner));
    brain.m_refreshTimeMs = 1000;
    brain.m_reactionDone = true;
    brain.m_reactionTime = 3.0f;
    MATurretAttackState attack;
    attack.onEnter(&brain, &brain);
    EXPECT_TRUE(brain.m_engaged);
    EXPECT_TRUE(brain.m_inRange);
    EXPECT_TRUE(brain.m_restPitchUnset);
    EXPECT_FALSE(brain.m_aiming);
    EXPECT_FALSE(brain.m_locked);
    EXPECT_EQ(brain.m_acquiredAtMs, 1000u);
    EXPECT_EQ(brain.m_lostAtMs, 0u);
    EXPECT_FALSE(brain.m_reactionDone);
    EXPECT_EQ(brain.m_reactionTime, 0.0f);

    brain.m_target = &target;
    brain.m_refreshTimeMs = 1100;
    attack.onUpdate(&brain, &brain);
    EXPECT_FALSE(brain.m_restPitchUnset) << "read once the respond state settles";
    EXPECT_TRUE(brain.m_engaged) << "lost this update: within the Disengage Time";
    EXPECT_FALSE(brain.m_inRange);
    EXPECT_EQ(brain.m_lostAtMs, 1100u);
    EXPECT_EQ(brain.m_acquiredAtMs, 1100u);
    EXPECT_TRUE(attack.canRun(&brain)) << "the attack goes on";

    brain.m_refreshTimeMs = 2100;
    attack.onUpdate(&brain, &brain);
    EXPECT_TRUE(brain.m_engaged) << "exactly the Disengage Time is not past it";
    brain.m_refreshTimeMs = 2101;
    attack.onUpdate(&brain, &brain);
    EXPECT_FALSE(brain.m_engaged);
    EXPECT_FALSE(attack.canRun(&brain));

    brain.m_engaged = true;
    brain.m_target = nullptr;
    attack.onUpdate(&brain, &brain);
    EXPECT_FALSE(brain.m_engaged);
}

// MA 0x001a5120 MATurretSpotlightState::OnEnter, MA 0x001a51d0 CanRun and
// MA 0x001a5190 OnExit: the tracking starts engaged and keeps the state
// runnable until it ends.
TEST_F(G42States, SpotlightEngagement) {
    TestUnitOf<MATurret> owner;
    MATurretAIBrain brain;
    ASSERT_TRUE(brain.attach(&owner));
    brain.m_refreshTimeMs = 42;
    MATurretSpotlightState spotlight;
    EXPECT_FALSE(spotlight.canRun(&brain));
    spotlight.onEnter(&brain, &brain);
    EXPECT_TRUE(brain.m_engaged);
    EXPECT_EQ(brain.m_acquiredAtMs, 42u);
    EXPECT_TRUE(spotlight.canRun(&brain));
    spotlight.onExit(&brain, &brain);
    EXPECT_FALSE(brain.m_engaged);
    EXPECT_FALSE(spotlight.canRun(&brain));
}

// MA 0x001a64d0 MATankAttackState::OnUpdate: a target beyond the preferred
// range, with a clear way, makes the tank close in (mode 0); not facing the
// target (broadside), it heads for 0.7 of the preferred range from the
// target on its own side.
TEST_F(G42States, TankAttackClosesIn) {
    gameTimer().reset(0.0);
    gameTimer().step(0.5, 1.0);
    TestUnitOf<MATank> owner;
    owner.setPreferredRange(50.0f);
    TestUnit target;
    target.setPosition({100.0f, 0.0f, 0.0f});
    MATankAIBrain brain;
    ASSERT_TRUE(brain.attach(&owner));
    brain.m_target = &target;
    MATankAttackState attack;
    attack.onEnter(&brain, &brain);
    attack.onUpdate(&brain, &brain);
    EXPECT_EQ(brain.m_attackMode, 0);
    // From the target towards the tank, 50 * 0.7 = 35 (rounded to float).
    EXPECT_EQ(brain.m_moveTarget, (Vec3{65.0f, 0.0f, 0.0f}));
}

// MA 0x001a83b0 MAVehicleDrivingState::CanRun: not before the time the
// brain holds (+0x1a4, game ms) has passed.
TEST_F(G42States, VehicleDrivingWaits) {
    TestUnit vehicle;
    MAVehicleAIBrain brain;
    ASSERT_TRUE(brain.attach(&vehicle));
    MAVehicleDrivingState driving;
    gameTimer().reset(0.0);
    gameTimer().step(1.0, 1.0);
    ASSERT_GT(gameTimer().gameTimeMs(), 0u);
    brain.m_fleeUntilMs = gameTimer().gameTimeMs();
    EXPECT_FALSE(driving.canRun(&brain));
    brain.m_fleeUntilMs = gameTimer().gameTimeMs() - 1;
    EXPECT_TRUE(driving.canRun(&brain));
}
