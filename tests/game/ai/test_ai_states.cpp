// Unit G12: the 'Mech and infantry AI states (MA 0x0019bf20-0x001a1399;
// ai.md 2.1, 2.5; vtables.md 7.7; docs/parity/G12-ai-states-1.md) in unit
// E17's state machine, run by the real brains (unit G11) of real units
// without a scene, waypoints, roads or squads: their names, priorities and
// keys, the slots they fill, the transitions the machine makes on what they
// answer and the timers and brain fields they read and write.
#include "engine/ai/MoeAIStateMachine.h"
#include "engine/core/GameTimer.h"
#include "engine/scene/SceneNode.h"
#include "game/ai/MAMechAIBrain.h"
#include "game/ai/MAPersonAIBrain.h"
#include "game/ai/states/AIStateSupport.h"
#include "game/ai/states/MAMechStates.h"
#include "game/ai/states/MAPersonStates.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/mech/MAMech.h"
#include "game/units/MAPerson.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>

using namespace ma;
using namespace ma::engine;
using namespace ma::game;

namespace {

template <typename T>
T* add(MoeAIBrainRoot& brain, std::uint32_t key = 0) {
    auto state = std::make_unique<T>();
    T* raw = state.get();
    brain.addSubState(std::move(state), key);
    return raw;
}

// A unit of class Unit with a body and a scene node the test owns.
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

    SceneNode m_parentNode;
    SceneNode m_testNode;
};

// The classes registered (IsKindOf walks the registry's class infos).
class G12Brains : public ::testing::Test {
protected:
    void SetUp() override { registerAll(registry()); }
};

} // namespace

// The constructors (MA 0x0019c0b0, 0x0019bfd0, 0x0019c070, 0x0019c130,
// 0x0019fd00, 0x0019fd80, 0x0019fdd0, 0x0019fe70, 0x0019ff00, 0x001a02d0,
// 0x001a0ad0): MoeAIState's (unit E17) with the name, Patrol 2 for the 'Mech,
// the attacks 0, the rest MoeAIState's 1.
TEST(G12States, NamesAndPriorities) {
    const auto check = [](const MoeAIState& s, const char* name, std::int32_t priority) {
        EXPECT_EQ(s.m_name, name);
        EXPECT_EQ(s.m_priority, priority) << name;
        EXPECT_TRUE(s.m_done) << name;
        EXPECT_EQ(s.m_key, 0u) << name;
        EXPECT_FALSE(s.sequential()) << name;
    };
    check(MAMechPatrolState{}, "Mech Patrol", 2);
    check(MAMechDefendState{}, "Mech Defend", 1);
    check(MAMechFollowState{}, "Mech Follow", 1);
    check(MAMechAttackState{}, "Mech Attack", 0);
    check(MAPersonWalkingState{}, "Person Walking", 1);
    check(MAPersonFleeState{}, "Person Flee", 1);
    check(MAPersonPatrolState{}, "Person Patrol", 1);
    check(MAPersonDefendState{}, "Person Defend", 1);
    check(MAPersonFollowState{}, "Person Follow", 1);
    check(MAPersonAttackState{}, "Person Attack", 0);
    check(MAPersonBuildingAttackState{}, "Person BuildingAttack", 0);
}

// The attack states need a body (MAAIBrain +0x24) to run: without one they
// refuse (MA 0x0019c1e0, 0x001a0930, 0x0019ff90), and their updates stop
// after MoeAIState's (MA 0x0019c7a0, 0x001a0310, 0x001a0b50); so does the
// 'Mech's patrol (MA 0x0019bf70). The brains are not attached: no body.
TEST_F(G12Brains, AttacksNeedABody) {
    MAMechAIBrain mechBrain;
    MAPersonAIBrain personBrain;
    ASSERT_EQ(mechBrain.m_body, nullptr);
    MAMechAttackState mech;
    MAPersonAttackState person;
    MAPersonBuildingAttackState building;
    EXPECT_FALSE(mech.canRun(&mechBrain));
    EXPECT_FALSE(person.canRun(&personBrain));
    EXPECT_FALSE(building.canRun(&personBrain));
    mech.onUpdate(&mechBrain, &mechBrain);
    person.onUpdate(&personBrain, &personBrain);
    building.onUpdate(&personBrain, &personBrain);
    MAMechPatrolState patrol;
    patrol.onUpdate(&mechBrain, &mechBrain); // no body: only MoeAIState's think
    EXPECT_EQ(patrol.currentSubState(), nullptr);
}

