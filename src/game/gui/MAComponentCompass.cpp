#include "game/gui/MAComponentCompass.h"

#include "engine/bootstrap/Registry.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgTexture.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/entity/MACorporal.h"
#include "game/gui/G37Pending.h"
#include "game/gui/MAComponentImage.h"
#include "game/mech/MAMech.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/world/GameClassIds.h"
#include "moe/PropertyBag.h"

namespace ma::game {

namespace pending = pendingG37;

// MA 0x000be530 MAComponentCompass::ctor
MAComponentCompass::MAComponentCompass() {
    m_flags |= kNodeFlag1 | kNodeFlag10;
}

// MA 0x000be480 MAComponentCompass::dtor, MA 0x000be510 MAComponentCompass::ScalarDeletingDtor
MAComponentCompass::~MAComponentCompass() = default;

// MA 0x000be5f0 MAComponentCompass::Create
std::unique_ptr<engine::RuntimeObj> MAComponentCompass::create() {
    return std::make_unique<MAComponentCompass>();
}

std::uint32_t MAComponentCompass::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentCompass");
    return id;
}

// MA 0x000bdfa0 MAComponentCompass::GetRuntimeClass
const moe::ClassInfo& MAComponentCompass::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentCompass");
    return info;
}

// MA 0x000beb00 MAComponentCompass::LoadProperties
bool MAComponentCompass::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_playerId = bag.get("PlayerID", Variant::makeUInt32(m_playerId)).asUInt32();
    m_materialPath = bag.get("TextureName", Variant::makeString(m_materialPath)).asString();
    m_source = variantRect(bag.get("SourceRect", rectVariant(m_source)));
    m_colour = variantColour(bag.get("TextureColor", colourVariant(m_colour)));
    m_textureAlpha = bag.get("TextureAlpha", Variant::makeInt32(m_textureAlpha)).asInt32();
    return MAComponent::loadProperties(bag);
}

// MA 0x000bedb0 MAComponentCompass::WriteAttributes
bool MAComponentCompass::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("PlayerID", Variant::makeUInt32(m_playerId));
    bag.set("TextureName", Variant::makeString(m_materialPath));
    bag.set("SourceRect", rectVariant(m_source));
    bag.set("TextureColor", colourVariant(m_colour));
    bag.set("TextureAlpha", Variant::makeInt32(m_textureAlpha));
    return MAComponent::saveProperties(bag);
}

// MA 0x000be130 MAComponentCompass::Initialize
bool MAComponentCompass::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    m_vehicle = nullptr;
    if (GameOptions::get().game() != nullptr) { // MA 0x000e5620, +0x124
        if (MAPlayer* player = PlayerList::local(static_cast<std::int32_t>(m_playerId))) // MA 0x000d2e70
            m_vehicle = player->vehicle();                                               // MA 0x000d2880
    }
    if (m_materialPath.empty())
        return true;
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer);
    // OpenMA: no renderer, no material (the original calls through it).
    if (renderer == nullptr)
        return false;
    return renderer->findMaterial(m_materialPath.c_str(), &m_material); // slot 14
}

// MA 0x000bdfb0 MAComponentCompass::Release
void MAComponentCompass::release() {
    m_vehicle = nullptr;
    if (m_material != nullptr) {
        m_material->release(); // slot 14
        m_material = nullptr;
    }
    GoGuiComponent::release();
}

// MA 0x000be1c0 MAComponentCompass::Render (assembly)
bool MAComponentCompass::render() {
    if (!MAComponent::render())
        return false;
    if (m_material == nullptr)
        return true;
    // The original calls slot 22 here and keeps the angle as a float; see
    // prepareDraw.
    const float angle = m_drawAngle;
    if (!m_draw && !formFlag3c())
        return true;
    engine::mgTexture* texture = nullptr;
    if (!m_material->texture(0, &texture)) // slot 11, with a reference
        return false;
    std::int32_t width = 0;
    std::int32_t height = 0;
    texture->getSize(&width, &height); // slot 3
    // The clamp of MA 0x0008f070 MAComponentImage::Render, inlined.
    const engine::GoGuiRect s = MAComponentImage::sourceRect(m_source, width, height);
    float u0, v0, u1, v1;
    if (texture->isLinear()) { // slot 4: texels
        u0 = static_cast<float>(s.x);
        v0 = static_cast<float>(s.y);
        u1 = static_cast<float>(s.x + s.width);
        v1 = static_cast<float>(s.y + s.height);
    } else {
        u0 = static_cast<float>(static_cast<X87>(s.x) / static_cast<X87>(width));
        v0 = static_cast<float>(static_cast<X87>(s.y) / static_cast<X87>(height));
        u1 = static_cast<float>(static_cast<X87>(s.x + s.width) / static_cast<X87>(width));
        v1 = static_cast<float>(static_cast<X87>(s.y + s.height) / static_cast<X87>(height));
    }
    const Rgba8 colour = {m_colour[0], m_colour[1], m_colour[2], static_cast<std::uint8_t>(m_textureAlpha)};
    engine::Sprite2DMgr* sprites = engine::Sprite2DMgr::get(); // MA 0x000111d0 SpriteBatch::Get
    texture->release();                                        // slot 10
    sprites->drawRotatedQuad(m_material, u0, v0, u1, v1, rectInts(viewport()).data(), packColour(colour),
                             angle); // MA 0x00047dc0
    return true;
}

// MA 0x0008b690 (the shared update)
bool MAComponentCompass::update() {
    if (!GoGuiComponent::update())
        return false;
    prepareDraw(); // OpenMA: the frame-rate split of Render
    return true;
}

// MA 0x000be3c0 (assembly)
X87 MAComponentCompass::headingAngle() {
    m_vehicle = nullptr;
    if (GameOptions::get().game() != nullptr) { // MA 0x000e5620, +0x124
        if (MAPlayer* player = PlayerList::local(static_cast<std::int32_t>(m_playerId))) // MA 0x000d2e70
            m_vehicle = player->vehicle();                                               // MA 0x000d2880
    }
    if (m_vehicle == nullptr)
        return kMinusHalfPi;
    // MA 0x000e5e30 MACorporal::GetPhysicsBody (called twice), the state's
    // heading (+0x74, degrees). OpenMA: a vehicle without a body (or not a
    // corporal) has heading 0 (the original reads through the null body).
    const MACorporal* corporal = asCorporal(m_vehicle);
    const engine::MoePhysicsBody* body = corporal != nullptr ? corporal->physicsBody() : nullptr;
    const X87 heading = body != nullptr ? static_cast<X87>(body->state().heading) : 0.0;
    const auto angle = static_cast<float>(static_cast<X87>(kMinusHalfPi) - heading * kDegToRad);
    if (m_vehicle->isKindOf(class_ids::MAMech()) &&
        static_cast<MAMech&>(*m_vehicle).torsoNode() != nullptr) // +0x4b0
        return static_cast<X87>(angle) -
               static_cast<MAMech&>(*m_vehicle).torsoTwist() * kDegToRad; // MA 0x000f09f0
    return angle;
}

void MAComponentCompass::prepareDraw() {
    if (m_material != nullptr && isDrawnByForm())
        m_drawAngle = static_cast<float>(headingAngle()); // slot 22
}

} // namespace ma::game
