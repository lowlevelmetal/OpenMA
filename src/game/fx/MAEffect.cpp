#include "game/fx/MAEffect.h"

#include "core/Geometry.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"
#include "engine/scene/SceneQuery.h"
#include "game/mech/MAMech.h"
#include "game/mech/MAMessages.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;
namespace cf = corporal_flag;

namespace {

// MACorporal flags the effect clears and sets that have no name yet.
constexpr std::uint32_t kCorporalFlag4000 = 0x4000;
constexpr std::uint32_t kCorporalFlag8000000 = 0x8000000; // SetDirectDamageTimer sets it

// The step back from the effect along the building's direction before the
// direct hit's ray (MA 0x002ebc6c), the ray's length, and the share of the
// damage the impact carries first (MA 0x002e8678).
constexpr float kRayStepBack = 0.2f;
constexpr float kRayLength = 10.0f;
constexpr float kImpactDamageShare = 0.1f;

} // namespace

// MA 0x001309f0 MAEffect::MAEffect
MAEffect::MAEffect() {
    // The blast's constructor (MA 0x0018ecf0, unit G09) zeroes it: the
    // stand-in's initialisers.
    m_attachTransform.setIdentityEuler(); // MA 0x001f56a0
    m_corporalFlags &= ~cf::CastShadows;
    m_indestructible = true; // +0x94
    m_flags |= engine::moe_flag::Group;
    if (m_node)
        m_node->setCastShadow(false); // MA 0x0004c390
    m_corporalFlags &= ~kCorporalFlag4000;
    MoeEntity::setCollidable(false); // MA 0x0006d820, not the slot
    if (m_node)
        m_node->setCollidable(false, 1); // MA 0x0004c1c0
    if (m_body)
        m_body->setTerrainFollow(false); // MA 0x00216ff0
}

// MA 0x00130b20 (scalar deleting), MA 0x001307b0 MAEffect::~MAEffect
MAEffect::~MAEffect() = default;

// MA 0x00130e90 MAEffect::Create
std::unique_ptr<MoeEntity> MAEffect::create() {
    return std::make_unique<MAEffect>();
}

// MA 0x00130960 MAEffect::GetTypeName
const char* MAEffect::typeName() const {
    return "3D Effect/Object";
}

// MA 0x001307a0 MAEffect::GetClassInfo
const moe::ClassInfo* MAEffect::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAEffect");
    return info;
}

// MA 0x00130820 MAEffect::Activate: MACorporal's; then the blast counts as
// done unless it has a damage and a radius above 0 (a NaN radius keeps it
// pending too).
bool MAEffect::activate() {
    if (!MACorporal::activate()) // MA 0x000eeb20
        return false;
    if (m_blast.amount() == 0 || m_blast.radius() <= 0.0f)
        m_blastDone = true;
    return true;
}

// MA 0x00130b80 (named maybe_MAEffect::Deactivate): the attachment cleared;
// with the kill timer on, a mech parent's +0x9a8 is cleared; then
// MACorporal's OnRemove (a tail jump).
void MAEffect::onRemove() {
    m_attachedUid = 0;
    if (m_killTimerOn) {
        MoeEntity* p = parent();
        if (p && p->isExactly(classId("MAMech")))
            static_cast<MAMech*>(p)->setAntiMissileEffectUid(0);
    }
    MACorporal::onRemove(); // MA 0x000e5990
}

// MA 0x00130970 MAEffect::CopyFromTemplate: +0x188, the blast's damage and
// radius, its delay and done flag, then MACorporal's. The original asks
// IsKindOf(MAEffect) of the source and ignores the answer. OpenMA: the
// fields are copied only from an MAEffect.
void MAEffect::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAEffect"))) {
        const auto& s = static_cast<const MAEffect&>(src);
        m_unknown188 = s.m_unknown188;
        m_blast.setAmount(s.m_blast.amount());
        m_blast.setRadius(s.m_blast.radius());
        m_blastDelay = s.m_blastDelay;
        m_blastDone = s.m_blastDone;
    }
    MACorporal::copyFrom(src, keepIdentity); // MA 0x000eab80
}

// MA 0x00130860 MAEffect::SetDirectDamageTimer
void MAEffect::setDirectDamageTimer(bool on, float time, std::uint32_t damage) {
    m_directDamageOn = on;
    m_killPending = m_killTimerOn || on;
    if (on)
        m_corporalFlags |= kCorporalFlag8000000;
    m_killTime = time;
    m_directDamage = damage;
}

// MA 0x00130b40 MAEffect::SetKillTimer: the time is the double game time plus
// the seconds, stored as a float.
void MAEffect::setKillTimer(bool on, float seconds) {
    m_killTimerOn = on;
    m_killPending = on || m_directDamageOn;
    m_killTime = static_cast<float>(engine::gameTimer().gameTime() + static_cast<X87>(seconds));
}

