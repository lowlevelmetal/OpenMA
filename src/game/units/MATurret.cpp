#include "game/units/MATurret.h"

#include "core/Transform.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/scene/SceneNode.h"
#include "game/player/GameOptions.h"
#include "game/units/G10Pending.h"
#include "game/units/UnitHelpers.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

#include <memory>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;
namespace pending = g10_pending;

namespace {

// MA 0x00306af4: a full turn; a smaller turret arc limits the yaw.
constexpr float kFullTurn = 360.0f;
// MA 0x002ea0dc, 0x002e9e64: the yaw limits as shares of the arc.
constexpr float kArcMin = -0.5f;
constexpr float kArcMax = 0.5f;
// MA 0x002ea128: degrees to radians.
constexpr float kDegToRad = 0.017453292f;
// The bodies' rotation limits the constructor sets.
constexpr float kRotationSpeed = 120.0f;
constexpr float kRotationAccel = 1000.0f;

// The node's rotation from a body's angles (degrees), each converted to
// radians and stored as a float argument (MA 0x001f56c0 Transform::SetEuler).
Transform rotationFrom(float yaw, float pitch, float roll) {
    Transform t;
    t.setEuler(static_cast<float>(static_cast<X87>(yaw) * kDegToRad),
               static_cast<float>(static_cast<X87>(pitch) * kDegToRad),
               static_cast<float>(static_cast<X87>(roll) * kDegToRad));
    return t;
}

} // namespace

MATurret* asTurret(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MATurret")) ? static_cast<MATurret*>(entity) : nullptr;
}

// --- lifetime ----------------------------------------------------------------------------------

// MA 0x001381b0 MATurret::MATurret
MATurret::MATurret() {
    m_brain = pending::MATurretAIBrain_create(this); // MA 0x00190650, embedded at +0x1e4
    m_flags |= engine::moe_flag::Group;              // MoeEntity's 0x8
    m_collisionType = 2;                             // +0xb4
    m_turretBody.setMaxRotationSpeed(kRotationSpeed); // MA 0x00216f90
    m_turretBody.setMaxRotationAccel(kRotationAccel); // MA 0x00216fb0
    m_barrelBody.setMaxRotationSpeed(kRotationSpeed);
    m_barrelBody.setMaxRotationAccel(kRotationAccel);
}

// MA 0x001389c0 MATurret::Create
std::unique_ptr<MoeEntity> MATurret::create() {
    return std::make_unique<MATurret>();
}

// MA 0x00137ec0 (the destructor), MA 0x001382e0 (scalar deleting), MA
// 0x001381a0 (the observer's thunk): the bodies' destructors (members), then
// the brain's.
MATurret::~MATurret() {
    pending::MATurretAIBrain_destroy(m_brain); // MA 0x00190610
}

// MA 0x00137eb0 MATurret::GetClassInfo
const moe::ClassInfo* MATurret::classInfo() const {
    static const moe::ClassInfo* info = engine::moeClassInfo("MATurret");
    return info;
}

// MA 0x00137f50
bool MATurret::isValidParent(MoeEntity* parent) {
    return unitIsValidParentOnCorporal(*this, parent);
}

// MA 0x00138130
const char* MATurret::typeName() const {
    return "Turret";
}

// MA 0x00138140
std::int32_t MATurret::slot26() {
    return pending::MATurretAIBrain_slot10(m_brain); // brain slot 10, MA 0x00190620
}

// MA 0x00138150
bool MATurret::findTrackNodesCallback(MoeEntity& entity, MATurret& turret) {
    return unitFindTrackNodes(entity, turret.m_turretNode, turret.m_barrelNode);
}

// --- properties ---------------------------------------------------------------------------------

