#pragma once

// The tanks' AI states (unit G42; local/re/maps/ai.md 2.1, 2.4; vtables.md
// 7.7), which MATankAIBrain (MA 0x00190940, unit G11) builds: patrol,
// defend, follow and attack. A tank (MATank, unit G10) aims a turret
// (embedded body +0x3b0) and a barrel (+0x62c) on its hull. Slots as for
// every MoeAIState (vtables.md 7.7); slot 7, where a class keeps it, is MA
// 0x0019fdc0 (unit G12's no-op copy of MoeAIState's).
// Parity record: docs/parity/G42-ai-states-2.md.

#include "engine/ai/MoeAIStateMachine.h"

namespace ma::game {

// MATankPatrolState (vtable 0x00312c7c).
class MATankPatrolState : public engine::MoeAIState {
public:
    // MA 0x001a60b0: "Tank Patrol".
    MATankPatrolState();
    // slot 0 MA 0x001a6430 (scalar deleting), MA 0x001a60d0
    ~MATankPatrolState() override;
    // slot 5 MA 0x001a60e0 MAGroundVehicleStateCommon::OnEnter
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 6 MA 0x001a6110: the turret straightened, then the locomotion.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 9 MA 0x001a1460 MAPatrolStateCommon::CanRun
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// MATankDefendState (vtable 0x00312cb0).
class MATankDefendState : public engine::MoeAIState {
public:
    // MA 0x001a6170: "Tank Defend".
    MATankDefendState();
    // slot 0 MA 0x001a6450 (scalar deleting), MA 0x001a6190
    ~MATankDefendState() override;
    // slot 5 MA 0x001a61a0 MADefendStateCommon::OnEnter
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 6 MA 0x001a6230: the defence ends when the defended entity is
    // gone; the locomotion.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 9 MA 0x001a6290 MADefendStateCommon::CanRun
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// MATankFollowState (vtable 0x00312ce4).
class MATankFollowState : public engine::MoeAIState {
public:
    // MA 0x001a62e0: "Tank Follow".
    MATankFollowState();
    // slot 0 MA 0x001a6470 (scalar deleting), MA 0x001a6300
    ~MATankFollowState() override;
    // slot 5 MA 0x001a6310 MAFollowStateCommon::OnEnter
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 6 MA 0x001a7c70: ai_state::followUpdate with the owner, on the
    // ground.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 7 MA 0x001a15f0 MAFollowStateCommon::OnExit
    void onExit(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 9 MA 0x001a63a0 MAFollowStateCommon::CanRun
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// MATankAttackState (vtable 0x00312d18).
class MATankAttackState : public engine::MoeAIState {
public:
    // MA 0x001a6490: "Tank Attack", priority 0.
    MATankAttackState();
    // slot 0 MA 0x001a64b0 (scalar deleting), MA 0x001a63f0
    ~MATankAttackState() override;
    // slot 5 MA 0x001a6400: MoeAIState's, the direct move mode (4, 3), the
    // first-shot delay to draw again.
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 6 MA 0x001a64d0: see the definition.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 9 MA 0x001a7b50: MAFlyerAttackState::CanRun's rule (MA
    // 0x001a2660) with the engage radius measured in full, not horizontally.
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

} // namespace ma::game
