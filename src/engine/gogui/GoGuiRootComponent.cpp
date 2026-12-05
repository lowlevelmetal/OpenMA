#include "engine/gogui/GoGuiRootComponent.h"

#include "engine/bootstrap/Registry.h"
#include "moe/PropertyBag.h"

namespace ma::engine {

// MA 0x0006b070 GoGuiRootComponent::ctor
GoGuiRootComponent::GoGuiRootComponent() {
    m_viewportX = 0;
    m_viewportY = 0;
    m_viewportWidth = 0;
    m_viewportHeight = 0;
    m_flags &= ~kNodeFlag10;
    m_componentFlags &= ~kFlag8;
}

// MA 0x0006af20 GoGuiRootComponent::dtor, MA 0x0006b0f0 GoGuiRootComponent::ScalarDeletingDtor
GoGuiRootComponent::~GoGuiRootComponent() = default;

// MA 0x0006b110 GoGuiRootComponent::Create
std::unique_ptr<RuntimeObj> GoGuiRootComponent::create() {
    return std::make_unique<GoGuiRootComponent>();
}

std::uint32_t GoGuiRootComponent::staticClassId() {
    static const std::uint32_t id = engine::classId("GoGuiRootComponent");
    return id;
}

// MA 0x0006af10 GoGuiRootComponent::GetRuntimeClass
const moe::ClassInfo& GoGuiRootComponent::runtimeClass() const {
    static const moe::ClassInfo& info = runtimeClassNamed("GoGuiRootComponent");
    return info;
}

// MA 0x0006b5b0 GoGuiRootComponent::LoadProperties
bool GoGuiRootComponent::loadProperties(const moe::DBPropertyBag& bag) {
    m_formX = bag.get("FormX", moe::Variant::makeInt32(m_formX)).asInt32();
    m_formY = bag.get("FormY", moe::Variant::makeInt32(m_formY)).asInt32();
    m_formWidth = bag.get("FormWidth", moe::Variant::makeInt32(m_formWidth)).asInt32();
    m_formHeight = bag.get("FormHeight", moe::Variant::makeInt32(m_formHeight)).asInt32();
    m_demoInterrupt =
        bag.get("Demo Interrupt", moe::Variant::makeInt32(m_demoInterrupt ? 1 : 0)).asInt32() != 0;
    return GoGuiComponent::loadProperties(bag);
}

// MA 0x0006b260 GoGuiRootComponent::SaveProperties (named WriteAttributes before)
bool GoGuiRootComponent::saveProperties(moe::DBPropertyBag& bag) {
    bag.set("FormX", moe::Variant::makeInt32(m_formX));
    bag.set("FormY", moe::Variant::makeInt32(m_formY));
    bag.set("FormWidth", moe::Variant::makeInt32(m_formWidth));
    bag.set("FormHeight", moe::Variant::makeInt32(m_formHeight));
    bag.set("Demo Interrupt", moe::Variant::makeInt32(m_demoInterrupt ? 1 : 0));
    return GoGuiComponent::saveProperties(bag);
}

// MA 0x0006af50 GoGuiRootComponent::Initialize
bool GoGuiRootComponent::initialize() {
    return GoGuiComponent::initialize();
}

// MA 0x0006af60 GoGuiRootComponent::Release
void GoGuiRootComponent::release() {
    GoGuiComponent::release();
}

} // namespace ma::engine
