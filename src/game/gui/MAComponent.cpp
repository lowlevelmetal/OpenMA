#include "game/gui/MAComponent.h"

#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiForm.h"

namespace ma::game {

// MA 0x000c3930 MAComponent::ctor
MAComponent::MAComponent() {
    m_componentFlags |= kFlag1 | kFlag8;
}

// MA 0x000c3890 MAComponent::dtor, MA 0x000c3960 MAComponent::ScalarDeletingDtor
MAComponent::~MAComponent() = default;

// MA 0x000c3980 MAComponent::Create
std::unique_ptr<engine::RuntimeObj> MAComponent::create() {
    return std::make_unique<MAComponent>();
}

std::uint32_t MAComponent::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponent");
    return id;
}

// MA 0x000c3880 MAComponent::GetRuntimeClass
const moe::ClassInfo& MAComponent::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponent");
    return info;
}

// MA 0x000c38f0 MAComponent::ReadAttributes
bool MAComponent::loadProperties(const moe::DBPropertyBag& bag) {
    return GoGuiComponent::loadProperties(bag);
}

// MA 0x000c3900 MAComponent::WriteAttributes
bool MAComponent::saveProperties(moe::DBPropertyBag& bag) {
    return GoGuiComponent::saveProperties(bag);
}

// MA 0x00087f50, MA 0x0008eff0, MA 0x000b0fa0, MA 0x000c40f0 (the classes'
// copies; each caller cites its own)
bool MAComponent::parentStateAllows(std::int32_t required) const {
    if (required == kShowAnyState)
        return true;
    const GoGuiComponent* parent = GoGuiComponent::fromNode(m_parent);
    if (parent == nullptr)
        return false;
    if (required == kShowFocusedOrPressed)
        return parent->state() == kStateFocused || parent->state() == kStatePressed;
    return parent->state() == required;
}

bool MAComponent::formShowsOutlines() const {
    return m_form != nullptr && (m_form->formFlags() & engine::GoGuiForm::kEditHandles) != 0;
}

bool MAComponent::formFlag3c() const {
    return m_form != nullptr && m_form->flag3c();
}

bool MAComponent::isDrawnByForm() const {
    if (m_form == nullptr || !m_form->isVisible())
        return false;
    for (const engine::DBNode* node = this; node != nullptr; node = node->parent()) {
        const GoGuiComponent* c = GoGuiComponent::fromNode(const_cast<engine::DBNode*>(node));
        if (c == nullptr || !c->isVisible())
            return false;
    }
    return true;
}

} // namespace ma::game
