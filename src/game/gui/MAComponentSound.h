#pragma once

// MAComponentSound (RuntimeClass, parent MAComponent; vtable 0x2f8450, 22
// slots, 0xa4 bytes, descriptor 0x34bb94; frontend map 8.2: "Sound
// Component"): a ChatterBox event played when the parent component enters a
// state, the menus' button sounds (105 in the retail forms). The component
// listens to its parent (GoGuiComponent's listener list): the parent's
// state changes reach its slot 21, which plays "SoundEvent" when the new
// state is "PlayState" (1 normal, 2 pressed, 3 focused, 4 "Hot", which no
// component state is, 5 disabled; the editor's choice list, MA 0x000bc7b0,
// is not ported).
//
// Its constructor clears the component flags 0x1, 0x8 and 0x10 (the base's
// 0x1f becomes 0x6: visible and enabled, without the editor's resize
// handles).
//
// Frame rate (PLAN 4.11): the sound starts from the parent's state change,
// which the dispatch makes in game frames; the component draws nothing.

#include "game/gui/MAComponent.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::game {

class MAComponentSound : public MAComponent {
public:
    // The component flags the constructor clears (+0x70 &= ~0x19).
    static constexpr std::uint32_t kClearedFlags = kFlag1 | kFlag8 | kShowHandles;

    // MA 0x000bc9e0 MAComponentSound::ctor: MAComponent's; no event, play
    // state 0; DBNode flags |= 0x11; component flags &= ~0x19.
    MAComponentSound();
    // MA 0x000bca80 MAComponentSound::dtor, MA 0x000bcb50 (deleting).
    ~MAComponentSound() override;

    // MA 0x000bcaf0 MAComponentSound::Create (0xa4 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384910).
    static std::uint32_t staticClassId();
    // OpenMA: the component as an MAComponentSound, or null.
    static MAComponentSound* from(engine::GoGuiComponent* component);

    // slot 0 MA 0x000bc780 MAComponentSound::GetRuntimeClass (descriptor 0x34bb94)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000bcc00 MAComponentSound::LoadProperties:
    // "SoundEvent" (string), "PlayState" (int32); then MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000bcd30 MAComponentSound::WriteAttributes: the same
    // keys and types.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000bc820 MAComponentSound::Initialize: the base's;
    // then, with a parent, this added to the parent's listeners.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x000bc840 MAComponentSound::Release: with a parent,
    // this removed from its listeners; then GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x000bc790 MAComponentSound::GetTypeName.
    const char* typeDescription() const override { return "Sound Component"; }
    // slot 13 (+0x34) MA 0x000c24c0 (MAComponentHUDArrow::Render's body, an
    // /OPT:ICF copy): MAComponent's Render as a bool.
    // slot 14 (+0x38) MA 0x0008b690 (MAComponentHealth::Update's body, shared):
    // GoGuiComponent's as a bool. Neither is overridden here.
    // slot 15 (+0x3c) MA 0x000bc7a0 MAComponentSound::GetHelpText.
    const char* helpText() const override { return "Sound Effect - based on its parent component state"; }
    // slot 21 (+0x54) MA 0x000bc860 MAComponentSound::OnParentStateChanged:
    // the parent (or this) changed state. Plays the event (ChatterBox
    // PlayEvent with no owner) when the form shows no edit handles, the new
    // state is the play state, the event is named and the form's +0x3c (the
    // editor's) is clear. The base's passing on to listeners is not called.
    void onStateChanged(std::int32_t oldState, std::int32_t newState) override;

    const std::string& soundEvent() const { return m_soundEvent; }
    std::int32_t playState() const { return m_playState; }

private:
    std::string m_soundEvent;     // +0x94 "SoundEvent"
    std::int32_t m_playState = 0; // +0xa0 "PlayState"
};

} // namespace ma::game
