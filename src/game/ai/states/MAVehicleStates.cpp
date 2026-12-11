#include "game/ai/states/MAVehicleStates.h"

#include "core/Math.h"
#include "engine/ai/MoePath.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "game/ai/MAAIBrain.h"
#include "game/ai/MAVehicleAIBrain.h"
#include "game/ai/states/MAStateCommon.h"
#include "game/mech/MAMover.h"
#include "game/weapons/MAWpnGrp.h"

namespace ma::game {

using engine::MoeAIBrainRoot;
using engine::MoeAIState;
using engine::MoeAIStateMachine;
using engine::MoeEntity;

namespace {

float f(X87 v) {
    return static_cast<float>(v);
}

constexpr float kQueueDistance = 20.0f; // push 0x41a00000
constexpr float kQueueArc = 45.0f;      // push 0x42340000
constexpr float kDangerRadius = 20.0f;  // MA 0x002e9aa8

Vec3 difference(const Vec3& a, const Vec3& b) {
    return Vec3{f(X87(a.x) - b.x), f(X87(a.y) - b.y), f(X87(a.z) - b.z)};
}

} // namespace

// --- MAVehicleDrivingState ---------------------------------------------------------------------

// MA 0x001a80c0 MAVehicleDrivingState::MAVehicleDrivingState
MAVehicleDrivingState::MAVehicleDrivingState() : MoeAIState("Vehicle Driving") {}

// MA 0x001a81c0 MAVehicleDrivingState::`scalar deleting destructor'
// MA 0x001a80e0 MAVehicleDrivingState::~MAVehicleDrivingState
MAVehicleDrivingState::~MAVehicleDrivingState() = default;

// MA 0x001a60e0 MAGroundVehicleStateCommon::OnEnter
void MAVehicleDrivingState::onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MAGroundVehicleStateCommon::onEnter(*this, machine, brain);
}

// MA 0x001a81e0 MAVehicleDrivingState::OnUpdate: while the vehicle steers,
// a vehicle it is after (its brain's target) within 20 ahead (45 degrees)
// stops it; one within 20 elsewhere is a point to drive away from (+0x198),
// as are the danger points within 20; otherwise the locomotion drives it.
void MAVehicleDrivingState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    MAVehicleAIBrain& b = *static_cast<MAVehicleAIBrain*>(brain);
    if (b.m_body == nullptr || !b.m_body->steerToAngle()) // +0x25c
        return;
    MACorporal* other = asCorporal(b.m_target);
    MACorporal* vehicle = asCorporal(b.m_vehicle);
    if (other != nullptr && other->isKindOf(engine::classId("MAVehicle"))) {
        if (MAWpnGrp::inRange(other, vehicle, kQueueDistance, false)) {
            if (MAWpnGrp::inArc(other, vehicle, kQueueArc)) {
                b.m_body->setThrottlePercent(0, true);
                return;
            }
            if (engine::MoePhysicsBody* body = other->physicsBody();
                body != nullptr) // OpenMA: the original reads it without asking
                b.m_fleeFrom = body->state().position;
            return;
        }
        const ai_state::DangerPoints& danger = ai_state::dangerPoints(); // 0x00387e90
        if (danger.active) {
            const Vec3& at = b.m_body->state().position;
            const float toSecond = f(engine::vec3Length(difference(danger.second, at)));
            const X87 toFirst = engine::vec3Length(difference(danger.first, at));
            if (toSecond <= kDangerRadius) {
                b.m_fleeFrom = danger.second;
                return;
            }
            if (toFirst <= kDangerRadius) {
                b.m_fleeFrom = danger.first;
                return;
            }
        }
    }
    static_cast<MAAIBrain*>(brain)->applyLocomotion(false, false, 0.0f);
}

// MA 0x001a83b0 MAVehicleDrivingState::CanRun
bool MAVehicleDrivingState::canRun(MoeAIBrainRoot* brain) {
    if (!MoeAIState::canRun(brain))
        return false;
    return static_cast<MAVehicleAIBrain*>(brain)->m_fleeUntilMs <
           engine::gameTimer().gameTimeMs(); // 0x364608
}

// --- MAVehicleFollowState ----------------------------------------------------------------------

// MA 0x001a80f0 MAVehicleFollowState::MAVehicleFollowState
MAVehicleFollowState::MAVehicleFollowState() : MoeAIState("Vehicle Follow") {}

// MA 0x001a83e0 MAVehicleFollowState::`scalar deleting destructor'
// MA 0x001a8110 MAVehicleFollowState::~MAVehicleFollowState
MAVehicleFollowState::~MAVehicleFollowState() = default;

// MA 0x001a8120 MAVehicleFollowState::OnEnter
void MAVehicleFollowState::onEnter(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onEnter(machine, brain);
    static_cast<MAAIBrain*>(brain)->setMoveMode(4, 3);
    MAFollowStateCommon::takeOrders(brain, static_cast<MAVehicleAIBrain*>(brain)->m_vehicle);
}

// MA 0x001a8400 MAVehicleFollowState::OnUpdate
void MAVehicleFollowState::onUpdate(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MoeAIState::onUpdate(machine, brain);
    MAVehicleAIBrain& b = *static_cast<MAVehicleAIBrain*>(brain);
    MAMover* vehicle = asMover(b.m_vehicle);
    if (b.m_body == nullptr || vehicle == nullptr) // OpenMA: also without a vehicle
        return;
    // The original asks IsKindOf(MAVehicle) (MA 0x0006d630) and drops the
    // answer.
    (void)vehicle->isKindOf(engine::classId("MAVehicle"));
    ai_state::followUpdate(brain, vehicle, true);
}

// MA 0x001a15f0 MAFollowStateCommon::OnExit
void MAVehicleFollowState::onExit(MoeAIStateMachine* machine, MoeAIBrainRoot* brain) {
    MAFollowStateCommon::onExit(*this, machine, brain);
}

// MA 0x001a63a0 MAFollowStateCommon::CanRun
bool MAVehicleFollowState::canRun(MoeAIBrainRoot* brain) {
    return MAFollowStateCommon::canRun(*this, brain);
}

} // namespace ma::game
