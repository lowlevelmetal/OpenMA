#pragma once

// MAComponentTargetingModeIndicator (RuntimeClass, parent MAComponent; vtable
// 0x2f72d0, 22 slots, 0xd0 bytes, descriptor 0x34bb00; frontend map 8.2: "HUD:
// Targeting Mode Indicator"): one sprite (.mgv) per targeting mode of the
// local player's HUD (0 normal, 1 multi-targeting), each with its own colour
// and alpha, the mode's sprite updated and drawn in the viewport.
//
// Frame rate (PLAN 4.11): the sprite of the mode advances in Update (game
// frames). The original's Render also reads the mode from the player's HUD
// (+0xcc), which the next Update uses; OpenMA reads it at the end of
// update, for a component the form draws (MAComponent::isDrawnByForm), so
// drawing never feeds a game frame.
//
// The secondary interfaces' thunks (+0xc the editor's attributes, MA 0x000b4990;
// +0x10 destructor only, MA 0x000b49a0) are not ported (PLAN 4.6).

#include "game/gui/MAComponent.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class Movie;
}

namespace ma::game {

class MAComponentTargetingModeIndicator : public MAComponent {
public:
    // The number of modes (sprites, colours and alphas).
    static constexpr std::size_t kModes = 2;

    // MA 0x000b48d0 MAComponentTargetingModeIndicator::ctor: MAComponent's;
    // player 0, not additive, no sprites, empty files, each colour 0x80 0x80
    // 0x80 0xff with alpha 0x80, mode 0; DBNode flags |= 0x11.
    MAComponentTargetingModeIndicator();
    // MA 0x000b49b0 MAComponentTargetingModeIndicator::dtor, MA 0x000b4a80 (deleting).
    ~MAComponentTargetingModeIndicator() override;

    // MA 0x000b4a20 MAComponentTargetingModeIndicator::Create (0xd0 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003845c4).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000b44d0 MAComponentTargetingModeIndicator::GetRuntimeClass (descriptor 0x34bb00)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000b5010 MAComponentTargetingModeIndicator::LoadProperties:
    // "PlayerID" (uint32), "AdditiveBlend" (int32), then for each mode
    // "SpriteFile%d", "DiffuseColor%d", "SpriteAlpha%d" (int32); then
    // MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000b5380 MAComponentTargetingModeIndicator::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000b4700 MAComponentTargetingModeIndicator::Initialize
    // (and its tail MA 0x000b470e): the base's; the movie manager made; each
    // mode's sprite descriptor loaded when it has a file (false when one
    // does not load).
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000b44e0 MAComponentTargetingModeIndicator::Release:
    // each sprite unloaded (slot 2) and deleted, then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000b4550 MAComponentTargetingModeIndicator::GetTypeName.
    const char* typeDescription() const override { return "HUD: Targeting Mode Indicator"; }
    // slot 13 (+0x34) MA 0x000b4760 MAComponentTargetingModeIndicator::Render
    // (drawn frames): the editor outline; the mode's sprite gets the
    // viewport, the mode's colour with its alpha's low byte and the blending
    // (3 additive, else 2), and is drawn.
    bool render() override;
    // slot 14 (+0x38) MA 0x000b4520 MAComponentTargetingModeIndicator::Update
    // (game frames): the base's; the mode's sprite's Update (slot 20).
    bool update() override;
    // slot 15 (+0x3c) MA 0x000b4560 MAComponentTargetingModeIndicator::GetHelpText.
    const char* helpText() const override {
        return "Displays one sprite at all times based on the player's targeting mode.";
    }

    std::uint32_t playerId() const { return m_playerId; }
    bool additive() const { return m_additive; }
    engine::Movie* sprite(std::size_t mode) const { return m_sprites[mode]; }
    const std::string& spriteFile(std::size_t mode) const { return m_spriteFiles[mode]; }
    const Rgba8& colour(std::size_t mode) const { return m_colours[mode]; }
    std::int32_t alpha(std::size_t mode) const { return m_alphas[mode]; }
    std::uint8_t mode() const { return m_mode; }

private:
    // OpenMA: the part of MA 0x000b4760 Render that reads the mode (see the
    // frame-rate note above): in a game, the local player's HUD's targeting
    // mode (+0xe4) when the player has a HUD.
    void readMode();

    std::uint32_t m_playerId = 0;                   // +0x94 "PlayerID"
    bool m_additive = false;                        // +0x98 "AdditiveBlend"
    std::array<engine::Movie*, kModes> m_sprites{}; // +0x9c
    std::array<std::string, kModes> m_spriteFiles;  // +0xa4 "SpriteFile%d"
    std::array<Rgba8, kModes> m_colours;            // +0xbc "DiffuseColor%d"
    std::array<std::int32_t, kModes> m_alphas{};    // +0xc4 "SpriteAlpha%d"
    std::uint8_t m_mode = 0;                        // +0xcc
};

} // namespace ma::game
