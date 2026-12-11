#pragma once

// MAComponentStatText (RuntimeClass, parent MAComponentDebugText; vtable
// 0x2f7380, 24 slots, 0x160 bytes, descriptor 0x34bb18; frontend map 8.2:
// "HUD: Statistic Text"): a text showing one of the local player's
// statistics: the ammunition of the vehicle's selected weapon group (stat
// 0) or the lives left as "x%d" (stat 1); "Invalid Value" for another. With
// "FlashComponent" the normal state's colour becomes the flashing colour and
// its alpha pulses between MaxOpaqueAlpha and MinOpaqueAlpha in four stages
// (full, fading, faint, rising, each TimeAtFlashStage%d seconds, a stage of
// 0 skipped) while the statistic's fraction lies within the limits
// ("UseLowerLimit"/"FlashRangeLowerLimit", "UseUpperLimit"/
// "FlashRangeUpperLimit"); outside them the normal colour and the full
// alpha come back.
//
// Slot 7 is MA 0x000a6d00, a copy of MAComponentDebugText::Release (filed
// as MAComponentCycleSelectionText's): inherited. Slots 13, 22 and 23 are
// the text's.
//
// Frame rate (PLAN 4.11): the text and the flashing are set in Update (game
// frames, game time); the text's own Render draws them.
//
// The secondary interfaces' thunks (+0xc the editor's attributes, MA 0x000b58e0;
// +0x10 destructor only, MA 0x000b58f0) are not ported (PLAN 4.6).

#include "game/gui/MAComponentDebugText.h"

#include <array>
#include <cstdint>
#include <memory>

namespace ma::engine {
class MoeEntity;
}

namespace ma::game {

class MAComponentStatText : public MAComponentDebugText {
public:
    // The statistics ("StatType").
    static constexpr std::int32_t kStatAmmo = 0;
    static constexpr std::int32_t kStatLives = 1;
    // The flash stages: full alpha, fading, faint, rising.
    static constexpr std::size_t kFlashStages = 4;
    // The state whose colour and alpha the flashing replaces
    // (GoGuiComponent::kStateNormal).
    static constexpr std::size_t kFlashState = 1;

    // MA 0x000b5900 MAComponentStatText::ctor: MAComponentDebugText's; player
    // 0, no vehicle, stat 0, stage 0, the text not from its id, no flashing,
    // no limits (lower 0, upper 1), stage times 0.5, 0.25, 0 and 0.25,
    // alphas 1 (max) and 0.4 (min), timer 0, current alpha 1, flashing colour
    // 0 0 0x60 0x80, saved colour 0, test value 1; DBNode flags |= 0x11.
    MAComponentStatText();
    // MA 0x000b5690 MAComponentStatText::dtor, MA 0x000b59f0 (deleting).
    ~MAComponentStatText() override;

    // MA 0x000b5ec0 MAComponentStatText::Create (0x160 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003845cc).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000b5680 MAComponentStatText::GetRuntimeClass (descriptor 0x34bb18)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000b6ac0 MAComponentStatText::LoadProperties:
    // "PlayerID" (uint32), "StatType", "FlashComponent", "FlashingFontColor",
    // "UseUpperLimit", "FlashRangeUpperLimit", "UseLowerLimit",
    // "FlashRangeLowerLimit", "MaxOpaqueAlpha", "MinOpaqueAlpha",
    // "TimeAtFlashStage0-3" (int32 flags, floats), then
    // MAComponentDebugText's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000b62e0 MAComponentStatText::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000b5f20 MAComponentStatText::Initialize: the
    // text's (its answer when false); the vehicle refreshed; the normal
    // state's colour saved.
    bool initialize() override;
    // slot 8 (+0x20) MA 0x000b56b0 MAComponentStatText::GetTypeName.
    const char* typeDescription() const override { return "HUD: Statistic Text"; }
    // slot 14 (+0x38) MA 0x000b5fc0 MAComponentStatText::Update (game frames):
    // the text's; the statistic's text and fraction (-1 without one; the
    // test value with the form's +0x3c set); the flashing on the fraction.
    // Returns the text's answer ANDed with the statistic's (not for an
    // unknown statistic).
    bool update() override;
    // slot 15 (+0x3c) MA 0x000b56c0 MAComponentStatText::GetHelpText.
    const char* helpText() const override {
        return "Displays Text for various in-game stats: Ammo, Player Lives";
    }

    // MA 0x000b5d30 (named MAComponentStatText::Helper_b5d30; OpenMA:
    // UpdateAmmo): the vehicle refreshed (no class test); without one, or
    // without its loadout or a maximum, the empty text; else the current
    // ammunition of the selected group formatted "%d" and the fraction
    // float(current) / float(maximum). Always true.
    bool updateAmmo(float* fraction);
    // MA 0x000b5c60 (named MAComponentStatText::Helper_b5c60; OpenMA:
    // UpdateLives): in a game with the local player, "x%d" of its lives and
    // the fraction float(lives), true; else the empty text, false.
    bool updateLives(float* fraction);
    // MA 0x000b5a10 (named MAComponentStatText::Helper_b5a10; OpenMA:
    // UpdateFlash): see the class comment.
    void updateFlash(float value);

    std::uint32_t playerId() const { return m_playerId; }
    std::int32_t statType() const { return m_statType; }
    std::int32_t flashStage() const { return m_flashStage; }
    bool flashes() const { return m_flash; }
    float flashAlpha() const { return m_flashAlpha; }
    float flashTimer() const { return m_flashTimer; }
    const Rgba8& flashingColour() const { return m_flashingColour; }
    const Rgba8& savedColour() const { return m_savedColour; }
    // +0x15c: the fraction the editor previews (form +0x3c); no attribute.
    void setTestValue(float value) { m_testValue = value; }

private:
    // The vehicle read of MA 0x000b5f20 and MA 0x000b5d30: in a game, the
    // local player's vehicle, else none.
    void refreshVehicle();

    std::uint32_t m_playerId = 0;           // +0x118 "PlayerID"
    engine::MoeEntity* m_vehicle = nullptr; // +0x11c
    std::int32_t m_statType = kStatAmmo;    // +0x120 "StatType"
    std::int32_t m_flashStage = 0;          // +0x124
    bool m_flash = false;                   // +0x128 "FlashComponent"
    bool m_useLowerLimit = false;           // +0x129 "UseLowerLimit"
    bool m_useUpperLimit = false;           // +0x12a "UseUpperLimit"
    float m_lowerLimit = 0.0f;              // +0x12c "FlashRangeLowerLimit"
    float m_upperLimit = 1.0f;              // +0x130 "FlashRangeUpperLimit"
    std::array<float, kFlashStages> m_stageTimes = {0.5f, 0.25f, 0.0f, 0.25f}; // +0x134 "TimeAtFlashStage%d"
    float m_maxAlpha = 1.0f;                                                   // +0x144 "MaxOpaqueAlpha"
    float m_minAlpha = 0.4f;                           // +0x148 "MinOpaqueAlpha" (0x3ecccccd)
    float m_flashTimer = 0.0f;                         // +0x14c game seconds in the stage
    float m_flashAlpha = 1.0f;                         // +0x150
    Rgba8 m_flashingColour = {0x00, 0x00, 0x60, 0x80}; // +0x154 "FlashingFontColor"
    Rgba8 m_savedColour = {0x00, 0x00, 0x00, 0x00};    // +0x158 the normal colour (Initialize)
    float m_testValue = 1.0f;                          // +0x15c
};

} // namespace ma::game
