#include "game/subobj/MASubObjRespondTranslate.h"

#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/scene/SceneNode.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using engine::SceneNode;
using moe::Variant;

// MA 0x00144f90 MASubObjRespondTranslate::MASubObjRespondTranslate
MASubObjRespondTranslate::MASubObjRespondTranslate() {
    m_respondCapable = true;
}

// MA 0x00145390 MASubObjRespondTranslate::Create
std::unique_ptr<MoeEntity> MASubObjRespondTranslate::create() {
    return std::make_unique<MASubObjRespondTranslate>();
}

// MA 0x00145010 (scalar deleting), MA 0x00144de0 (the destructor), the
// listener's MA 0x00144f80
MASubObjRespondTranslate::~MASubObjRespondTranslate() = default;

// MA 0x001647d0 MAModSubObject::ResolveTemplate
bool MASubObjRespondTranslate::validate(void* context, std::string& error) {
    return MAModSubObject::validate(context, error); // MA 0x00170970
}

// MA 0x00144e20 (unnamed)
const char* MASubObjRespondTranslate::typeName() const {
    return "MASubObjRespondTranslate";
}

// MA 0x00145440 MASubObjRespondTranslate::Reset
bool MASubObjRespondTranslate::activate() {
    if (!MAModSubObject::activate()) // MA 0x00122440
        return false;
    captureStart();
    return true;
}

// MA 0x00144f20 (unnamed). OpenMA: the fields are taken from a
// MASubObjRespondTranslate only (the original asks, ignores the answer and
// reads src's fields whatever src is).
void MASubObjRespondTranslate::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (src.isKindOf(classId("MASubObjRespondTranslate"))) {
        const auto& m = static_cast<const MASubObjRespondTranslate&>(src);
        m_offset = m.m_offset;
        m_translateTime = m.m_translateTime;
        m_translateDelay = m.m_translateDelay;
    }
    MAModSubObject::copyFrom(src, keepIdentity);
}

// MA 0x00144dd0 MASubObjRespondTranslate::GetClassInfo
const moe::ClassInfo* MASubObjRespondTranslate::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MASubObjRespondTranslate");
    return info;
}

// MA 0x001456b0 (unnamed): the static string 0x388f28.
const char* MASubObjRespondTranslate::targetLabel() const {
    static std::string label;
    return respondLabel(label, "<Response> Translate: ", m_respondState);
}

// MA 0x00144e10 (unnamed)
const char* MASubObjRespondTranslate::helpText() const {
    return "Translates the object in response to a game state";
}

// MA 0x001451d0 MASubObjRespondTranslate::Update. OpenMA: without a bound
// node nothing is moved (the original calls through the null node).
bool MASubObjRespondTranslate::isActiveNow() {
    if (m_respondState != kRespondNone && !isActivated()) // MA 0x00214450
        return true;
    if (m_done)
        return true;
    const std::uint32_t elapsed = engine::gameTimer().gameTimeMs() - m_beginTime; // 0x364608
    if (elapsed < m_translateDelay)
        return true;
    const std::uint32_t moving = elapsed - m_translateDelay;
    Vec3 position;
    if (moving > m_translateTime) {
        m_done = true;
        position.x = static_cast<float>(X87(m_offset.x) + X87(m_startPosition.x));
        position.y = static_cast<float>(X87(m_offset.y) + X87(m_startPosition.y));
        position.z = static_cast<float>(X87(m_offset.z) + X87(m_startPosition.z));
    } else {
        const X87 t = static_cast<X87>(moving) / static_cast<X87>(m_translateTime);
        const X87 dx = t * X87(m_offset.x);                       // kept on the stack
        const float dy = static_cast<float>(t * X87(m_offset.y)); // stored
        const float dz = static_cast<float>(t * X87(m_offset.z)); // stored
        position.x = static_cast<float>(dx + X87(m_startPosition.x));
        position.y = static_cast<float>(X87(dy) + X87(m_startPosition.y));
        position.z = static_cast<float>(X87(dz) + X87(m_startPosition.z));
    }
    if (SceneNode* bound = node())    // slot 29
        bound->setPosition(position); // slot 12 (+0x30)
    return true;
}

// MA 0x001452f0 MASubObjRespondTranslate::Activate
void MASubObjRespondTranslate::activateRespond() {
    MoeEntitySubModifier::activateRespond(); // MA 0x00214430
    captureStart();
}

// MA 0x00145330 MASubObjRespondTranslate::Deactivate. OpenMA: without a bound
// node nothing is moved.
void MASubObjRespondTranslate::deactivateRespond() {
    MoeEntitySubModifier::deactivateRespond(); // MA 0x00214440
    m_done = true;
    SceneNode* bound = node();
    const Vec3 position{static_cast<float>(X87(m_offset.x) + X87(m_startPosition.x)),
                        static_cast<float>(X87(m_offset.y) + X87(m_startPosition.y)),
                        static_cast<float>(X87(m_offset.z) + X87(m_startPosition.z))};
    if (bound)
        bound->setPosition(position); // slot 12 (+0x30)
}

// MA 0x00144ef0 MASubObjRespondTranslate::IsDone
bool MASubObjRespondTranslate::isDone() {
    return !isActivated() || m_done;
}

// MA 0x00145490 MASubObjRespondTranslate::SaveProperties
bool MASubObjRespondTranslate::saveProperties(moe::PropertyBag& bag) {
    bag.set("TranslateOffset", Variant::makeVec3(m_offset));
    bag.set("TranslateTime", Variant::makeUInt32(m_translateTime));
    bag.set("TranslateDelay", Variant::makeUInt32(m_translateDelay));
    return MAModSubObject::saveProperties(bag);
}

// MA 0x001457d0 MASubObjRespondTranslate::LoadProperties
bool MASubObjRespondTranslate::loadProperties(const moe::PropertyBag& bag) {
    m_offset = bag.get("TranslateOffset", Variant::makeVec3(m_offset)).asVec3();
    m_translateTime = bag.get("TranslateTime", Variant::makeUInt32(m_translateTime)).asUInt32();
    m_translateDelay = bag.get("TranslateDelay", Variant::makeUInt32(m_translateDelay)).asUInt32();
    return MAModSubObject::loadProperties(bag);
}

// The common part of MA 0x00145440 and MA 0x001452f0: the time, then the
// bound node's position (MA 0x0004c200), then not done. OpenMA: without a
// bound node the start position stays (the original reads through the null
// node).
void MASubObjRespondTranslate::captureStart() {
    m_beginTime = engine::gameTimer().gameTimeMs();
    if (SceneNode* bound = node()) // slot 29
        m_startPosition = bound->position();
    m_done = false;
}

} // namespace ma::game
