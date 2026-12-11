#include "game/units/MAFlyer.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/BoundingVolume.h"
#include "game/units/G10Pending.h"
#include "game/units/UnitHelpers.h"
#include "moe/PropertyBag.h"

#include <memory>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::MoePhysicsBody;
using moe::Variant;
namespace pending = g10_pending;

namespace {

// MA 0x002e83ac, 0x002e95d0
constexpr float kZero = 0.0f;
constexpr float kPercent = 100.0f;
// MA 0x002e8548: the maximum speed a flyer gains on activation.
constexpr float kExtraSpeed = 10.0f;
// The pitch the helicopter holds (degrees) and its rate scale; a crashing
// flyer's (MA 0x0034c654, 0x0034c658; the plane's MA 0x0034c668, 0x0034c66c).
constexpr float kHeliPitch = 5.0f;
constexpr float kHeliPitchRate = 0.1f;
constexpr float kCrashPitch = 75.0f;
constexpr float kCrashPitchRate = 0.1f;
// MA 0x002e9de8: the yaw rate (degrees per second) above which a flyer banks.
constexpr float kBankYawRate = 5.0f;
// MA 0x00302254 (the helicopter), MA 0x0034c664 (the plane, negated): the
// bank per unit of yaw-rate fraction; MA 0x0034c660 the bank's rate scale.
constexpr float kHeliBank = -40.0f;
constexpr float kPlaneBank = 70.0f;
constexpr float kBankRate = 0.3f;
// MA 0x0034c650 (the helicopter), MA 0x0034c65c (the plane): the share of the
// horizontal free speed a crashing flyer loses per second.
constexpr float kHeliCrashDecay = 0.03f;
constexpr float kPlaneCrashDecay = 0.03f;
// MA 0x0034c670: the crash's gravity.
constexpr float kCrashGravity = -20.0f;
// The hover bob's first phase (pi / 2, its cosine 0).
constexpr float kBobStart = 1.5707964f;
// MA 0x00112270: the climb input's scale.
constexpr float kClimbScale = 10.0f;

double frameDt() {
    return engine::gameTimer().frameDt(); // 0x00364600
}

// The crash's horizontal slowdown (the common tail of MA 0x00111c10 and MA
// 0x00111f40): the free velocity's horizontal length, l = FastLength3(x, 0,
// z), becomes k = float(l - dt * decay * l), at least 0, along its direction;
// its y is kept.
void slowCrash(MoePhysicsBody& body, float decay) {
    Vec3& drift = body.freeState().velocity; // body +0x1ac
    const float x = drift.x;
    const float y = drift.y;
    const float z = drift.z;
    const X87 length = math::fastLength3(x, 0.0f, z); // MA 0x001f5900
    auto k = static_cast<float>(-(frameDt() * decay * length) + length);
    if (k < kZero)
        k = 0.0f;
    Vec3 dir{x, 0.0f, z};
    (void)dir.normalize(); // MA 0x00037c50
    drift = Vec3{static_cast<float>(static_cast<X87>(dir.x) * k), y,
                 static_cast<float>(static_cast<X87>(dir.z) * k)};
}

} // namespace

MAFlyer* asFlyer(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MAFlyer")) ? static_cast<MAFlyer*>(entity) : nullptr;
}

// --- lifetime ----------------------------------------------------------------------------------

// MA 0x001115f0 MAFlyer::MAFlyer
MAFlyer::MAFlyer() {
    m_brain = pending::MAFlyerAIBrain_create(this); // MA 0x0018ca70, embedded at +0x1e4
    m_flags |= engine::moe_flag::Group;             // MoeEntity's 0x8
    m_collisionType = 2;                            // +0xb4
}

// MA 0x001122e0 MAFlyer::Create
std::unique_ptr<MoeEntity> MAFlyer::create() {
    return std::make_unique<MAFlyer>();
}

