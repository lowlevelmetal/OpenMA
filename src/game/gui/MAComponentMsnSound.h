#pragma once

// MAComponentMsnSound (RuntimeClass, parent MAComponent; vtable 0x2f6208, 27
// slots, 0x9c bytes, descriptor 0x34ba10; frontend map 8.2: "Mission
// Specific (Briefing) Sound"): the briefing voice of the mission being
// briefed. The mission's .wdf names up to five ChatterBox events, which the
// mission loader keeps in GameOptions (+0x48, five strings); the component
// plays the one its index selects. The briefing screen (MAMenuMissionBriefing,
// unit G32) finds it among its form's components and drives it through the
// five slots this class adds: SetIndex, GetIndex, Play, Stop, IsPlaying.
// One retail form holds it (menus\MissionBriefing\MissionBriefing.ggf).
//
// It has no attributes of its own (MAComponent's LoadProperties and
// WriteAttributes) and draws nothing.
//
// Frame rate (PLAN 4.11): the briefing screen calls it from its game-frame
// logic.

#include "game/gui/MAComponent.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAComponentMsnSound : public MAComponent {
public:
    // The component flags the constructor clears (+0x70 &= ~0x19).
    static constexpr std::uint32_t kClearedFlags = kFlag1 | kFlag8 | kShowHandles;
    // The briefing sounds GameOptions keeps (indices 0-4).
    static constexpr std::int32_t kSoundCount = 5;

    // MA 0x000adca0 MAComponentMsnSound::ctor: MAComponent's; component flags
    // &= ~0x19; no event playing, index -1; DBNode flags |= 0x11.
    MAComponentMsnSound();
    // MA 0x000adbd0 MAComponentMsnSound::dtor, MA 0x000adcf0 (deleting). A
    // voice still playing is not stopped.
    ~MAComponentMsnSound() override;

    // MA 0x000add10 MAComponentMsnSound::Create (0x9c bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384574).
    static std::uint32_t staticClassId();
    // OpenMA: the component as an MAComponentMsnSound, or null.
    static MAComponentMsnSound* from(engine::GoGuiComponent* component);

    // slot 0 MA 0x000adbc0 MAComponentMsnSound::GetRuntimeClass (descriptor 0x34ba10)
    const moe::ClassInfo& runtimeClass() const override;
    // slots 4 and 5: MAComponent's (MA 0x000c38f0, MA 0x000c3900); slots 6
    // and 7: GoGuiComponent's (MA 0x000693b0, MA 0x00069b70).
    // slot 8 (+0x20) MA 0x000adc10 MAComponentMsnSound::GetTypeName.
    const char* typeDescription() const override { return "Mission Specific (Briefing) Sound"; }
    // slot 13: MAComponent's Render (MA 0x001433e0); slot 14: MA 0x00011690.
    // slot 15 (+0x3c) MA 0x000adc20 MAComponentMsnSound::GetHelpText.
    const char* helpText() const override {
        return "Briefing sound event associated with current mission (chatterbox event is specified through "
               "mission wdf file).";
    }

    // slot 22 (+0x58) MA 0x000adbf0 (named MAComponentMsnSound::Slot22;
    // OpenMA: SetIndex): the briefing sound to play (+0x98).
    virtual void setIndex(std::int32_t index);
    // slot 23 (+0x5c) MA 0x000adc00 (named Slot23; OpenMA: GetIndex).
    virtual std::int32_t index() const;
    // slot 24 (+0x60) MA 0x000add70 (named Slot24; OpenMA: Play): an index
    // outside 0-4 plays nothing and answers 0. Otherwise, when GameOptions'
    // briefing sound of that index is named and the form's +0x3c (the
    // editor's) is clear, ChatterBox plays it (no owner) and its handle is
    // kept. Answers the handle kept (the previous one when nothing played).
    virtual std::uint32_t play();
    // slot 25 (+0x64) MA 0x000adc30 (named Slot25; OpenMA: Stop): a handle
    // kept is stopped (ChatterBox StopEvent) and forgotten.
    virtual void stop();
    // slot 26 (+0x68) MA 0x000adc60 (named Slot26; OpenMA: IsPlaying): with
    // a handle, whether ChatterBox still plays it; false without one.
    virtual bool isPlaying() const;

    std::uint32_t handle() const { return m_handle; }

private:
    std::uint32_t m_handle = 0; // +0x94, the ChatterBox event handle playing
    std::int32_t m_index = -1;  // +0x98, the briefing sound (GameOptions +0x48 + index * 0xc)
};

} // namespace ma::game
