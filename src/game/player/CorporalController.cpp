#include "game/player/CorporalController.h"

#include "core/Math.h"
#include "core/Scalar.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntity.h"
#include "game/camera/MACameraThird.h"
#include "game/entity/MACorporal.h"
#include "game/frontend/PlayerProfile.h"
#include "game/hud/MAPlayerHUD.h"
#include "game/mech/MAMover.h"
#include "game/player/ControlMap.h"
#include "game/player/MAPlayer.h"
#include "game/units/MAFlyer.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
namespace action = input_action;

bool g_skipPitchCurve = false; // 0x00389410
bool g_skipTwistCurve = false; // 0x00389411

// The curve as MA 0x00184420 and MA 0x00184970 compute it inline.
float applyStickCurve(float v, const StickCurve& curve) {
    const X87 sign = v < 0.0f ? -1.0 : 1.0;
    X87 over = static_cast<X87>(v) * sign - static_cast<X87>(curve.knee);
    if (over < 0.0)
        over = 0.0;
    const X87 signedOver = over * sign;
    const X87 squared = static_cast<X87>(v) * static_cast<X87>(v) * static_cast<X87>(curve.a);
    const X87 overSquared = signedOver * signedOver * static_cast<X87>(curve.b);
    auto out = static_cast<float>((squared + overSquared) * sign);
    if (out < -1.0f)
        out = -1.0f;
    else if (out > 1.0f)
        out = 1.0f;
    return out;
}

// --- CorporalController ---------------------------------------------------------------------

// MA 0x001840b0 (named VehicleController::VehicleController)
CorporalController::CorporalController() = default;

// MA 0x00184130 (the destructor)
CorporalController::~CorporalController() = default;

// MA 0x00184370
const char* CorporalController::behaviourName() const {
    return "Default Corporal Behavior";
}

// MA 0x00184350 (named VehicleController::IsTargetDead)
bool CorporalController::isTargetDead() const {
    const MACorporal* corporal = asCorporal(m_vehicle);
    // OpenMA: a vehicle that is not an MACorporal (a stand-in) reads as dead.
    return corporal == nullptr || corporal->hitPoints() < 1;
}

// MA 0x00184150 (named VehicleController::Deactivate)
void CorporalController::deactivate() {
    if (!isTargetDead())
        asCorporal(m_vehicle)->releaseTriggers();
    m_aim.clear(); // OpenMA: the direct mouse aim waits no longer
    PlayerController::deactivate();
}

// MA 0x00184420 (named VehicleController::OnLookPitch)
void CorporalController::onLookPitch() {
    if (m_camera == nullptr || m_altMode || !dirty(action::LookPitch) ||
        !m_camera->isKindOf(classId("MACameraThird")))
        return;
    float target = m_events[action::LookPitch].value;
    if (isTargetDead() && m_owner != nullptr) {
        // A dead player's view tips to the profile's "up".
        const bool invert =
            m_owner->localIndex() == 0 ? profiles::slot(0).invertY() : profiles::slot(1).invertY();
        target = invert ? 1.0f : -1.0f;
    }
    if (!g_skipPitchCurve)
        target = applyStickCurve(target, kPitchCurve);
    if (m_hud != nullptr)
        target = static_cast<float>(m_hud->inputScale() * static_cast<X87>(target)); // slot 17 MA 0x00185350

    float current = 0.0f;
    if (!(target == 0.0f)) {
        current = static_cast<X87>(target) * m_smoothedPitch < 0.0 ? 0.0f : m_smoothedPitch;
        if (!(current == target)) {
            const auto magnitude = static_cast<float>(math::abs(target));
            if (math::abs(current) > static_cast<X87>(magnitude)) {
                current = target; // a smaller magnitude takes effect at once
            } else {
                const X87 change = static_cast<X87>(target) - static_cast<X87>(current);
                current = static_cast<float>(engine::gameTimer().frameDt() *
                                                 static_cast<X87>(kPitchCurve.rate) * change +
                                             static_cast<X87>(current));
                // Passing the target (or reaching it) snaps to it.
                if ((static_cast<X87>(target) - static_cast<X87>(current)) * change <= 0.0)
                    current = target;
            }
        }
    }
    m_smoothedPitch = current;
    if (!m_invertY)
        current = static_cast<float>(static_cast<X87>(current) * -1.0);
    auto* camera = static_cast<MACameraThird*>(m_camera);
    // OpenMA: the direct mouse aim's pitch (MouseAim.h), at most a full
    // deflection with the stick's; none for a dead player, whose view tips.
    takeDirectAim();
    if (!isTargetDead())
        current = m_aim.pitch(current, camera->pitchRate(), engine::gameTimer().frameDt());
    camera->addUserPitch(current); // MA 0x000e2f80
    if (camera->userPitch() >= camera->maxPitch())
        m_aim.reachedPitchLimit(1);
    else if (camera->userPitch() <= camera->minPitch())
        m_aim.reachedPitchLimit(-1);
}

void CorporalController::takeDirectAim() {
    m_aim.take(m_owner, m_invertY, m_hud != nullptr ? m_hud->inputScale() : 1.0);
}

// MA 0x00184170 (named VehicleController::OnCycleWeapon)
void CorporalController::onCycleWeapon() {
    if (m_altMode || isTargetDead())
        return;
    if (dirty(action::CycleWeapon) && m_events[action::CycleWeapon].wasPressed())
        asCorporal(m_vehicle)->cycleWeaponGroup();
}

// MA 0x001841b0 (named VehicleController::OnSelectEnergy)
void CorporalController::onSelectEnergy() {
    if (m_altMode || isTargetDead())
        return;
    if (dirty(action::SelectEnergy) && m_events[action::SelectEnergy].wasPressed())
        asCorporal(m_vehicle)->selectWeaponGroup(0);
}