// MA 0x00111370 (the destructor), MA 0x001116f0 (scalar deleting), MA
// 0x001115e0 (the observer's thunk): the message's destructor (MA
// 0x00186f40), then the brain's.
MAFlyer::~MAFlyer() {
    pending::MAFlyerAIBrain_destroy(m_brain); // MA 0x0018ca60
}

// MA 0x00111360 MAFlyer::GetClassInfo
const moe::ClassInfo* MAFlyer::classInfo() const {
    static const moe::ClassInfo* info = engine::moeClassInfo("MAFlyer");
    return info;
}

// MA 0x00137910
bool MAFlyer::isValidParent(MoeEntity* parent) {
    return unitIsValidParent(*this, parent);
}

// MA 0x00111510
const char* MAFlyer::typeName() const {
    return "Flyer";
}

// MA 0x00137980
bool MAFlyer::syncModelToBody(std::uint32_t dtMs) {
    return unitSyncModelToBody(*this, dtMs);
}

// --- properties ---------------------------------------------------------------------------------

// MA 0x00112590 MAFlyer::SaveProperties
bool MAFlyer::saveProperties(moe::PropertyBag& bag) {
    bag.set("EngageRadius", Variant::makeFloat(m_flyerEngageRadius));
    bag.set("MaxHeight", Variant::makeFloat(m_maxHeight));
    bag.set("DefaultHeight", Variant::makeFloat(m_defaultHeight));
    bag.set("IsHelicopter", Variant::makeInt32(m_isHelicopter ? 1 : 0));
    bag.set("IsDropShip", Variant::makeInt32(m_isDropShip ? 1 : 0));
    bag.set("IsPlane", Variant::makeInt32(m_isPlane ? 1 : 0));
    bag.set("SlowToFire", Variant::makeInt32(m_slowToFire ? 1 : 0));
    bag.set("MaxFireSpeed", Variant::makeFloat(m_maxFireSpeed));
    bag.set("AtSpeedTime", Variant::makeFloat(m_atSpeedTime));
    return MAMover::saveProperties(bag); // MA 0x00107570
}

// MA 0x00112b60 MAFlyer::LoadProperties: the floats with their current
// values as defaults, the flags with 0.
bool MAFlyer::loadProperties(const moe::PropertyBag& bag) {
    m_flyerEngageRadius = bag.get("EngageRadius", Variant::makeFloat(m_flyerEngageRadius)).asFloat();
    m_maxHeight = bag.get("MaxHeight", Variant::makeFloat(m_maxHeight)).asFloat();
    m_defaultHeight = bag.get("DefaultHeight", Variant::makeFloat(m_defaultHeight)).asFloat();
    m_isHelicopter = bag.get("IsHelicopter", Variant::makeInt32(0)).asInt32() != 0;
    m_isDropShip = bag.get("IsDropShip", Variant::makeInt32(0)).asInt32() != 0;
    m_isPlane = bag.get("IsPlane", Variant::makeInt32(0)).asInt32() != 0;
    m_slowToFire = bag.get("SlowToFire", Variant::makeInt32(0)).asInt32() != 0;
    m_maxFireSpeed = bag.get("MaxFireSpeed", Variant::makeFloat(m_maxFireSpeed)).asFloat();
    m_atSpeedTime = bag.get("AtSpeedTime", Variant::makeFloat(m_atSpeedTime)).asFloat();
    return MAMover::loadProperties(bag); // MA 0x00107fe0
}

// MA 0x00111520 MAFlyer::CopyFrom: the engagement radius, the four flags,
// the fire speed and time (not the heights); then MAMover's.
void MAFlyer::copyFrom(const MoeEntity& src, bool keepIdentity) {
    // OpenMA: a source that is no MAFlyer gives nothing (the original reads
    // it regardless).
    if (src.isKindOf(classId("MAFlyer"))) {
        const auto& s = static_cast<const MAFlyer&>(src);
        m_flyerEngageRadius = s.m_flyerEngageRadius;
        m_isHelicopter = s.m_isHelicopter;
        m_isDropShip = s.m_isDropShip;
        m_isPlane = s.m_isPlane;
        m_slowToFire = s.m_slowToFire;
        m_maxFireSpeed = s.m_maxFireSpeed;
        m_atSpeedTime = s.m_atSpeedTime;
    }
    MAMover::copyFrom(src, keepIdentity); // MA 0x00105aa0
}

