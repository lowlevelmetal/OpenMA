#include "game/gui/MAComponentMsnImage.h"

#include "engine/bootstrap/Registry.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/player/GameOptions.h"
#include "moe/PropertyBag.h"

namespace ma::game {

// MA 0x000ae1f0 MAComponentMsnImage::ctor
MAComponentMsnImage::MAComponentMsnImage() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000ae090 MAComponentMsnImage::dtor, MA 0x000ae250 MAComponentMsnImage::ScalarDeletingDtor
MAComponentMsnImage::~MAComponentMsnImage() = default;

// MA 0x000ae350 MAComponentMsnImage::Create
std::unique_ptr<engine::RuntimeObj> MAComponentMsnImage::create() {
    return std::make_unique<MAComponentMsnImage>();
}

std::uint32_t MAComponentMsnImage::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentMsnImage");
    return id;
}

// MA 0x000ae080 MAComponentMsnImage::GetRuntimeClass
const moe::ClassInfo& MAComponentMsnImage::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentMsnImage");
    return info;
}

// MA 0x000ae820 MAComponentMsnImage::LoadProperties
bool MAComponentMsnImage::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_colour = variantColour(bag.get("TextureColor", colourVariant(m_colour))); // MA 0x00087fd0, 0x00088460
    m_alpha = bag.get("TextureAlpha", Variant::makeInt32(m_alpha)).asInt32();
    m_imageType = bag.get("MAMAImageType", Variant::makeInt32(m_imageType)).asInt32();
    m_grayRect = bag.get("GrayRectForNullTexture", Variant::makeBool(m_grayRect)).asInt32() != 0;
    return MAComponent::loadProperties(bag);
}

// MA 0x000ae510 MAComponentMsnImage::WriteAttributes
bool MAComponentMsnImage::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("TextureColor", colourVariant(m_colour));
    bag.set("TextureAlpha", Variant::makeInt32(m_alpha));
    bag.set("MAMAImageType", Variant::makeInt32(m_imageType));
    bag.set("GrayRectForNullTexture", Variant::makeInt32(m_grayRect ? 1 : 0));
    return MAComponent::saveProperties(bag);
}

// MA 0x000ae3b0 MAComponentMsnImage::Initialize
bool MAComponentMsnImage::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer);
    const GameOptions& options = GameOptions::get(); // MA 0x000e5620
    const std::string& path =
        m_imageType == kMapImage ? options.mapImage() : options.missionImage(); // +0x30, +0x24
    // OpenMA: without a renderer no texture is found (the original calls
    // through it).
    if (!path.empty() && renderer != nullptr)
        renderer->findTexture(path.c_str(), &m_texture); // slot 16
    return true;
}

// MA 0x000ae0b0 MAComponentMsnImage::Release
void MAComponentMsnImage::release() {
    if (m_texture != nullptr) {
        m_texture->release(); // slot 10
        m_texture = nullptr;
    }
    GoGuiComponent::release();
}

// MA 0x000ae270 MAComponentMsnImage::Render
bool MAComponentMsnImage::render() {
    if (!MAComponent::render())
        return false;
    engine::Sprite2DMgr* sprites = engine::Sprite2DMgr::get(); // MA 0x000111d0 SpriteBatch::Get
    const engine::GoGuiRect r = viewport();
    if (m_texture == nullptr) {
        if (m_grayRect)
            sprites->drawRect(rectInts(r).data(), kNullTextureColour, nullptr); // MA 0x00047a20
        return true;
    }
    std::int32_t width = 0;
    std::int32_t height = 0;
    m_texture->getSize(&width, &height); // slot 3
    const engine::GoGuiRect source = {0, 0, width, height};
    const Rgba8 colour = {m_colour[0], m_colour[1], m_colour[2], static_cast<std::uint8_t>(m_alpha)};
    // MA 0x00048d00, the colour's bytes as one dword.
    sprites->drawTexture(m_texture, rectInts(source).data(), rectInts(r).data(), packColour(colour),
                         kBlending);
    return true;
}

} // namespace ma::game
