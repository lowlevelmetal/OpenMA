#include "game/gui/MAComponentConditionalImage.h"

#include "engine/bootstrap/Registry.h"
#include "moe/PropertyBag.h"

namespace ma::game {

// MA 0x000a67d0 MAComponentConditionalImage::ctor
MAComponentConditionalImage::MAComponentConditionalImage() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
    (void)m_unknownC8;
}

// MA 0x000a66f0 MAComponentConditionalImage::dtor
// MA 0x000a6810 MAComponentConditionalImage::ScalarDeletingDtor
MAComponentConditionalImage::~MAComponentConditionalImage() = default;

// MA 0x000a6840 MAComponentConditionalImage::Create
std::unique_ptr<engine::RuntimeObj> MAComponentConditionalImage::create() {
    return std::make_unique<MAComponentConditionalImage>();
}

std::uint32_t MAComponentConditionalImage::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentConditionalImage");
    return id;
}

// MA 0x000a66e0 MAComponentConditionalImage::GetRuntimeClass
const moe::ClassInfo& MAComponentConditionalImage::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentConditionalImage");
    return info;
}

// MA 0x000a6b50 MAComponentConditionalImage::LoadProperties
bool MAComponentConditionalImage::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_playerId = bag.get("PlayerID", Variant::makeUInt32(m_playerId)).asUInt32();
    m_zoomOnly = bag.get("ZoomOnlyDisplay", Variant::makeInt32(m_zoomOnly ? 1 : 0)).asInt32() != 0;
    return MAComponentImage::loadProperties(bag);
}

// MA 0x000a6960 MAComponentConditionalImage::WriteAttributes
bool MAComponentConditionalImage::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("PlayerID", Variant::makeUInt32(m_playerId));
    bag.set("ZoomOnlyDisplay", Variant::makeInt32(m_zoomOnly ? 1 : 0));
    return MAComponentImage::saveProperties(bag);
}

// MA 0x000a6830 MAComponentConditionalImage::Render
bool MAComponentConditionalImage::render() {
    return MAComponentImage::render();
}

} // namespace ma::game
