#pragma once

// MAComponentSlider (RuntimeClass, parent MAComponentMaskedImage; vtable
// 0x2f56e0, 22 slots, 0x110 bytes, descriptor 0x34b9b0; frontend map 8.2:
// "Slider (User Control Or Stat-Linked)") and MAComponentSliderArrow
// (parent MAComponentSprite; vtable 0x2f54e8, 0xd8 bytes, descriptor
// 0x34b998: "Slider Direction Arrow Sprite").
//
// A slider shows a value from 0 to 1 as the part of its masked image the
// mask's alpha test passes (the masked image's reference, +0xc0). Types 0
// and 1 are set by the user with the D-pad (horizontal, vertical) in
// NumValues steps while the slider has the focus (the volume menus); the
// others follow a stat of a local player's vehicle (2 health, 3 jump jets,
// 4 the charged weapon's heat, 5 the defense percentage, 6 the defense
// meter, 7 and 8 the selected weapon group). A slider can flash: while its
// value lies in the flash range, its alpha steps through four stages (the
// maximum, falling, the minimum, rising), each lasting its time.
//
// A slider arrow follows a slider through its tab id ("LinkedID",
// MAComponentLink's search, unit G37) and shows while the slider takes the
// input and can move its way; its pressed half is never shown (the
// slider's two "moving" tests are an /OPT:ICF `return false`, MA
// 0x001a9fa0).
//
// The slider's Initialize (slot 6, MA 0x000a85d0) and Release (slot 7, MA
// 0x000a85e0) are the masked image's code; the arrow's Release and Render
// are MAComponentSprite's (MA 0x000a7980, 0x000a7990). The port inherits
// them.
//
// Frame rate (PLAN 4.11): the value and the flash change in Update (game
// frames, on the game timer's frame time); Render (drawn frames) only draws.

#include "game/gui/MAComponentMaskedImage.h"
#include "game/gui/MAComponentSprite.h"

#include <array>
#include <cstdint>
#include <memory>

namespace ma::game {

class MAComponentSlider : public MAComponentMaskedImage {
public:
    // The SliderType values.
    static constexpr std::int32_t kHorizontal = 0;
    static constexpr std::int32_t kVertical = 1;
    static constexpr std::int32_t kHealth = 2;
    static constexpr std::int32_t kJumpJets = 3;
    static constexpr std::int32_t kHeat = 4;
    static constexpr std::int32_t kDefensePercent = 5;
    static constexpr std::int32_t kDefenseMeter = 6;
    static constexpr std::int32_t kWeaponGroupCharge = 7;
    static constexpr std::int32_t kWeaponGroupValue = 8;
    static constexpr int kFlashStages = 4;
    // A held direction repeats after this (the float 0.25 at 0x002eba2c).
    static const float kRepeatSeconds;

    // MA 0x000a8a50 MAComponentSlider::ctor: the masked image's; player 0,
    // horizontal, stage 0, no flashing and no limits, the range 0 to 1, the
    // stage times 0.5, 0.25, 0, 0.25, the alphas 1 and 0.4, the stage time
    // 0, the flash alpha 1, 10 values at position 0, the editor's test
    // value 0.5; DBNode flags |= 0x11. The held time +0x100 is left unset
    // (OpenMA: 0).
    MAComponentSlider();
    // MA 0x000a85b0 MAComponentSlider::dtor, MA 0x000a8b10 (deleting).
    ~MAComponentSlider() override;

    // MA 0x000a8e60 MAComponentSlider::Create (0x110 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384554).
    static std::uint32_t staticClassId();
    // OpenMA: the component as this class (IsKindOf), null otherwise.
    static MAComponentSlider* from(engine::GoGuiComponent* component);

