#pragma once

// The slot bodies several AI states share (local/re/maps/ai.md 2.1, 2.6;
// vtables.md 7.7): one original function in the vtables of several state
// classes, written once here and called by each class's override. Unit G42
// ports them; the Mech and Person states of unit G12 use them too:
//
//   MAPatrolStateCommon::CanRun (slot 9 of the six Patrol states),
//   MADefendStateCommon::OnEnter / CanRun (slots 5 and 9 of the Defend
//     states; the Flyer's has its own OnEnter),
//   MAFollowStateCommon::OnEnter / OnExit / CanRun (slots 5, 7 and 9 of the
//     Follow states; the Vehicle's has its own OnEnter),
//   MAGroundVehicleStateCommon::OnEnter (slot 5 of Tank Patrol and Vehicle
//     Driving).
//
// The behaviour a squad follows is its MAAIGroup's active behaviour (brain
// +0x174, group +0x9c, unit G13): MADefend gives the entity to defend and the
// leash's radius, MAFollow the entity to follow and the radius to keep.
// Parity record: docs/parity/G42-ai-states-2.md.

#include "core/Math.h"

#include <cstdint>

namespace ma::engine {
class MoeAIBrainRoot;
class MoeAIState;
class MoeAIStateMachine;
class MoeEntity;
} // namespace ma::engine

namespace ma::game {

class MAMover;

struct MAPatrolStateCommon {
    // MA 0x001a1460 MAPatrolStateCommon::CanRun: MoeAIState's.
    static bool canRun(engine::MoeAIState& state, engine::MoeAIBrainRoot* brain);
};

struct MADefendStateCommon {
    // MA 0x001a61a0 MADefendStateCommon::OnEnter: MoeAIState's, the patrol
    // move mode (2, 3), then takeOrders().
    static void onEnter(engine::MoeAIState& state, engine::MoeAIStateMachine* machine,
                        engine::MoeAIBrainRoot* brain);
    // MA 0x001a6290 MADefendStateCommon::CanRun: MoeAIState's, then the brain
    // defending (+0xa0) under an MADefend behaviour.
    static bool canRun(engine::MoeAIState& state, engine::MoeAIBrainRoot* brain);
    // The tail of MA 0x001a61a0 (and of MA 0x001a14b0, the Flyer's OnEnter):
    // under an MADefend behaviour whose entity exists, the brain defends it
    // (+0xa0 set, +0xa4 its UID, +0xa8 the radius). The entity is looked up
    // through `unit`'s library (the brain's owner).
    static void takeOrders(engine::MoeAIBrainRoot* brain, engine::MoeEntity* unit);
};

struct MAFollowStateCommon {
    // MA 0x001a6310 MAFollowStateCommon::OnEnter: MoeAIState's, the direct
    // move mode (4, 3), then takeOrders().
    static void onEnter(engine::MoeAIState& state, engine::MoeAIStateMachine* machine,
                        engine::MoeAIBrainRoot* brain);
    // MA 0x001a15f0 MAFollowStateCommon::OnExit: the brain stops following
    // (+0x110 cleared), then MoeAIState's (nothing).
    static void onExit(engine::MoeAIState& state, engine::MoeAIStateMachine* machine,
                       engine::MoeAIBrainRoot* brain);
    // MA 0x001a63a0 MAFollowStateCommon::CanRun: MoeAIState's, then the brain
    // following (+0x110) under an MAFollow behaviour.
    static bool canRun(engine::MoeAIState& state, engine::MoeAIBrainRoot* brain);
    // The tail of MA 0x001a6310 (and of MA 0x001a8120, the Vehicle's
    // OnEnter): under an MAFollow behaviour whose entity exists, the brain
    // follows it (+0x110 set, +0x114 its UID, +0x118 the radius). The entity
    // is looked up through `unit`'s library (the owner; the Vehicle's: its
    // vehicle, brain +0x194).
    static void takeOrders(engine::MoeAIBrainRoot* brain, engine::MoeEntity* unit);
};

struct MAGroundVehicleStateCommon {
    // MA 0x001a60e0 MAGroundVehicleStateCommon::OnEnter: MoeAIState's, then
    // the patrol move mode (2, 3), else the road mode (0, 1).
    static void onEnter(engine::MoeAIState& state, engine::MoeAIStateMachine* machine,
                        engine::MoeAIBrainRoot* brain);
};

namespace ai_state {

// The brain's owner (MoeAIBrainRoot +0x20) as the unit it is; null when it
// has none or it is no mover.
MAMover* owner(engine::MoeAIBrainRoot* brain);
// owner->library->FindByUID(uid, true) (MA 0x0006bf50), as the states look
// entities up: through the library of `unit` (MoeEntity +0x68). Null without
// a library.
engine::MoeEntity* findByUid(engine::MoeEntity* unit, std::uint32_t uid);

// The body of the Follow states' OnUpdate after MoeAIState's and the body
// check (MA 0x001a29a0 Flyer, 0x001a7c70 Tank, 0x001a8400 Vehicle): `unit`
// keeps within the brain's follow radius of the followed entity. Seen from
// 8 above (a line of fire, flags 2) and, for a ground unit (`ground`), with
// a clear way and an allowed zone, it moves straight: to 0.6 of the radius
// from the followed entity on its own side when outside the radius, else
// to where it is. Unseen, it keeps a path it is on (move mode 1), else it
// computes one on the mech map (nodes within 30, 2 ms) or makes for where
// it last saw the entity (when more than 5 away) or 0.6 of the radius from
// it. It runs at the followed entity's speed (0 below 5), at full speed
// (100) when the squared distance exceeds the squared radius by more than
// 10000, or when unseen or blocked.
void followUpdate(engine::MoeAIBrainRoot* brain, MAMover* unit, bool ground);

// MA 0x00387e90 (a byte), 0x00387e9c and 0x00387ea8 (two points): places
// civilians (MAPersonFleeState::CanRun MA 0x001a0100, unit G12) and vehicles
// (MAVehicleDrivingState::OnUpdate) keep 20 away from while the byte is
// set. No writer is known (the analysis finds only these two readers), so in
// the original they stay zero and the flight never happens.
struct DangerPoints {
    bool active = false;
    Vec3 first;  // 0x00387e9c
    Vec3 second; // 0x00387ea8
};
DangerPoints& dangerPoints();

} // namespace ai_state

} // namespace ma::game
