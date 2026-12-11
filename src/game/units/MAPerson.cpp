#include "game/units/MAPerson.h"

#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/AnimNode.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/BoundingVolume.h"
#include "game/mech/MAMessages.h"
#include "game/units/G10Pending.h"
#include "game/units/UnitHelpers.h"
#include "moe/PropertyBag.h"

#include <memory>

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::MoeEntityLibrary;
using moe::Variant;
namespace pending = g10_pending;

namespace {

// MA 0x002fcba8: the share of the node's bounding sphere a person's own
// sphere keeps.
constexpr float kBoundsShrink = 0.8f;
// The corporal's flag MAPerson::Update keeps equal to IsSoldier (+0x9c bit
// 14; no reader found in this unit).
constexpr std::uint32_t kSoldierFlag = 0x4000;
// MA 0x002ecc68: the heading difference (degrees) within which a soldier with
// a target stands in its fire pose.
constexpr float kFirePoseArc = 50.0f;
// MA 0x002e8dc0, 0x002e83ac
constexpr float kOne = 1.0f;
constexpr float kZero = 0.0f;

// MA 0x0034c5e8: each animation state's name in the model (searched with
// strstr by AnimNode::FindAnimation); the second word of each pair is the
// editor's name of its speed (AnimStand .. Firing). States 6 and 7 have none.
constexpr const char* kAnimationNames[person_anim::Count] = {
    "", "walk", "walkfast", "run", "fire pose", "firing", nullptr, nullptr,
};

} // namespace

MAPerson* asPerson(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MAPerson")) ? static_cast<MAPerson*>(entity) : nullptr;
}

// --- lifetime ----------------------------------------------------------------------------------

// MA 0x00110640 MAPerson::MAPerson
MAPerson::MAPerson() {
    m_brain = pending::MAPersonAIBrain_create(this); // MA 0x0018c4e0, embedded at +0x238
    m_corporalFlags |= corporal_flag::StaticModel;   // 0x1000
    m_collisionType = 2;                             // +0xb4
    m_flags |= engine::moe_flag::Group;              // MoeEntity's 0x8, cleared by MAMover's constructor
}

// MA 0x00110d20 MAPerson::Create
std::unique_ptr<MoeEntity> MAPerson::create() {
    return std::make_unique<MAPerson>();
}

// MA 0x00110320 (the destructor), MA 0x00110730 (scalar deleting), MA
// 0x00110630 (the observer's thunk)
MAPerson::~MAPerson() {
    pending::MAPersonAIBrain_destroy(m_brain); // MA 0x0018c4d0
}

// MA 0x00110310 MAPerson::GetClassInfo
const moe::ClassInfo* MAPerson::classInfo() const {
    static const moe::ClassInfo* info = engine::moeClassInfo("MAPerson");
    return info;
}

// MA 0x00137f50
bool MAPerson::isValidParent(MoeEntity* parent) {
    return unitIsValidParentOnCorporal(*this, parent);
}

// MA 0x00110510
const char* MAPerson::typeName() const {
    return "Civilian";
}

// --- properties ---------------------------------------------------------------------------------

// MA 0x00110dd0 MAPerson::SaveProperties
bool MAPerson::saveProperties(moe::PropertyBag& bag) {
    bag.set("PersonIsSoldier", Variant::makeInt32(m_isSoldier ? 1 : 0));
    bag.set("EngageRadius", Variant::makeFloat(m_personEngageRadius));
    bag.set("EngageArc", Variant::makeFloat(m_engageArc));
    bag.set("PitchLimit", Variant::makeFloat(m_pitchLimit));
    return MAMover::saveProperties(bag); // MA 0x00107570
}

// MA 0x00111080 MAPerson::LoadProperties: PersonIsSoldier with 0 as its
// default, the others with their current values. The person's EngageRadius
// is read here into +0x3f4 and again by MAMover's into +0x1a0.
bool MAPerson::loadProperties(const moe::PropertyBag& bag) {
    m_isSoldier = bag.get("PersonIsSoldier", Variant::makeInt32(0)).asInt32() != 0;
    m_personEngageRadius = bag.get("EngageRadius", Variant::makeFloat(m_personEngageRadius)).asFloat();
    m_engageArc = bag.get("EngageArc", Variant::makeFloat(m_engageArc)).asFloat();
    m_pitchLimit = bag.get("PitchLimit", Variant::makeFloat(m_pitchLimit)).asFloat();
    return MAMover::loadProperties(bag); // MA 0x00107fe0
}

// MA 0x001105d0 MAPerson::CopyFrom: IsSoldier, the engagement radius and arc
// and the pitch limit; then MAMover's.
void MAPerson::copyFrom(const MoeEntity& src, bool keepIdentity) {
    // The original asks whether the source is an MAPerson and copies its
    // fields whatever the answer. OpenMA: a source that is none gives nothing.
    if (src.isKindOf(classId("MAPerson"))) {
        const auto& s = static_cast<const MAPerson&>(src);
        m_isSoldier = s.m_isSoldier;
        m_personEngageRadius = s.m_personEngageRadius;
        m_engageArc = s.m_engageArc;
        m_pitchLimit = s.m_pitchLimit;
    }
    MAMover::copyFrom(src, keepIdentity); // MA 0x00105aa0
}