    // slot 0 MA 0x000a85a0 MAComponentSlider::GetRuntimeClass (descriptor 0x34b9b0)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000a9c10 MAComponentSlider::LoadProperties:
    // "PlayerID", "SliderType", "NumValues", "FlashComponent",
    // "UseUpperLimit", "FlashRangeUpperLimit", "UseLowerLimit",
    // "FlashRangeLowerLimit", "MaxOpaqueAlpha", "MinOpaqueAlpha",
    // "TimeAtFlashStage0-3"; then the masked image's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000a9400 MAComponentSlider::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 8 (+0x20) MA 0x000a85f0 MAComponentSlider::GetTypeName.
    const char* typeDescription() const override { return "Slider (User Control Or Stat-Linked)"; }
    // slot 13 (+0x34) MA 0x000a8880 MAComponentSlider::Render (drawn
    // frames): the masked image's when the value is above 0.
    bool render() override;
    // slot 14 (+0x38) MA 0x000a8ec0 MAComponentSlider::Update (game frames):
    // GoGuiComponent's; a user slider takes the D-pad while focused or
    // pressed (state 2-4); in the editor's form mode the value is the test
    // value; a stat slider (with a game, the local player PlayerID and its
    // vehicle; else nothing more) reads its stat; then the flash.
    bool update() override;
    // slot 15 (+0x3c) MA 0x000a8600 MAComponentSlider::GetHelpText.
    const char* helpText() const override {
        return "'Slider' can be set to change based on user input (horizontal or vertical) or various player "
               "stats.";
    }

    // MA 0x000a88a0: the position moved by `delta` and kept in 0 ..
    // NumValues - 1; the value position / (NumValues - 1), kept in [0, 1].
    void step(std::int32_t delta);
    // MA 0x000a8990: the position nearest to `value` (ftol(value *
    // (NumValues - 1) + 0.5), kept in 0 .. NumValues - 1) and the value of
    // that position, kept in [0, 1] (the volume menus set their sliders so).
    void setValueSnapped(float value);
    // MA 0x000a8980 MAComponentSlider::GetValue: the value (+0xc0).
    float value() const { return m_reference; }
    // MA 0x000a8930: a user slider (type 0 or 1) can move up (its value is
    // above 0) or down (below 1).
    bool canMove(bool up) const;
    // MA 0x000a8d40 (named MAComponentCheck::Slot24, shared with the check
    // box's slot 24): focused, pressed or state 4.
    bool takesInput() const;
    // MA 0x000a8b30 (named MAComponentSlider::SetValue; OpenMA: UpdateFlash):
    // with flashing on, inside the flash range (a set limit included: lower
    // <= value <= upper) the stage time grows by the frame time and the
    // alpha moves (stage 0 the maximum, 1 down at (max - min) / stage 1's
    // time a second, 2 the minimum, 3 up likewise), kept between the
    // alphas; the image alpha is ftol(alpha * 128); past the stage's time
    // the next stage with a time comes (at most four tries) and the stage
    // time restarts. Outside the range stage 0 and the maximum alpha.
    void updateFlash(float value);
    // MA 0x000a8d60 MAComponentSlider::HandleInput: Right / Up (by type) a
    // step up, Left / Down a step down, on a press or while held past the
    // repeat time; the held time restarts after a step and otherwise grows
    // by the frame time (held or not).
    void handleInput();

    std::uint32_t playerId() const { return m_playerId; }
    std::int32_t sliderType() const { return m_type; }
    std::int32_t numValues() const { return m_numValues; }
    std::int32_t position() const { return m_position; }
    bool flashes() const { return m_flash; }
    std::int32_t flashStage() const { return m_stage; }
    float flashAlpha() const { return m_flashAlpha; }
    float stageTime() const { return m_stageTime; }
    float heldTime() const { return m_held; }
    float stageDuration(int stage) const { return m_stageTimes[static_cast<std::size_t>(stage)]; }
    float maxAlpha() const { return m_maxAlpha; }
    float minAlpha() const { return m_minAlpha; }
    float testValue() const { return m_testValue; }

private:
    // OpenMA: the tail MA 0x000a88a0 and MA 0x000a8990 share (the position
    // kept in range, the value its share, kept in [0, 1]).
    void setPosition(std::int32_t position);

