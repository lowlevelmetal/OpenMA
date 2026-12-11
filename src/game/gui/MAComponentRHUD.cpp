#include "game/gui/MAComponentRHUD.h"

#include "engine/bootstrap/Registry.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "game/gui/MAComponentDamage.h"
#include "game/gui/StatMath.h"
#include "game/mech/MAMech.h"
#include "game/mech/MechArmor.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/world/GameClassIds.h"
#include "moe/PropertyBag.h"

#include <cstdio>

namespace ma::game {

namespace {

// The texture drawn over the component (MA 0x000c2e60, unit G37's).
void drawBand(engine::GoGuiComponent& component, engine::mgTexture* texture, const Rgba8& colour) {
    (void)MAComponentDamage::drawPartOn(component, texture, colour);
}

// A level clamped to 0-10 (the original's SETLE / DEC / AND and compares).
std::int32_t clampLevel(std::int32_t level) {
    if (level <= 0)
        return 0;
    return level >= MAComponentRHUD::kLevels - 1 ? MAComponentRHUD::kLevels - 1 : level;
}

} // namespace

// MA 0x000b1f40 MAComponentRHUD::ctor
MAComponentRHUD::MAComponentRHUD() {
    m_flags |= kNodeFlag10;
}

// MA 0x000b1e10 MAComponentRHUD::dtor, MA 0x000b1fa0 MAComponentRHUD::ScalarDeletingDtor
MAComponentRHUD::~MAComponentRHUD() = default;

// MA 0x000b22c0 MAComponentRHUD::Create
std::unique_ptr<engine::RuntimeObj> MAComponentRHUD::create() {
    return std::make_unique<MAComponentRHUD>();
}

std::uint32_t MAComponentRHUD::staticClassId() {
    static const std::uint32_t id = engine::classId("MAComponentRHUD");
    return id;
}

// MA 0x000b1e00 MAComponentRHUD::GetRuntimeClass
const moe::ClassInfo& MAComponentRHUD::runtimeClass() const {
    static const moe::ClassInfo& info = engine::runtimeClassNamed("MAComponentRHUD");
    return info;
}

// MA 0x000b25c0 MAComponentRHUD::LoadProperties
bool MAComponentRHUD::loadProperties(const moe::DBPropertyBag& bag) {
    using moe::Variant;
    m_playerId = bag.get("PlayerID", Variant::makeUInt32(m_playerId)).asUInt32();
    m_bandAlpha = bag.get("BandAlpha", Variant::makeInt32(m_bandAlpha)).asInt32();
    return MAComponent::loadProperties(bag);
}

// MA 0x000b23a0 MAComponentRHUD::WriteAttributes
bool MAComponentRHUD::saveProperties(moe::DBPropertyBag& bag) {
    using moe::Variant;
    bag.set("PlayerID", Variant::makeUInt32(m_playerId));
    bag.set("BandAlpha", Variant::makeInt32(m_bandAlpha));
    return MAComponent::saveProperties(bag);
}

// MA 0x000b2020 MAComponentRHUD::Initialize, MA 0x000b2083 (its loop)
bool MAComponentRHUD::initialize() {
    if (!GoGuiComponent::initialize())
        return false;
    findMech();
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer);
    // OpenMA: without a renderer no texture is found (the original calls
    // through it).
    if (renderer == nullptr)
        return false;
    if (!renderer->findTexture("menus\\hud\\hudright\\hud-right_b0.tif", &m_background)) // slot 16
        return false;
    for (std::int32_t i = 0; i < kLevels; ++i) {
        char name[64];
        std::snprintf(name, sizeof name, "menus\\hud\\hudright\\hud-right_h%d.tif", static_cast<int>(i));
        if (!renderer->findTexture(name, &m_heat[static_cast<std::size_t>(i)]))
            return false;
        std::snprintf(name, sizeof name, "menus\\hud\\hudright\\hud-right_a%d.tif", static_cast<int>(i));
        if (!renderer->findTexture(name, &m_armor[static_cast<std::size_t>(i)]))
            return false;
    }
    return true;
}

// MA 0x000b1e30 MAComponentRHUD::Release
void MAComponentRHUD::release() {
    for (std::size_t i = 0; i < kLevels; ++i) {
        if (m_heat[i] != nullptr) {
            m_heat[i]->release(); // slot 10
            m_heat[i] = nullptr;
        }
        if (m_armor[i] != nullptr) {
            m_armor[i]->release();
            m_armor[i] = nullptr;
        }
    }
    if (m_background != nullptr) {
        m_background->release();
        m_background = nullptr;
    }
    m_mech = nullptr;
    GoGuiComponent::release();
}

// MA 0x000b1fc0 (named maybe_MAComponentRHUD::Helper_b1fc0)
void MAComponentRHUD::findMech() {
    m_mech = nullptr;
    if (GameOptions::get().game() == nullptr) // MA 0x000e5620, +0x124
        return;
    MAPlayer* player = PlayerList::local(static_cast<std::int32_t>(m_playerId)); // MA 0x000d2e70
    if (player == nullptr)
        return;
    engine::MoeEntity* vehicle = player->vehicle(); // MA 0x000d2880
    if (vehicle != nullptr && vehicle->isKindOf(class_ids::MAMech()))
        m_mech = vehicle;
}

// The heat level of MA 0x000b2170: the heat percent (+0x59c) / 10.
std::int32_t MAComponentRHUD::heatLevel() const {
    if (m_mech == nullptr)
        return kNoMechHeat;
    return clampLevel(static_cast<MAMech&>(*m_mech).heatPercent() / 10);
}

// The armour level of MA 0x000b2170: hit points * 10 / maximum (location 0).
std::int32_t MAComponentRHUD::armorLevel() const {
    if (m_mech == nullptr)
        return kNoMechArmor;
    // OpenMA: no armour (never the case for an MAMech) or a maximum of
    // 0 (a divide error in the original) gives level 0.
    const MechArmor* armor = static_cast<MAMech&>(*m_mech).armor();
    const std::int32_t maximum = armor != nullptr ? armor->maxHitPoints(0) : 0; // MA 0x00104e70
    if (maximum == 0)
        return 0;
    return clampLevel(stat_math::div32(stat_math::mul32(armor->hitPoints(0), 10), maximum)); // MA 0x00104eb0
}

// MA 0x000b2160 MAComponentRHUD::Render, MA 0x000b2170 (its body)
bool MAComponentRHUD::render() {
    if (!MAComponent::render())
        return false;
    findMech();
    drawBand(*this, m_background, kBackgroundColour);
    const std::int32_t heat = heatLevel();
    const std::int32_t armor = armorLevel();
    const Rgba8 band = {0x80, 0x80, 0x80, static_cast<std::uint8_t>(m_bandAlpha)};
    drawBand(*this, m_heat[static_cast<std::size_t>(heat)], band);
    drawBand(*this, m_armor[static_cast<std::size_t>(armor)], band);
    return true;
}

} // namespace ma::game
