#include "game/units/MAVehicle.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/BoundingVolume.h"
#include "game/units/G10Pending.h"
#include "game/units/UnitHelpers.h"
#include "game/world/GameRandom.h"
#include "moe/PropertyBag.h"

#include <memory>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;
namespace pending = g10_pending;

namespace {

// MA 0x0013af70: the corporal's flags an activated vehicle sets (0x40
// MechStepDestroy and 0x8000000, as MAFlyer's).
constexpr std::uint32_t kActivatedFlags = 0x8000040u;
// The kick: the gravity (MA 0x0013b5f3, -100), the turn of the 'Mech's
// velocity (+-pi/4, 0xbec90fdb / 0x3ec90fdb), the lift's and the push's
// shares of the 'Mech's mass (MA 0x00306e20, 0x00306e1c), the lift at or
// below which the vehicle is destroyed at once (MA 0x002ecd40), and the
// tumble's rotation limits.
constexpr float kKickGravity = -100.0f;
constexpr float kKickTurnMin = -0.7853982f;
constexpr float kKickTurnMax = 0.7853982f;
constexpr float kLiftShare = 0.03f;
constexpr float kPushShare = 0.04f;
constexpr float kMinLift = 3.0f;
constexpr float kTumbleAccel = 4000.0f;
constexpr float kTumbleSpeed = 2000.0f;

} // namespace

MAVehicle* asVehicle(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MAVehicle")) ? static_cast<MAVehicle*>(entity) : nullptr;
}

// --- lifetime ----------------------------------------------------------------------------------

// MA 0x0013b090 MAVehicle::MAVehicle
MAVehicle::MAVehicle() {
    m_brain = pending::MAVehicleAIBrain_create(this); // MA 0x00190e90, embedded at +0x1e4
    m_corporalFlags |= corporal_flag::StaticModel | corporal_flag::AlignToTerrain; // 0x1800
    m_flags |= engine::moe_flag::Group;                                            // MoeEntity's 0x8
    m_collisionType = 2;                                                           // +0xb4
}

// MA 0x0013b420 MAVehicle::Create
std::unique_ptr<MoeEntity> MAVehicle::create() {
    return std::make_unique<MAVehicle>();
}

// MA 0x0013aef0 (the destructor), MA 0x0013b140 (scalar deleting), MA
// 0x0013b080 (the observer's thunk)
MAVehicle::~MAVehicle() {
    pending::MAVehicleAIBrain_destroy(m_brain); // MA 0x00190e30
}

// MA 0x0013aee0 MAVehicle::GetClassInfo
const moe::ClassInfo* MAVehicle::classInfo() const {
    static const moe::ClassInfo* info = engine::moeClassInfo("MAVehicle");
    return info;
}

// MA 0x00137910
bool MAVehicle::isValidParent(MoeEntity* parent) {
    return unitIsValidParent(*this, parent);
}

// MA 0x0013b010
const char* MAVehicle::typeName() const {
    return "Vehicle";
}

// --- properties ---------------------------------------------------------------------------------

// MA 0x0013b800 MAVehicle::SaveProperties
bool MAVehicle::saveProperties(moe::PropertyBag& bag) {
    bag.set("MechKickable", Variant::makeBool(m_mechKickable));
    return MAMover::saveProperties(bag); // MA 0x00107570
}

// MA 0x0013b8e0 MAVehicle::LoadProperties: MechKickable (a bool) with its
// current value as the default.
bool MAVehicle::loadProperties(const moe::PropertyBag& bag) {
    m_mechKickable = bag.get("MechKickable", Variant::makeBool(m_mechKickable)).asBool();
    return MAMover::loadProperties(bag); // MA 0x00107fe0
}

// MA 0x0013b040 MAVehicle::CopyFrom: MechKickable, then MAMover's.
void MAVehicle::copyFrom(const MoeEntity& src, bool keepIdentity) {
    // OpenMA: a source that is no MAVehicle gives nothing (the original reads
    // it regardless).
    if (src.isKindOf(classId("MAVehicle")))
        m_mechKickable = static_cast<const MAVehicle&>(src).m_mechKickable;
    MAMover::copyFrom(src, keepIdentity); // MA 0x00105aa0
}

