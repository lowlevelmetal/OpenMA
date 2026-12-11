#include "game/gui/MAComponentImage.h"

#include "engine/bootstrap/Registry.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "moe/PropertyBag.h"

#include <algorithm>

namespace ma::game {

// MA 0x0008f1a0 MAComponentImage::ctor
MAComponentImage::MAComponentImage() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x0008f290 MAComponentImage::dtor, MA 0x0008f360 MAComponentImage::ScalarDeletingDtor
MAComponentImage::~MAComponentImage() = default;

// MA 0x0008f300 MAComponentImage::Create
std::unique_ptr<engine::RuntimeObj> MAComponentImage::create() {
    return std::make_unique<MAComponentImage>();
}

std::uint32_t MAComponentImage::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentImage");
    return id;
}

MAComponentImage* MAComponentImage::from(engine::GoGuiComponent* component) {
    return component != nullptr && component->isKindOf(staticClassId())
               ? static_cast<MAComponentImage*>(component)
               : nullptr;
}

// MA 0x0008ed60 MAComponentImage::GetRuntimeClass
const moe::ClassInfo& MAComponentImage::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentImage");
    return info;
}

// MA 0x0008f990 MAComponentImage::LoadProperties
bool MAComponentImage::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_textureName = bag.get("TextureName", Variant::makeString(m_textureName)).asString();
    m_source = variantRect(bag.get("Source Rect", rectVariant(m_source)));
    m_colour = variantColour(bag.get("TextureColor", colourVariant(m_colour)));
    m_alpha = bag.get("TextureAlpha", Variant::makeInt32(m_alpha)).asInt32();
    if (bag.get("AdditiveBlend", Variant::makeInt32(0)).asInt32() != 0)
        m_blending = 3;
    m_blending = bag.get("TextureBlending", Variant::makeInt32(m_blending)).asInt32();
    m_parentStateRequired =
        bag.get("ParentStateRequiredToShow", Variant::makeInt32(m_parentStateRequired)).asInt32();
    return MAComponent::loadProperties(bag);
}

// MA 0x0008fd30 MAComponentImage::WriteAttributes
bool MAComponentImage::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("TextureName", Variant::makeString(m_textureName));
    bag.set("Source Rect", rectVariant(m_source));
    bag.set("TextureColor", colourVariant(m_colour));
    bag.set("TextureAlpha", Variant::makeInt32(m_alpha));
    bag.set("TextureBlending", Variant::makeInt32(m_blending));
    bag.set("ParentStateRequiredToShow", Variant::makeInt32(m_parentStateRequired));
    return MAComponent::saveProperties(bag);
}

// MA 0x0008efa0 MAComponentImage::Initialize
bool MAComponentImage::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    if (m_textureName.empty())
        return true;
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer);
    // OpenMA: no renderer, no texture (the original calls through it).
    if (renderer == nullptr)
        return false;
    return renderer->findTexture(m_textureName.c_str(), &m_texture); // slot 16
}

// MA 0x0008ed70 MAComponentImage::Release
void MAComponentImage::release() {
    if (m_texture != nullptr) {
        m_texture->release(); // slot 10
        m_texture = nullptr;
    }
    GoGuiComponent::release();
}

// MA 0x0008f070 MAComponentImage::Render
bool MAComponentImage::render() {
    if (!parentStateShows())
        return true;
    if (!MAComponent::render())
        return false;
    if (m_texture == nullptr)
        return true;
    engine::Sprite2DMgr* sprites = engine::Sprite2DMgr::get(); // MA 0x000111d0 SpriteBatch::Get
    std::int32_t width = 0;
    std::int32_t height = 0;
    m_texture->getSize(&width, &height); // slot 3
    const engine::GoGuiRect source = sourceRect(m_source, width, height);
    const Rgba8 colour = {m_colour[0], m_colour[1], m_colour[2], static_cast<std::uint8_t>(m_alpha)};
    // MA 0x00048d00, the colour's bytes as one dword.
    sprites->drawTexture(m_texture, rectInts(source).data(), rectInts(viewport()).data(), packColour(colour),
                         m_blending);
    return true;
}

// MA 0x0008f380 MAComponentImage::SetTexture
void MAComponentImage::setTexture(const std::string& name) {
    if (&name != &m_textureName)
        m_textureName = name;
    if (m_texture != nullptr) {
        m_texture->release(); // slot 10
        m_texture = nullptr;
    }
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer);
    if (renderer != nullptr)                                      // OpenMA: the original calls through it
        renderer->findTexture(m_textureName.c_str(), &m_texture); // slot 16
}

// MA 0x0008eff0
bool MAComponentImage::parentStateShows() const {
    return parentStateAllows(m_parentStateRequired);
}

// The clamp in MA 0x0008f070 (and MA 0x000a4330's copy)
engine::GoGuiRect MAComponentImage::sourceRect(const engine::GoGuiRect& source, std::int32_t textureWidth,
                                               std::int32_t textureHeight) {
    if (source.width == 0 || source.height == 0)
        return {0, 0, textureWidth, textureHeight};
    engine::GoGuiRect r = source;
    if (std::min(textureHeight, source.height) < 1)
        r.height = 0;
    else if (textureHeight < source.height)
        r.height = textureHeight;
    if (std::min(textureWidth, source.width) < 1)
        r.width = 0;
    else if (textureWidth < source.width)
        r.width = textureWidth;
    return r;
}

} // namespace ma::game