// MA 0x00138a70 MATurret::SaveProperties
bool MATurret::saveProperties(moe::PropertyBag& bag) {
    bag.set("TurretArc", Variant::makeFloat(m_turretArc));
    bag.set("TurretSpeed", Variant::makeFloat(m_turretBody.maxRotationSpeed())); // +0x4b8
    bag.set("TurretRadius", Variant::makeFloat(m_turretRadius));
    bag.set("AquireArc", Variant::makeFloat(m_acquireArc));
    bag.set("MinPitch", Variant::makeFloat(m_minPitch));
    bag.set("MaxPitch", Variant::makeFloat(m_maxPitch));
    bag.set("FiringArc", Variant::makeFloat(m_firingArc));
    bag.set("AquireTime", Variant::makeUInt32(m_acquireTime));
    bag.set("DisengageTime", Variant::makeUInt32(m_disengageTime));
    bag.set("SpotLightTurret", Variant::makeInt32(m_spotlight ? 1 : 0));
    return MAMover::saveProperties(bag); // MA 0x00107570
}

// MA 0x001390c0 MATurret::LoadProperties: TurretArc 360, TurretSpeed 120
// (the turret body's maximum rotation speed), TurretRadius 100, AquireArc
// 120, AquireTime 1000 and DisengageTime 5000 by default (not the
// constructor's values); the pitches, FiringArc and SpotLightTurret keep
// their current values.
bool MATurret::loadProperties(const moe::PropertyBag& bag) {
    m_turretArc = bag.get("TurretArc", Variant::makeFloat(360.0f)).asFloat();
    m_turretBody.setMaxRotationSpeed(bag.get("TurretSpeed", Variant::makeFloat(120.0f)).asFloat());
    m_turretRadius = bag.get("TurretRadius", Variant::makeFloat(100.0f)).asFloat();
    m_acquireArc = bag.get("AquireArc", Variant::makeFloat(120.0f)).asFloat();
    m_minPitch = bag.get("MinPitch", Variant::makeFloat(m_minPitch)).asFloat();
    m_maxPitch = bag.get("MaxPitch", Variant::makeFloat(m_maxPitch)).asFloat();
    m_firingArc = bag.get("FiringArc", Variant::makeFloat(m_firingArc)).asFloat();
    m_acquireTime = bag.get("AquireTime", Variant::makeUInt32(1000)).asUInt32();
    m_disengageTime = bag.get("DisengageTime", Variant::makeUInt32(5000)).asUInt32();
    m_spotlight =
        bag.get("SpotLightTurret", Variant::makeInt32(m_spotlight ? 1 : 0)).asInt32() != 0;
    return MAMover::loadProperties(bag); // MA 0x00107fe0
}

// MA 0x00138910 MATurret::CopyFrom: the arcs, radius, times, spotlight and
// pitches, the turret body's maximum rotation speed; then MAMover's.
void MATurret::copyFrom(const MoeEntity& src, bool keepIdentity) {
    // OpenMA: a source that is no MATurret gives nothing (the original reads
    // it regardless).
    if (src.isKindOf(classId("MATurret"))) {
        const auto& s = static_cast<const MATurret&>(src);
        m_turretArc = s.m_turretArc;
        m_firingArc = s.m_firingArc;
        m_turretRadius = s.m_turretRadius;
        m_acquireArc = s.m_acquireArc;
        m_acquireTime = s.m_acquireTime;
        m_disengageTime = s.m_disengageTime;
        m_spotlight = s.m_spotlight;
        m_minPitch = s.m_minPitch;
        m_maxPitch = s.m_maxPitch;
        m_turretBody.setMaxRotationSpeed(s.m_turretBody.maxRotationSpeed());
    }
    MAMover::copyFrom(src, keepIdentity); // MA 0x00105aa0
}

// --- activation and the frame -------------------------------------------------------------------

