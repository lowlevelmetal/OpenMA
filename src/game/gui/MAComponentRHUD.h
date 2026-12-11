#pragma once

// MAComponentRHUD (RuntimeClass, parent MAComponent; vtable 0x2f6a48, 22
// slots, 0xfc bytes, descriptor 0x34baa0; frontend map 8.2: "HUD: Right
// HUD"): the right-hand HUD band of an early HUD: a background
// (menus\hud\hudright\hud-right_b0.tif) under one of eleven heat textures
// (hud-right_h0..h10.tif, the 'Mech's heat percent in tens) and one of
// eleven armour textures (hud-right_a0..a10.tif, location 0's hit points in
// tenths), drawn over the viewport. No retail form holds it.
//
// Frame rate (PLAN 4.11): it has no update of its own; Render (drawn frames)
// reads the local player's 'Mech and draws.

#include "game/gui/MAComponent.h"

#include <array>
#include <cstdint>
#include <memory>

namespace ma::engine {
class MoeEntity;
class mgTexture;
} // namespace ma::engine

namespace ma::game {

class MAComponentRHUD : public MAComponent {
public:
    // The textures of each band (indices 0-10).
    static constexpr std::int32_t kLevels = 11;
    // The background's colour (0x80 0x80 0x80, alpha 0xc0) and the bands'
    // (0x80 0x80 0x80 with "BandAlpha").
    static constexpr Rgba8 kBackgroundColour = {0x80, 0x80, 0x80, 0xc0};
    // The bands drawn without a 'Mech.
    static constexpr std::int32_t kNoMechHeat = 4;
    static constexpr std::int32_t kNoMechArmor = 9;

    // MA 0x000b1f40 MAComponentRHUD::ctor: MAComponent's; player 0, no 'Mech,
    // no textures, band alpha 0x80; DBNode flags |= 0x10 (only).
    MAComponentRHUD();
    // MA 0x000b1e10 MAComponentRHUD::dtor, MA 0x000b1fa0 (deleting). The
    // textures are released by Release only.
    ~MAComponentRHUD() override;

    // MA 0x000b22c0 MAComponentRHUD::Create (0xfc bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003845a4).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000b1e00 MAComponentRHUD::GetRuntimeClass (descriptor 0x34baa0)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000b25c0 MAComponentRHUD::LoadProperties:
    // "PlayerID" (uint32), "BandAlpha" (int32); then MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000b23a0 MAComponentRHUD::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000b2020 MAComponentRHUD::Initialize (its loop at
    // MA 0x000b2083, seeded as a function): the base's; findMech; the
    // renderer's findTexture (slot 16) of the background, then for 0 to 10
    // the heat and the armour texture; false at the first not found.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000b1e30 MAComponentRHUD::Release: for each level
    // its heat then its armour texture released (slot 10); the background;
    // no 'Mech; GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000b1e90 MAComponentRHUD::GetTypeName.
    const char* typeDescription() const override { return "HUD: Right HUD"; }
    // slot 13 (+0x34) MA 0x000b2160 MAComponentRHUD::Render (its body at MA
    // 0x000b2170, seeded as a function; drawn frames): MAComponent's;
    // findMech; the background; then, with a 'Mech, the heat texture of
    // heat percent / 10 and the armour texture of hit points * 10 / maximum
    // (location 0), each clamped to 0-10; without one, heat 4 and armour 9.
    // Each drawn with MAComponentDamage's texture draw.
    bool render() override;
    // slot 14: MA 0x0008b690 (shared): GoGuiComponent's. slot 15:
    // GoGuiComponent's help text (MA 0x00069c50).

    // MA 0x000b1fc0 (named maybe_MAComponentRHUD::Helper_b1fc0; OpenMA:
    // FindMech): the local player's vehicle when there is a game and it is
    // an MAMech, else none (+0x98).
    void findMech();
    // The heat and armour levels Render draws (0-10).
    std::int32_t heatLevel() const;
    std::int32_t armorLevel() const;

    std::uint32_t playerId() const { return m_playerId; }
    engine::MoeEntity* mech() const { return m_mech; }
    std::int32_t bandAlpha() const { return m_bandAlpha; }
    engine::mgTexture* armorTexture(std::int32_t i) const { return m_armor[static_cast<std::size_t>(i)]; }
    engine::mgTexture* heatTexture(std::int32_t i) const { return m_heat[static_cast<std::size_t>(i)]; }
    engine::mgTexture* background() const { return m_background; }

private:
    std::uint32_t m_playerId = 0;                      // +0x94 "PlayerID"
    engine::MoeEntity* m_mech = nullptr;               // +0x98
    std::array<engine::mgTexture*, kLevels> m_armor{}; // +0x9c hud-right_a%d.tif
    std::array<engine::mgTexture*, kLevels> m_heat{};  // +0xc8 hud-right_h%d.tif
    engine::mgTexture* m_background = nullptr;         // +0xf4 hud-right_b0.tif
    std::int32_t m_bandAlpha = 0x80;                   // +0xf8 "BandAlpha"
};

} // namespace ma::game
