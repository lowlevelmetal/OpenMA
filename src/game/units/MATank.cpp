#include "game/units/MATank.h"

#include "core/Transform.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeMsg.h"
#include "engine/scene/SceneNode.h"
#include "game/mech/MAMessages.h"
#include "game/units/G10Pending.h"
#include "game/units/UnitHelpers.h"
#include "moe/PropertyBag.h"

#include <memory>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;
namespace pending = g10_pending;

namespace {

// MA 0x002ea128: degrees to radians.
constexpr float kDegToRad = 0.017453292f;

} // namespace

MATank* asTank(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MATank")) ? static_cast<MATank*>(entity) : nullptr;
}

const MATank* asTank(const MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MATank")) ? static_cast<const MATank*>(entity) : nullptr;
}

// --- lifetime ----------------------------------------------------------------------------------

// MA 0x001399e0 MATank::MATank (assembly read: the turret body is +0x3b0, the
// barrel's +0x62c)
MATank::MATank() {
    m_brain = pending::MATankAIBrain_create(this);    // MA 0x00190940, embedded at +0x1e4
    m_flags |= engine::moe_flag::Group;               // MoeEntity's 0x8
    m_corporalFlags |= corporal_flag::AlignToTerrain; // 0x800
    m_collisionType = 2;                              // +0xb4
    m_turretBody.setMaxRotationSpeed(120.0f);         // MA 0x00216f90
    m_turretBody.setMaxRotationAccel(1000.0f);        // MA 0x00216fb0
    m_barrelBody.setMaxRotationSpeed(10.0f);
    m_barrelBody.setMaxRotationAccel(1000.0f);
}

// MA 0x0013a130 MATank::Create
std::unique_ptr<MoeEntity> MATank::create() {
    return std::make_unique<MATank>();
}

// MA 0x00139770 (the destructor), MA 0x00139b30 (scalar deleting), MA
// 0x001399d0 (the observer's thunk)
MATank::~MATank() {
    pending::MATankAIBrain_destroy(m_brain); // MA 0x001908d0
}

// MA 0x00139760 MATank::GetClassInfo
const moe::ClassInfo* MATank::classInfo() const {
    static const moe::ClassInfo* info = engine::moeClassInfo("MATank");
    return info;
}

// MA 0x00137910
bool MATank::isValidParent(MoeEntity* parent) {
    return unitIsValidParent(*this, parent);
}

// MA 0x00139970
const char* MATank::typeName() const {
    return "Tank";
}

// MA 0x00139980
bool MATank::findTrackNodesCallback(MoeEntity& entity, MATank& tank) {
    return unitFindTrackNodes(entity, tank.m_turretNode, tank.m_barrelNode);
}

// --- properties ---------------------------------------------------------------------------------

// MA 0x0013a1e0 MATank::SaveProperties
bool MATank::saveProperties(moe::PropertyBag& bag) {
    bag.set("TurretArc", Variant::makeFloat(m_turretArc));
    bag.set("TurretSpeed", Variant::makeFloat(m_turretBody.maxRotationSpeed())); // +0x4d0
    bag.set("EngageRadius", Variant::makeFloat(m_tankEngageRadius));
    bag.set("FiringArc", Variant::makeFloat(m_firingArc));
    bag.set("IsBoat", Variant::makeInt32(m_isBoat ? 1 : 0));
    bag.set("SlowToFire", Variant::makeInt32(m_slowToFire ? 1 : 0));
    bag.set("MaxFireSpeed", Variant::makeFloat(m_maxFireSpeed));
    bag.set("AtSpeedTime", Variant::makeFloat(m_atSpeedTime));
    bag.set("EvasionArc", Variant::makeFloat(m_evasionArc));
    bag.set("EvasionShot", Variant::makeInt32(m_evasionShot ? 1 : 0));
    return MAMover::saveProperties(bag); // MA 0x00107570
}

// MA 0x0013a840 MATank::LoadProperties: TurretArc 360 and TurretSpeed 120
// (the turret body's maximum rotation speed) by default, the flags 0, the
// other floats their current values.
bool MATank::loadProperties(const moe::PropertyBag& bag) {
    m_turretArc = bag.get("TurretArc", Variant::makeFloat(360.0f)).asFloat();
    m_turretBody.setMaxRotationSpeed(bag.get("TurretSpeed", Variant::makeFloat(120.0f)).asFloat());
    m_tankEngageRadius = bag.get("EngageRadius", Variant::makeFloat(m_tankEngageRadius)).asFloat();
    m_firingArc = bag.get("FiringArc", Variant::makeFloat(m_firingArc)).asFloat();
    m_isBoat = bag.get("IsBoat", Variant::makeInt32(0)).asInt32() != 0;
    m_slowToFire = bag.get("SlowToFire", Variant::makeInt32(0)).asInt32() != 0;
    m_maxFireSpeed = bag.get("MaxFireSpeed", Variant::makeFloat(m_maxFireSpeed)).asFloat();
    m_atSpeedTime = bag.get("AtSpeedTime", Variant::makeFloat(m_atSpeedTime)).asFloat();
    m_evasionArc = bag.get("EvasionArc", Variant::makeFloat(m_evasionArc)).asFloat();
    m_evasionShot = bag.get("EvasionShot", Variant::makeInt32(0)).asInt32() != 0;
    return MAMover::loadProperties(bag); // MA 0x00107fe0
}

