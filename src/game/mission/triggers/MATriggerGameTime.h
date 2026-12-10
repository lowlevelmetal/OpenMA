#pragma once

// MATriggerGameTime (MoeClassInfo 0x0034d6ec, 0x94 bytes, vtables 0x0030ea48,
// 0x0030ea40 at +0x20, 0x0030ea38 at +0x24; local/re/maps/ai.md 3.2): in a
// network game with a time limit, fires once the share of the time left
// falls below a percentage. It reads both times from the World's net hook
// (its slot 16, the limit, through MA 0x000c7290 and its slot 15, the time
// left as MAGlobalStats reads it for "TimeLeft", through MA 0x000c72a0). The
// editor slots 16-18 (MA 0x00171720, 0x00171830, 0x00171880) are not ported.

#include "game/mission/triggers/MATrigger.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MATriggerGameTime : public MATrigger {
public:
    // The percentage's default (10).
    static constexpr std::int32_t kDefaultPercentLeft = 10;

    // MA 0x001717e0 (unnamed; the constructor, also inlined in MA 0x001718c0
    // Create): MATrigger's; 10 percent; flags | 0x8.
    MATriggerGameTime();
    // MA 0x001718c0 MATriggerGameTime::Create (0x94 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x00171810 (scalar deleting), MA 0x001716b0 (the destructor)
    ~MATriggerGameTime() override;
    // slots 2, 3, 9, 10, 11: MA 0x0016dee0, 0x001025d0, 0x001044c0,
    // 0x00124670, 0x001025c0, as inherited.
    // slot 4 (+0x10) MA 0x00171710 (unnamed): "Trigger GameTime Left
    // (multplayer)" (sic).
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00171780 MATriggerGameTime::Update: nothing while
    // idle or without a time limit (0); fires when left * 100 / limit (32-bit
    // integers, the product wrapping, the quotient truncated) is below the
    // percentage.
    void update(std::uint32_t dtMs) override;
    // slot 14 (+0x38) MA 0x001716d0 MATriggerGameTime::CopyFrom: unless
    // keepIdentity the percentage; then MATrigger's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x001716a0 MATriggerGameTime::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0: MA 0x001719a0 MATriggerGameTime::SaveProperties
    // (m_nPercentLeft int32), then MATrigger's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x00171a80 MATriggerGameTime::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::int32_t percentLeft() const { return m_percentLeft; }
    void setPercentLeft(std::int32_t percent) { m_percentLeft = percent; }

protected:
    std::int32_t m_percentLeft = kDefaultPercentLeft; // +0x90 m_nPercentLeft
};

} // namespace ma::game