// --- activation and the frame -------------------------------------------------------------------

// MA 0x00110750 (named maybe_MAPerson::Activate) and MA 0x00110840 (its
// tail): MAMover's; a person under a corporal (a building's roof) ignores
// its collisions and may not move (speed cap 0); a zero engagement radius
// takes the person's own; the brain attaches; the node's bounds become a
// sphere about the model, its radius 0.8 of the node's world sphere (its
// centre relative to the node's position), covering the children; the
// corporal's flag 0x40 (MechStepDestroy: a 'Mech steps on it) is set.
bool MAPerson::activate() {
    if (!MAMover::activate()) // MA 0x00107470
        return false;
    MoeEntity* up = parent();
    if (up != nullptr && up->isKindOf(classId("MACorporal"))) {
        ignoreCollisionsWith(*up); // MA 0x000e7c90
        if (m_body != nullptr)     // OpenMA: the original's body always exists here
            m_body->setSpeedCap(0.0f);
    }
    if (m_engageRadius == 0.0f)
        m_engageRadius = m_personEngageRadius;
    if (!pending::MAPersonAIBrain_attach(m_brain, this)) // brain slot 5, MA 0x0018c9f0
        return false;
    if (m_node != nullptr) {
        const engine::Sphere& world = m_node->worldSphere(); // node +0xd8
        const Vec3& at = m_node->position();                 // MA 0x0004c200
        engine::Sphere local;
        local.center = Vec3{static_cast<float>(static_cast<X87>(world.center.x) - at.x),
                            static_cast<float>(static_cast<X87>(world.center.y) - at.y),
                            static_cast<float>(static_cast<X87>(world.center.z) - at.z)};
        local.radius = static_cast<float>(static_cast<X87>(world.radius) * kBoundsShrink);
        // MA 0x0004c750 (the "Math\Volume" heap), MA 0x001fa7c0, MA 0x0004cd30
        m_node->setBoundingVolume(std::make_unique<engine::SphereVolume>(local), false);
        m_node->setFlags(m_node->flags() | engine::node_flags::kVolumeCoversChildren); // 0x1000
    }
    m_corporalFlags |= corporal_flag::MechCrush; // 0x40
    return true;
}

// MA 0x001104d0 MAPerson::Update: the brain runs before the body steps.
void MAPerson::update(std::uint32_t dtMs) {
    m_corporalFlags = (m_corporalFlags & ~kSoldierFlag) | (m_isSoldier ? kSoldierFlag : 0u);
    pending::MAAIBrain_update(m_brain); // brain slot 6, MA 0x0018bc90
    MAMover::update(dtMs);              // MA 0x00107410
}

// MA 0x00110a80 (OpenMA: MAPerson::UpdateAnimation), MACorporal::Update's
// hook after the body's step. Nothing in the editor (0x00368630) or without
// a model (+0xac). The speed and the target speed as fractions of the
// maximum (both 0 when the maximum is 0), then the state:
//   - the brain fired (its +0x194): Firing, and the brain's flag cleared;
//   - a soldier with a target, at most at the walk threshold and within 50
//     degrees of its target heading: FirePose;
//   - above the walk threshold: Run when the target speed is above the run
//     threshold, else Walk;
//   - otherwise Walk while turning right (yaw rate > 0), else Stand.
// The primary animation playing is remembered (+0x400); a changed state
// with a node starts its animation (slot 3) at weight 1 and its speed.
void MAPerson::updateAfterStep(std::uint32_t /*dtMs*/) {
    if (MoeEntityLibrary::editorMode() || m_modelNode == nullptr)
        return;
    engine::MoePhysicsBody* body = m_body;
    if (body == nullptr) // OpenMA: a model always has a body in the original
        return;
    const auto angle = static_cast<float>(
        pending::headingDelta_114070(body->state().heading, body->targetState().heading)); // MA 0x00114070
    auto speedFrac = static_cast<float>(body->state().getSpeed());                         // MA 0x0021b0b0
    const X87 targetSpeed = body->targetState().getSpeed();
    float targetFrac = 0.0f;
    if (body->maxSpeed() == kZero) {
        speedFrac = 0.0f;
    } else {
        const X87 inverse = static_cast<X87>(kOne) / body->maxSpeed();
        speedFrac = static_cast<float>(speedFrac * inverse);
        targetFrac = static_cast<float>(inverse * targetSpeed);
    }

    const std::int32_t previous = m_animState;
    if (pending::MAPersonAIBrain_fired(m_brain)) {
        m_animState = person_anim::Firing;
        pending::MAPersonAIBrain_clearFired(m_brain);
    } else if (m_isSoldier && pending::MAAIBrain_target(m_brain) != nullptr &&
               math::abs(speedFrac) <= m_walkThreshold && math::abs(angle) < kFirePoseArc) {
        m_animState = person_anim::FirePose;
    } else if (math::abs(speedFrac) > m_walkThreshold) {
        m_animState = math::abs(targetFrac) > m_runThreshold ? person_anim::Run : person_anim::Walk;
    } else {
        // The original converts the comparison to a float and tests its
        // absolute value against 0.
        const std::int32_t turning = body->state().yawRate > kZero ? 1 : 0;
        m_animState =
            math::abs(static_cast<float>(turning)) == kZero ? person_anim::Stand : person_anim::Walk;
    }

    engine::AnimNode* anim = unitAnimNode(m_modelNode);
    if (anim == nullptr) // OpenMA: see unitAnimNode
        return;
    if (const std::int32_t primary = anim->primaryAnimation(); primary != 0) // MA 0x00052160
        m_lastPrimaryAnim = primary;
    if (m_node != nullptr && previous != m_animState) {
        const std::int32_t handle = animationHandle(m_animState);
        m_unknownB0 = static_cast<std::uint32_t>(handle); // +0xb0, the animation playing
        if (handle != 0)
            anim->playAnimationIndex(handle, 1.0f, m_animRates[static_cast<std::size_t>(m_animState)]);
    }
}

