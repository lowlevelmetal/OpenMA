#include "game/subobj/MASubObjRespondRotate.h"

#include "core/Math.h"
#include "core/Random.h"
#include "core/Transform.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/scene/SceneNode.h"
#include "game/world/roads/TransformVariant.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

// MA 0x001442f0 MASubObjRespondRotate::MASubObjRespondRotate
MASubObjRespondRotate::MASubObjRespondRotate() {
    m_respondCapable = true;
}

// MA 0x00144740 MASubObjRespondRotate::Create
std::unique_ptr<MoeEntity> MASubObjRespondRotate::create() {
    return std::make_unique<MASubObjRespondRotate>();
}

// MA 0x00144370 (scalar deleting), MA 0x001440b0 (the destructor), the
// listener's MA 0x001442e0
MASubObjRespondRotate::~MASubObjRespondRotate() = default;

// MA 0x001647d0 MAModSubObject::ResolveTemplate
bool MASubObjRespondRotate::validate(void* context, std::string& error) {
    return MAModSubObject::validate(context, error); // MA 0x00170970
}

// MA 0x001440f0 (unnamed)
const char* MASubObjRespondRotate::typeName() const {
    return "MASubObjRespondRotate";
}

// MA 0x001447f0 MASubObjRespondRotate::Reset
bool MASubObjRespondRotate::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    begin();
    return true;
}

// MA 0x00144270 (unnamed). OpenMA: the fields are taken from a
// MASubObjRespondRotate only (the original asks, ignores the answer and reads
// src's fields whatever src is).
void MASubObjRespondRotate::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MASubObjRespondRotate"))) {
        const auto& m = static_cast<const MASubObjRespondRotate&>(src);
        m_offset = m.m_offset;
        m_translateTime = m.m_translateTime;
        m_translateDelay = m.m_translateDelay;
    }
    MAModSubObject::copyFrom(src, keepIdentity);
}

// MA 0x001440a0 MASubObjRespondRotate::GetClassInfo
const moe::ClassInfo* MASubObjRespondRotate::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MASubObjRespondRotate");
    return info;
}

// MA 0x00144a20 (unnamed): the static string 0x388f0c.
const char* MASubObjRespondRotate::targetLabel() const {
    static std::string label;
    return respondLabel(label, "<Response> Rotate: ", m_respondState);
}

// MA 0x00142de0 (unnamed)
const char* MASubObjRespondRotate::helpText() const {
    return "Rotates a sub object in response to a game state";
}

// MA 0x00144580 MASubObjRespondRotate::Update. OpenMA: without a bound node
// nothing is turned (the original calls through the null node; the data
// always names one).
bool MASubObjRespondRotate::isActiveNow() {
    if (m_respondState != kRespondNone && !isActivated()) // MA 0x00214450
        return true;
    if (m_done)
        return true;
    const std::uint32_t elapsed = engine::gameTimer().gameTimeMs() - m_beginTime; // 0x364608
    if (elapsed < m_translateDelay)
        return true;
    const std::uint32_t moving = elapsed - m_translateDelay;
    float yaw;
    float pitch;
    float roll;
    if (moving > m_translateTime) {
        m_done = true;
        yaw = static_cast<float>(X87(m_startAngles.x) + X87(m_offset.x));
        pitch = static_cast<float>(X87(m_startAngles.y) + X87(m_offset.y));
        roll = static_cast<float>(X87(m_startAngles.z) + X87(m_offset.z));
    } else {
        // Unsigned to x87 (FILD, plus 2^32 when the sign bit is set), then
        // the division at x87 precision.
        const X87 t = static_cast<X87>(moving) / static_cast<X87>(m_translateTime);
        yaw = static_cast<float>(t * X87(m_offset.x) + X87(m_startAngles.x));
        pitch = static_cast<float>(t * X87(m_offset.y) + X87(m_startAngles.y));
        roll = static_cast<float>(t * X87(m_offset.z) + X87(m_startAngles.z));
    }
    SceneNode* bound = node(); // slot 29
    if (!bound)
        return true;
    Transform rotation;
    rotation.setEuler(yaw, pitch, roll); // MA 0x001f56c0 Transform::SetEuler2
    bound->setRotation(rotation);        // slot 13 (+0x34)
    return true;
}

// MA 0x00144730 MASubObjRespondRotate::Activate
void MASubObjRespondRotate::activateRespond() {
    MoeEntitySubModifier::activateRespond(); // MA 0x00214430
    begin();
}

// MA 0x001441c0 MASubObjRespondRotate::Deactivate. OpenMA: without a bound
// node nothing is turned.
void MASubObjRespondRotate::deactivateRespond() {
    MoeEntitySubModifier::deactivateRespond(); // MA 0x00214440
    m_done = true;
    SceneNode* bound = node();
    Transform rotation;
    rotation.setIdentityEuler(); // MA 0x001f56a0
    rotation.setEuler(static_cast<float>(X87(m_startAngles.x) + X87(m_offset.x)),
                      static_cast<float>(X87(m_startAngles.y) + X87(m_offset.y)),
                      static_cast<float>(X87(m_startAngles.z) + X87(m_offset.z))); // MA 0x001f5580
    if (bound)
        bound->setRotation(rotation); // slot 13 (+0x34)
}

// MA 0x00144240 MASubObjRespondRotate::IsDone
bool MASubObjRespondRotate::isDone() {
    return !isActivated() || m_done;
}

// MA 0x00144810 MASubObjRespondRotate::SaveProperties
bool MASubObjRespondRotate::saveProperties(moe::PropertyBag& bag) {
    Transform rotation;
    rotation.setEuler(m_offset.x, m_offset.y, m_offset.z);        // MA 0x001f56c0
    bag.set("TranslateRotation", variantFromTransform(rotation)); // MA 0x0011d640
    bag.set("TranslateTime", Variant::makeUInt32(m_translateTime));
    bag.set("TranslateDelay", Variant::makeUInt32(m_translateDelay));
    return MAModSubObject::saveProperties(bag);
}

// MA 0x00144b40 MASubObjRespondRotate::LoadProperties
bool MASubObjRespondRotate::loadProperties(const moe::PropertyBag& bag) {
    Transform zero;
    zero.setIdentityEuler();         // MA 0x001f56a0
    zero.setEuler(0.0f, 0.0f, 0.0f); // MA 0x001f56c0
    // MA 0x0011eff0, 0x0011d640 (unit G13's conversions)
    Transform rotation = variantAsTransform(bag.get("TranslateRotation", variantFromTransform(zero)));
    rotation.getEuler(&m_offset.x, &m_offset.y, &m_offset.z); // MA 0x001f5750
    m_translateTime = bag.get("TranslateTime", Variant::makeUInt32(m_translateTime)).asUInt32();
    m_translateDelay = bag.get("TranslateDelay", Variant::makeUInt32(m_translateDelay)).asUInt32();
    return MAModSubObject::loadProperties(bag);
}

// MA 0x001446a0 MASubObjRespondRotate::Begin. OpenMA: without a bound node
// the start angles stay (the original reads through the null node).
void MASubObjRespondRotate::begin() {
    m_beginTime = engine::gameTimer().gameTimeMs();
    if (SceneNode* bound = node()) {
        Transform rotation = bound->rotation(); // MA 0x0004c210, copied
        rotation.getEuler(&m_startAngles.x, &m_startAngles.y, &m_startAngles.z);
    }
    m_done = false;
}

} // namespace ma::game
