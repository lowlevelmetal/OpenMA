// Unit G12: the 'Mech and infantry AI states (MA 0x0019bf20-0x001a1399;
// ai.md 2.1, 2.5; vtables.md 7.7; docs/parity/G12-ai-states-1.md) in unit
// E17's state machine. The brain is a plain MoeAIBrainRoot here: its
// MAAIBrain fields (unit G11) are pending stubs that answer neutral values
// (no body, no target), so these tests check what the states do on their
// own: their names, priorities and keys, the slots they fill, the
// transitions the machine makes on what they answer, the timers they read,
// and the pending calls they make.
#include "core/Pending.h"
#include "engine/ai/MoeAIStateMachine.h"
#include "engine/core/GameTimer.h"
#include "game/ai/states/AIStateSupport.h"
#include "game/ai/states/MAMechStates.h"
#include "game/ai/states/MAPersonStates.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>

using namespace ma;
using namespace ma::engine;
using namespace ma::game;

namespace {

template <typename T> T* add(MoeAIBrainRoot& brain, std::uint32_t key = 0) {
    auto state = std::make_unique<T>();
    T* raw = state.get();
    brain.addSubState(std::move(state), key);
    return raw;
}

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
// after MoeAIState's (MA 0x0019c7a0, 0x001a0310, 0x001a0b50).
TEST(G12States, AttacksNeedABody) {
    MoeAIBrainRoot brain;
    MAMechAttackState mech;
    MAPersonAttackState person;
    MAPersonBuildingAttackState building;
    EXPECT_FALSE(mech.canRun(&brain));
    EXPECT_FALSE(person.canRun(&brain));
    EXPECT_FALSE(building.canRun(&brain));
    EXPECT_TRUE(pending::wasReported(0x0018a230)) << "the brain's body is MAAIBrain's (G11)";
    mech.onUpdate(&brain, &brain);
    person.onUpdate(&brain, &brain);
    building.onUpdate(&brain, &brain);
    MAMechPatrolState patrol;
    patrol.onUpdate(&brain, &brain); // no body: only MoeAIState's think
    EXPECT_EQ(patrol.currentSubState(), nullptr);
}

// MA 0x001a0030: Walking runs once the flee time (ms, unsigned) is below the
// game clock's milliseconds; MA 0x001a0100: Flee runs only on a threat, a
// pending flee time or a danger point (no writer in retail: inactive).
TEST(G12States, WalkingAndFleeTimers) {
    MoeAIBrainRoot brain;
    MAPersonWalkingState walking;
    MAPersonFleeState flee;
    gameTimer().reset(0.0);
    EXPECT_FALSE(walking.canRun(&brain)) << "0 < 0 fails at the start of a level";
    gameTimer().reset(2.5);
    EXPECT_TRUE(walking.canRun(&brain));
    EXPECT_FALSE(ai_state::dangerPoints().active);
    EXPECT_FALSE(flee.canRun(&brain));

    ai_state::DangerPoints& danger = ai_state::dangerPoints();
    danger.active = true;
    danger.first = Vec3{100.0f, 0.0f, 0.0f};
    danger.second = Vec3{30.0f, 0.0f, 0.0f};
    EXPECT_FALSE(flee.canRun(&brain)) << "both more than 20 away";
    danger.first = Vec3{0.0f, 0.0f, 19.0f};
    EXPECT_TRUE(flee.canRun(&brain)) << "the first within 20";
    EXPECT_TRUE(pending::wasReported(0x0018c4e0));
    danger = ai_state::DangerPoints{};
    walking.m_priority = 3; // MoeAIState::CanRun: finished
    EXPECT_FALSE(walking.canRun(&brain));
}

// The machine (MA 0x0021c1b0 Think) on a person brain: Flee cannot run,
// Walking can; Walking's OnEnter asks for the road (move mode 0) and its
// update for the brain's locomotion, both pending in unit G11.
TEST(G12States, PersonBrainWalks) {
    gameTimer().reset(10.0);
    MoeAIBrainRoot brain;
    MAPersonWalkingState* walking = add<MAPersonWalkingState>(brain);
    add<MAPersonFleeState>(brain);
    brain.update();
    EXPECT_EQ(brain.currentSubState(), walking);
    EXPECT_TRUE(pending::wasReported(0x0018bab0)) << "SetMoveMode";
    EXPECT_TRUE(pending::wasReported(0x0018bba0)) << "ApplyLocomotion";
}

// The 'Mech's machine: Patrol's CanRun is unit G42's shared body (pending,
// false), Attack needs a body: nothing runs.
TEST(G12States, MechBrainIdleWithoutItsUnits) {
    MoeAIBrainRoot brain;
    add<MAMechPatrolState>(brain);
    add<MAMechDefendState>(brain);
    add<MAMechFollowState>(brain);
    add<MAMechAttackState>(brain);
    brain.update();
    EXPECT_EQ(brain.currentSubState(), nullptr);
    EXPECT_TRUE(pending::wasReported(0x001a1460));
    EXPECT_TRUE(pending::wasReported(0x001a6290));
    EXPECT_TRUE(pending::wasReported(0x001a63a0));
}

// Forcing a state by key (MA 0x0021b970) runs the slots each class fills:
// Defend's and Follow's OnEnter are unit G42's; Attack's OnEnter (MA
// 0x0019c170) sets the move mode and the defensive device's clock; Patrol's
// (MA 0x0019bf30) asks for the waypoint route and then the road.
TEST(G12States, ForcedStatesEnterThroughTheirSlots) {
    gameTimer().reset(5.0);
    MoeAIBrainRoot brain;
    add<MAMechPatrolState>(brain, 11);
    add<MAMechDefendState>(brain, 12);
    add<MAMechFollowState>(brain, 13);
    MAMechAttackState* attack = add<MAMechAttackState>(brain, 14);
    EXPECT_TRUE(brain.forceSubStateByKey(12, &brain));
    EXPECT_TRUE(pending::wasReported(0x001a61a0));
    EXPECT_TRUE(brain.forceSubStateByKey(13, &brain));
    EXPECT_TRUE(pending::wasReported(0x001a6310));
    EXPECT_TRUE(brain.forceSubStateByKey(14, &brain));
    EXPECT_TRUE(pending::wasReported(0x001a15f0)) << "Follow's OnExit on the way out";
    EXPECT_EQ(brain.currentSubState(), attack);
    EXPECT_TRUE(brain.forceSubStateByKey(11, &brain));
    EXPECT_TRUE(pending::wasReported(0x0018bab0));
}