// MA 0x00110590
std::int32_t MAPerson::animationHandle(std::int32_t state) {
    auto& handle = m_animHandles[static_cast<std::size_t>(state)];
    if (handle == -1) {
        engine::AnimNode* anim = unitAnimNode(m_modelNode);
        // OpenMA: the original asks the model's interface whatever it is; a
        // missing name (states 6 and 7) is searched as the empty string.
        const char* name = kAnimationNames[static_cast<std::size_t>(state)];
        handle = anim != nullptr ? anim->findAnimation(name != nullptr ? name : "") : 0;
    }
    return handle;
}

// MA 0x00110520
X87 MAPerson::animationProgress(std::int32_t handle) {
    if (m_lastPrimaryAnim != handle)
        return kZero;
    engine::AnimNode* anim = unitAnimNode(m_modelNode);
    if (anim == nullptr) // OpenMA
        return kZero;
    auto progress = static_cast<float>(anim->animationProgress(handle)); // slot 5
    if (anim->primaryAnimation() == handle && progress == kZero)
        progress = kOne;
    return progress;
}

// MA 0x00110cd0: the handle looked up as MA 0x00110590 does (inline in the
// original), then its progress.
X87 MAPerson::stateAnimationProgress(std::int32_t state) {
    return animationProgress(animationHandle(state));
}

// --- damage -------------------------------------------------------------------------------------

// MA 0x001109e0: a 'Mech's speed (its body's velocity's length, truncated)
// above the damage threshold (compared unsigned) is the damage it does to a
// person with hit points left (slot 23, the 'Mech as the source); a 'Mech
// moving slower does nothing, and MAMover's PreDamage does not run for a
// 'Mech either way.
void MAPerson::preDamage(const engine::MoeMsg& msg) {
    MoeEntity* sender = unitSenderEntity(msg);
    // OpenMA: the original asks a null sender too (through a null this).
    if (sender == nullptr || !sender->isKindOf(classId("MAMech"))) {
        MAMover::preDamage(msg); // MA 0x00105c30
        return;
    }
    MACorporal* mech = asCorporal(sender);
    engine::MoePhysicsBody* body = mech != nullptr ? mech->physicsBody() : nullptr; // MA 0x000e5e30
    if (body == nullptr)                                                            // OpenMA
        return;
    const Vec3& v = body->state().velocity; // body +0x54
    const auto lengthSq = static_cast<float>((static_cast<X87>(v.x) * v.x + static_cast<X87>(v.y) * v.y) +
                                             static_cast<X87>(v.z) * v.z);
    const X87 speed = math::sqrtClamped(lengthSq); // MA 0x001f5c80
    const std::uint32_t amount = ftolU32(speed);   // MA 0x001d0a50
    if (amount > m_damageThreshold && m_hitPoints != 0)
        takeDamage(static_cast<std::int32_t>(amount), sender); // slot 23
}

// MA 0x00110460: a sender (the entity of the message's sender) that is
// neither rubble nor a power-up moves the body (MoePhysicsBody::ApplyImpact
// with the message's impact, contact only); no sender moves it fully; then
// MAMover's.
void MAPerson::postDamage(const engine::MoeMsg& msg) {
    MoeEntity* sender = unitSenderEntity(msg);
    const MADamageMsg* damage = MADamageMsg::from(msg);
    if (sender == nullptr) {
        if (m_body != nullptr && damage != nullptr) // OpenMA: the original's body and message are given
            m_body->applyImpact(damage->impact, false);
    } else if (!sender->isKindOf(classId("MARubble")) && !sender->isKindOf(classId("MAPowerUp"))) {
        if (m_body != nullptr && damage != nullptr)
            m_body->applyImpact(damage->impact, true);
    }
    MAMover::postDamage(msg); // MA 0x001070f0
}

} // namespace ma::game
