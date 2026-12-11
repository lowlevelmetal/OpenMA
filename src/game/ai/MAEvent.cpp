#include "game/ai/MAEvent.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "game/mission/triggers/MAMsg.h"
#include "game/mission/triggers/MATrigger.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;
using moe::Variant;

// MA 0x001260a0 (the constructor)
MAEvent::MAEvent() {
    m_flags |= engine::moe_flag::Group;
}

// MA 0x00126220 MAEvent::Create
std::unique_ptr<MoeEntity> MAEvent::create() {
    return std::make_unique<MAEvent>();
}

// MA 0x001260e0 MAEvent::ScalarDeletingDtor, MA 0x00125ec0
MAEvent::~MAEvent() = default;

// MA 0x00125ee0 MAEvent::IsValidParent
bool MAEvent::isValidParent(MoeEntity* parent) {
    if (parent == nullptr || !parent->isKindOf(classId("MAAIGroup")))
        return false;
    return MoeEntity::isValidParent(parent); // MA 0x00070d30 (true)
}

// MA 0x00125f20
const char* MAEvent::typeName() const {
    return "AI Event";
}

// MA 0x00126100 (named maybe_MAEvent::Activate). OpenMA: an entity outside
// a library finds no trigger (the original reads its library without a
// test).
bool MAEvent::activate() {
    if (!MAEntity::activate()) // MA 0x00103500
        return false;
    if (m_triggerId != 0 && m_library != nullptr) {
        MoeEntity* trigger = m_library->findByUid(m_triggerId, true); // MA 0x0006bf50
        if (MATrigger* t = asTrigger(trigger))
            t->addTarget(*this); // MA 0x00175f90
    }
    return true;
}

// MA 0x00126070 MAEvent::RemapEntityUID
void MAEvent::replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) {
    if (m_triggerId == oldUid)
        m_triggerId = newUid;
    MoeEntity::replaceSetMember(oldUid, newUid); // MA 0x0006dac0
}

// MA 0x00126020 MAEvent::CopyFrom. OpenMA: the fields are read only from
// another MAEvent (the original's kind test is an assertion whose answer is
// dropped).
void MAEvent::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(classId("MAEvent"))) {
        const auto& e = static_cast<const MAEvent&>(src);
        m_triggerId = e.m_triggerId;
        m_priority = e.m_priority;
    }
    MAEntity::copyFrom(src, keepIdentity); // MA 0x00103380
}

// MA 0x00125eb0 MAEvent::GetClassInfo
const moe::ClassInfo* MAEvent::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAEvent");
    return info;
}

// MA 0x00126300 MAEvent::SaveProperties
bool MAEvent::saveProperties(moe::PropertyBag& bag) {
    bag.set("TriggerID", Variant::makeUInt32(m_triggerId));
    bag.set("Priority", Variant::makeUInt32(m_priority));
    return MAEntity::saveProperties(bag); // MA 0x00103ae0
}

// MA 0x00126480 MAEvent::LoadProperties
bool MAEvent::loadProperties(const moe::PropertyBag& bag) {
    m_triggerId = bag.get("TriggerID", Variant::makeUInt32(m_triggerId)).asUInt32();
    m_priority = bag.get("Priority", Variant::makeUInt32(m_priority)).asUInt32();
    return MAEntity::loadProperties(bag); // MA 0x00103ff0
}

// MA 0x00125ff0 (unnamed)
void MAEvent::handleMessage(engine::MoeMsg& msg) {
    MAEntity::handleMessage(msg); // MA 0x0006d990
    if (msg.type() == MATriggerMsg::kType)
        m_triggered = true;
}

MAEvent* asEvent(MoeEntity* entity) {
    return entity && entity->isKindOf(classId("MAEvent")) ? static_cast<MAEvent*>(entity) : nullptr;
}

} // namespace ma::game