// MA 0x001a0030: Walking runs once the flee time (MAPersonAIBrain +0x1a8,
// ms, unsigned) is below the game clock's milliseconds; MA 0x001a0100: Flee
// runs only on a threat (+0x1a4), a pending flee time or a danger point (no
// writer in retail: inactive).
TEST_F(G12Brains, WalkingAndFleeTimers) {
    MAPersonAIBrain brain;
    MAPersonWalkingState walking;
    MAPersonFleeState flee;
    gameTimer().reset(0.0);
    EXPECT_FALSE(walking.canRun(&brain)) << "0 < 0 fails at the start of a level";
    gameTimer().reset(2.5);
    EXPECT_TRUE(walking.canRun(&brain));
    brain.m_fleeUntilMs = 2500;
    EXPECT_FALSE(walking.canRun(&brain)) << "fleeing until now";
    brain.m_fleeUntilMs = 0;
    EXPECT_FALSE(ai_state::dangerPoints().active);
    EXPECT_FALSE(flee.canRun(&brain));

    ai_state::DangerPoints& danger = ai_state::dangerPoints();
    danger.active = true;
    danger.first = Vec3{100.0f, 0.0f, 0.0f};
    danger.second = Vec3{30.0f, 0.0f, 0.0f};
    EXPECT_FALSE(flee.canRun(&brain)) << "both more than 20 away";
    danger.first = Vec3{0.0f, 0.0f, 19.0f};
    EXPECT_TRUE(flee.canRun(&brain)) << "the first within 20";
    danger = ai_state::DangerPoints{};
    walking.m_priority = 3; // MoeAIState::CanRun: finished
    EXPECT_FALSE(walking.canRun(&brain));
}

// The machine (MA 0x0021c1b0 Think) on a person's brain (MA 0x0018c4e0 adds
// Walking and Flee): Flee cannot run, Walking can; Walking's OnEnter asks
// for the road (move mode 0, MA 0x0018bab0), already the brain's mode.
TEST_F(G12Brains, PersonBrainWalks) {
    gameTimer().reset(10.0);
    TestUnitOf<MAPerson> person;
    MAPersonAIBrain brain;
    ASSERT_TRUE(brain.attach(&person));
    brain.MoeAIBrainRoot::update(); // MA 0x0021b3a0: the machine's think
    ASSERT_NE(brain.currentSubState(), nullptr);
    EXPECT_EQ(brain.currentSubState()->m_name, "Person Walking");
    EXPECT_EQ(brain.m_moveMode, move_mode::RoadPath);
}

// The 'Mech's machine (MA 0x00189220 adds Patrol, Defend, Follow and
// Attack): Patrol's CanRun (MA 0x001a1460) is MoeAIState's, Defend and
// Follow have no orders, Attack no target: the patrol runs, and with no
// waypoint route (MA 0x0018bab0 mode 2) nor road (mode 0) to take the brain
// halts (mode 7).
TEST_F(G12Brains, MechBrainPatrols) {
    gameTimer().reset(10.0);
    TestUnitOf<MAMech> mech;
    MAMechAIBrain brain;
    ASSERT_TRUE(brain.attach(&mech));
    brain.MoeAIBrainRoot::update(); // MA 0x0021b3a0: the machine's think
    ASSERT_NE(brain.currentSubState(), nullptr);
    EXPECT_EQ(brain.currentSubState()->m_name, "Mech Patrol");
    EXPECT_FALSE(brain.m_defending);
    EXPECT_EQ(brain.m_moveMode, move_mode::Halted);
}

// Forcing a state by key (MA 0x0021b970) runs the slots each class fills:
// Defend's and Follow's OnEnter (MA 0x001a61a0, 0x001a6310) set the move
// mode (2 and 4; no waypoint route: halted) and take no orders without a
// squad; Follow's OnExit (MA 0x001a15f0) stops the following; Attack's
// OnEnter (MA 0x0019c170) goes to the move target (mode 4), resets the
// first shot's delay and sets the defensive device's clock 20 s ahead.
TEST_F(G12Brains, ForcedStatesEnterThroughTheirSlots) {
    gameTimer().reset(5.0);
    TestUnitOf<MAMech> mech;
    MAMechAIBrain brain;
    ASSERT_TRUE(brain.attach(&mech));
    add<MAMechPatrolState>(brain, 11);
    add<MAMechDefendState>(brain, 12);
    add<MAMechFollowState>(brain, 13);
    MAMechAttackState* attack = add<MAMechAttackState>(brain, 14);
    EXPECT_TRUE(brain.forceSubStateByKey(12, &brain));
    EXPECT_EQ(brain.m_moveMode, move_mode::Halted) << "no waypoint route";
    EXPECT_FALSE(brain.m_defending);
    EXPECT_TRUE(brain.forceSubStateByKey(13, &brain));
    EXPECT_EQ(brain.m_moveMode, move_mode::Point);
    brain.m_following = true;
    brain.m_reactionDone = true;
    brain.m_reactionTime = 3.0f;
    EXPECT_TRUE(brain.forceSubStateByKey(14, &brain));
    EXPECT_FALSE(brain.m_following) << "Follow's OnExit on the way out";
    EXPECT_EQ(brain.currentSubState(), attack);
    EXPECT_EQ(brain.m_moveMode, move_mode::Point);
    EXPECT_FALSE(brain.m_reactionDone);
    EXPECT_EQ(brain.m_reactionTime, 0.0f);
    EXPECT_EQ(brain.m_nextDefenseTime, 25.0f);
    EXPECT_TRUE(brain.forceSubStateByKey(11, &brain));
    EXPECT_EQ(brain.m_moveMode, move_mode::Halted) << "neither a route nor a road";
}