// --- activation and the frame -------------------------------------------------------------------

// MA 0x00111710 MAFlyer::Activate: MAMover's; a plane counts as a drop ship
// (+0x3cc); a helicopter or a drop ship keeps its forward vector level (body
// +0x25e); a drop ship follows the terrain and is no helicopter; the brain
// attaches; gravity off, the maximum speed raised by 10, a zero engagement
// radius takes the flyer's; the corporal's flag 0x8000000.
bool MAFlyer::activate() {
    if (!MAMover::activate()) // MA 0x00107470
        return false;
    if (m_isPlane)
        m_isDropShip = true;
    if (m_isHelicopter || m_isDropShip) {
        if (m_body != nullptr) // OpenMA: the original's body always exists here
            m_body->setPlanarHeading(true);
        if (m_isDropShip) {
            if (m_body != nullptr)
                m_body->setTerrainFollow(true);
            m_isHelicopter = false;
        }
    }
    if (!pending::MAFlyerAIBrain_attach(m_brain, this)) // brain slot 5, MA 0x0018cd00
        return false;
    if (m_body != nullptr) {
        m_body->setGravityDisabled(true);
        m_body->setMaxSpeed(static_cast<float>(static_cast<X87>(m_body->maxSpeed()) + kExtraSpeed));
    }
    if (m_engageRadius == 0.0f)
        m_engageRadius = m_flyerEngageRadius;
    m_corporalFlags |= 0x8000000u; // no reader found in this unit
    return true;
}

// MA 0x00112110 MAFlyer::Update: MAMover's, then the brain (after the body
// stepped); a crashing flyer on the ground completes its crash (the kept
// destroyed message to MACorporal::OnMessage); then the helicopter's or the
// plane's flight.
void MAFlyer::update(std::uint32_t dtMs) {
    MAMover::update(dtMs);              // MA 0x00107410
    pending::MAAIBrain_update(m_brain); // brain slot 6, MA 0x0018bc90
    if (m_crashing && m_body != nullptr && !m_body->isAirborne(m_body->state()))
        MACorporal::handleMessage(m_crashMsg); // MA 0x00130940 (MACorporal::OnMessage's copy)
    if (m_isHelicopter)
        updateHelicopter();
    else if (m_isPlane)
        updatePlane();
}

