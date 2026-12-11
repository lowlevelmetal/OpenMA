#include "game/player/MechController.h"

#include "core/Math.h"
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
#include "game/hud/MAPlayerHUD.h"
#include "game/mech/MAMech.h"
#include "game/player/ControlMap.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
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
        if (MAMech* mech = asMech(m_vehicle)) {
            mech->setJumpJets(false); // slot 55, MA 0x000f0d60
            mech->clearAirInputs();   // slot 56, MA 0x000ef1a0
        }
    }
    CorporalController::deactivate();
}

// MA 0x00197ad0 MechController::OnJumpJets
void MechControllerBase::onJumpJets() {
    if (m_altMode || isTargetDead() || !dirty(action::JumpJets))
        return;
    if (MAMech* mech = asMech(m_vehicle))
        mech->setJumpJets(m_events[action::JumpJets].value != 0.0f); // slot 55
}

// --- MechController --------------------------------------------------------------------------

// MA 0x001847f0 MechController::MechController
MechController::MechController() = default;

// MA 0x00184850 (the destructor)
MechController::~MechController() = default;

// MA 0x00184920
void MechController::deactivate() {
    if (!isTargetDead()) {
        MAMech* mech = asMech(m_vehicle);
        // The torso (MAMech +0x23c when +0x4b0 is set; MA 0x00184860).
        if (mech != nullptr && mech->physicsBody() != nullptr && mech->hasTorso())
            mech->setBodyTurn(0.0f, true); // slot 53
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
        target = static_cast<float>(m_hud->inputScale() * static_cast<X87>(target)); // slot 17 MA 0x00185350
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
    MAMech* mech = asMech(m_vehicle);
    engine::MoePhysicsBody* body = asCorporal(m_vehicle)->physicsBody();
    if (body == nullptr || mech == nullptr || !mech->hasTorso() || body->steerToAngle())
        return;

    float throttle = 0.0f;
    float lateral = 0.0f;
    float twist = 0.0f;
    readSticks(throttle, lateral, twist);
    // OpenMA: the direct mouse aim's yaw (MouseAim.h) joins the twist where
    // it turns the aim, at that place's rate: the torso's standing or in the
    // air, the body's turn rate on the move. Unused (the turn locked), it is
    // dropped.
    takeDirectAim();
    const std::uint32_t dtMs = engine::gameTimer().frameDtMs();
    const float stickTwist = twist;
    if (dirty(action::JumpJets) && mech->isThrusting()) { // slot 57
        // In the air the sticks steer the jump.
        mech->setJumpThrottle(throttle); // slot 50
        mech->setAirLateral(lateral);    // slot 52
    }
    if (mech->isJumping()) { // slot 58
        twist = m_aim.twist(stickTwist, mech->torsoMaxSpeed(), dtMs);
        mech->setBodyTurn(twist, true); // slot 53
        body->state().yawRate = 0.0f;
        body->targetState().yawRate = 0.0f;
        const Vec3 input{lateral, 0.0f, throttle};
        mech->setMoveInput(MAMech::hasMoveInput(input)); // +0x52c, MA 0x000f0b40
        return;
    }
    mech->clearAirInputs(); // slot 56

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
    const auto current = static_cast<float>(math::wrapDegrees360(mech->torsoBody().state().heading));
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

    mech->setGroundThrottle(magnitude);          // slot 49
    const bool turnBlocked = mech->turnLocked(); // +0x8a6
    if (body->state().getSpeed() == 0.0 && body->targetState().getSpeed() == 0.0) {
        body->state().yawRate = 0.0f;
        body->targetState().yawRate = 0.0f;
        twist = m_aim.twist(stickTwist, mech->torsoMaxSpeed(), dtMs);
        mech->setBodyTurn(twist, true); // slot 53
        return;
    }
    if (turnBlocked)
        return;
    twist = m_aim.twist(stickTwist, mech->turnRate(), dtMs);
    if (wanted == current) {
        // The legs face the wanted heading: the twist turns the whole mech.
        body->setMaxRotationSpeed(mech->turnRate()); // +0x228
        const auto rate = static_cast<float>(static_cast<X87>(mech->turnRate()) * twist);
        body->state().yawRate = rate;
        body->targetState().yawRate = rate;
        mech->clearTorsoTurn(); // +0x2c0, +0x304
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
    mech->setTorsoAim(static_cast<float>(static_cast<X87>(mech->turnRate()) * twist), wanted); // slot 54
}

} // namespace ma::game
