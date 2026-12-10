#include "game/mission/actions/MAActionBroadcast.h"

#include "game/mission/actions/MAAction.h"
#include "game/world/World.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x00166600 (unnamed; the constructor)
MAActionBroadcast::MAActionBroadcast() {
    markAsSubclass();
}

// MA 0x00166720 MAActionBroadcast::Create
std::unique_ptr<MoeEntity> MAActionBroadcast::create() {
    return std::make_unique<MAActionBroadcast>();
}

// MA 0x00166640 (scalar deleting), MA 0x001664f0 (the destructor)
MAActionBroadcast::~MAActionBroadcast() = default;

// MA 0x00166550
const char* MAActionBroadcast::typeName() const {
    return "Action - Broadcast msg";
}

// MA 0x00166510 MAActionBroadcast::CopyFrom. OpenMA: from an
// MAActionBroadcast only (the original reads src's fields unchecked).
void MAActionBroadcast::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MAActionBroadcast"))) {
        const auto& s = static_cast<const MAActionBroadcast&>(src);
        m_textId = s.m_textId;
        m_seconds = s.m_seconds;
    }
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x001664e0 MAActionBroadcast::GetClassInfo
const moe::ClassInfo* MAActionBroadcast::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionBroadcast");
    return info;
}

// MA 0x001665e0 MAActionBroadcast::Execute
void MAActionBroadcast::perform(MoeEntity* /*source*/) {
    m_text = World::get().getText(m_textId); // MA 0x000cb1e0
    World::postAppMessage(
        reinterpret_cast<std::uintptr_t>(m_text.c_str()),
        static_cast<std::uintptr_t>(static_cast<std::uint32_t>(m_seconds))); // MA 0x000c7e30
}

// MA 0x00166800 MAActionBroadcast::SaveProperties
bool MAActionBroadcast::saveProperties(moe::PropertyBag& bag) {
    bag.set("m_nTextID", Variant::makeUInt32(m_textId));
    bag.set("m_nSeconds", Variant::makeInt32(m_seconds));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x00166980 MAActionBroadcast::LoadProperties
bool MAActionBroadcast::loadProperties(const moe::PropertyBag& bag) {
    m_textId = bag.get("m_nTextID", Variant::makeUInt32(m_textId)).asUInt32();
    m_seconds = bag.get("m_nSeconds", Variant::makeInt32(m_seconds)).asInt32();
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
