#pragma once

// MASubObjRespondSound (MoeClassInfo 0x0034ce0c, 0x100 bytes, vtables
// 0x00307cc8, 0x00307cbc at +0x20, 0x00307cb4 at +0x24, the node listener
// 0x00307cac at +0xc4; local/re/maps/subobj.md 2.5): a scripted response
// that plays a 3-D sound at the bound node. Nothing in the original creates
// its voice (+0xe4 stays null, so Activate goes straight to Deactivate), and
// unlike the other respond classes its constructor leaves it not
// respond-capable, so the tree's respond helpers never count or activate
// it. No shipped .mtb file uses it.

#include "game/subobj/MAModSubObject.h"

#include <memory>
#include <string>

namespace ma::engine {
class SoundVoice;
}

namespace ma::game {

class MASubObjRespondSound : public MAModSubObject {
public:
    // The defaults of the distances (0x3f800000, 0x447a0000).
    static constexpr float kDefaultMinDist = 1.0f;
    static constexpr float kDefaultMaxDist = 1000.0f;

    // MA 0x00143640 MASubObjRespondSound::MASubObjRespondSound:
    // MAModSubObject's; not stopped, no voice, no resource, distances 1 and
    // 1000, the override on. (Not respond-capable.)
    MASubObjRespondSound();
    // MA 0x00143760 MASubObjRespondSound::Create (0x100 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00143810 (scalar deleting), MA 0x001436f0 (the
    // destructor); the listener's slot 0 MA 0x001436e0.
    ~MASubObjRespondSound() override;
    // slot 2 (+0x08) MA 0x001647d0 MAModSubObject::ResolveTemplate: the
    // parent's answer (MA 0x00170970).
    bool validate(void* context, std::string& error) override;
    // slot 4 (+0x10) MA 0x001433d0 (unnamed): "MASubObjRespondSound".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00143510 MAModSubObject::ResetShared: the parent's
    // Reset.
    bool activate() override;
    // slot 10 (+0x28) MA 0x001433a0 (unnamed): the voice released (mode 0),
    // then the parent's OnRemove.
    void onRemove() override;
    // slot 11: MA 0x001433e0 (true, as inherited).
    // slot 14 (+0x38) MA 0x00143aa0 (unnamed): unless keepIdentity the
    // resource name and the three distance fields, then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00143390 MASubObjRespondSound::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x00143980 (unnamed): "<Response> Sound: " and the
    // respond state's name.
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x001436d0 (unnamed): "Plays a sound during a
    // response from a game state".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x001435c0 (unnamed): a responding modifier (state
    // set) waits for its activation; then, not stopped and with a voice, a
    // voice no longer playing deactivates it (slot 26) and the voice follows
    // the bound node's world position. True. (No time window.)
    bool isActiveNow() override;
    // slot 25 (+0x64) MA 0x001434a0 (unnamed): the sub-modifier's Activate;
    // with a voice, not stopped and the voice plays; without, slot 26.
    void activateRespond() override;
    // slot 26 (+0x68) MA 0x001434d0 (unnamed): the stopped byte cleared (the
    // activated byte stays).
    void deactivateRespond() override;
    // slot 27 (+0x6c) MA 0x001434e0 (unnamed): not activated, or stopped.
    bool isDone() override;

    // +0x20 slot 0: MA 0x00143b20 MASubObjRespondSound::SaveProperties
    // (SoundResource; SoundMinDist, SoundMaxDist float; SoundOverrideDist
    // int32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00143db0 MASubObjRespondSound::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    bool stopped() const { return m_stopped; }
    engine::SoundVoice* voice() const { return m_voice; }
    const std::string& soundResource() const { return m_soundResource; }
    float minDist() const { return m_minDist; }
    float maxDist() const { return m_maxDist; }
    bool overrideDist() const { return m_overrideDist; }

protected:
    bool m_stopped = false;                // +0xe0 (cleared by Activate and Deactivate, never set)
    engine::SoundVoice* m_voice = nullptr; // +0xe4 (never created)
    std::string m_soundResource;           // +0xe8
    float m_minDist = kDefaultMinDist;     // +0xf4
    float m_maxDist = kDefaultMaxDist;     // +0xf8
    bool m_overrideDist = true;            // +0xfc
};

} // namespace ma::game