// --- activation and the frame -------------------------------------------------------------------

// MA 0x0013af70
bool MAVehicle::activate() {
    if (!MAMover::activate()) // MA 0x00107470
        return false;
    if (!pending::MAVehicleAIBrain_attach(m_brain, this)) // brain slot 5, MA 0x00190e40
        return false;
    m_corporalFlags |= kActivatedFlags;
    return true;
}

// MA 0x0013b1f0 MAVehicle::Update: the brain runs after the body stepped.
void MAVehicle::update(std::uint32_t dtMs) {
    MAMover::update(dtMs);              // MA 0x00107410
    pending::MAAIBrain_update(m_brain); // brain slot 6, MA 0x0018bc90
    if (m_kicked && m_body != nullptr && !m_body->isAirborne(m_body->state()) &&
        !(m_corporalFlags & corporal_flag::Dying))
        MACorporal::handleMessage(m_kickMsg); // MA 0x00130940
}

// --- messages and damage ------------------------------------------------------------------------

// MA 0x0013b7d0
void MAVehicle::handleMessage(engine::MoeMsg& msg) {
    if (msg.type() == MADestroyedMsg::kType) {
        onDestroyedMessage(msg);
        return;
    }
    MACorporal::handleMessage(msg); // MA 0x00130940
}

// MA 0x0013b4d0 MAVehicle::OnDestroyedMessage (assembly read): nothing for a
// dying or kicked vehicle; a vehicle that is not kickable, or that no 'Mech
// destroyed, is destroyed as any corporal (MACorporal::OnDestroyedMessage).
// A 'Mech's kick: no hit points left, the brain stops (its +0x84), the
// message kept (+0x38c, MA 0x000f0730 the message's copy) with the vehicle
// as its sender (MA 0x00071670), the node's bounds a unit sphere about its
// origin, the body falling under (0, -100, 0) with drive, steering and the
// level forward vector off. The 'Mech's velocity, turned about y by a game
// RNG draw in [-pi/4, pi/4] (MA 0x00037d00 Vec3::RotateY), times 0.04 of the
// 'Mech's mass, is the push; 0.03 of the mass times the 'Mech's speed is the
// lift. A lift at or below 3: destroyed as any corporal now. Above: the free
// velocity is the push with the lift added to its y, the body tumbles
// (rotation acceleration 4000, speed 2000, every turn at 100%, heading and
// pitch locked, roll free), the corporal stops following the ground's slope.
// Either way the vehicle counts as kicked.
void MAVehicle::onDestroyedMessage(const engine::MoeMsg& msg) {
    if ((m_corporalFlags & corporal_flag::Dying) || m_kicked)
        return;
    MoeEntity* sender = unitSenderEntity(msg);
    // OpenMA: a null sender is no 'Mech (the original asks through null).
    if (!m_mechKickable || sender == nullptr || !sender->isExactly(classId("MAMech"))) {
        MACorporal::onDestroyedMessage(msg); // MA 0x000e7310
        return;
    }
    m_hitPoints = 0;
    updateHitPercent();                            // MA 0x00103330
    pending::MAAIBrain_setEnabled(m_brain, false); // MAVehicle +0x268
    if (const MADestroyedMsg* destroyed = MADestroyedMsg::from(msg))
        m_kickMsg = *destroyed; // MA 0x000f0730
    m_kickMsg.setSender(this);  // MA 0x00071670
    if (m_node != nullptr) {    // OpenMA: the original's node always exists here
        engine::Sphere unit;
        unit.set(Vec3{0.0f, 0.0f, 0.0f}, 1.0f);                                         // MA 0x001fac70
        m_node->setBoundingVolume(std::make_unique<engine::SphereVolume>(unit), false); // MA 0x0004cd30
    }
    MACorporal* mech = asCorporal(sender);
    engine::MoePhysicsBody* kicker = mech != nullptr ? mech->physicsBody() : nullptr; // MA 0x000e5e30
    if (m_body == nullptr || kicker == nullptr) {                                     // OpenMA
        m_kicked = true;
        return;
    }
    m_body->setGravity(Vec3{0.0f, kKickGravity, 0.0f});
    m_body->setPlanarHeading(false);
    m_body->setGravityDisabled(false); // MA 0x00216fe0
    m_body->setDriveEnabled(false);    // MA 0x00217000
    m_body->setSteerToAngle(false);    // MA 0x00216fd0
    Vec3 push = kicker->state().velocity;
    const auto turn =
        static_cast<float>(GameRandom::get().randFloatRange(kKickTurnMin, kKickTurnMax)); // MA 0x001f7110
    push = pending::Vec3_rotateY(push, turn);                                             // MA 0x00037d00
    const float mass = kicker->mass();                                                    // body +0x13c
    const X87 lift = static_cast<X87>(mass) * kLiftShare * kicker->state().getSpeed();
    const X87 share = static_cast<X87>(mass) * kPushShare;
    push = Vec3{static_cast<float>(push.x * share), static_cast<float>(push.y * share),
                static_cast<float>(push.z * share)};
    if (!(lift > kMinLift)) { // at or below it, or NaN
        MACorporal::onDestroyedMessage(msg);
        m_kicked = true;
        return;
    }
    m_body->freeState().velocity = Vec3{push.x, static_cast<float>(push.y + lift), push.z};
    m_body->setMaxRotationAccel(kTumbleAccel);   // MA 0x00216fb0
    m_body->setMaxRotationSpeed(kTumbleSpeed);   // MA 0x00216f90
    m_body->setTurnPercent(100, 100, 100, true); // MA 0x00217710
    m_corporalFlags &= ~corporal_flag::AlignToTerrain;
    m_body->setAxisLocked(1, true);  // +0x26c
    m_body->setAxisLocked(2, false); // +0x26d
    m_body->setAxisLocked(0, true);  // +0x26b
    m_kicked = true;
}

