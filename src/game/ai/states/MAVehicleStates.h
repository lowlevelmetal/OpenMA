#pragma once

// The civilian vehicles' AI states (unit G42; local/re/maps/ai.md 2.1;
// vtables.md 7.7), which MAVehicleAIBrain (MA 0x00190e90, unit G11) builds:
// driving the roads and following. The brain drives its vehicle (brain
// +0x194). Slots as for every MoeAIState (vtables.md 7.7); slot 7, where a
// class keeps it, is MA 0x0019fdc0 (unit G12's no-op copy of MoeAIState's).
// Parity record: docs/parity/G42-ai-states-2.md.

#include "engine/ai/MoeAIStateMachine.h"

namespace ma::game {

// MAVehicleDrivingState (vtable 0x00312d70).
class MAVehicleDrivingState : public engine::MoeAIState {
public:
    // MA 0x001a80c0: "Vehicle Driving".
    MAVehicleDrivingState();
    // slot 0 MA 0x001a81c0 (scalar deleting), MA 0x001a80e0
    ~MAVehicleDrivingState() override;
    // slot 5 MA 0x001a60e0 MAGroundVehicleStateCommon::OnEnter
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 6 MA 0x001a81e0: see the definition.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 9 MA 0x001a83b0: MoeAIState's, and not fleeing (the brain's
    // +0x1a4 before the game time in ms).
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

// MAVehicleFollowState (vtable 0x00312da8).
class MAVehicleFollowState : public engine::MoeAIState {
public:
    // MA 0x001a80f0: "Vehicle Follow".
    MAVehicleFollowState();
    // slot 0 MA 0x001a83e0 (scalar deleting), MA 0x001a8110
    ~MAVehicleFollowState() override;
    // slot 5 MA 0x001a8120: MAFollowStateCommon::OnEnter's (MA 0x001a6310)
    // with the followed entity looked up through the vehicle.
    void onEnter(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 6 MA 0x001a8400: ai_state::followUpdate with the vehicle, on the
    // ground.
    void onUpdate(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 7 MA 0x001a15f0 MAFollowStateCommon::OnExit
    void onExit(engine::MoeAIStateMachine* machine, engine::MoeAIBrainRoot* brain) override;
    // slot 9 MA 0x001a63a0 MAFollowStateCommon::CanRun
    bool canRun(engine::MoeAIBrainRoot* brain) override;
};

} // namespace ma::game
