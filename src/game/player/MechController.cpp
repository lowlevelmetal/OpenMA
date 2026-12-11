#include "game/player/MechController.h"

#include "core/Scalar.h"
#include "core/Transform.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntity.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/VectorOps.h"
#include "engine/scene/SceneNode.h"
#include "game/camera/MACamera.h"
#include "game/camera/MACameraNode.h"
#include "game/entity/MACorporal.h"
#include "game/player/ControlMap.h"
#include "game/player/G03Pending.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
namespace pending = g03_pending;
namespace action = input_action;

namespace {

// MA 0x002f6cc0: degrees per radian as the game stores it (57.295776f).
constexpr float kDegreesPerRadian = 57.2957763671875f;
// MA 0x0034da64 and 0x0034da60 (data words nothing writes): the smallest
// heading change that turns the legs, and the change that turns them at
// full rate.
constexpr float kMinHeadingChange = 3.0f;
constexpr float kFullTurnChange = 20.0f;
// MA 0x002fd040: the legs' turn rate, degrees per second.
constexpr float kLegsTurnRate = 720.0f;

} // namespace

// --- MechControllerBase ---------------------------------------------------------------------

// MA 0x00197a10 (named maybe_MechControllerBase::MechControllerBase)
MechControllerBase::MechControllerBase() = default;

// MA 0x00197a30 (the destructor)
MechControllerBase::~MechControllerBase() = default;

// MA 0x00197a80 (named maybe_MechController::Bind)
void MechControllerBase::bind(MoeEntity* camera, MoeEntity* vehicle, MAPlayerHUD* hud) {
    if (vehicle != nullptr && !vehicle->isKindOf(classId("MAMech"))) {
        MoverController::bind(camera, nullptr, nullptr);
        return;
    }
    MoverController::bind(camera, vehicle, hud);
}

// MA 0x00197b40
const char* MechControllerBase::behaviourName() const {
    return "Default 'Mech Behavior";
}

// MA 0x00197a40 (named MechController::Deactivate)
void MechControllerBase::deactivate() {
    if (!isTargetDead()) {
        pending::MAMech_setJumpJets(m_vehicle, false);
        pending::MAMech_slot56(m_vehicle);
    }
    CorporalController::deactivate();
}

// MA 0x00197ad0 MechController::OnJumpJets
void MechControllerBase::onJumpJets() {
    if (m_altMode || isTargetDead() || !dirty(action::JumpJets))
        return;
    pending::MAMech_setJumpJets(m_vehicle, m_events[action::JumpJets].value != 0.0f);
}

// --- MechController --------------------------------------------------------------------------

// MA 0x001847f0 MechController::MechController
MechController::MechController() = default;

// MA 0x00184850 (the destructor)
MechController::~MechController() = default;

// MA 0x00184920
void MechController::deactivate() {
    if (!isTargetDead()) {
        const MACorporal* mech = asCorporal(m_vehicle);
        // The legs (MAMech +0x23c when +0x4b0 is set; MA 0x00184860).
        if (mech->physicsBody() != nullptr && pending::MAMech_hasLegs(m_vehicle))
            pending::MAMech_setBodyTurn(m_vehicle, 0.0f, 1);
    }
    MechControllerBase::deactivate();
}

// MA 0x00184970 MechController::ReadSticks
void MechController::readSticks(float& throttle, float& lateral, float& twist) {
    throttle = dirty(action::Throttle) ? m_events[action::Throttle].value : 0.0f;
    lateral = dirty(action::Lateral) ? m_events[action::Lateral].value : 0.0f;
    float target = dirty(action::Twist) ? m_events[action::Twist].value : 0.0f;
    twist = target;
    if (!g_skipTwistCurve)
        target = applyStickCurve(target, kTwistCurve);
    if (m_hud != nullptr)
        target = static_cast<float>(pending::MAPlayerHUD_inputScale(m_hud) * static_cast<X87>(target));
    if (target == 0.0f) {
        twist = 0.0f;
        m_smoothedTwist = twist;
        return;
    }
    twist = static_cast<X87>(target) * m_smoothedTwist < 0.0 ? 0.0f : m_smoothedTwist;
    if (!(twist == target)) {
        const auto magnitude = static_cast<float>(math::abs(target));
        if (math::abs(twist) > static_cast<X87>(magnitude)) {
            twist = target;
            m_smoothedTwist = target;
            return;
        }
        const X87 change = static_cast<X87>(target) - static_cast<X87>(twist);
        const X87 next = engine::gameTimer().frameDt() * static_cast<X87>(kTwistCurve.rate) * change +
                         static_cast<X87>(twist);
        twist = static_cast<float>(next);
        // Unlike the pitch's, the test uses the value before it was stored.
        if ((static_cast<X87>(target) - next) * change <= 0.0)
            twist = target;
    }
    m_smoothedTwist = twist;
}