// MA 0x00138300 (named maybe_MATurret::Activate): MAMover's; the track nodes
// found (post-order over the turret's tree); both bodies frozen (no linear
// step), the turret's steering to its angles, the barrel's not; a turret arc
// below 360 limits the yaw to [-arc/2, arc/2]; a turret on a corporal
// ignores its collisions; a turret not forced to its land height and placed
// below the terrain stops following it; the corporal's flag 0x2000 cleared;
// in a network game a client marks the entity 0x30000, the host tracks it;
// the brain attaches.
bool MATurret::activate() {
    if (!MAMover::activate()) // MA 0x00107470
        return false;
    engine::traversePostOrder(*this, [this](MoeEntity& e) { return findTrackNodesCallback(e, *this); });
    m_turretBody.setSteerToAngle(true); // MA 0x00216fd0
    m_turretBody.setFrozen(true);       // +0x5fe
    m_barrelBody.setSteerToAngle(false);
    m_barrelBody.setFrozen(true); // +0x876
    if (m_turretArc < kFullTurn) {
        m_turretBody.setAngleLimited(0, true); // +0x600
        m_turretBody.setAngleLimits(0, static_cast<float>(static_cast<X87>(m_turretArc) * kArcMin),
                                    static_cast<float>(static_cast<X87>(m_turretArc) * kArcMax)); // MA 0x00217ff0
    }
    MoeEntity* up = parent();
    if (up != nullptr && up->isKindOf(classId("MACorporal")))
        ignoreCollisionsWith(*up); // MA 0x000e7c90
    if (!(m_corporalFlags & corporal_flag::ForceLandHeight) && m_body != nullptr) { // OpenMA: the body checked
        const Vec3 at = m_body->state().position;
        if (pending::MATerrain_getHeight(at) > static_cast<X87>(at.y)) // MA 0x000de590
            m_body->setTerrainFollow(false);
    }
    m_corporalFlags &= ~corporal_flag::NotStaticModel; // 0x2000
    World& world = World::get();                       // MA 0x000cb000
    if (GameOptions::get().isMultiplayer()) {          // +0x84
        if (!world.netIsHost())                        // MA 0x000c7260
            m_flags |= 0x30000u;
        else
            (void)world.netTrackEntity(this, 0); // MA 0x000c7210
    }
    return pending::MATurretAIBrain_attach(m_brain, this); // brain slot 5, MA 0x001907e0
}

// MA 0x001380e0 MATurret::Update: the brain runs before the bodies step.
void MATurret::update(std::uint32_t dtMs) {
    pending::MAAIBrain_update(m_brain); // brain slot 6, MA 0x0018bc90
    m_turretBody.step(dtMs);            // MA 0x00219d60
    if (m_barrelNode != nullptr)
        m_barrelBody.step(dtMs);
    MAMover::update(dtMs); // MA 0x00107410
}

// MA 0x001387c0: with a turret node, its rotation (slot 13) from the turret
// body's yaw and roll and, when the turret node is also the barrel's, the
// barrel body's pitch (then done), else the turret body's pitch; with a
// barrel node and the barrel steering to its angles, the barrel's rotation
// (slot 31, the checked setter) from the barrel body's three angles.
bool MATurret::syncModelToBody(std::uint32_t dtMs) {
    if (!MACorporal::syncModelToBody(dtMs)) // MA 0x000e8ac0
        return false;
    if (m_turretNode != nullptr) {
        const engine::MoeMotionState& yaw = m_turretBody.state();
        if (m_turretNode == m_barrelNode) {
            m_turretNode->setRotation(rotationFrom(yaw.heading, m_barrelBody.state().pitch, yaw.roll));
            return true;
        }
        m_turretNode->setRotation(rotationFrom(yaw.heading, yaw.pitch, yaw.roll));
    }
    if (m_barrelNode != nullptr && m_barrelBody.steerToAngle()) {
        const engine::MoeMotionState& pitch = m_barrelBody.state();
        (void)m_barrelNode->setRotationChecked(rotationFrom(pitch.heading, pitch.pitch, pitch.roll));
    }
    return true;
}

} // namespace ma::game
