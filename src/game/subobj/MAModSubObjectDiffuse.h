#pragma once

// MAModSubObjectDiffuse (MoeClassInfo 0x0034d03c, 0xf8 bytes, vtables
// 0x003096d8 with 30 slots, 0x003096cc at +0x20, 0x003096c4 at +0x24 and
// the node listener 0x003096bc at +0xc4; local/re/maps/subobj.md 5.7): a
// diffuse colour animation the original never finished ("Modifier not
// implemented (Yet)"): it loads and keeps its colours and schedules a start
// at Reset, but its Update only binds the node and asks the time window. No
// retail .mtb file uses it.

#include "game/subobj/MAModSubObject.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAModSubObjectDiffuse : public MAModSubObject {
public:
    // MA 0x0014fd80 MAModSubObjectDiffuse::MAModSubObjectDiffuse:
    // MAModSubObject's; the colours, offset and times 0, no ping-pong.
    MAModSubObjectDiffuse();
    // MA 0x0014ff40 MAModSubObjectDiffuse::Create (0xf8 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0014fff0 (scalar deleting), MA 0x0014fde0 (the destructor);
    // the listener's slot 0 MA 0x0014ff30.
    ~MAModSubObjectDiffuse() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (the inherited
    // Validate). slot 3: MA 0x00120790 (true, as inherited).
    // slot 4 (+0x10) MA 0x0014fe10 (unnamed): "MAModSubObjectDiffuse".
    const char* typeName() const override;
    // slot 7: MA 0x00120950 MAModSubObject::Tick (inherited).
    // slot 9 (+0x24) MA 0x00150010 MAModSubObjectDiffuse::Reset: the
    // parent's; then the reset time is now and the begin time is StartTime
    // plus a random offset below DiffuseRndOffset (GameRandom's RandMod; none
    // drawn for an offset of 0).
    bool activate() override;
    // slot 10: MA 0x001440e0 MAModSubObject::OnRemoveShared (inherited).
    // slot 11: MA 0x00011690 (true, as inherited).
    // slot 14 (+0x38) MA 0x0014fed0 (unnamed; OpenMA: CopyFrom): the colours,
    // the offset and ping-pong (whatever keepIdentity says), then the
    // parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slots 16-18: the editor's (MA 0x0014fe20, 0x00150060, 0x00150120), not
    // ported.
    // slot 20 (+0x50) MA 0x0014fd70 MAModSubObjectDiffuse::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0014fec0 (unnamed): "Diffuse - Node".
    const char* targetLabel() const override;
    // slot 22 (+0x58) MA 0x0014fdd0 (unnamed): "Modifier not implemented
    // (Yet)".
    const char* helpText() const override;
    // slot 23 (+0x5c) MA 0x001501c0 MAModSubObjectDiffuse::Update: with a
    // bound node, the time window is asked (its answer dropped). True.
    bool isActiveNow() override;

    // +0x20 slot 0: MA 0x001501e0 MAModSubObjectDiffuse::SaveProperties
    // (DiffuseStartColor, DiffuseEndColor, DiffuseRndOffset uint32;
    // DiffusePingPong int32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00150490 MAModSubObjectDiffuse::LoadProperties: the
    // same keys (ping-pong: non-zero), then the parent's.
    bool loadProperties(const moe::PropertyBag& bag) override;
    // +0x24 slot 0: MA 0x00120940 (the message's type read, nothing done).

    std::uint32_t startColor() const { return m_startColor; }
    std::uint32_t endColor() const { return m_endColor; }
    std::uint32_t rndOffset() const { return m_rndOffset; }
    std::uint32_t resetTime() const { return m_resetTime; }
    std::uint32_t beginTime() const { return m_beginTime; }
    bool pingPong() const { return m_pingPong; }

protected:
    std::uint32_t m_startColor = 0; // +0xe0 DiffuseStartColor
    std::uint32_t m_endColor = 0;   // +0xe4 DiffuseEndColor
    std::uint32_t m_rndOffset = 0;  // +0xe8 DiffuseRndOffset (ms)
    std::uint32_t m_resetTime = 0;  // +0xec the game time of the Reset
    std::uint32_t m_beginTime = 0;  // +0xf0 StartTime + the random offset (never read)
    bool m_pingPong = false;        // +0xf4 DiffusePingPong
};

} // namespace ma::game
