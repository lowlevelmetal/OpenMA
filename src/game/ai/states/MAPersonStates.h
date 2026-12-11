#pragma once

// The infantry's AI states (unit G12; local/re/maps/ai.md 2.1): Walking and
// Flee for every person, Patrol, Defend, Follow, Attack and BuildingAttack
// for soldiers, which MAPersonAIBrain (MA 0x0018c4e0, MA 0x0018c770, unit
// G11) adds. MoeAIStates (unit E17) like the 'Mech's (MAMechStates.h): slot
// 7 is MoeAIState's no-op (MA 0x0019fdc0) except Follow's, and Flee's slot 5
// is MoeAIState's (MA 0x0019fdb0 jumps to it). Parity record:
// docs/parity/G12-ai-states-1.md.

#include "engine/ai/MoeAIStateMachine.h"

namespace ma::game {

// "Person Walking" (vtable 0x003128b4), priority 1.
class MAPersonWalkingState : public engine::MoeAIState {
public:
    // MA 0x0019fd00 MAPersonWalkingState::MAPersonWalkingState
    MAPersonWalkingState();
    // Slot 0: MA 0x001a0010 (scalar deleting), MA 0x0019fd20 (the body).
    ~MAPersonWalkingState() override;
    // Slot 5, MA 0x0019fd30: MoeAIState's, then the road (move mode 0, 2).
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 6, MA 0x0019fd50: MoeAIState's, then the brain's locomotion.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 9, MA 0x001a0030: MoeAIState's, and the flee time (ms) is past.
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// "Person Flee" (vtable 0x003128ec), priority 1.
class MAPersonFleeState : public engine::MoeAIState {
public:
    // MA 0x0019fd80 MAPersonFleeState::MAPersonFleeState
    MAPersonFleeState();
    // Slot 0: MA 0x001a0060 (scalar deleting), MA 0x0019fda0 (the body).
    ~MAPersonFleeState() override;
    // Slot 5 is MA 0x0019fdb0, a jump to MoeAIState::OnEnter: not overridden.
    // Slot 6, MA 0x001a0080: run straight away from the flee point at full
    // throttle.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 9, MA 0x001a0100: still fleeing; or a threat within 100 (10 s);
    // or within 20 of a danger point (5 s).
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// "Person Patrol" (vtable 0x00312920), priority 1.
class MAPersonPatrolState : public engine::MoeAIState {
public:
    // MA 0x0019fdd0 MAPersonPatrolState::MAPersonPatrolState
    MAPersonPatrolState();
    // Slot 0: MA 0x001a0270 (scalar deleting), MA 0x0019fdf0 (the body).
    ~MAPersonPatrolState() override;
    // Slot 5, MA 0x0019fe00: MoeAIState's, the waypoint route (move mode 2)
    // else the road (0).
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 6, MA 0x0019fe30: MoeAIState's; with a body and the corporal's
    // flag 0x20000 clear, the brain's locomotion.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 9, MA 0x001a1460 MAPatrolStateCommon::CanRun (unit G42).
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// "Person Defend" (vtable 0x00312958), priority 1.
class MAPersonDefendState : public engine::MoeAIState {
public:
    // MA 0x0019fe70 MAPersonDefendState::MAPersonDefendState
    MAPersonDefendState();
    // Slot 0: MA 0x001a0290 (scalar deleting), MA 0x0019fe90 (the body).
    ~MAPersonDefendState() override;
    // Slot 5, MA 0x001a61a0 MADefendStateCommon::OnEnter (unit G42).
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 6, MA 0x0019fea0: MoeAIState's; with a body, the leash dropped
    // when the defended entity is gone, and the brain's locomotion.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 9, MA 0x001a6290 MADefendStateCommon::CanRun (unit G42).
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// "Person Follow" (vtable 0x00312990), priority 1.
class MAPersonFollowState : public engine::MoeAIState {
public:
    // MA 0x0019ff00 MAPersonFollowState::MAPersonFollowState
    MAPersonFollowState();
    // Slot 0: MA 0x001a02b0 (scalar deleting), MA 0x0019ff20 (the body).
    ~MAPersonFollowState() override;
    // Slot 5, MA 0x001a6310 MAFollowStateCommon::OnEnter (unit G42).
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 6, MA 0x001a0f50: the 'Mech's follow without the torso.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 7, MA 0x001a15f0 MAFollowStateCommon::OnExit (unit G42).
    void onExit(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 9, MA 0x001a63a0 MAFollowStateCommon::CanRun (unit G42).
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// "Person Attack" (vtable 0x003129c8), priority 0.
class MAPersonAttackState : public engine::MoeAIState {
public:
    // MA 0x001a02d0 MAPersonAttackState::MAPersonAttackState
    MAPersonAttackState();
    // Slot 0: MA 0x001a02f0 (scalar deleting), MA 0x0019ff30 (the body).
    ~MAPersonAttackState() override;
    // Slot 5, MA 0x0019ff40: MoeAIState's, an aim spread of 0-3 shots, move
    // mode 4.
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 6, MA 0x001a0310: see the definition.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 9, MA 0x001a0930: see the definition.
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// "Person BuildingAttack" (vtable 0x003129f0), priority 0: a soldier inside
// a building (the corporal's flag 0x20000) firing from it.
class MAPersonBuildingAttackState : public engine::MoeAIState {
public:
    // MA 0x001a0ad0 MAPersonBuildingAttackState::MAPersonBuildingAttackState
    MAPersonBuildingAttackState();
    // Slot 0: MA 0x001a0af0 (scalar deleting), MA 0x0019ff80 (the body).
    ~MAPersonBuildingAttackState() override;
    // Slot 5, MA 0x001a0b10: MoeAIState's, an aim spread of 0-3 shots, the
    // heading to turn about kept, move mode 7.
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 6, MA 0x001a0b50: see the definition.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 9, MA 0x0019ff90: MoeAIState's, a body, the flag 0x20000, and a
    // target within the Engagement Radius.
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

} // namespace ma::game
