#pragma once

// The 'Mech's AI states (unit G12; local/re/maps/ai.md 2.1, 2.5, 2.6;
// vtables.md 7.7): Patrol, Defend, Follow and Attack, which MAMechAIBrain's
// constructor (MA 0x00189220, unit G11) adds with the behaviour class ids of
// MAPatrol, MADefend and MAFollow and no key for Attack. Each is a
// MoeAIState (unit E17, 0x34 bytes, vtables of 10 slots); the slots a state
// does not override are MoeAIState's (1-4, 8: SetSubStateByIndex,
// SetSubState, Think, SelectBestSubState, the machine forward) or shared
// bodies: slot 7 OnExit is MA 0x0019fdc0 (a jump to the shared `ret 8`,
// MoeAIState's no-op) except Follow's, and the Patrol/Defend/Follow slots
// the 'Mech shares with the other units' states are unit G42's
// (MAPatrolStateCommon, MADefendStateCommon, MAFollowStateCommon).
//
// A state's slots get the machine that runs it and the brain at the top,
// always an MAAIBrain (unit G11); the brain's fields are reached through
// g12_pending until that unit lands. Parity record:
// docs/parity/G12-ai-states-1.md.

#include "engine/ai/MoeAIStateMachine.h"

namespace ma::game {

// "Mech Patrol" (vtable 0x003127c4), priority 2.
class MAMechPatrolState : public engine::MoeAIState {
public:
    // MA 0x0019c0b0 MAMechPatrolState::MAMechPatrolState
    MAMechPatrolState();
    // Slot 0: MA 0x0019c0d0 (scalar deleting), MA 0x0019bf20 (the body:
    // MoeAIState's).
    ~MAMechPatrolState() override;

    // Slot 5, MA 0x0019bf30 MAMechPatrolState::OnEnter: MoeAIState's, the
    // leash dropped (+0xa0), then the waypoint route (move mode 2), else the
    // road (mode 0).
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 6, MA 0x0019bf70 MAMechPatrolState::OnUpdate: MoeAIState's; with a
    // body, the torso back to centre and the brain's locomotion.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 9, MA 0x001a1460 MAPatrolStateCommon::CanRun (unit G42).
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// "Mech Defend" (vtable 0x003127ec), priority 1.
class MAMechDefendState : public engine::MoeAIState {
public:
    // MA 0x0019bfd0 MAMechDefendState::MAMechDefendState
    MAMechDefendState();
    // Slot 0: MA 0x0019c0f0 (scalar deleting), MA 0x0019bff0 (the body).
    ~MAMechDefendState() override;

    // Slot 5, MA 0x001a61a0 MADefendStateCommon::OnEnter (unit G42).
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 6, MA 0x0019c000 MAMechDefendState::OnUpdate: MoeAIState's; with a
    // body, the torso back to centre, the leash dropped when the defended
    // entity is gone, and the brain's locomotion.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 9, MA 0x001a6290 MADefendStateCommon::CanRun (unit G42).
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// "Mech Follow" (vtable 0x00312820), priority 1.
class MAMechFollowState : public engine::MoeAIState {
public:
    // MA 0x0019c070 MAMechFollowState::MAMechFollowState
    MAMechFollowState();
    // Slot 0: MA 0x0019c110 (scalar deleting), MA 0x0019c090 (the body).
    ~MAMechFollowState() override;

    // Slot 5, MA 0x001a6310 MAFollowStateCommon::OnEnter (unit G42).
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 6, MA 0x0019c300 MAMechFollowState::OnUpdate: see the definition.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 7, MA 0x001a15f0 MAFollowStateCommon::OnExit (unit G42).
    void onExit(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 9, MA 0x001a63a0 MAFollowStateCommon::CanRun (unit G42).
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// "Mech Attack" (vtable 0x00312854), priority 0: the 'Mech's fight
// (ai.md 2.5).
class MAMechAttackState : public engine::MoeAIState {
public:
    // The tactical modes OnUpdate chooses (MAMechAIBrain +0x1b4; 6 after the
    // brain's construction).
    enum Mode : std::int32_t {
        Engage = 0,     // close to 0.7 x the preferred range
        Strafe = 1,     // side-step square to the target, flipping sides
        Reposition = 2, // break away from a target that is too close
        Hold = 3,       // stay
        Approach = 4,   // no line of fire: path or head for the last sighting
        JumpInPlace = 5,
    };

    // MA 0x0019c130 MAMechAttackState::MAMechAttackState
    MAMechAttackState();
    // Slot 0: MA 0x0019c150 (scalar deleting), MA 0x0019c0a0 (the body).
    ~MAMechAttackState() override;

    // Slot 5, MA 0x0019c170 MAMechAttackState::OnEnter
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 6, MA 0x0019c7a0 MAMechAttackState::OnUpdate
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // Slot 9, MA 0x0019c1e0 MAMechAttackState::CanRun
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

} // namespace ma::game
