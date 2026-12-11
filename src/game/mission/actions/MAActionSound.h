#pragma once

// MAActionSound (MoeClassInfo 0x0034d5ac, 0x84 bytes, vtables 0x0030df20,
// 0x0030df14 at +0x20, 0x0030df0c at +0x24): plays a sound event of the
// ChatterBox (unit G30): the radio chatter and cues of the levels. An
// interruptible sound's handle joins a list that the next interrupting sound
// stops; a sound can also stop the music.

#include "game/mission/actions/MAAction.h"

#include <string>
#include <vector>

namespace ma::game {

class MAActionSound : public MAAction {
public:
    // MA 0x0016ce60 MAActionSound::MAActionSound: MAAction's, no event,
    // interruptible, interrupting, not stopping the music, flag 0x8.
    MAActionSound();
    // MA 0x0016cf40 MAActionSound::Create (0x84 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0016cff0 (scalar deleting), MA 0x0016cee0 (the destructor)
    ~MAActionSound() override;
    // slot 2 (+0x08) MA 0x0016d140 (named maybe_MAActionSound::PostLoad):
    // MoeEntity's answer; then with an event name, when the ChatterBox HAS
    // the event (ChatterBox::HasEvent answers true), the error is "Sound
    // event not available '<name>'" and the answer false. (The polarity is
    // the executable's; the check reads inverted. Nothing at run time calls
    // slot 2.)
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x0016cca0: "Action Sound".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x0016d0d0 MAActionSound::CopyFrom: the event name
    // whatever keepIdentity says; the three flags unless keepIdentity; then
    // MAAction's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0016cc90 MAActionSound::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0016d010 MAActionSound::Execute: with an event
    // name, an interrupting sound first stops the interruptible ones; one
    // that stops the music disables the Game's music controller (GameOptions
    // +0x124, Game +0x88); then the event plays (ChatterBox::PlayEvent(name,
    // null, 0)) and an interruptible sound's handle joins the list.
    void perform(engine::MoeEntity* source) override;

    // MA 0x0016ce10 MAActionSound::StopInterruptibleSounds: every handle of
    // the list stopped (ChatterBox::StopEvent), in order; the list emptied.
    static void stopInterruptibleSounds();
    // 0x389168..0x389170: the handles of the interruptible sounds playing.
    static const std::vector<std::uint32_t>& interruptibleSounds();
    // OpenMA, the soft relaunch (which stands in for XLaunchNewImage): the
    // list emptied without stopping anything, as a new process finds it. Its
    // handles were the destroyed ChatterBox's, whose successor numbers its
    // events from 1 again: the next session's first interrupting sound
    // stopped whichever of its own events had those numbers.
    static void forgetInterruptibleSounds();

    // +0x20 slot 0: MA 0x0016d2e0 MAActionSound::SaveProperties (SoundEvent
    // string; InterruptableSound, InterruptsOtherSound, StopsMusic int32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0016d570 MAActionSound::LoadProperties (the name up
    // to its first NUL).
    bool loadProperties(const moe::PropertyBag& bag) override;

    const std::string& soundEvent() const { return m_soundEvent; }
    void setSoundEvent(const std::string& name) { m_soundEvent = name; }
    bool interruptible() const { return m_interruptible; }
    void setInterruptible(bool on) { m_interruptible = on; }
    bool interrupts() const { return m_interrupts; }
    void setInterrupts(bool on) { m_interrupts = on; }
    bool stopsMusic() const { return m_stopsMusic; }
    void setStopsMusic(bool on) { m_stopsMusic = on; }

protected:
    std::string m_soundEvent;    // +0x74 SoundEvent
    bool m_interruptible = true; // +0x80 InterruptableSound
    bool m_interrupts = true;    // +0x81 InterruptsOtherSound
    bool m_stopsMusic = false;   // +0x82 StopsMusic
};

} // namespace ma::game