// MA 0x00111c10 (OpenMA: MAFlyer::UpdateHelicopter), x87 reviewed:
//   - the pitch steers to 5 degrees (75 while crashing) at rate scale 0.1;
//   - the roll to the yaw rate's fraction of the maximum rotation speed
//     times -40 when the yaw rate is above 5 degrees per second (times 0
//     otherwise), at rate scale 0.3;
//   - crashing: the horizontal free speed slows (0.03 per second);
//   - otherwise, with no free velocity at all, the hover bobs: the first
//     frame keeps the position and starts the phase at pi/2, then each frame
//     y = the kept y + cos(phase) and phase += dt;
//   - otherwise a helicopter steering to its angles that crossed the height
//     its brain holds (brain +0x1ac) between the last step and this one
//     stops there: y = that height, no free velocity.
void MAFlyer::updateHelicopter() {
    MoePhysicsBody* body = m_body; // MA 0x000e5e30
    if (body == nullptr)           // OpenMA
        return;
    engine::MoeMotionState& state = body->state();
    // The speed is read when there is a cap, and dropped (MA 0x0021b0b0).
    float yawFraction = 0.0f;
    if (body->maxRotationSpeed() != kZero)
        yawFraction = static_cast<float>(static_cast<X87>(state.yawRate) / body->maxRotationSpeed());
    if (m_crashing)
        body->setTargetAngle(1, kCrashPitch, true, kCrashPitchRate); // MA 0x002179e0
    else
        body->setTargetAngle(1, kHeliPitch, true, kHeliPitchRate);
    const X87 bankScale = math::abs(state.yawRate) > kBankYawRate ? kHeliBank : kZero;
    body->setTargetAngle(2, static_cast<float>(static_cast<X87>(yawFraction) * bankScale), true, kBankRate);

    if (m_crashing) {
        slowCrash(*body, kHeliCrashDecay);
        return;
    }
    const Vec3& drift = body->freeState().velocity;
    const X87 freeSq = (static_cast<X87>(drift.x) * drift.x + static_cast<X87>(drift.y) * drift.y) +
                       static_cast<X87>(drift.z) * drift.z;
    if (freeSq == 0.0) {
        if (!m_bobbing) {
            m_bobPhase = kBobStart;
            m_bobCentre = state.position;
            m_bobbing = true;
            return;
        }
        const X87 c = math::cos(m_bobPhase); // MA 0x001f5a70
        state.position.y = static_cast<float>(static_cast<X87>(m_bobCentre.y) + c);
        m_bobPhase = static_cast<float>(frameDt() + m_bobPhase);
        return;
    }
    m_bobbing = false;
    if (!m_isHelicopter || !body->steerToAngle())
        return;
    const float hold = pending::MAFlyerAIBrain_holdHeight(m_brain);
    const int now = static_cast<X87>(state.position.y) - hold < 0.0 ? -1 : 1;
    const int before = static_cast<X87>(body->prevState().position.y) - hold < 0.0 ? -1 : 1;
    if (now != before) {
        state.position.y = hold;
        body->freeState().velocity = Vec3{}; // MA 0x000e5e30 again
    }
}

// MA 0x00111f40 (OpenMA: MAFlyer::UpdatePlane): the yaw rate's fraction of
// the turn limit at the current velocity (MoePhysicsBody::TurnRateLimit with
// radius 5; of the maximum rotation speed when that limit is 0); crashing,
// the pitch steers to 75 at rate scale 0.1; in the air the roll steers to
// -(70 * fraction) when the yaw rate is above 5 degrees per second (0
// otherwise) at rate scale 0.3; a crashing plane's horizontal free speed
// slows (0.03 per second).
void MAFlyer::updatePlane() {
    MoePhysicsBody* body = m_body;
    if (body == nullptr) // OpenMA
        return;
    engine::MoeMotionState& state = body->state();
    float yawFraction = 0.0f;
    const X87 limit = body->turnRateLimit(state.velocity, 5.0f); // MA 0x00218580
    if (limit != 0.0)
        yawFraction = static_cast<float>(static_cast<X87>(state.yawRate) / limit);
    else if (body->maxRotationSpeed() != kZero)
        yawFraction = static_cast<float>(static_cast<X87>(state.yawRate) / body->maxRotationSpeed());
    if (m_crashing)
        body->setTargetAngle(1, kCrashPitch, true, kCrashPitchRate);
    if (body->isAirborne(state)) { // body slot 3
        const X87 bank = math::abs(state.yawRate) > kBankYawRate
                             ? -(static_cast<X87>(kPlaneBank) * yawFraction)
                             : static_cast<X87>(yawFraction) * kZero;
        body->setTargetAngle(2, static_cast<float>(bank), true, kBankRate);
    }
    if (m_crashing)
        slowCrash(*body, kPlaneCrashDecay);
}

// MA 0x001115a0
bool MAFlyer::getTargetPoint(Vec3& out) {
    if (m_node == nullptr)
        return false;
    out = m_node->worldPosition(); // MA 0x0004c900
    return true;
}

