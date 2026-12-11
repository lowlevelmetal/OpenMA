#pragma once

// MARubble (MoeClassInfo 0x0034cac8, 0x240 bytes, primary vtable 0x00305a90
// with 42 slots, observer 0x00305a74 at +0x98, receiver 0x00305a7c at +0x24,
// property interface 0x00305a84 at +0x20; unit G21, local/re/maps/fx.md 9.5,
// subobj.md 6.5): falling rubble of a collapse sequence (spawned by MoeEFX
// modifiers). A mover it touches takes its Damage directly (MAMover::PreDamage,
// MA 0x00105c30) until AccumulationTime milliseconds after its first update.
//
// Slots it keeps from MAEffect: 2 MA 0x001378e0 (MACorporal's Validate), 3
// MA 0x0012fb30 (MACorporal::IsValidParent's copy), 9 MA 0x0012fb10 (a
// forward to MAEffect::Activate), 10 MA 0x0012fb20 (MAEffect's OnRemove's
// copy), the receiver's slot 0 MA 0x0012fbb0 (MACorporal's OnMessage's
// copy). The observer's slot 0 MA 0x0012fc20 is the thunk to the deleting
// destructor. Slots 16-18 (MA 0x0012fb40, 0x0012fd40, 0x0012fdb0) are the
// editor's.

#include "game/fx/MAEffect.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MARubble : public MAEffect {
public:
    // MA 0x0012faa0 MARubble::MARubble (and its inline copy in Create):
    // MAEffect's, the damage, accumulation time and start time 0.
    MARubble();
    // MA 0x0012fc30 MARubble::Create (0x240 bytes; the constructor inline)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x0012fd20 (scalar deleting), MA 0x0012fae0 (the
    // destructor: the vtables reset, then MAEffect's).
    ~MARubble() override;
    // slot 4 (+0x10) MA 0x0012fbc0: "Rubble".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x0012fe10 MARubble::Update: MAEffect's; the start
    // time (game ms) taken on the first update; once the start plus the
    // accumulation time is below the game time (32-bit unsigned), the
    // damage is 0.
    void update(std::uint32_t dtMs) override;
    // slot 14 (+0x38) MA 0x0012fbd0 MARubble::CopyFrom: Damage and
    // AccumulationTime, then MAEffect's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0012fa90 MARubble::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x00305a84) -----------------------
    // slot 0 MA 0x0012fe50 MARubble::SaveProperties: Damage and
    // AccumulationTime (uint32), then MAEffect's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x0012ffd0 MARubble::LoadProperties
    bool loadProperties(const moe::PropertyBag& bag) override;

    // +0x230, the damage MAMover::PreDamage applies.
    std::uint32_t damage() const { return m_damage; }
    std::uint32_t accumulationTime() const { return m_accumulationTime; }
    std::uint32_t startTime() const { return m_startTime; }

protected:
    std::uint32_t m_damage = 0;           // +0x230 Damage
    std::uint32_t m_accumulationTime = 0; // +0x234 AccumulationTime (ms)
    std::uint32_t m_startTime = 0;        // +0x238 (game ms of the first update)
    // +0x23c: not written by the constructor; no reader found.
};

} // namespace ma::game