// MA 0x0013b020
void MAVehicle::preDamage(const engine::MoeMsg& msg) {
    (void)unitSenderEntity(msg); // MA 0x00071660, the answer dropped
    MAMover::preDamage(msg);     // MA 0x00105c30
}

// MA 0x0013b250 MAVehicle::PostDamage: nothing at all for a dying vehicle;
// no sender entity moves the body fully; a kicked vehicle ignores a 'Mech; a
// projectile or a power-up does not move it; any other sender moves it
// contact only, unless the vehicle was kicked: then a building it hits takes
// a damage message (as MAFlyer's crash: the impact with (5, 20, 0) at +0x04
// and the vehicle's position at +0x20) and the kept message goes to
// MACorporal::OnMessage. Then MAMover's (not after the 'Mech's).
void MAVehicle::postDamage(const engine::MoeMsg& msg) {
    MoeEntity* sender = unitSenderEntity(msg);
    if (m_corporalFlags & corporal_flag::Dying)
        return;
    const MADamageMsg* damage = MADamageMsg::from(msg);
    if (sender == nullptr) {
        if (m_body != nullptr && damage != nullptr) // OpenMA: the original's are given
            m_body->applyImpact(damage->impact, false);
    } else {
        if (m_kicked && sender->isExactly(classId("MAMech")))
            return;
        if (!sender->isExactly(classId("MAProjectile")) && !sender->isExactly(classId("MAPowerUp"))) {
            if (!m_kicked) {
                if (m_body != nullptr && damage != nullptr)
                    m_body->applyImpact(damage->impact, true);
            } else {
                if (sender->isExactly(classId("MABuilding"))) {
                    MADamageMsg hit(sender, this); // MA 0x00188670
                    if (damage != nullptr)
                        hit.impact = damage->impact;
                    hit.impact.leverArm = position(); // MA 0x000e7700
                    hit.impact.invInertia = Vec3{5.0f, 20.0f, 0.0f};
                    hit.post(); // MA 0x00188760
                }
                MACorporal::handleMessage(m_kickMsg); // MA 0x00130940
            }
        }
    }
    MAMover::postDamage(msg); // MA 0x001070f0
}

} // namespace ma::game