// MA 0x00130d30 MAEffect::AttachTo
void MAEffect::attachTo(MoeEntity* owner, bool skeleton) {
    m_attachedUid = owner ? owner->uid() : 0;
    // OpenMA: the owner is read as an MACorporal (its node +0xa8); anything
    // else has no node.
    MACorporal* corporal = asCorporal(owner);
    if (m_attachedUid == 0 || !corporal || !corporal->sceneNode()) {
        m_attachedUid = 0;
        return;
    }
    engine::SceneNode* bone = nullptr;
    if (skeleton && owner->isExactly(classId("MAMech")))
        bone = static_cast<const MAMech*>(owner)->torsoNode(); // +0x4b0
    m_attachToSkeleton = bone != nullptr;
    if (!m_attachToSkeleton) {
        m_attachTransform = corporal->sceneNode()->worldTransform(); // MA 0x0004c220, 0x00022870
        const Vec3 o = corporal->position();                         // MA 0x000e7700, the owner first
        const Vec3 p = position();
        m_attachOffset = Vec3{static_cast<float>(static_cast<X87>(p.x) - o.x),
                              static_cast<float>(static_cast<X87>(p.y) - o.y),
                              static_cast<float>(static_cast<X87>(p.z) - o.z)};
        return;
    }
    m_attachTransform = bone->worldTransform();
    const Mat44 inverse = bone->inverseWorldMatrix();    // MA 0x0004c250
    m_attachOffset = inverse.transformPoint(position()); // MA 0x001f65f0
}

// MA 0x00130bd0 (named maybe_MAEffect::RayTestEntity)
void MAEffect::rayTestEntity(const Ray& ray, float length, engine::SceneQueryResult& result) {
    engine::SceneQuery query;
    query.initRay(ray, length); // MA 0x00051f70
    query.type = static_cast<std::int32_t>(engine::SceneQueryType::Type3);
    query.wantDetails = true;
    // World::Get, the scene (+0x14). OpenMA: nothing without a scene.
    if (engine::SceneMgr* scene = World::get().sceneMgr())
        scene->rayQuery(query, result); // MA 0x0004b7c0
}

// MA 0x00130f40 MAEffect::ApplyDirectDamage
void MAEffect::applyDirectDamage() {
    if (!m_directDamageOn || m_directDamage == 0)
        return;
    MoeEntity* owner = m_library->findByUid(m_attachedUid, true); // MA 0x0006bf50
    if (!owner)
        return;
    MACorporal* building = owner->isExactly(classId("MABuilding")) ? asCorporal(owner) : nullptr;
    if (building) {
        // The building's direction from the effect, each component a float.
        const Vec3 e = position();
        const Vec3 b = building->position();
        const Vec3 d{static_cast<float>(static_cast<X87>(b.x) - e.x),
                     static_cast<float>(static_cast<X87>(b.y) - e.y),
                     static_cast<float>(static_cast<X87>(b.z) - e.z)};
        const Vec3 at = position();
        Ray ray;
        ray.origin = Vec3{static_cast<float>(at.x - static_cast<X87>(d.x) * kRayStepBack),
                          static_cast<float>(at.y - static_cast<X87>(d.y) * kRayStepBack),
                          static_cast<float>(at.z - static_cast<X87>(d.z) * kRayStepBack)};
        ray.dir = d;
        // OpenMA: the result starts empty, so a ray that hits nothing finds
        // no building (the original reads its stack's contents).
        engine::SceneQueryResult hit;
        rayTestEntity(ray, kRayLength, hit);
        if (!hit.node || hit.node->owner() != static_cast<void*>(owner)) // node +0x150
            return;
        // The impact is built as the constructor's (InitFromBody(null), MA
        // 0x0021b030) and filled in.
        MADamageMsg msg(owner, this);                    // MA 0x00188670 (receiver, sender)
        msg.impact.leverArm = ray.pointAt(hit.distance); // MA 0x001f7d50
        // The damage, read as unsigned, and a tenth of it in the impact's
        // +0x04 and +0x08 (the fields the inverse inertia takes in a
        // collision; the building's damage reads them).
        const X87 amount = static_cast<X87>(m_directDamage);
        msg.impact.invInertia =
            Vec3{static_cast<float>(amount * kImpactDamageShare), static_cast<float>(amount), 0.0f};
        msg.impact.normal = Vec3{0.0f, 1.0f, 0.0f};
        msg.impact.other = owner;
        msg.impact.contact = hit.leaf; // the result's +0x08
        msg.splash = false;
        owner->handleMessage(msg); // its receiver's slot 0, at once
        return;
    }
    MADamageMsg msg(owner, this);
    msg.impact.leverArm = Vec3{0.0f, 0.0f, 0.0f};
    msg.impact.other = this;
    msg.impact.normal = Vec3{0.0f, 1.0f, 0.0f};
    msg.impact.contact = nullptr;
    msg.splash = false;
    owner->handleMessage(msg);
}