    std::uint32_t m_playerId = 0;                                              // +0xc8 "PlayerID"
    std::int32_t m_type = kHorizontal;                                         // +0xcc "SliderType"
    std::int32_t m_stage = 0;                                                  // +0xd0
    bool m_flash = false;                                                      // +0xd4 "FlashComponent"
    bool m_useLower = false;                                                   // +0xd5 "UseLowerLimit"
    bool m_useUpper = false;                                                   // +0xd6 "UseUpperLimit"
    float m_lower = 0.0f;                                                      // +0xd8 "FlashRangeLowerLimit"
    float m_upper = 1.0f;                                                      // +0xdc "FlashRangeUpperLimit"
    std::array<float, kFlashStages> m_stageTimes = {0.5f, 0.25f, 0.0f, 0.25f}; // +0xe0 "TimeAtFlashStage0-3"
    float m_maxAlpha = 1.0f;                                                   // +0xf0 "MaxOpaqueAlpha"
    float m_minAlpha = 0.4f;       // +0xf4 "MinOpaqueAlpha" (0x3ecccccd)
    float m_stageTime = 0.0f;      // +0xf8
    float m_flashAlpha = 1.0f;     // +0xfc
    float m_held = 0.0f;           // +0x100
    std::int32_t m_numValues = 10; // +0x104 "NumValues"
    std::int32_t m_position = 0;   // +0x108
    float m_testValue = 0.5f;      // +0x10c
};

class MAComponentSliderArrow : public MAComponentSprite {
public:
    // MA 0x000a7f60 MAComponentSliderArrow::ctor: the sprite's; no link, an
    // up arrow, frame 0; DBNode flags |= 0x11.
    MAComponentSliderArrow();
    // MA 0x000a7e70 MAComponentSliderArrow::dtor, MA 0x000a7fa0 (deleting).
    ~MAComponentSliderArrow() override;

    // MA 0x000a80c0 MAComponentSliderArrow::Create (0xd8 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x0038454c).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000a7e60 MAComponentSliderArrow::GetRuntimeClass (descriptor 0x34b998)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000a8460 MAComponentSliderArrow::LoadProperties:
    // "UpArrow", "LinkedID", then the sprite's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000a82b0 MAComponentSliderArrow::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000a7e90 MAComponentSliderArrow::Initialize: the
    // sprite's (false ends it); the slider with tab id LinkedID. True.
    bool initialize() override;
    // slot 8 (+0x20) MA 0x000a7f20 MAComponentSliderArrow::GetTypeName.
    const char* typeDescription() const override { return "Slider Direction Arrow Sprite"; }
    // slot 14 (+0x38) MA 0x000a7fc0 MAComponentSliderArrow::Update (game
    // frames): as MAComponentCycleArrow's with the slider's tests.
    bool update() override;
    // slot 15 (+0x3c) MA 0x000a7f30 MAComponentSliderArrow::GetHelpText.
    const char* helpText() const override {
        return "A slider arrow sprite which shows how a slider can be moved (1st half of sprite is 'normal' "
               "state; 2nd half is 'pressed' state).";
    }

    // MA 0x000a7ed0: the slider moves this arrow's way; the slider's tests
    // are MA 0x001a9fa0 (`return false`), so never.
    bool pressedBy(const MAComponentSlider& slider) const;

    std::uint32_t linkedId() const { return m_linkedId; }
    engine::GoGuiComponent* linked() const { return m_linked; }
    bool upArrow() const { return m_upArrow; }
    std::int32_t frameInHalf() const { return m_frameInHalf; }

private:
    std::uint32_t m_linkedId = 0;               // +0xc8 "LinkedID"
    engine::GoGuiComponent* m_linked = nullptr; // +0xcc
    bool m_upArrow = true;                      // +0xd0 "UpArrow"
    std::int32_t m_frameInHalf = 0;             // +0xd4
};

} // namespace ma::game
