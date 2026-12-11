#include "game/gui/MAComponentDamage.h"

#include "engine/bootstrap/Registry.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/gui/G37Pending.h"
#include "game/mech/MAMech.h"
#include "game/mech/MechArmor.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/world/GameClassIds.h"
#include "moe/PropertyBag.h"

#include <string>

namespace ma::game {

namespace pending = pendingG37;

namespace {

// The chassis table at 0x0034bc28 (entries of eight dwords: the chassis id
// MAMech +0x4bc holds, the folder, the six texture files, none for a part
// the chassis lacks; ended by an entry without a folder).
struct ChassisTextures {
    std::int32_t chassis;
    const char* folder;
    const char* files[MAComponentDamage::kParts];
};
constexpr ChassisTextures kChassisTextures[] = {
    {10,
     "Menus\\SingleHud\\Catapult",
     {"cat_all.tif", "cat_torso.tif", "cat_leftleg.tif", "cat_rightleg.tif", nullptr, nullptr}},
    {12,
     "Menus\\SingleHud\\Madcat",
     {"mad_all.tif", "mad_torso.tif", "mad_leftleg.tif", "mad_rightleg.tif", "mad_leftarm.tif",
      "mad_rightarm.tif"}},
};

// The whole body's colour.
constexpr Rgba8 kBodyColour = {0x30, 0x30, 0x30, 0xff};

} // namespace

// MA 0x000c2cb0 MAComponentDamage::ctor
MAComponentDamage::MAComponentDamage() {
    m_flags |= kNodeFlag10;
}

// MA 0x000c2b70 MAComponentDamage::dtor, MA 0x000c2d00 MAComponentDamage::ScalarDeletingDtor
MAComponentDamage::~MAComponentDamage() = default;

// MA 0x000c2ff0 MAComponentDamage::Create
std::unique_ptr<engine::RuntimeObj> MAComponentDamage::create() {
    return std::make_unique<MAComponentDamage>();
}

std::uint32_t MAComponentDamage::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentDamage");
    return id;
}

// MA 0x000c2b60 MAComponentDamage::GetRuntimeClass
const moe::ClassInfo& MAComponentDamage::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentDamage");
    return info;
}

// MA 0x000c31e0 MAComponentDamage::LoadProperties
bool MAComponentDamage::loadProperties(const moe::DBPropertyBag& bag) {
    m_playerId = bag.get("PlayerID", moe::Variant::makeUInt32(m_playerId)).asUInt32();
    return MAComponent::loadProperties(bag);
}

// MA 0x000c30a0 MAComponentDamage::WriteAttributes
bool MAComponentDamage::saveProperties(moe::DBPropertyBag& bag) {
    bag.set("PlayerID", moe::Variant::makeUInt32(m_playerId));
    return MAComponent::saveProperties(bag);
}

// MA 0x000c2d90 MAComponentDamage::Initialize
bool MAComponentDamage::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    refreshMech();
    for (const ChassisTextures& entry : kChassisTextures) {
        if (entry.chassis != m_chassis)
            continue;
        engine::mgD3DRenderer* renderer = nullptr;
        engine::mgD3DRenderer::getChecked(&renderer);
        for (std::size_t i = 0; i < kParts; ++i) {
            if (entry.files[i] == nullptr)
                continue;
            // sprintf "%s\\%s" into a 260-byte buffer.
            const std::string path = std::string(entry.folder) + "\\" + entry.files[i];
            // slot 16. OpenMA: no renderer, no texture (the original calls
            // through it).
            if (renderer == nullptr || !renderer->findTexture(path.c_str(), &m_textures[i]))
                m_textures[i] = nullptr;
        }
        break;
    }
    return true;
}

// MA 0x000c2b90 MAComponentDamage::Release
void MAComponentDamage::release() {
    for (engine::mgTexture*& texture : m_textures) {
        if (texture != nullptr) {
            texture->release(); // slot 10
            texture = nullptr;
        }
    }
    m_mech = nullptr;
    GoGuiComponent::release();
}

