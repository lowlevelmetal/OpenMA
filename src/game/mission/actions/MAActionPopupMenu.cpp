#include "game/mission/actions/MAActionPopupMenu.h"

#include "engine/moe/AppBase.h"
#include "game/mission/actions/MAAction.h"
#include "moe/PropertyBag.h"

namespace ma::game {

using engine::MoeEntity;
using moe::Variant;

// MA 0x00168b60 (unnamed; the constructor)
MAActionPopupMenu::MAActionPopupMenu() {
    markAsSubclass();
}

// MA 0x00168d70 MAActionPopupMenu::Create
std::unique_ptr<MoeEntity> MAActionPopupMenu::create() {
    return std::make_unique<MAActionPopupMenu>();
}

// MA 0x00168b90 (scalar deleting), MA 0x00168a90 (the destructor)
MAActionPopupMenu::~MAActionPopupMenu() = default;

// MA 0x00168af0
const char* MAActionPopupMenu::typeName() const {
    return "Popup Menu";
}

// MA 0x00168ab0 MAActionPopupMenu::CopyFrom. OpenMA: from an
// MAActionPopupMenu only (the original reads src's fields unchecked).
void MAActionPopupMenu::copyFrom(const MoeEntity& src, bool keepIdentity) {
    if (!keepIdentity && src.isKindOf(engine::classId("MAActionPopupMenu"))) {
        const auto& s = static_cast<const MAActionPopupMenu&>(src);
        m_captionTextId = s.m_captionTextId;
        m_bodyTextId = s.m_bodyTextId;
    }
    MAAction::copyFrom(src, keepIdentity); // MA 0x0016f260
}

// MA 0x00168a80 MAActionPopupMenu::GetClassInfo
const moe::ClassInfo* MAActionPopupMenu::classInfo() const {
    static const moe::ClassInfo* const info = engine::moeClassInfo("MAActionPopupMenu");
    return info;
}

// MA 0x00168d30 MAActionPopupMenu::Execute
void MAActionPopupMenu::perform(MoeEntity* /*source*/) {
    engine::AppBase* app = engine::AppBase::instance(); // 0x368618
    if (app == nullptr)
        return;
    PopupMenuMessage message;
    message.flag = m_flag7c;
    message.bodyTextId = m_bodyTextId;
    message.captionTextId = m_captionTextId;
    app->handleMessage(2, reinterpret_cast<std::uintptr_t>(&message), 0);
}

// MA 0x00168e50 MAActionPopupMenu::SaveProperties
bool MAActionPopupMenu::saveProperties(moe::PropertyBag& bag) {
    bag.set("CaptionTextID", Variant::makeUInt32(m_captionTextId));
    bag.set("BodyTextID", Variant::makeUInt32(m_bodyTextId));
    return MAAction::saveProperties(bag); // MA 0x00070d30
}

// MA 0x00168fd0 MAActionPopupMenu::LoadProperties
bool MAActionPopupMenu::loadProperties(const moe::PropertyBag& bag) {
    m_captionTextId = bag.get("CaptionTextID", Variant::makeUInt32(m_captionTextId)).asUInt32();
    m_bodyTextId = bag.get("BodyTextID", Variant::makeUInt32(m_bodyTextId)).asUInt32();
    return MAAction::loadProperties(bag); // MA 0x00070d30
}

} // namespace ma::game