// MA 0x0013a080 MATank::CopyFrom: the turret arc, firing arc, evasion arc,
// engagement radius, the turret body's maximum rotation speed, the evasion
// flag, IsBoat, SlowToFire and the fire speed and time; then MAMover's.
void MATank::copyFrom(const MoeEntity& src, bool keepIdentity) {
    // OpenMA: a source that is no MATank gives nothing (the original reads
    // it regardless).
    if (src.isKindOf(classId("MATank"))) {
        const auto& s = static_cast<const MATank&>(src);
        m_turretArc = s.m_turretArc;
        m_firingArc = s.m_firingArc;
        m_evasionArc = s.m_evasionArc;
        m_tankEngageRadius = s.m_tankEngageRadius;
        m_turretBody.setMaxRotationSpeed(s.m_turretBody.maxRotationSpeed());
        m_evasionShot = s.m_evasionShot;
        m_isBoat = s.m_isBoat;
        m_slowToFire = s.m_slowToFire;
        m_maxFireSpeed = s.m_maxFireSpeed;
        m_atSpeedTime = s.m_atSpeedTime;
    }
    MAMover::copyFrom(src, keepIdentity); // MA 0x00105aa0
}

// --- activation and the frame -------------------------------------------------------------------

// MA 0x00139b50 MATank::Activate: MAMover's; the track nodes found; both
// bodies steer to their angles and are frozen (no linear step); a zero
// engagement radius takes the tank's; the brain attaches.
bool MATank::activate() {
    if (!MAMover::activate()) // MA 0x00107470
        return false;
    engine::traversePostOrder(*this, [this](MoeEntity& e) { return findTrackNodesCallback(e, *this); });
    m_turretBody.setSteerToAngle(true); // MA 0x00216fd0
    m_turretBody.setFrozen(true);       // +0x616
    m_barrelBody.setSteerToAngle(true);
    m_barrelBody.setFrozen(true); // +0x892
    if (m_engageRadius == 0.0f)
        m_engageRadius = m_tankEngageRadius;
    return pending::MATankAIBrain_attach(m_brain, this); // brain slot 5, MA 0x001908e0
}

// MA 0x00139920 MATank::Update: the brain runs after the body stepped; the
// turret's and the barrel's bodies step after the brain.
void MATank::update(std::uint32_t dtMs) {
    MAMover::update(dtMs);              // MA 0x00107410
    pending::MAAIBrain_update(m_brain); // brain slot 6, MA 0x0018bc90
    m_tiltedThisFrame = false;
    m_turretBody.step(dtMs); // MA 0x00219d60
    m_barrelBody.step(dtMs);
}

// MA 0x00139fa0 (assembly read): each node keeps its own Euler angles
// (Transform::GetEuler of its rotation) but the turret node's yaw, which
// becomes the turret body's heading, and the barrel node's pitch, which
// becomes the barrel body's pitch (degrees to radians, stored as float
// arguments); both through SetRotation (slot 13).
bool MATank::syncModelToBody(std::uint32_t dtMs) {
    if (!MACorporal::syncModelToBody(dtMs)) // MA 0x000e8ac0
        return false;
    if (m_turretNode != nullptr) {
        float yaw = 0.0f;
        float pitch = 0.0f;
        float roll = 0.0f;
        m_turretNode->rotation().getEuler(&yaw, &pitch, &roll); // MA 0x0004c210, 0x001f5750
        Transform t;
        t.setEuler(static_cast<float>(static_cast<X87>(m_turretBody.state().heading) * kDegToRad), pitch,
                   roll); // MA 0x001f56c0
        m_turretNode->setRotation(t);
    }
    if (m_barrelNode != nullptr) {
        float yaw = 0.0f;
        float pitch = 0.0f;
        float roll = 0.0f;
        m_barrelNode->rotation().getEuler(&yaw, &pitch, &roll);
        Transform t;
        t.setEuler(yaw, static_cast<float>(static_cast<X87>(m_barrelBody.state().pitch) * kDegToRad), roll);
        m_barrelNode->setRotation(t);
    }
    return true;
}

// MA 0x00139eb0: no sender entity moves the body fully (ApplyImpact); a
// projectile tilts a tank that is no boat, once a frame (AlignToNormal with
// the impact's +0x10); people, rubble and power-ups do nothing; any other
// sender moves it contact only; then MAMover's.
void MATank::postDamage(const engine::MoeMsg& msg) {
    MoeEntity* sender = unitSenderEntity(msg);
    const MADamageMsg* damage = MADamageMsg::from(msg);
    if (sender == nullptr) {
        if (m_body != nullptr && damage != nullptr) // OpenMA: the original's are given
            m_body->applyImpact(damage->impact, false);
    } else if (sender->isExactly(classId("MAProjectile"))) {
        if (!m_isBoat && !m_tiltedThisFrame) {
            if (damage != nullptr)
                alignToNormal(damage->impact.velocity); // MA 0x000e80b0, msg +0x28
            m_tiltedThisFrame = true;
        }
    } else if (!sender->isKindOf(classId("MAPerson")) && !sender->isKindOf(classId("MARubble")) &&
               !sender->isExactly(classId("MAPowerUp"))) {
        if (m_body != nullptr && damage != nullptr)
            m_body->applyImpact(damage->impact, true);
    }
    MAMover::postDamage(msg); // MA 0x001070f0
}

} // namespace ma::game
