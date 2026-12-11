#pragma once

// MAModSubObjectBlend (MoeClassInfo 0x0034d1d4, 0x110 bytes, vtables
// 0x0030b540, 0x0030b538 at +0x20, 0x0030b530 at +0x24, the node listener
// 0x0030b528 at +0xc4; local/re/maps/subobj.md 5.7): fades the bound node's
// alpha. Each frame of its time window the level steps by AlphaLevelDelta
// per second between MinAlphaLevel and MaxAlphaLevel (StepClamp); at a bound
// it turns back (PingPong) or starts again from the original alpha (Loop).
// The node is drawn alpha blended (or additive) with the level, plus a random
// amount with UseRandomModifier. Fading debris, glows and collapse dust.

#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAModSubObjectBlend : public MAModSubObject {
public:
    // MA 0x0015bb90 MAModSubObjectBlend::MAModSubObjectBlend:
    // MAModSubObject's; level 1.0 between 0 and 1.0 at no speed, sign 1.0,
    // original alpha 1.0 read from the node, no random amount, no flags.
    MAModSubObjectBlend();
    // MA 0x0015bea0 MAModSubObjectBlend::Create (0x110 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0015bf50 (scalar deleting), MA 0x0015bc20 (the
    // destructor); the listener's slot 0 MA 0x0015be90.
    ~MAModSubObjectBlend() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (inherited).
    // slot 4: MA 0x00122450, "MAModSubObject" (inherited).
    // slot 9 (+0x24) MA 0x0015c250 MAModSubObjectBlend::Reset: the parent's;
    // then a restart pending and the sign 1.0; a fade in (AlphaLevelDelta
    // above 0) starts from alpha 0 instead of the node's (and asks for the
    // bound node, binding it). True.
    bool activate() override;
    // slot 10: MA 0x001440e0 MAModSubObject::OnRemoveShared (inherited).
    // slot 14 (+0x38) MA 0x0015bdc0 MAModSubObjectBlend::CopyFrom: without
    // keepIdentity the levels, speed, sign, random amount, original alpha and
    // flags; then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0015bb80 MAModSubObjectBlend::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0015bdb0 (unnamed): "AlphaBlend - Node".
    const char* targetLabel() const override;
    // slot 22: MA 0x00069c50, the default help text (inherited).
    // slot 23 (+0x5c) MA 0x0015c2b0 MAModSubObjectBlend::Update: inside the
    // time window, with a bound node: the original alpha is read once (the
    // node's alpha when its blend mode is alpha or additive, else 1.0); a
    // pending restart starts from it; the level steps (StepClamp), and at a
    // bound the sign turns (PingPong) or the level restarts (Loop); the
    // node's render state gets the blend mode (additive or alpha), z writes
    // off and the level (+ RandFloat(RandomModifier)) as its alpha. True.
    bool isActiveNow() override;

    // +0x20 slot 0: MA 0x0015c430 MAModSubObjectBlend::SaveProperties
    // (MaxAlphaLevel, MinAlphaLevel, AlphaLevelDelta, float; StartDelay from
    // the schedule's StartTime, uint32; CurAlphaLevel float; PingPong, Loop
    // int32; CurSign, RandomModifier float; UseRandomModifier, GetOrigAlpha
    // int32; OrigAlpha float; Additive int32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0015cc40 MAModSubObjectBlend::LoadProperties: the
    // same keys (StartDelay into +0x10c), the parent's, and then a non-zero
    // StartDelay becomes StartTime with TimingFlags bit 0.
    bool loadProperties(const moe::PropertyBag& bag) override;

    float maxAlpha() const { return m_maxAlpha; }
    float minAlpha() const { return m_minAlpha; }
    float alphaDelta() const { return m_alphaDelta; }
    float curAlpha() const { return m_curAlpha; }
    float curSign() const { return m_curSign; }
    float randomModifier() const { return m_randomModifier; }
    float origAlpha() const { return m_origAlpha; }
    bool getOrigAlpha() const { return m_getOrigAlpha; }
    bool pingPong() const { return m_pingPong; }
    bool loop() const { return m_loop; }
    bool useRandom() const { return m_useRandom; }
    bool additive() const { return m_additive; }
    bool resetPending() const { return m_resetPending; }
    std::uint32_t startDelay() const { return m_startDelay; }

protected:
    float m_maxAlpha = 1.0f;        // +0xe0 (key MaxAlphaLevel)
    float m_minAlpha = 0.0f;        // +0xe4 (key MinAlphaLevel)
    float m_alphaDelta = 0.0f;      // +0xe8 (key AlphaLevelDelta, per second)
    std::uint32_t m_unknownEc = 0;  // +0xec (not set by the constructor; no reader found)
    float m_curAlpha = 1.0f;        // +0xf0 (key CurAlphaLevel)
    float m_curSign = 1.0f;         // +0xf4 (key CurSign)
    float m_randomModifier = 0.0f;  // +0xf8 (key RandomModifier)
    float m_origAlpha = 1.0f;       // +0xfc (key OrigAlpha)
    bool m_getOrigAlpha = true;     // +0x100 (key GetOrigAlpha)
    bool m_pingPong = false;        // +0x101 (key PingPong)
    bool m_loop = false;            // +0x102 (key Loop)
    bool m_useRandom = false;       // +0x103 (key UseRandomModifier)
    bool m_additive = false;        // +0x104 (key Additive)
    bool m_resetPending = false;    // +0x105
    std::uint32_t m_unknown108 = 0; // +0x108 (0; no reader found)
    std::uint32_t m_startDelay = 0; // +0x10c (key StartDelay; moved into StartTime at load)
};

} // namespace ma::game