// MA 0x001312f0 MAEffect::Update: the blast fires once its delay has run out
// (the delay counts down by the frame step while it is above 0 or NaN); the
// timed removal (after the direct hit and the destruction effect, slot 32)
// once the game time is past the kill time; then an attached effect follows
// its owner: an owner gone, or whose corporal flag 0x80000000 is clear, drops
// the attachment and ends the update there, without MACorporal's update; a
// skeleton attachment to an owner that is no longer a mech with a skeleton
// drops it too (MACorporal's update still runs).
void MAEffect::update(std::uint32_t dtMs) {
    const Timer& timer = engine::gameTimer();
    if (!m_blastDone) {
        if (!(m_blastDelay <= 0.0f)) {
            m_blastDelay = static_cast<float>(static_cast<X87>(m_blastDelay) - timer.frameDt());
        } else {
            m_blastDone = true;
            m_blast.fire(position(), this); // MA 0x000e7700, 0x0018ef00
        }
    }
    if (m_killPending && timer.gameTime() > static_cast<X87>(m_killTime)) {
        applyDirectDamage();
        spawnDestructionEffect(); // slot 32 (+0x80)
        setPendingDelete(true);   // MA 0x0006d6a0
    }
    if (m_attachedUid != 0) {
        MoeEntity* owner = m_library->findByUid(m_attachedUid, true);
        MACorporal* corporal = asCorporal(owner);
        // OpenMA: an owner that is no MACorporal counts as gone (the
        // original reads its +0x9c).
        if (!corporal || !(corporal->corporalFlags() & cf::Flag80000000)) {
            m_attachedUid = 0;
            return;
        }
        Vec3 at;
        if (!m_attachToSkeleton) {
            const Vec3 o = corporal->position();
            at = Vec3{static_cast<float>(static_cast<X87>(m_attachOffset.x) + o.x),
                      static_cast<float>(static_cast<X87>(m_attachOffset.y) + o.y),
                      static_cast<float>(static_cast<X87>(m_attachOffset.z) + o.z)};
        } else {
            engine::SceneNode* bone = owner->isExactly(classId("MAMech"))
                                          ? static_cast<const MAMech*>(owner)->torsoNode()
                                          : nullptr;
            if (!bone) {
                m_attachedUid = 0;
                MACorporal::update(dtMs); // MA 0x000e9530
                return;
            }
            at = bone->world().transformPoint(m_attachOffset); // node +0x110, MA 0x001f65f0
        }
        setPosition(at); // MA 0x000e76b0
    }
    MACorporal::update(dtMs);
}

// MA 0x00131490 MAEffect::SaveProperties
bool MAEffect::saveProperties(moe::PropertyBag& bag) {
    bag.set("EffectBlastDamage", Variant::makeUInt32(m_blast.amount()));
    bag.set("EffectBlastRadius", Variant::makeFloat(m_blast.radius()));
    bag.set("EffectBlastDelay", Variant::makeFloat(m_blastDelay));
    bag.set("EffectBlastDamageDone", Variant::makeInt32(m_blastDone ? 1 : 0));
    return MACorporal::saveProperties(bag); // MA 0x000eb690
}

// MA 0x00131740 MAEffect::LoadProperties: AsFloat's x87 results stored as
// floats; the done flag is the int32 being non-zero.
bool MAEffect::loadProperties(const moe::PropertyBag& bag) {
    m_blast.setAmount(bag.get("EffectBlastDamage", Variant::makeUInt32(m_blast.amount())).asUInt32());
    m_blast.setRadius(bag.get("EffectBlastRadius", Variant::makeFloat(m_blast.radius())).asFloat());
    m_blastDelay = bag.get("EffectBlastDelay", Variant::makeFloat(m_blastDelay)).asFloat();
    m_blastDone = bag.get("EffectBlastDamageDone", Variant::makeInt32(m_blastDone ? 1 : 0)).asInt32() != 0;
    return MACorporal::loadProperties(bag); // MA 0x000ecee0
}

MAEffect* asEffect(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MAEffect")) ? static_cast<MAEffect*>(entity) : nullptr;
}

const MAEffect* asEffect(const MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MAEffect")) ? static_cast<const MAEffect*>(entity) : nullptr;
}

} // namespace ma::game
