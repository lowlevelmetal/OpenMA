#include "game/gui/MAComponentLink.h"

#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiRootComponent.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "moe/PropertyBag.h"

namespace ma::game {

namespace {

// 0x00384950: the class the link searches accept (0: any).
std::uint32_t g_linkClassFilter = 0;

} // namespace

// MA 0x000c3320 MAComponentLink::ctor
MAComponentLink::MAComponentLink() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000c32b0 MAComponentLink::dtor, MA 0x000c3360 MAComponentLink::ScalarDeletingDtor
MAComponentLink::~MAComponentLink() = default;

// MA 0x000c34b0 MAComponentLink::Create
std::unique_ptr<engine::RuntimeObj> MAComponentLink::create() {
    return std::make_unique<MAComponentLink>();
}

std::uint32_t MAComponentLink::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentLink");
    return id;
}

// MA 0x000c32a0 MAComponentLink::GetRuntimeClass
const moe::ClassInfo& MAComponentLink::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentLink");
    return info;
}

// MA 0x000c37c0 MAComponentLink::LoadProperties
bool MAComponentLink::loadProperties(const moe::DBPropertyBag& bag) {
    m_linkedId = bag.get("LinkedID", moe::Variant::makeUInt32(m_linkedId)).asUInt32();
    return MAComponent::loadProperties(bag);
}

// MA 0x000c36c0 MAComponentLink::WriteAttributes
bool MAComponentLink::saveProperties(moe::DBPropertyBag& bag) {
    bag.set("LinkedID", moe::Variant::makeUInt32(m_linkedId));
    return MAComponent::saveProperties(bag);
}

// MA 0x000c3540 MAComponentLink::Initialize
bool MAComponentLink::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    m_linked = findLinked(m_form, m_linkedId);
    return true;
}

// MA 0x000c33e0 MAComponentLink::Render
bool MAComponentLink::render() {
    if (!MAComponent::render())
        return false;
    engine::Sprite2DMgr* sprites = engine::Sprite2DMgr::get(); // MA 0x000111d0 SpriteBatch::Get
    const auto rect = rectInts(viewport());
    if (formShowsOutlines()) {
        sprites->drawRect(rect.data(), {0xff, 0xff, 0xff, 0x80}, nullptr); // MA 0x00047a20
        return true;
    }
    if (m_linked == nullptr)
        return true;
    if (m_linked->state() == kStatePressed)
        sprites->drawRect(rect.data(), {0x00, 0xff, 0xff, 0xff}, nullptr);
    else if (m_linked->state() == kStateFocused)
        sprites->drawRect(rect.data(), {0x00, 0x00, 0xff, 0xff}, nullptr);
    return true;
}

// MA 0x000c32f0
void MAComponentLink::setLinkClassFilter(std::uint32_t classId) {
    g_linkClassFilter = classId;
}

std::uint32_t MAComponentLink::linkClassFilter() {
    return g_linkClassFilter;
}

// MA 0x000c3380
engine::GoGuiComponent* MAComponentLink::findLinked(engine::GoGuiForm* form, std::uint32_t id) {
    if (form == nullptr)
        return nullptr;
    for (engine::DBNode* node = form->firstNode(); node != nullptr; node = node->nextNode()) {
        // OpenMA: a node that is not a component (a loaded form holds only
        // components) is skipped; the original reads +0x68 of every node.
        engine::GoGuiComponent* c = engine::GoGuiComponent::fromNode(node);
        if (c == nullptr || c->isKindOf(engine::GoGuiRootComponent::staticClassId())) // 0x003685c4
            continue;
        if (g_linkClassFilter != 0 && !c->isKindOf(g_linkClassFilter))
            continue;
        if (c->tabId() == id)
            return c;
    }
    return nullptr;
}

} // namespace ma::game
