#include "game/fx/MAEffectShield.h"

#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/scene/SceneNode.h"
#include "game/mech/MAMessages.h"
#include "game/subobj/MAModSubObjectShield.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;
namespace {

// The ripple a hit starts (0x41f00000, 0x40a00000).
constexpr float kRippleFrequency = 30.0f;
constexpr float kRippleAmplitude = 5.0f;

} // namespace

// MA 0x00130180 MAEffectShield::MAEffectShield
MAEffectShield::MAEffectShield() = default;

// MA 0x001303f0 (scalar deleting), MA 0x001301e0
MAEffectShield::~MAEffectShield() = default;

// MA 0x00130340 MAEffectShield::Create
std::unique_ptr<MoeEntity> MAEffectShield::create() {
    return std::make_unique<MAEffectShield>();
}

// MA 0x00130290
const char* MAEffectShield::typeName() const {
    return "Shield Effect";
}

// MA 0x00130170 MAEffectShield::GetClassInfo
const moe::ClassInfo* MAEffectShield::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAEffectShield");
    return info;
}

// MA 0x00130210
bool MAEffectShield::activate() {
    if (!MAEffect::activate()) // MA 0x00130820
        return false;
    setCollidable(true); // slot 5 (+0x14)
    return true;
}

// MA 0x001302a0: the original copies this shield's radius into the source
// (the template), not the source's into this one; the source keeps the
// value. The original asks IsKindOf(MAEffectShield) of the source and
// ignores the answer. OpenMA: the write goes only to an MAEffectShield.
void MAEffectShield::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MAEffectShield"))) {
        // The template is written through the const reference the port's
        // slot takes, as the original writes it.
        const_cast<MAEffectShield&>(static_cast<const MAEffectShield&>(src)).m_radius = m_radius;
    }
    MAEffect::copyFrom(src, keepIdentity); // MA 0x00130970
}

// MA 0x001304a0 MAEffectShield::Update: the node scaled to the radius (its
// slot 14); attached to the parent (MAEffect::AttachTo, not to a skeleton)
// while not attached; the strength recharges by rate * frame step, up to its
// maximum (the sum computed before the comparison; a NaN keeps the sum);
// then MAEffect's update.
void MAEffectShield::update(std::uint32_t dtMs) {
    if (m_node)                                               // OpenMA: the original calls through the node
        m_node->setScale(Vec3{m_radius, m_radius, m_radius}); // slot 14 (+0x38)
    if (parent() && m_attachedUid == 0)
        attachTo(parent(), false); // MA 0x00130d30
    X87 strength = static_cast<X87>(m_rechargeRate) * engine::gameTimer().frameDt() + m_strength;
    if (strength > m_maxStrength)
        strength = m_maxStrength;
    m_strength = static_cast<float>(strength);
    MAEffect::update(dtMs); // MA 0x001312f0
}

// MA 0x00130530 MAEffectShield::ApplyDamage: MACorporal's; then the hit
// point (the impact's +0x20) in the node's space, negated, goes to the
// shield modifier of the shield's tree (a post-order walk from the shield,
// MA 0x0006d900).
void MAEffectShield::applyDamage(const engine::MoeMsg& msg, bool wasAlive, bool isAlive) {
    MACorporal::applyDamage(msg, wasAlive, isAlive); // MA 0x000e7080
    // OpenMA: the message is a damage message (the original reads its +0x38
    // as one), and the node exists (the original calls through it).
    const MADamageMsg* damage = MADamageMsg::from(msg);
    if (!damage || !m_node)
        return;
    const Mat44 inverse = m_node->inverseWorldMatrix();                 // MA 0x0004c250
    const Vec3 local = inverse.transformPoint(damage->impact.leverArm); // MA 0x001f65f0
    const Vec3 direction{-local.x, -local.y, -local.z};
    engine::traversePostOrder(*this, [&](MoeEntity& e) { return notifyShieldModifier(e, &direction); });
}

// MA 0x001302e0 MAEffectShield::NotifyShieldModifier
bool MAEffectShield::notifyShieldModifier(MoeEntity& modifier, const Vec3* direction) {
    if (!modifier.isExactly(classId("MAModSubObjectShield")))
        return true;
    if (direction) {
        static_cast<MAModSubObjectShield*>(&modifier)->onHit(*direction); // MA 0x00145de0
        static_cast<MAModSubObjectShield*>(&modifier)->setRipple(kRippleFrequency,
                                                                 kRippleAmplitude); // +0xfc, +0x100
    }
    return false;
}

// MA 0x001305d0 MAEffectShield::SaveProperties
bool MAEffectShield::saveProperties(moe::PropertyBag& bag) {
    bag.set("Radius", Variant::makeFloat(m_radius));
    return MAEffect::saveProperties(bag); // MA 0x00131490
}

// MA 0x001306b0 MAEffectShield::LoadProperties
bool MAEffectShield::loadProperties(const moe::PropertyBag& bag) {
    m_radius = bag.get("Radius", Variant::makeFloat(m_radius)).asFloat();
    return MAEffect::loadProperties(bag); // MA 0x00131740
}

} // namespace ma::game
