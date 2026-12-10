#pragma once

// MAComponentSprite (RuntimeClass, parent MAComponent; vtable 0x2f69a0, 22
// slots, 0xc8 bytes, descriptor 0x34ba88; frontend map 8.2: "Sprite
// (Generic)"): a sprite sequence from a .mgv descriptor (usually tifs, a
// SpriteMovie that runs on game time), drawn into the viewport with a
// colour, an alpha and a blending mode. A fixed frame (+0xac, set by the
// subclasses) shows one frame always; "PlayWhilePaused" steps the frames on
// the real clock instead, so the sprite moves in a paused game. Update
// counts the frames it advanced (+0xb8). MAComponentCycleSelectionSprite,
// SliderArrow, CycleArrow, SpriteStat, StatSwipe and others derive from it.
//
// Frame rate (PLAN 4.11): the frames advance in Update (game frames) and
// Render (drawn frames) only draws.

#include "game/gui/MAComponent.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class MovieBase;
}

namespace ma::game {

class MAComponentSprite : public MAComponent {
public:
    // MA 0x000b1230 MAComponentSprite::ctor: MAComponent's; no sprite, no
    // file, colour 0x80 0x80 0x80 0xff, alpha 0x80, no fixed frame (-1),
    // autoplay, blending 2, any parent state, last step 0, not played while
    // paused; DBNode flags |= 0x11. The frame count +0xb8 is left unset
    // (OpenMA: 0).
    MAComponentSprite();
    // MA 0x000b1310 MAComponentSprite::dtor, MA 0x000b13e0 (deleting).
    ~MAComponentSprite() override;

    // MA 0x000b1380 MAComponentSprite::Create (0xc8 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x0038459c).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000b0d70 MAComponentSprite::GetRuntimeClass (descriptor 0x34ba88)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000b1700 MAComponentSprite::LoadProperties:
    // "SpriteFile", "AutoPlay", "SpriteColor", "SpriteAlpha",
    // "AdditiveBlend" (0 by default; non-zero makes the blending 3 before
    // "SpriteBlending" is read with it as the default), "SpriteBlending",
    // "ParentStateRequiredToShow", "PlayWhilePaused"; then MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000b1b10 MAComponentSprite::WriteAttributes (no
    // "AdditiveBlend").
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000b0f40 MAComponentSprite::Initialize: the base's;
    // with a file, the movie manager made and the descriptor loaded (false
    // when it does not), paused unless autoplay.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x00087ce0 MAComponentMovie::Release (shared): the
    // sprite unloaded and deleted, then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000b0d80 MAComponentSprite::GetTypeName.
    const char* typeDescription() const override { return "Sprite (Generic)"; }
    // slot 13 (+0x34) MA 0x000b1130 MAComponentSprite::Render (drawn
    // frames): true without drawing when hidden (showsNow); the editor
    // outline; the sprite gets the viewport, the colour with the alpha's low
    // byte and the blending, and is drawn.
    bool render() override;
    // slot 14 (+0x38) MA 0x000b1030 MAComponentSprite::Update (game frames):
    // GoGuiComponent's; with a sprite: a fixed frame is set and that is all;
    // else the sprite's Update, or, when played while paused and it has more
    // than one frame, the next frame (wrapping) whenever the real clock is
    // past the last step by more than float(duration) / frames (the step
    // time then the clock's, as a float); then the frames advanced, counted
    // over the wrap.
    bool update() override;
    // slot 15 (+0x3c) MA 0x000b0d90 MAComponentSprite::GetHelpText (shared
    // with MAComponentStatSwipe and MAComponentSpriteStat).
    const char* helpText() const override {
        return "Sprite specified in an mgv file (usually a sequence of tifs).";
    }

    // MA 0x000b0fa0: a fixed frame always shows; else "Visible Only When
    // Parent Component State" decides (MAComponent::parentStateAllows with
    // +0xbc).
    bool showsNow() const;

    engine::MovieBase* sprite() const { return m_sprite; }
    const std::string& spriteFile() const { return m_spriteFile; }
    const Rgba8& colour() const { return m_colour; }
    std::int32_t alpha() const { return m_alpha; }
    std::int32_t fixedFrame() const { return m_fixedFrame; }
    // +0xac, the frame the subclasses show (-1 for none).
    void setFixedFrame(std::int32_t frame) { m_fixedFrame = frame; }
    bool autoPlay() const { return m_autoPlay; }
    std::int32_t blending() const { return m_blending; }
    std::int32_t framesAdvanced() const { return m_framesAdvanced; }
    std::int32_t parentStateRequired() const { return m_parentStateRequired; }
    float lastStepTime() const { return m_lastStepTime; }
    bool playWhilePaused() const { return m_playWhilePaused; }

protected:
    engine::MovieBase* m_sprite = nullptr;     // +0x94
    std::string m_spriteFile;                  // +0x98 "SpriteFile"
    Rgba8 m_colour = {0x80, 0x80, 0x80, 0xff}; // +0xa4 "SpriteColor"
    std::int32_t m_alpha = 0x80;               // +0xa8 "SpriteAlpha" (0-128)
    std::int32_t m_fixedFrame = -1;            // +0xac
    bool m_autoPlay = true;                    // +0xb0 "AutoPlay"
    std::int32_t m_blending = 2;               // +0xb4 "SpriteBlending"
    std::int32_t m_framesAdvanced = 0;         // +0xb8, the frames the last Update advanced
    std::int32_t m_parentStateRequired = 0;    // +0xbc "ParentStateRequiredToShow"
    float m_lastStepTime = 0.0f;               // +0xc0, real seconds (Clock::Seconds)
    bool m_playWhilePaused = false;            // +0xc4 "PlayWhilePaused"
};

} // namespace ma::game
