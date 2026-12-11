#include "game/gui/MAComponentPowerupIcon.h"

#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/gui/G34Pending.h"
#include "game/gui/MAComponentImage.h"
#include "game/pickups/MAPowerUp.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "moe/PropertyBag.h"

namespace ma::game {

namespace pending = pendingG34;

// MA 0x000a45f0 MAComponentPowerupIcon::ctor
MAComponentPowerupIcon::MAComponentPowerupIcon() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000a4540 MAComponentPowerupIcon::dtor, MA 0x000a45d0 MAComponentPowerupIcon::ScalarDeletingDtor
MAComponentPowerupIcon::~MAComponentPowerupIcon() = default;

// MA 0x000a46d0 MAComponentPowerupIcon::Create
std::unique_ptr<engine::RuntimeObj> MAComponentPowerupIcon::create() {
    return std::make_unique<MAComponentPowerupIcon>();
}

std::uint32_t MAComponentPowerupIcon::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentPowerupIcon");
    return id;
}

// MA 0x000a4080 MAComponentPowerupIcon::GetRuntimeClass
const moe::ClassInfo& MAComponentPowerupIcon::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentPowerupIcon");
    return info;
}

// MA 0x000a4ca0 MAComponentPowerupIcon::LoadProperties
bool MAComponentPowerupIcon::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_playerId = bag.get("PlayerID", Variant::makeUInt32(m_playerId)).asUInt32();
    m_testImage = bag.get("TestImage", Variant::makeString(m_testImage)).asString();
    m_colour = variantColour(bag.get("ImageColor", colourVariant(m_colour)));
    m_alpha = bag.get("ImageAlpha", Variant::makeFloat(m_alpha)).asFloat();
    m_fadeTime = bag.get("ImageFadeTime", Variant::makeFloat(m_fadeTime)).asFloat();
    m_blending = bag.get("ImageBlending", Variant::makeInt32(m_blending)).asInt32();
    m_source = variantRect(bag.get("Source Rect", rectVariant(m_source)));
    m_drawAlpha = m_alpha; // OpenMA
    return MAComponent::loadProperties(bag);
}

// MA 0x000a5050 MAComponentPowerupIcon::WriteAttributes
bool MAComponentPowerupIcon::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("PlayerID", Variant::makeUInt32(m_playerId));
    bag.set("TestImage", Variant::makeString(m_testImage));
    bag.set("ImageColor", colourVariant(m_colour));
    bag.set("ImageAlpha", Variant::makeFloat(m_alpha));
    bag.set("ImageFadeTime", Variant::makeFloat(m_fadeTime));
    bag.set("ImageBlending", Variant::makeInt32(m_blending));
    bag.set("Source Rect", rectVariant(m_source));
    return MAComponent::saveProperties(bag);
}

// MA 0x000a42d0 MAComponentPowerupIcon::Initialize
bool MAComponentPowerupIcon::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    if (m_form == nullptr || !m_form->flag3c() || m_testImage.empty())
        return true;
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer);
    if (renderer == nullptr) // OpenMA: the original calls through it
        return false;
    return renderer->findTexture(m_testImage.c_str(), &m_texture); // slot 16
}

// MA 0x000a4090 MAComponentPowerupIcon::Release
void MAComponentPowerupIcon::release() {
    if (m_texture != nullptr) {
        m_texture->release(); // slot 10
        m_texture = nullptr;
    }
    GoGuiComponent::release();
}

// MA 0x000a4330 MAComponentPowerupIcon::Render
bool MAComponentPowerupIcon::render() {
    if (!MAComponent::render())
        return false;
    if (formShowsOutlines())
        engine::Sprite2DMgr::get()->drawFrame(rectInts(viewport()).data(), kOutlineColour); // MA 0x00048780
    // The player's icon and the time left: refreshIcon, in the game frame.
    const float alpha = m_drawAlpha;
    // Skipped only when the alpha equals 0 (ordered: NaN draws).
    if (m_texture == nullptr || alpha == 0.0f)
        return true;
    engine::Sprite2DMgr* sprites = engine::Sprite2DMgr::get(); // MA 0x000111d0 SpriteBatch::Get
    std::int32_t width = 0;
    std::int32_t height = 0;
    m_texture->getSize(&width, &height); // slot 3
    const engine::GoGuiRect source = MAComponentImage::sourceRect(m_source, width, height);
    const auto alphaByte = static_cast<std::uint8_t>(ftol32(static_cast<X87>(alpha) * 128.0f));
    const Rgba8 colour = {m_colour[0], m_colour[1], m_colour[2], alphaByte};
    // MA 0x00048d00, the colour's bytes as one dword.
    sprites->drawTexture(m_texture, rectInts(source).data(), rectInts(viewport()).data(), packColour(colour),
                         m_blending);
    return true;
}

// MA 0x0008b690 (shared Update) and the game-frame part of MA 0x000a4330
bool MAComponentPowerupIcon::update() {
    if (!GoGuiComponent::update())
        return false;
    if (isDrawnByForm())
        refreshIcon();
    return true;
}

// MA 0x000a40c0
void MAComponentPowerupIcon::setIcon(std::int32_t icon) {
    if (m_texture != nullptr) {
        m_texture->release(); // slot 10
        m_texture = nullptr;
    }
    m_icon = icon;
    m_texture = MAPowerUp::hudIconTexture(icon); // MA 0x000cf000
}

// The game-frame part of MA 0x000a4330 MAComponentPowerupIcon::Render
void MAComponentPowerupIcon::refreshIcon() {
    m_drawAlpha = m_alpha;
    if (GameOptions::get().game() == nullptr) // MA 0x000e5620, +0x124
        return;
    MAPlayer* player = PlayerList::local(static_cast<std::int32_t>(m_playerId)); // MA 0x000d2e70
    if (player == nullptr)
        return;
    const std::int32_t icon = player->powerupTimerId(m_slot); // MA 0x000d2560
    if (icon != m_icon)
        setIcon(icon);
    const X87 left = player->powerupTimeLeft(m_slot, m_fadeTime); // MA 0x000d2fe0
    m_drawAlpha = static_cast<float>(left / static_cast<X87>(m_fadeTime) * static_cast<X87>(m_alpha));
}

} // namespace ma::game