// MA 0x001841f0 (named VehicleController::OnSelectBallistic)
void CorporalController::onSelectBallistic() {
    if (m_altMode || isTargetDead())
        return;
    if (dirty(action::SelectBallistic) && m_events[action::SelectBallistic].wasPressed())
        asCorporal(m_vehicle)->selectWeaponGroup(1);
}

// MA 0x00184230 (named VehicleController::OnSelectMissile)
void CorporalController::onSelectMissile() {
    if (m_altMode || isTargetDead())
        return;
    if (dirty(action::SelectMissile) && m_events[action::SelectMissile].wasPressed())
        asCorporal(m_vehicle)->selectWeaponGroup(2);
}

// MA 0x00184270 (named VehicleController::OnFireDefensive)
void CorporalController::onFireDefensive() {
    if (m_altMode || isTargetDead() || m_hud == nullptr)
        return;
    if (m_hud->fireEnabled() && dirty(action::FireDefensive)) // slot 23 MA 0x0005bf00
        asCorporal(m_vehicle)->triggerDefensive(&m_events[action::FireDefensive], m_hud);
}

// MA 0x001842c0 (named VehicleController::OnFire)
void CorporalController::onFire() {
    if (m_altMode || isTargetDead() || m_hud == nullptr)
        return;
    if (m_hud->fireEnabled() && dirty(action::FireSelected))
        asCorporal(m_vehicle)->triggerSelected(&m_events[action::FireSelected], m_hud);
}

// MA 0x00184310 (named VehicleController::OnAltAction28)
void CorporalController::onToggleSteer() {
    if (!m_altMode || isTargetDead())
        return;
    if (dirty(action::ToggleSteer) && m_events[action::ToggleSteer].wasPressed())
        asCorporal(m_vehicle)->toggleSteer();
}

// MA 0x00184700 (named VehicleController::OnThrottle)
void CorporalController::throttleToVehicle() {
    if (m_altMode || isTargetDead())
        return;
    if (dirty(action::Throttle))
        if (MAMover* mover = asMover(m_vehicle)) // OpenMA: the original calls through a null vehicle
            mover->setThrottle(m_events[action::Throttle].value); // slot 45 (+0xb4)
}

// MA 0x00184780 (named VehicleController::OnTwist)
void CorporalController::twistToVehicle() {
    if (m_altMode || isTargetDead())
        return;
    if (dirty(action::Twist)) {
        const InputEvent& twist = m_events[action::Twist];
        if (MAMover* mover = asMover(m_vehicle))
            mover->setTurn(twist.value, twist.releasedSeconds); // slot 44 (+0xb0)
    }
}

// --- FlyerController ------------------------------------------------------------------------

// MA 0x00184670 (named HoverController::HoverController)
FlyerController::FlyerController() = default;

// MA 0x00184690 (the destructor)
FlyerController::~FlyerController() = default;

// MA 0x001846a0
void FlyerController::bind(MoeEntity* camera, MoeEntity* vehicle, MAPlayerHUD* hud) {
    if (vehicle != nullptr && !vehicle->isKindOf(classId("MAFlyer"))) {
        PlayerController::bind(camera, nullptr, nullptr);
        return;
    }
    PlayerController::bind(camera, vehicle, hud);
}

// MA 0x001846f0
const char* FlyerController::behaviourName() const {
    return "Default Flyer Behavior";
}

// MA 0x00184700
void FlyerController::onThrottle() {
    throttleToVehicle();
}

// MA 0x00184740 (named HoverController::OnTurn)
void FlyerController::onTurn() {
    if (m_altMode || isTargetDead())
        return;
    if (dirty(action::Lateral))
        if (MAFlyer* flyer = asFlyer(m_vehicle)) // OpenMA: the original calls through a null vehicle
            flyer->setClimb(m_events[action::Lateral].value); // slot 47 (+0xbc), MA 0x00112270
}

// MA 0x00184780
void FlyerController::onTwist() {
    twistToVehicle();
}

// --- MoverController ------------------------------------------------------------------------

// MA 0x00184f60 (named WalkerController::WalkerController)
MoverController::MoverController() = default;

// MA 0x00184f80 (the destructor)
MoverController::~MoverController() = default;

// MA 0x00184f90
void MoverController::bind(MoeEntity* camera, MoeEntity* vehicle, MAPlayerHUD* hud) {
    if (vehicle != nullptr && !vehicle->isKindOf(classId("MAMover"))) {
        PlayerController::bind(camera, nullptr, nullptr);
        return;
    }
    PlayerController::bind(camera, vehicle, hud);
}

// MA 0x00184fe0
const char* MoverController::behaviourName() const {
    return "Default Mover Behavior";
}

// MA 0x00184700
void MoverController::onThrottle() {
    throttleToVehicle();
}

// MA 0x00184ff0 (named WalkerController::OnTurn)
void MoverController::onTurn() {
    if (m_altMode || isTargetDead())
        return;
    if (dirty(action::Lateral))
        if (MAMover* mover = asMover(m_vehicle))
            mover->slot46(m_events[action::Lateral].value); // slot 46 (+0xb8)
}

// MA 0x00184780
void MoverController::onTwist() {
    twistToVehicle();
}

// MA 0x00185030 (named Controller::OnSpecial)
void MoverController::onSpecial() {
    if (m_altMode || isTargetDead())
        return;
    if (dirty(action::Special) && m_events[action::Special].wasPressed())
        if (MAMover* mover = asMover(m_vehicle))
            mover->setDefense(true, false); // slot 43 (+0xac)
}

} // namespace ma::game
