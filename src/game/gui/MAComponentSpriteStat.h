#pragma once

// MAComponentSpriteStat (RuntimeClass, parent MAComponentSprite; vtable
// 0x2f6788, 22 slots, 0x108 bytes, descriptor 0x34ba70; frontend map 8.2:
// "Sprite (Stat linked)"): a sprite whose frame a statistic of a local
// player's vehicle selects (its armour, jump jets, heat or charged weapon as
// a fraction of the frames; the selected weapon's kind and upgrade; whether
// it has jump jets; its defense type; its barrel count), optionally flashing
// (its alpha pulsing between two values through four timed stages) while the
// statistic is within a range. The HUD's weapon and defense icons are these
// (16 in the retail forms). The sprite is paused on its first frame.
//
// Frame rate (PLAN 4.11): the statistic, the frame, the flash and whether
// the sprite shows (+0x104) are decided in Update (game frames); Render
// (drawn frames) draws the sprite when it shows.

#include "game/gui/MAComponentSprite.h"

#include <array>
#include <cstdint>
#include <memory>

namespace ma::game {

class MAComponentSpriteStat : public MAComponentSprite {
public:
    // "StatType" (the editor's choices).
    static constexpr std::int32_t kArmor = 0;
    static constexpr std::int32_t kJumpJetRecharge = 1;
    static constexpr std::int32_t kHeat = 2;
    static constexpr std::int32_t kWeaponType = 3;
    static constexpr std::int32_t kChargedWeapon = 4;
    static constexpr std::int32_t kJumpJetAvailable = 5;
    static constexpr std::int32_t kDefenseType = 6;
    static constexpr std::int32_t kNumberOfBarrels = 7;
    // The flash stages: at the maximum alpha, decreasing, at the minimum,
    // increasing ("TimeAtFlashStage%d" each lasts).
    static constexpr std::int32_t kFlashStages = 4;
    // The heat statistic's scale of the maximum heat (MA 0x002ecff0, 1.2f).
    static constexpr float kHeatScale = 1.2f;
    // The charged weapon's percent to a fraction (MA 0x002f5c84, 0.01f).
    static constexpr float kPercent = 0.01f;
    // The alpha to sprite alpha scale (MA 0x002eb7c0, 128.0f).
    static constexpr float kAlphaScale = 128.0f;
    // The value the flash is given when no statistic was read.
    static constexpr float kNoValue = -1.0f;

    // MA 0x000af740 MAComponentSpriteStat::ctor: MAComponentSprite's; DBNode
    // flags |= 0x11; player 0, armour, stage 0, no flash, no limits (lower
    // 0, upper 1), stage times 0.5, 0.25, 0, 0.25, alphas 1 and 0.4, timer
    // 0, flash alpha 1, test value 1, shown.
    MAComponentSpriteStat();
    // MA 0x000af480 MAComponentSpriteStat::dtor, MA 0x000af7f0 (deleting).
    ~MAComponentSpriteStat() override;

    // MA 0x000afa20 MAComponentSpriteStat::Create (0x108 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384594).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000af470 MAComponentSpriteStat::GetRuntimeClass (descriptor 0x34ba70)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000b0820 MAComponentSpriteStat::LoadProperties:
    // "StatType" (int32), "PlayerID" (uint32), "FlashComponent",
    // "UseUpperLimit" (int32), "FlashRangeUpperLimit" (float),
    // "UseLowerLimit" (int32), "FlashRangeLowerLimit", "MaxOpaqueAlpha",
    // "MinOpaqueAlpha", "TimeAtFlashStage0" to 3 (floats); then
    // MAComponentSprite's. The test value is not saved.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000b00c0 MAComponentSpriteStat::WriteAttributes: the
    // same keys and types in the same order.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000aea80 MAComponentStatSwipe::Initialize (shared):
    // MAComponentSprite's, then the sprite paused.
    bool initialize() override;
    // slot 7: MA 0x000a7980 (an /OPT:ICF jump to MAComponentMovie::Release),
    // MAComponentSprite's.
    // slot 8 (+0x20) MA 0x000af4c0 MAComponentSpriteStat::GetTypeName.
    const char* typeDescription() const override { return "Sprite (Stat linked)"; }
    // slot 13 (+0x34) MA 0x000af4a0 MAComponentSpriteStat::Render (drawn
    // frames): MAComponentSprite's when the last Update showed it, else true.
    bool render() override;
    // slot 14 (+0x38) MA 0x000afa80 MAComponentSpriteStat::Update (game
    // frames): shown; MAComponentSprite's (false: not shown, false); without
    // a sprite not shown. In the editor (the form's +0x3c) the test value is
    // the fraction; otherwise, in a game, the local player's vehicle's
    // statistic (not shown without either). The frame clamped to the
    // sprite's frames (GotoFrame, slot 7) and the flash run with the value.
    bool update() override;
    // slot 15: MA 0x000b0d90 MAComponentSprite::GetHelpText (shared).

