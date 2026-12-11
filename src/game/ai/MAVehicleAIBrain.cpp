#include "game/ai/MAVehicleAIBrain.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/moe/MoeEntity.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/ai/AIClassIds.h"
#include "game/ai/AIStates.h"
#include "game/ai/states/MAVehicleStates.h"
#include "game/weapons/MAWpnGrp.h"

namespace ma::game {

using engine::MoeEntity;
namespace ids = ai_class_ids;

// MA 0x00190e90 MAVehicleAIBrain::MAVehicleAIBrain
MAVehicleAIBrain::MAVehicleAIBrain() {
    addState(*this, std::make_unique<MAVehicleDrivingState>(), 0);
    addState(*this, std::make_unique<MAVehicleFollowState>(), ids::MAFollow());
}

// MA 0x00190fe0 (scalar deleting), MA 0x00190e30
MAVehicleAIBrain::~MAVehicleAIBrain() = default;

// MA 0x00190e40 (unnamed; OpenMA: Attach). The original asks
// IsKindOf(MAVehicle) and ignores the answer.
bool MAVehicleAIBrain::attach(MoeEntity* owner) {
    if (!MAAIBrain::attach(owner)) // MA 0x00189fa0
        return false;
    m_vehicle = owner;
    return true;
}

// MA 0x00190e80
void MAVehicleAIBrain::refresh() {
    refreshTarget();
}

// MA 0x00191000 (unnamed; OpenMA: MoveTo; ftol): arrived within 5;
// otherwise the body's target heading toward the point (rate scale 1), and
// the throttle (30, 60 to run, or the speed's percent of the maximum), a
// third of it while the heading is more than 45 degrees off, truncated
// (_ftol2) and clamped by the body. Answers false until it arrives.
bool MAVehicleAIBrain::moveTo(const Vec3& point, bool run, bool /*face*/, float speed, bool /*jump*/) {
    if (!MAAIBrain::moveTo(point, run, false, 0.0f, false)) // MA 0x0018a8f0
        return false;
    const Vec3& at = m_body->state().position;
    if (MAWpnGrp::withinRangeXZ(at, point, 5.0f)) // MA 0x00114120
        return true;
    const Vec3 direction{static_cast<float>(static_cast<X87>(point.x) - at.x), 0.0f,
                         static_cast<float>(static_cast<X87>(point.z) - at.z)};
    m_body->setTargetFromDirection(0, direction, true, 1.0f); // MA 0x002183e0
    const float turn = static_cast<float>(
        MAWpnGrp::angleDifference(m_body->targetState().heading, m_body->state().heading)); // MA 0x00114070
    float throttle;
    if (speed == 0.0f)
        throttle = run ? 60.0f : 30.0f;
    else
        throttle = static_cast<float>((static_cast<X87>(speed) / m_body->maxSpeed()) * 100.0f);
    X87 percent = throttle;
    if (math::abs(turn) > 90.0f)                            // MA 0x002fb20c
        percent = static_cast<X87>(throttle) * 0.33333334f; // MA 0x002eea64
    else if (math::abs(turn) > 45.0f)                       // MA 0x00311a5c
        percent = static_cast<X87>(throttle) * 0.33333334f;
    m_body->setThrottlePercent(ftol32(percent), true); // MA 0x001d0a50, 0x00217690
    return false;
}

} // namespace ma::game
