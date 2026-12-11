#pragma once

// MAEffectCluster (MoeClassInfo 0x0034c8c0, 0x260 bytes, primary vtable
// 0x00303be0 with 42 slots, observer 0x00303bc8 at +0x98, receiver
// 0x00303bd0 at +0x24, property interface 0x00303bd8 at +0x20; unit G21,
// local/re/maps/fx.md 9.3): an effect that spawns a line of effects along
// its right vector, one every SpacingTime seconds after an initial delay
// (carpet explosions).
//
// Slots it keeps from MAEffect: 2 is MA 0x001378e0 (a forward to MA
// 0x0017ad30, MACorporal's Validate), 3 MA 0x0012fb30 (an identical copy of
// MACorporal::IsValidParent), 10 MA 0x0012fb20 (an identical copy of
// MAEffect's OnRemove), the receiver's slot 0 MA 0x0012fbb0 (an identical
// copy of MACorporal's OnMessage). The observer's slot 0 MA 0x00123ad0 is
// the thunk to the deleting destructor. Slots 16-18 (MA 0x00123970,
// 0x00123b60, 0x00123c40) are the editor's.

#include "game/fx/MAEffect.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAEffectCluster : public MAEffect {
public:
    // MA 0x00123ae0 MAEffectCluster::MAEffectCluster: MAEffect's, the
    // attributes 0 but the initial delay 3, the countdown 0.
    MAEffectCluster();
    // MA 0x00123e80 MAEffectCluster::Create (0x260 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00123b40 (scalar deleting), MA 0x00123910 (the
    // destructor: the vtables reset, then MAEffect's).
    ~MAEffectCluster() override;
    // slot 4 (+0x10) MA 0x00123a50: "3D Effect Cluster".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00123cf0 MAEffectCluster::Update
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x00123940 MAEffectCluster::Activate: MAEffect's,
    // then the effects to go = NumberOfEffects and the next time 0.
    bool activate() override;
    // slot 14 (+0x38) MA 0x00123a60 MAEffectCluster::CopyFromTemplate:
    // EffectUID, LinearSpacing, NumberOfEffects, SpacingTime, InitalDelay,
    // then MAEffect's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00123900 MAEffectCluster::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x00303bd8) -----------------------
    // slot 0 MA 0x00123f30 MAEffectCluster::SaveProperties: EffectUID
    // (uint32), LinearSpacing (float), NumberOfEffects (uint32), SpacingTime
    // and "InitalDelay" (float; the key is spelt so), then MAEffect's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00124270 MAEffectCluster::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t effectUid() const { return m_effectUid; }
    float linearSpacing() const { return m_linearSpacing; }
    std::uint32_t numberOfEffects() const { return m_numberOfEffects; }
    float spacingTime() const { return m_spacingTime; }
    float initialDelay() const { return m_initialDelay; }
    float nextTime() const { return m_nextTime; }
    std::uint32_t remaining() const { return m_remaining; }

protected:
    std::uint32_t m_effectUid = 0;       // +0x230 EffectUID
    float m_linearSpacing = 0.0f;        // +0x234 LinearSpacing
    std::uint32_t m_numberOfEffects = 0; // +0x238 NumberOfEffects
    float m_spacingTime = 0.0f;          // +0x23c SpacingTime
    // +0x240..+0x24b: not written by the constructor; no reader found.
    float m_initialDelay = 3.0f;   // +0x24c InitalDelay
    float m_nextTime = 0.0f;       // +0x250 the game time of the next spawn (0: not started)
    std::uint32_t m_remaining = 0; // +0x254 the effects still to spawn
};

} // namespace ma::game