    // MA 0x000af810 (named maybe_MAComponentSpriteStat::Helper_af810; OpenMA:
    // Flash): with "FlashComponent", while `value` is within the enabled
    // limits (lower: value >= limit, upper: value <= limit, both ordered),
    // the flash alpha follows the stages on the game timer's frame time: at
    // the maximum, falling by (max - min) / time * dt, at the minimum,
    // rising; clamped to [min, max]; the sprite alpha is ftol(alpha * 128).
    // When a stage's time is passed (the unrounded timer, ordered greater),
    // the next stage with a time not equal to 0 starts (at most four
    // tries) and the timer restarts. Outside the limits: stage 0 and the
    // sprite alpha ftol(max * 128).
    void flash(float value);

    std::uint32_t playerId() const { return m_playerId; }
    std::int32_t statType() const { return m_statType; }
    std::int32_t flashStage() const { return m_flashStage; }
    bool flashComponent() const { return m_flashComponent; }
    bool useLowerLimit() const { return m_useLowerLimit; }
    bool useUpperLimit() const { return m_useUpperLimit; }
    float flashLowerLimit() const { return m_flashLowerLimit; }
    float flashUpperLimit() const { return m_flashUpperLimit; }
    const std::array<float, kFlashStages>& stageTimes() const { return m_stageTimes; }
    float maxAlpha() const { return m_maxAlpha; }
    float minAlpha() const { return m_minAlpha; }
    float flashTimer() const { return m_flashTimer; }
    float flashAlpha() const { return m_flashAlpha; }
    float testValue() const { return m_testValue; }
    // The editor's "GoGui Test Value" (not serialised).
    void setTestValue(float value) { m_testValue = value; }
    bool shown() const { return m_shown; }

private:
    std::uint32_t m_playerId = 0;                                              // +0xc8 "PlayerID"
    std::int32_t m_statType = kArmor;                                          // +0xcc "StatType"
    std::int32_t m_flashStage = 0;                                             // +0xd0
    bool m_flashComponent = false;                                             // +0xd4 "FlashComponent"
    bool m_useLowerLimit = false;                                              // +0xd5 "UseLowerLimit"
    bool m_useUpperLimit = false;                                              // +0xd6 "UseUpperLimit"
    float m_flashLowerLimit = 0.0f;                                            // +0xd8 "FlashRangeLowerLimit"
    float m_flashUpperLimit = 1.0f;                                            // +0xdc "FlashRangeUpperLimit"
    std::array<float, kFlashStages> m_stageTimes = {0.5f, 0.25f, 0.0f, 0.25f}; // +0xe0 "TimeAtFlashStage%d"
    float m_maxAlpha = 1.0f;                                                   // +0xf0 "MaxOpaqueAlpha"
    float m_minAlpha = 0.4f;   // +0xf4 "MinOpaqueAlpha" (0x3ecccccd)
    float m_flashTimer = 0.0f; // +0xf8, seconds in the stage
    float m_flashAlpha = 1.0f; // +0xfc
    float m_testValue = 1.0f;  // +0x100 the editor's test value
    bool m_shown = true;       // +0x104, drawn by Render
};

} // namespace ma::game
