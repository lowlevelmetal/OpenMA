#pragma once

// MAComponentCheck (RuntimeClass, parent MAComponentDebugText; vtable
// 0x2f5fc8, 26 slots, 0x140 bytes, descriptor 0x34b9e0; frontend map 8.2:
// "Checkbox Component"): a text with a check box sprite at its left, which
// the D-pad of any pad ticks (left) and clears (right) while the box is
// focused or pressed. The sprite's four frames are the box normal,
// focused, ticked and ticked focused. Slots 24 and 25 start here.
//
// Frame rate (PLAN 4.11): the toggling and the sprite's update run in Update
// (game frames). The original's Render sets the sprite's frame, from which
// the next Update's sprite update goes on; OpenMA sets it at the end of
// update for a box the form draws (MAComponent::isDrawnByForm), and Render
// (drawn frames) sets the same frame and draws.

#include "game/gui/MAComponentDebugText.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class Movie;
}

namespace ma::game {

class MAComponentCheck : public MAComponentDebugText {
public:
    // MA 0x000acb10 MAComponentCheck::ctor: the text's; no sprite, no file
    // and no tag, colour 0x80 0x80 0x80 0xff, alpha 0x80, not additive, not
    // ticked; DBNode flags |= 0x11.
    MAComponentCheck();
    // MA 0x000acbe0 MAComponentCheck::dtor, MA 0x000accc0 (deleting). The
    // sprite is freed by Release, not here (as the original).
    ~MAComponentCheck() override;

    // MA 0x000acc60 MAComponentCheck::Create (0x140 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384564).
    static std::uint32_t staticClassId();
    // OpenMA: the component as this class (IsKindOf), null otherwise.
    static MAComponentCheck* from(engine::GoGuiComponent* component);

    // slot 0 MA 0x000ac7d0 MAComponentCheck::GetRuntimeClass (descriptor 0x34b9e0)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000ad040 MAComponentCheck::LoadProperties:
    // "CheckIDTag", "SpriteFile", "CheckBoxAdditiveBlend" and "CheckedBox"
    // (bools), "SpriteColor", "SpriteAlpha"; then the text's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000ad330 MAComponentCheck::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000ac9b0 MAComponentCheck::Initialize: the text's
    // (false ends it); with a sprite file the sprite loaded (false when it
    // does not) and played looping. True.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000ac7e0 MAComponentCheck::Release: the sprite
    // unloaded and freed, then the text's.
    void release() override;
    // slot 8 (+0x20) MA 0x000ac8a0 MAComponentCheck::GetTypeName.
    const char* typeDescription() const override { return "Checkbox Component"; }
    // slot 13 (+0x34) MA 0x000aca00 MAComponentCheck::Render (drawn frames):
    // the text's (its answer ignored); the sprite at the viewport's left,
    // centred on its height, in its size, coloured with the alpha's low
    // byte, blended additively or not, at its frame, drawn. True.
    bool render() override;
    // slot 14 (+0x38) MA 0x000ac820 MAComponentCheck::Update (game frames):
    // the text's (false ends it); the toggle polled while the box takes the
    // input (slots 24, 25); the sprite updated.
    bool update() override;
    // slot 15 (+0x3c) MA 0x000ac8b0 MAComponentCheck::GetHelpText.
    const char* helpText() const override { return "Sprite checkbox with a text"; }
    // slot 24 (+0x60) MA 0x000a8d40 (named MAComponentCheck::Slot24, shared
    // with MAComponentSlider): focused, pressed or state 4.
    virtual bool takesInput() const;
    // slot 25 (+0x64) MA 0x000ac860 MAComponentCheck::PollToggleInput: any
    // pad's left press ticks the box, a right press clears it.
    virtual void pollToggleInput();

    // The sprite's frame: 1 when focused, plus 2 when ticked.
    std::int32_t spriteFrame() const;

    bool checked() const { return m_checked; }
    void setChecked(bool on) { m_checked = on; } // +0x13d
    const std::string& checkIdTag() const { return m_checkIdTag; }
    const std::string& spriteFile() const { return m_spriteFile; }
    const Rgba8& spriteColour() const { return m_spriteColour; }
    std::int32_t spriteAlpha() const { return m_spriteAlpha; }
    bool spriteAdditive() const { return m_spriteAdditive; }
    engine::Movie* sprite() const { return m_sprite; }

private:
    engine::Movie* m_sprite = nullptr;               // +0x118
    std::string m_spriteFile;                        // +0x11c "SpriteFile"
    std::string m_checkIdTag;                        // +0x128 "CheckIDTag"
    Rgba8 m_spriteColour = {0x80, 0x80, 0x80, 0xff}; // +0x134 "SpriteColor"
    std::int32_t m_spriteAlpha = 0x80;               // +0x138 "SpriteAlpha"
    bool m_spriteAdditive = false;                   // +0x13c "CheckBoxAdditiveBlend"
    bool m_checked = false;                          // +0x13d "CheckedBox"
};

} // namespace ma::game
