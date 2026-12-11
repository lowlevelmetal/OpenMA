#pragma once

// MAComponentDamage (RuntimeClass, parent MAComponent; vtable 0x2f9728, 22
// slots, 0xb8 bytes, descriptor 0x34bc10; frontend map 8.2: "HUD: Mech
// Damage"): a paper doll of the local player's 'Mech. Initialize loads the
// textures of the 'Mech's chassis (a short table: the Catapult's whole body,
// torso and legs, the Madcat's with its arms too, under
// Menus\SingleHud\<chassis>); Render draws the whole body in grey, then each
// part whose armour location is damaged tinted by the damage. No retail
// form holds one.
//
// Frame rate (PLAN 4.11): the original's Render refreshes the 'Mech and its
// chassis id (which Initialize reads); OpenMA refreshes them in update
// (game frames), for a component the form draws, and Render only draws.
//
// The secondary interfaces' thunks (+0xc the editor's attributes, MA 0x000c2c90;
// +0x10 destructor only, MA 0x000c2ca0) are not ported (PLAN 4.6).

#include "game/gui/MAComponent.h"

#include <array>
#include <cstdint>
#include <memory>

namespace ma::engine {
class MoeEntity;
class mgTexture;
} // namespace ma::engine

namespace ma::game {

class MAComponentDamage : public MAComponent {
public:
    // The textures: the whole body, then the parts (torso, left leg, right
    // leg, left arm, right arm).
    static constexpr std::size_t kParts = 6;
    // The chassis id the constructor starts with (the Madcat's).
    static constexpr std::int32_t kDefaultChassis = 12;

    // MA 0x000c2cb0 MAComponentDamage::ctor: MAComponent's; player 0, no
    // 'Mech, chassis 12, no textures; DBNode flags |= 0x10 (not 0x1).
    MAComponentDamage();
    // MA 0x000c2b70 MAComponentDamage::dtor, MA 0x000c2d00 (deleting).
    ~MAComponentDamage() override;

    // MA 0x000c2ff0 MAComponentDamage::Create (0xb8 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384944).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000c2b60 MAComponentDamage::GetRuntimeClass (descriptor 0x34bc10)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000c31e0 MAComponentDamage::LoadProperties:
    // "PlayerID" (uint32), then MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000c30a0 MAComponentDamage::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000c2d90 MAComponentDamage::Initialize: the base's;
    // the 'Mech refreshed; the chassis's entry of the table (when one
    // matches) gives "<folder>\<file>" for each texture it names, found by
    // the renderer (slot 16; none when it fails).
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000c2b90 MAComponentDamage::Release: each texture
    // released (slot 10), the 'Mech forgotten, then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000c2c20 MAComponentDamage::GetTypeName.
    const char* typeDescription() const override { return "HUD: Mech Damage"; }
    // slot 13 (+0x34) MA 0x000c2ef0 MAComponentDamage::Render (drawn frames):
    // the whole body in 30 30 30 ff; with the 'Mech's armour, each part with
    // a texture and a location whose hit points are not the maximum in 00
    // 00 v ff, v the low byte of (-current * 256) / maximum.
    bool render() override;
    // slot 14 (+0x38): MA 0x0008b690 (shared, GoGuiComponent's as a bool).
    // OpenMA: then the 'Mech refreshed for a component the form draws (the
    // frame-rate split of Render).
    bool update() override;

    // MA 0x000c2bd0 (named MAComponentDamage::Helper_c2bd0; OpenMA:
    // PartLocation): the armour location of part 1-5 (1 the torso is
    // location 0, 2-5 themselves), -1 for any other.
    static std::int32_t partLocation(std::int32_t part);
    // MA 0x000c2d20 (named MAComponentDamage::Helper_c2d20; OpenMA:
    // RefreshMech): none; in a game, the local player's vehicle when it is an
    // MAMech, with its chassis id (+0x4bc).
    void refreshMech();

    std::uint32_t playerId() const { return m_playerId; }
    engine::MoeEntity* mech() const { return m_mech; }
    std::int32_t chassis() const { return m_chassis; }
    engine::mgTexture* texture(std::size_t part) const { return m_textures[part]; }

    // The same as drawPart with `component` as ECX: MAComponentRHUD (unit
    // G36) calls the function on itself; it reads only the component's
    // viewport.
    static bool drawPartOn(const engine::GoGuiComponent& component, engine::mgTexture* texture,
                           const Rgba8& colour);

private:
    // MA 0x000c2e60 (named MAComponentDamage::Helper_c2e60; OpenMA:
    // DrawPart): the whole texture into the viewport in `colour`, blending
    // 1; false without a texture.
    bool drawPart(engine::mgTexture* texture, const Rgba8& colour) const;

    std::uint32_t m_playerId = 0;                        // +0x94 "PlayerID"
    engine::MoeEntity* m_mech = nullptr;                 // +0x98
    std::int32_t m_chassis = kDefaultChassis;            // +0x9c (MAMech +0x4bc)
    std::array<engine::mgTexture*, kParts> m_textures{}; // +0xa0
};

} // namespace ma::game
