#pragma once

// The flyers' AI states (unit G42; local/re/maps/ai.md 2.1, 2.2; vtables.md
// 7.7), which MAFlyerAIBrain (MA 0x0018ca70, unit G11) builds: patrol,
// defend, follow and attack, and the dropship's landing. Each is a
// MoeAIState of 0x34 bytes with ten slots: 0 the destructor, 5 OnEnter, 6
// OnUpdate, 7 OnExit, 9 CanRun; slots 1-4 and 8 are MoeAIState's. Where a
// class keeps slot 7 it is MA 0x0019fdc0 (unit G12's no-op copy of
// MoeAIState's), so OpenMA inherits MoeAIState's.
//
// The flyer flies where the brain's move goal (+0x104) and altitude (+0x1ac)
// put it; the states set both and call the brain's locomotion every update.
// Parity record: docs/parity/G42-ai-states-2.md.

#include "engine/ai/MoeAIStateMachine.h"

namespace ma::game {

// MAFlyerPatrolState (vtable 0x00312a40): the waypoint route at the unit's
// default height.
class MAFlyerPatrolState : public engine::MoeAIState {
public:
    // MA 0x001a13a0: "Flyer Patrol".
    MAFlyerPatrolState();
    // slot 0 MA 0x001a16b0 (scalar deleting), MA 0x001a13c0
    ~MAFlyerPatrolState() override;
    // slot 5 MA 0x001a13d0
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 6 MA 0x001a1410
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 9 MA 0x001a1460 MAPatrolStateCommon::CanRun
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// MAFlyerDefendState (vtable 0x00312a78): patrols near the entity its
// MADefend behaviour names.
class MAFlyerDefendState : public engine::MoeAIState {
public:
    // MA 0x001a1480: "Flyer Defend".
    MAFlyerDefendState();
    // slot 0 MA 0x001a16d0 (scalar deleting), MA 0x001a14a0
    ~MAFlyerDefendState() override;
    // slot 5 MA 0x001a14b0
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 6 MA 0x001a1550
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 9 MA 0x001a6290 MADefendStateCommon::CanRun
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// MAFlyerFollowState (vtable 0x00312ab0): keeps near the entity its MAFollow
// behaviour names.
class MAFlyerFollowState : public engine::MoeAIState {
public:
    // MA 0x001a15c0: "Flyer Follow".
    MAFlyerFollowState();
    // slot 0 MA 0x001a16f0 (scalar deleting), MA 0x001a15e0
    ~MAFlyerFollowState() override;
    // slot 5 MA 0x001a6310 MAFollowStateCommon::OnEnter
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 6 MA 0x001a29a0
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 7 MA 0x001a15f0 MAFollowStateCommon::OnExit
    void onExit(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 9 MA 0x001a63a0 MAFollowStateCommon::CanRun
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// MAFlyerAttackState (vtable 0x00312ae8): attack passes at the target.
class MAFlyerAttackState : public engine::MoeAIState {
public:
    // MA 0x001a1710: "Flyer Attack", priority 0.
    MAFlyerAttackState();
    // slot 0 MA 0x001a1730 (scalar deleting), MA 0x001a1610
    ~MAFlyerAttackState() override;
    // slot 5 MA 0x001a1620: MoeAIState's, then the direct move mode (4, 3).
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 6 MA 0x001a1750: see the definition.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 9 MA 0x001a2660: see the definition.
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// MAFlyerDropshipLandingState (vtable 0x00312b10): the dropship's landing;
// added by its brain when the flyer is a dropship.
class MAFlyerDropshipLandingState : public engine::MoeAIState {
public:
    // MA 0x001a1640: "Flyer Dropship Landing".
    MAFlyerDropshipLandingState();
    // slot 0 MA 0x001a2780 (scalar deleting), MA 0x001a1660
    ~MAFlyerDropshipLandingState() override;
    // slot 5 MA 0x001a27a0
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 6 MA 0x001a2800
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 9 MA 0x001a1670: MoeAIState's, a body, and the flyer a dropship
    // (+0x3cc).
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

} // namespace ma::game