// MA 0x00184b60 MechController::UpdateMovement
void MechController::onFrameEnd() {
    if (m_altMode || isTargetDead() || m_camera == nullptr)
        return;
    // The camera's render node (+0x9c). OpenMA: none for a camera that is no MACamera.
    const MACamera* cameraEntity = asMACamera(m_camera);
    engine::SceneNode* cameraNode = cameraEntity != nullptr ? cameraEntity->renderNode() : nullptr;
    if (cameraNode == nullptr)
        return;
    engine::MoePhysicsBody* body = asCorporal(m_vehicle)->physicsBody();
    if (body == nullptr || !pending::MAMech_hasLegs(m_vehicle) || body->steerToAngle())
        return;

    float throttle = 0.0f;
    float lateral = 0.0f;
    float twist = 0.0f;
    readSticks(throttle, lateral, twist);
    if (dirty(action::JumpJets) && pending::MAMech_slot57(m_vehicle)) {
        // In the air the sticks steer the jump.
        pending::MAMech_setJumpThrottle(m_vehicle, throttle);
        pending::MAMech_setAirLateralInput(m_vehicle, lateral);
    }
    if (pending::MAMech_slot58(m_vehicle)) {
        pending::MAMech_setBodyTurn(m_vehicle, twist, 1);
        body->state().yawRate = 0.0f;
        body->targetState().yawRate = 0.0f;
        const Vec3 input{lateral, 0.0f, throttle};
        pending::MAMech_setMoveInput(m_vehicle, pending::MAMech_hasMoveInput(m_vehicle, input));
        return;
    }
    pending::MAMech_slot56(m_vehicle);

    // Camera-relative movement: the stick's direction, in the frame of the
    // camera's up vector, as a heading in degrees.
    const Vec3 stick{-lateral, 0.0f, throttle};
    const auto magnitude = static_cast<float>(engine::vec3Length(stick));
    Transform camera = cameraNode->rotation(); // MA 0x0011d5f0, the copy
    Vec3 cameraDir;
    Vec3 cameraUp;
    camera.getDirectionUp(&cameraDir, &cameraUp);
    Transform frame;
    frame.setDirectionUp(stick, cameraUp);
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    frame.getEuler(&yaw, &pitch, &roll);
    const auto current = static_cast<float>(math::wrapDegrees360(pending::MAMech_legsHeading(m_vehicle)));
    auto wanted = static_cast<float>(math::wrapDegrees360(
        static_cast<float>(static_cast<X87>(yaw) * static_cast<X87>(kDegreesPerRadian))));
    const auto wanted180 = static_cast<float>(math::wrapDegrees180(wanted));
    const auto change = static_cast<float>(math::abs(static_cast<float>(math::wrapDegrees180(
        static_cast<float>(static_cast<X87>(wanted180) - math::wrapDegrees180(m_heading))))));

    if (magnitude == 0.0f || change < kMinHeadingChange) {
        wanted = m_heading; // too small a change keeps the heading
    } else {
        const X87 factor = static_cast<X87>(change) / static_cast<X87>(kFullTurnChange);
        m_heading = wanted;
        if (1.0 < factor)
            m_turnFactor = 1.0f;
        else if (factor < 0.0)
            m_turnFactor = 0.0f;
        else
            m_turnFactor = static_cast<float>(factor);
    }

    pending::MAMech_setThrottle(m_vehicle, magnitude);
    const bool turnBlocked = pending::MAMech_turnBlocked(m_vehicle);
    if (body->state().getSpeed() == 0.0 && body->targetState().getSpeed() == 0.0) {
        body->state().yawRate = 0.0f;
        body->targetState().yawRate = 0.0f;
        pending::MAMech_setBodyTurn(m_vehicle, twist, 1);
        return;
    }
    if (turnBlocked)
        return;
    if (wanted == current) {
        // The legs face the wanted heading: the twist turns the whole mech.
        body->setMaxRotationSpeed(pending::MAMech_turnRate(m_vehicle));
        const auto rate = static_cast<float>(static_cast<X87>(pending::MAMech_turnRate(m_vehicle)) * twist);
        body->state().yawRate = rate;
        body->targetState().yawRate = rate;
        pending::MAMech_clearTurnAims(m_vehicle);
        return;
    }
    const float sign =
        math::wrapDegrees180(static_cast<float>(static_cast<X87>(wanted) - static_cast<X87>(current))) > 0.0
            ? -1.0f
            : 1.0f;
    body->setMaxRotationSpeed(kLegsTurnRate);
    const auto rate = static_cast<float>(static_cast<X87>(kLegsTurnRate) * static_cast<X87>(m_turnFactor) *
                                         static_cast<X87>(sign));
    body->state().yawRate = rate;
    body->targetState().yawRate = rate;
    pending::MAMech_setTorsoAim(
        m_vehicle, static_cast<float>(static_cast<X87>(pending::MAMech_turnRate(m_vehicle)) * twist), wanted);
}

} // namespace ma::game
