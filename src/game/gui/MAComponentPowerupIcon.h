#pragma once

// MAComponentPowerupIcon (RuntimeClass; vtable 0x2f4a10, 22 slots, 0xd0
// bytes, descriptor 0x34b908; frontend map 8.2: "HUD: Powerup Icon"): the
// icon of the powerup a local player picked up last, fading out over a time.
// The player's powerup slot (+0xc4, always 0 here) gives an icon index; the
// component swaps its texture when the index changes and draws it with the
// alpha scaled by the time left over the fade time. In the editor (the
// form's flag +0x3c) it shows a test image instead.
//
// Its class descriptor names MAComponentImage as its parent (IsKindOf
// answers so, vtables map 2), but its code derives from MAComponent: its
// constructor is MAComponent's and its fields its own. The port follows the
// code (the class table keeps the descriptor's parent).
//
// Frame rate (PLAN 4.11): the original's Render asks the player for the
// icon and the time left, which also clears the player's slot flag once the
// time is out; OpenMA asks in update (game frames), for a component the
// form draws, and Render only draws the result.

#include "game/gui/MAComponent.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class mgTexture;
}

namespace ma::game {

class MAComponentPowerupIcon : public MAComponent {
public:
    // MA 0x000a45f0 MAComponentPowerupIcon::ctor: MAComponent's; player 0,
    // no test image, colour 0x80 0x80 0x80 0xff, alpha 1, blending 2, the
    // whole texture, no texture, slot 0, icon -1, fade time 2 s; DBNode
    // flags |= 0x11.
    MAComponentPowerupIcon();
    // MA 0x000a4540 MAComponentPowerupIcon::dtor, MA 0x000a45d0 (deleting).
    ~MAComponentPowerupIcon() override;

    // MA 0x000a46d0 MAComponentPowerupIcon::Create (0xd0 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384200).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000a4080 MAComponentPowerupIcon::GetRuntimeClass (descriptor 0x34b908)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000a4ca0 MAComponentPowerupIcon::LoadProperties:
    // "PlayerID", "TestImage", "ImageColor", "ImageAlpha", "ImageFadeTime",
    // "ImageBlending", "Source Rect"; then MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000a5050 MAComponentPowerupIcon::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000a42d0 MAComponentPowerupIcon::Initialize: the
    // base's; in the editor (the form's flag +0x3c) with a test image, the
    // renderer's texture of that name, its answer returned; else true.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000a4090 MAComponentPowerupIcon::Release: the
    // texture released, then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000a4100 MAComponentPowerupIcon::GetTypeName.
    const char* typeDescription() const override { return "HUD: Powerup Icon"; }
    // slot 13 (+0x34) MA 0x000a4330 MAComponentPowerupIcon::Render (drawn
    // frames): the editor outline; with a texture and an alpha not 0, the
    // source rectangle (MAComponentImage::sourceRect) drawn into the
    // viewport with the colour, ftol(alpha * 128) as its alpha, and the
    // blending.
    bool render() override;
    // slot 14 (+0x38) MA 0x0008b690 (shared): GoGuiComponent's Update; then,
    // OpenMA, the game-frame part of MA 0x000a4330 (refreshIcon) for a
    // component the form draws.
    bool update() override;
    // slot 15 (+0x3c) MA 0x000a4110 MAComponentPowerupIcon::GetHelpText.
    const char* helpText() const override {
        return "When a powerup is picked up by a particular player, displays the appropriate icon for the "
               "powerup and fades it out over time.";
    }

    // MA 0x000a40c0: the texture released; the icon index kept and the
    // powerups' icon texture of that index taken.
    void setIcon(std::int32_t icon);
    // The game-frame part of MA 0x000a4330: the alpha drawn is the
    // component's; in a game with the local player `PlayerID`, the player's
    // icon of the slot is taken when it changed and the alpha becomes
    // float((time left / fade time) * alpha).
    void refreshIcon();

    std::uint32_t playerId() const { return m_playerId; }
    const std::string& testImage() const { return m_testImage; }
    const Rgba8& colour() const { return m_colour; }
    float alpha() const { return m_alpha; }
    std::int32_t blending() const { return m_blending; }
    engine::GoGuiRect source() const { return m_source; }
    engine::mgTexture* texture() const { return m_texture; }
    std::int32_t slot() const { return m_slot; }
    std::int32_t icon() const { return m_icon; }
    float fadeTime() const { return m_fadeTime; }
    float drawAlpha() const { return m_drawAlpha; }

private:
    std::uint32_t m_playerId = 0;              // +0x94 "PlayerID"
    std::string m_testImage;                   // +0x98 "TestImage"
    Rgba8 m_colour = {0x80, 0x80, 0x80, 0xff}; // +0xa4 "ImageColor"
    float m_alpha = 1.0f;                      // +0xa8 "ImageAlpha" (0-1)
    std::int32_t m_blending = 2;               // +0xac "ImageBlending"
    engine::GoGuiRect m_source;                // +0xb0 "Source Rect"
    engine::mgTexture* m_texture = nullptr;    // +0xc0
    std::int32_t m_slot = 0;                   // +0xc4, the player's powerup slot
    std::int32_t m_icon = -1;                  // +0xc8, the icon index shown
    float m_fadeTime = 2.0f;                   // +0xcc "ImageFadeTime" (seconds)
    // OpenMA: the alpha refreshIcon computed for Render (the original's
    // Render local); the component's alpha until then.
    float m_drawAlpha = 1.0f;
};

} // namespace ma::game
