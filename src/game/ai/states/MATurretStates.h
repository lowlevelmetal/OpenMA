#pragma once

// The turrets' AI states (unit G42; local/re/maps/ai.md 2.1, 2.4; vtables.md
// 7.7), which MATurretAIBrain (MA 0x00190650, unit G11) builds: patrol and
// attack, or for a turret with a spotlight, the spotlight's sweep and its
// tracking. A turret (MATurret, unit G10) turns on two embedded bodies: the
// turret's (+0x398, yaw) and the barrel's (+0x610, pitch). Slots as for every
// MoeAIState (vtables.md 7.7); where a class keeps slot 5 or 7 it is MA
// 0x0019fdb0 or 0x0019fdc0 (unit G12's copies of MoeAIState's), so OpenMA
// inherits MoeAIState's.
//
// Attack and spotlight share the tracking: the target must stay within the
// Engagement Radius for the Targeting Time before the turret aims (it gives
// up after the Disengage Time out of range); it turns the turret towards the
// target while the target is within half the Turret Arc and pitches the
// barrel at it (within Min and Max Pitch), and locks on once the barrel
// faces the target. Parity record: docs/parity/G42-ai-states-2.md.

#include "engine/ai/MoeAIStateMachine.h"

namespace ma::game {

// MATurretPatrolState (vtable 0x00312b90).
class MATurretPatrolState : public engine::MoeAIState {
public:
    // MA 0x001a4fe0: "Turret Patrol".
    MATurretPatrolState();
    // slot 0 MA 0x001a52d0 (scalar deleting), MA 0x001a5000
    ~MATurretPatrolState() override;
    // slot 6 MA 0x001a5010: a jump to MoeAIState's (MA 0x0021c280).
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 9 MA 0x001a1460 MAPatrolStateCommon::CanRun
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// MATurretAttackState (vtable 0x00312bc8).
class MATurretAttackState : public engine::MoeAIState {
public:
    // MA 0x001a52f0: "Turret Attack", priority 0.
    MATurretAttackState();
    // slot 0 MA 0x001a5310 (scalar deleting), MA 0x001a5020
    ~MATurretAttackState() override;
    // slot 5 MA 0x001a5030: the turret's respond state 1 (raised); the
    // tracking restarted (acquired now, in range, the rest pitch to read,
    // the first-shot delay to draw).
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 6 MA 0x001a5330: see the definition.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 7 MA 0x001a50a0: disengaged; respond state 2 (lowered); the
    // turret turned back to 0; a barrel with a node no longer steered.
    void onExit(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 9 MA 0x001a5a20: a visible target within the Engagement Radius,
    // or the attack still going on.
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// MATurretSpotlightState (vtable 0x00312bf0): the spotlight tracks a target.
class MATurretSpotlightState : public engine::MoeAIState {
public:
    // MA 0x001a5ac0: "Turret Spotlight", priority 0.
    MATurretSpotlightState();
    // slot 0 MA 0x001a5ae0 (scalar deleting), MA 0x001a5110
    ~MATurretSpotlightState() override;
    // slot 5 MA 0x001a5120: the tracking restarted; the barrel steered.
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 6 MA 0x001a5b00: see the definition.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 7 MA 0x001a5190: disengaged; the turret turned back to 0.
    void onExit(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 9 MA 0x001a51d0: a target within the Engagement Radius, or the
    // tracking still going on.
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// MATurretSpotlightPatrolState (vtable 0x00312c18): the spotlight sweeps.
class MATurretSpotlightPatrolState : public engine::MoeAIState {
public:
    // MA 0x001a5240: "Turret Spotlight Patrol".
    MATurretSpotlightPatrolState();
    // slot 0 MA 0x001a6010 (scalar deleting), MA 0x001a5260
    ~MATurretSpotlightPatrolState() override;
    // slot 5 MA 0x001a6030: the barrel's pitch kept within Min and Max
    // Pitch; the barrel steered, the turret not.
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 6 MA 0x001a5270: the turret turns at its full rate.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 7 MA 0x001a52a0: the turret steered again.
    void onExit(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 9 MA 0x001a1460 MAPatrolStateCommon::CanRun
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

} // namespace ma::game