// MA 0x00112190
void MAFlyer::setTurn(float fraction, float /*unused*/) {
    if (m_body == nullptr || m_body->steerToAngle() || !m_body->isAirborne(m_body->state()))
        return;
    m_body->setTurnPercent(ftol32(static_cast<X87>(fraction) * kPercent), 0, 0, true); // MA 0x00217710
}

// MA 0x00112200
void MAFlyer::setThrottle(float fraction) {
    if (m_body == nullptr || m_body->steerToAngle() || !m_body->isAirborne(m_body->state()))
        return;
    m_body->setThrottlePercent(ftol32(static_cast<X87>(fraction) * kPercent), true); // MA 0x00217690
}

// MA 0x00112270
void MAFlyer::setClimb(float value) {
    if (m_body == nullptr || m_body->steerToAngle())
        return;
    m_body->freeState().velocity =
        Vec3{0.0f, static_cast<float>(static_cast<X87>(value) * kClimbScale), 0.0f};
}

// --- messages and damage ------------------------------------------------------------------------

// MA 0x00112560
void MAFlyer::handleMessage(engine::MoeMsg& msg) {
    if (msg.type() == MADestroyedMsg::kType) {
        startCrash(msg);
        return;
    }
    MACorporal::handleMessage(msg); // MA 0x00130940
}

// MA 0x00112390 (OpenMA: MAFlyer::StartCrash): no hit points left; the brain
// stops (its +0x84); the message is kept (+0x3d8) with the flyer as its
// sender (MA 0x00071670); the node's bounds become a unit sphere about its
// origin; crashing; the body falls under (0, -20, 0) with drive and the
// level forward vector off, keeping its horizontal velocity as free
// velocity.
void MAFlyer::startCrash(const engine::MoeMsg& msg) {
    m_hitPoints = 0;
    updateHitPercent();                            // MA 0x00103330
    pending::MAAIBrain_setEnabled(m_brain, false); // MAFlyer +0x268
    if (const MADestroyedMsg* destroyed = MADestroyedMsg::from(msg))
        m_crashMsg = *destroyed; // +0x04 .. +0x6c copied
    m_crashMsg.setSender(this);
    if (m_node != nullptr) { // OpenMA: the original's node always exists here
        engine::Sphere unit;
        unit.set(Vec3{0.0f, 0.0f, 0.0f}, 1.0f);                                         // MA 0x001fac70
        m_node->setBoundingVolume(std::make_unique<engine::SphereVolume>(unit), false); // MA 0x0004cd30
    }
    m_crashing = true;
    if (m_body == nullptr) // OpenMA
        return;
    m_body->setGravity(Vec3{0.0f, kCrashGravity, 0.0f});
    m_body->setPlanarHeading(false);
    m_body->setGravityDisabled(false);
    m_body->setDriveEnabled(false);
    const Vec3 velocity = m_body->state().velocity;
    m_body->freeState().velocity = Vec3{velocity.x, 0.0f, velocity.z};
}

// MA 0x00111a80 MAFlyer::PostDamage: a projectile's hit does nothing here;
// no sender entity moves the body fully, any other sender contact only, while
// the flyer flies. A crashing flyer instead completes its crash on whatever
// it hit (but a projectile), and damages a building it hit: a damage message
// to the building carrying the impact with its +0x04..+0x0c set to (5, 20, 0)
// and its +0x20 to the flyer's position. Then MAMover's.
void MAFlyer::postDamage(const engine::MoeMsg& msg) {
    MoeEntity* sender = unitSenderEntity(msg);
    const MADamageMsg* damage = MADamageMsg::from(msg);
    if (sender == nullptr) {
        if (m_body != nullptr && damage != nullptr) // OpenMA: the original's are given
            m_body->applyImpact(damage->impact, false);
    } else if (!sender->isExactly(classId("MAProjectile"))) {
        if (!m_crashing) {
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
            MACorporal::handleMessage(m_crashMsg); // MA 0x00130940
        }
    }
    MAMover::postDamage(msg); // MA 0x001070f0
}

} // namespace ma::game
