#pragma once

// MAModSubObjectSound (MoeClassInfo 0x0034d32c, 0x104 bytes, vtables
// 0x0030c9b0 with 30 slots, 0x0030c9a4 at +0x20, 0x0030c99c at +0x24 and the
// node listener 0x0030c994 at +0xc4; local/re/maps/subobj.md 5.7): a 3-D
// voice that follows its bound node. Its voice is never created in the
// original (only the constructor and OnRemove write it, like the voice of
// MASubObjRespondSound), so the modifier plays nothing; its settings are
// loaded and saved all the same. Six shipped trees use it.
//
// The editor slots 16-18 (MA 0x00164800 DeclareAttributes, 0x00164ca0
// SetAttribute, 0x00164970 GetAttribute) are not ported.

#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class SoundVoice;
}

namespace ma::game {

class MAModSubObjectSound : public MAModSubObject {
public:
    // MA 0x00164a90 MAModSubObjectSound::MAModSubObjectSound:
    // MAModSubObject's; no voice, no resource, distances 1 and 1000, Delay 0,
    // the override and loop flags set, the first-frame flag set, not
    // playing.
    MAModSubObjectSound();
    // MA 0x00164bd0 MAModSubObjectSound::Create (0x104 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00164c80 (scalar deleting), MA 0x00164b60 (the destructor:
    // the resource name, then MAModSubObject's); the listener's slot 0 MA
    // 0x00164b50.
    ~MAModSubObjectSound() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4 (+0x10) MA 0x001647f0 (unnamed): "MAModSubObjectSound".
    const char* typeName() const override;
    // slot 9: MA 0x00143510 MAModSubObject::ResetShared (inherited).
    // slot 10 (+0x28) MA 0x001647a0 (unnamed): a voice is released (mode 0)
    // and forgotten, then MAModSubObject's OnRemove (MA 0x001226b0).
    void onRemove() override;
    // slot 11: MA 0x001433e0 (true, as inherited).
    // slot 14 (+0x38) MA 0x00164e60 (unnamed): unless keepIdentity the
    // resource name, the distances and the override and loop flags (not
    // Delay), then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00164790 MAModSubObjectSound::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x001648d0 (unnamed): "Sound Node".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x00164b40 (unnamed): "Plays a sound at the sub
    // object's position".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x001648e0 MAModSubObjectSound::Update: with a bound
    // node and the time window open (MA 0x00122590): the first-frame flag
    // cleared; with a voice, its position the node's world position, and
    // the first time it is played. True.
    bool isActiveNow() override;
    // slot 24 (+0x60) MA 0x00164a30 (named maybe_MAModSubObjectSound::
    // ShouldRun): only the enabled flag and the warning level: false when
    // disabled; with a target and a warning level, a target that is an
    // MACorporal runs only at that warning level (its slot 26); true
    // otherwise. No distance cull, no damage window.
    bool shouldRun() override;

    // +0x20 slot 0: MA 0x00164ef0 MAModSubObjectSound::SaveProperties
    // (SoundResource string; SoundMinDist, SoundMaxDist float;
    // SoundOverrideDist, SoundLoop int32; Delay uint32 = StartTime), then the
    // parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x001652b0 MAModSubObjectSound::LoadProperties: the
    // same keys, the parent's, then a non-zero Delay becomes the StartTime
    // with timing flag 0x1; the parent's answer.
    bool loadProperties(const moe::PropertyBag& bag) override;

    engine::SoundVoice* voice() const { return m_voice; }
    const std::string& soundResource() const { return m_soundResource; }
    float minDist() const { return m_minDist; }
    float maxDist() const { return m_maxDist; }
    std::uint32_t delay() const { return m_delay; }
    bool overrideDist() const { return m_overrideDist; }
    bool loop() const { return m_loop; }
    bool firstFrame() const { return m_firstFrame; }
    bool played() const { return m_played; }

protected:
    engine::SoundVoice* m_voice = nullptr; // +0xe0 (never created)
    std::string m_soundResource;           // +0xe4 (key SoundResource)
    float m_minDist = 1.0f;                // +0xf0 (key SoundMinDist)
    float m_maxDist = 1000.0f;             // +0xf4 (key SoundMaxDist)
    std::uint32_t m_unknownF8 = 0;         // +0xf8 (0; no reader found)
    std::uint32_t m_delay = 0;             // +0xfc (key Delay)
    bool m_overrideDist = true;            // +0x100 (key SoundOverrideDist)
    bool m_loop = true;                    // +0x101 (key SoundLoop)
    bool m_firstFrame = true;              // +0x102 (cleared by the first active update; no other reader)
    bool m_played = false;                 // +0x103
};

} // namespace ma::game
