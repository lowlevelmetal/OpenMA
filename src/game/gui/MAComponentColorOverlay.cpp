#include "game/gui/MAComponentColorOverlay.h"

#include "engine/bootstrap/Registry.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "moe/PropertyBag.h"

#include <bit>

namespace ma::game {

namespace {

// 32-bit sums of the original's integers, which wrap.
std::int32_t add32(std::int32_t a, std::int32_t b) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) + static_cast<std::uint32_t>(b));
}
std::int32_t sub32(std::int32_t a, std::int32_t b) {
    return static_cast<std::int32_t>(static_cast<std::uint32_t>(a) - static_cast<std::uint32_t>(b));
}

// 1/255 as the executable stores it (the float 0x3b808081 at 0x002e97f4).
constexpr float kInv255 = std::bit_cast<float>(0x3b808081u);

} // namespace

// MA 0x000a55b0 MAComponentColorOverlay::ctor
MAComponentColorOverlay::MAComponentColorOverlay() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000a5360 MAComponentColorOverlay::dtor, MA 0x000a5650 MAComponentColorOverlay::ScalarDeletingDtor
MAComponentColorOverlay::~MAComponentColorOverlay() = default;

// MA 0x000a57b0 MAComponentColorOverlay::Create
std::unique_ptr<engine::RuntimeObj> MAComponentColorOverlay::create() {
    return std::make_unique<MAComponentColorOverlay>();
}

std::uint32_t MAComponentColorOverlay::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentColorOverlay");
    return id;
}

MAComponentColorOverlay* MAComponentColorOverlay::from(engine::GoGuiComponent* component) {
    return component != nullptr && component->isKindOf(staticClassId())
               ? static_cast<MAComponentColorOverlay*>(component)
               : nullptr;
}

// MA 0x000a5350 MAComponentColorOverlay::GetRuntimeClass
const moe::ClassInfo& MAComponentColorOverlay::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentColorOverlay");
    return info;
}

// MA 0x000a61e0 MAComponentColorOverlay::LoadProperties
bool MAComponentColorOverlay::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_overlayColour = variantColour(bag.get("OverlayColor", colourVariant(m_overlayColour)));
    m_overlayAlpha = bag.get("OverlayAlpha", Variant::makeFloat(m_overlayAlpha)).asFloat();
    m_blending = bag.get("OverlayBlending", Variant::makeInt32(m_blending)).asInt32();
    m_playerId = bag.get("PlayerID", Variant::makeUInt32(m_playerId)).asUInt32();
    m_onlyWhenZoomed =
        bag.get("DisplayOnlyWhenZoomed", Variant::makeInt32(m_onlyWhenZoomed ? 1 : 0)).asInt32() != 0;
    m_frameEnabled = bag.get("EnableFrame", Variant::makeBool(m_frameEnabled)).asInt32() != 0;
    m_frameInset = bag.get("FrameInset", Variant::makeInt32(m_frameInset)).asInt32();
    m_frameThickness = bag.get("FrameThickNess", Variant::makeInt32(m_frameThickness)).asInt32();
    m_frameColour = variantColour(bag.get("FrameColor", colourVariant(m_frameColour)));
    m_frameAlpha = bag.get("FrameAlpha", Variant::makeFloat(m_frameAlpha)).asFloat();
    return MAComponent::loadProperties(bag);
}

// MA 0x000a5ae0 MAComponentColorOverlay::WriteAttributes
bool MAComponentColorOverlay::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("OverlayColor", colourVariant(m_overlayColour));
    bag.set("OverlayAlpha", Variant::makeFloat(m_overlayAlpha));
    bag.set("OverlayBlending", Variant::makeInt32(m_blending));
    bag.set("PlayerID", Variant::makeUInt32(m_playerId));
    bag.set("DisplayOnlyWhenZoomed", Variant::makeInt32(m_onlyWhenZoomed ? 1 : 0));
    bag.set("EnableFrame", Variant::makeInt32(m_frameEnabled ? 1 : 0));
    bag.set("FrameInset", Variant::makeInt32(m_frameInset));
    bag.set("FrameThickNess", Variant::makeInt32(m_frameThickness));
    bag.set("FrameColor", colourVariant(m_frameColour));
    bag.set("FrameAlpha", Variant::makeFloat(m_frameAlpha));
    return MAComponent::saveProperties(bag);
}

// MA 0x000a5810 MAComponentColorOverlay::Initialize
bool MAComponentColorOverlay::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    if (m_material == nullptr) {
        engine::mgD3DRenderer* renderer = nullptr;
        engine::mgD3DRenderer::getChecked(&renderer);
        if (renderer != nullptr) {
            renderer->createMaterial(0, &m_material); // slot 13
            engine::MaterialRenderState state;
            state.construct();   // MA 0x0003d530
            state.setDefaults(); // MA 0x0003d550
            state.mask |= 0x1 | 0x20;
            state.bits = (state.bits & ~0x2u & ~0x200u) | 0x1;
            // OpenMA: a renderer that made no material (a test's) leaves it
            // null; the original's always makes one.
            if (m_material != nullptr)
                m_material->setRenderState(state); // slot 4
        }
    }
    if (m_material != nullptr) {
        // The material's own state is changed in place and set again.
        engine::MaterialRenderState state = *m_material->renderState(); // slot 5
        state.setBlend(m_blending);
        m_material->setRenderState(state); // slot 4
    }
    if (m_blending == 2)
        m_overlayColour[3] = static_cast<std::uint8_t>(ftol32(static_cast<X87>(m_overlayAlpha) * 128.0f));
    else
        m_overlayColour[3] = 0x80;
    return true;
}

// MA 0x000a5380 MAComponentColorOverlay::Release
void MAComponentColorOverlay::release() {
    if (m_material != nullptr) {
        m_material->release(); // slot 14
        m_material = nullptr;
    }
    GoGuiComponent::release();
}

// MA 0x000a5670 MAComponentColorOverlay::Render
bool MAComponentColorOverlay::render() {
    if (!MAComponent::render())
        return false;
    engine::GoGuiRect r = viewport();
    engine::Sprite2DMgr* sprites = engine::Sprite2DMgr::get(); // MA 0x000111d0 SpriteBatch::Get
    switch (m_blending) {
    case 1:
    case 2:
        sprites->drawRect(rectInts(r).data(), m_overlayColour, nullptr); // MA 0x00047a20
        break;
    case 3:
    case 4:
        sprites->drawRect(rectInts(r).data(), m_overlayColour, m_material);
        break;
    default:
        break;
    }
    if (!m_frameEnabled)
        return true;
    const std::int32_t inset = m_frameInset;
    r.x = add32(r.x, inset);
    r.y = add32(r.y, inset);
    r.width = sub32(r.width, add32(inset, inset));
    r.height = sub32(r.height, add32(inset, inset));
    const Rgba8 colour = {m_frameColour[0], m_frameColour[1], m_frameColour[2],
                          static_cast<std::uint8_t>(ftol32(static_cast<X87>(m_frameAlpha) * 128.0f))};
    if (m_frameThickness == 1)
        sprites->drawFrame(rectInts(r).data(), colour); // MA 0x00048780
    else
        sprites->drawThickFrame(rectInts(r).data(), colour, m_frameThickness); // MA 0x000480a0
    return true;
}

// MA 0x00084eb0 (named MAFrontEnd::Helper_84eb0; OpenMA: SetOverlayColor)
void MAComponentColorOverlay::setOverlayColour(const Rgba8& colour) {
    m_overlayColour = colour;
    m_overlayAlpha = static_cast<float>(static_cast<X87>(colour[3]) * kInv255);
}

} // namespace ma::game