// MA 0x000c2ef0 MAComponentDamage::Render (assembly)
bool MAComponentDamage::render() {
    if (!MAComponent::render())
        return false;
    // The original refreshes the 'Mech here; see update.
    drawPart(m_textures[0], kBodyColour);
    if (m_mech == nullptr)
        return true;
    const MechArmor* armor = static_cast<MAMech&>(*m_mech).armor(); // +0x1e4
    if (armor == nullptr)
        return true;
    for (std::int32_t part = 1; part < static_cast<std::int32_t>(kParts); ++part) {
        engine::mgTexture* texture = m_textures[static_cast<std::size_t>(part)];
        if (texture == nullptr)
            continue;
        const std::int32_t location = partLocation(part);
        if (location == -1)
            continue;
        const std::int32_t current = armor->hitPoints(location);    // MA 0x00104eb0
        const std::int32_t maximum = armor->maxHitPoints(location); // MA 0x00104e70
        if (current == maximum)
            continue;
        // NEG, SHL 8, CDQ / IDIV, the quotient's low byte. OpenMA: a maximum
        // of 0 (a divide error in the original) draws nothing, and INT_MIN /
        // -1 gives INT_MIN.
        if (maximum == 0)
            continue;
        const auto scaled = static_cast<std::int32_t>((0u - static_cast<std::uint32_t>(current)) << 8);
        const std::int32_t value = maximum == -1
                                       ? static_cast<std::int32_t>(0u - static_cast<std::uint32_t>(scaled))
                                       : scaled / maximum;
        drawPart(texture, {0x00, 0x00, static_cast<std::uint8_t>(value), 0xff});
    }
    return true;
}

// MA 0x0008b690 (the shared update) and the refresh of MA 0x000c2ef0
bool MAComponentDamage::update() {
    if (!GoGuiComponent::update())
        return false;
    if (isDrawnByForm())
        refreshMech(); // OpenMA: the frame-rate split of Render
    return true;
}

// MA 0x000c2bd0
std::int32_t MAComponentDamage::partLocation(std::int32_t part) {
    switch (part) {
    case 1:
        return 0;
    case 2:
        return 2;
    case 3:
        return 3;
    case 4:
        return 4;
    case 5:
        return 5;
    default:
        return -1;
    }
}

// MA 0x000c2d20
void MAComponentDamage::refreshMech() {
    m_mech = nullptr;
    if (GameOptions::get().game() == nullptr) // MA 0x000e5620, +0x124
        return;
    MAPlayer* player = PlayerList::local(static_cast<std::int32_t>(m_playerId)); // MA 0x000d2e70
    if (player == nullptr)
        return;
    engine::MoeEntity* vehicle = player->vehicle(); // MA 0x000d2880
    if (vehicle == nullptr || !vehicle->isKindOf(class_ids::MAMech()))
        return;
    m_mech = vehicle;
    m_chassis = static_cast<MAMech&>(*vehicle).mechType(); // +0x4bc
}

// MA 0x000c2e60 (assembly)
bool MAComponentDamage::drawPart(engine::mgTexture* texture, const Rgba8& colour) const {
    return drawPartOn(*this, texture, colour);
}

bool MAComponentDamage::drawPartOn(const engine::GoGuiComponent& component, engine::mgTexture* texture,
                                   const Rgba8& colour) {
    if (texture == nullptr)
        return false;
    engine::Sprite2DMgr* sprites = engine::Sprite2DMgr::get(); // MA 0x000111d0 SpriteBatch::Get
    std::int32_t width = 0;
    std::int32_t height = 0;
    texture->getSize(&width, &height); // slot 3
    const std::int32_t source[4] = {0, 0, width, height};
    sprites->drawTexture(texture, source, rectInts(component.viewport()).data(), packColour(colour),
                         1); // MA 0x00048d00
    return true;
}

} // namespace ma::game
