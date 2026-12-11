#pragma once

// MAFollow (MoeClassInfo 0x0034c8e8, 0xa0 bytes, primary vtable 0x00303e18
// with 24 slots, property interface 0x00303e10, message receiver 0x00303e08;
// unit G13, local/re/maps/ai.md 2.6): orders to follow a corporal and stay
// within a radius of it ("AI Behavior - Follow"; the editor offers
// MACorporals as the target).
//
// Slots it keeps from MABehavior: 2, 3, 7, 10 and the receiver's (MA
// 0x00126890). Slots 16-18 (MA 0x00124690 DeclareAttributes, 0x001247e0
// SetAttribute, 0x00124850 GetAttribute, with the declaration's tail MA
// 0x001246e0) are the editor's.

#include "game/ai/MABehavior.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAFollow : public MABehavior {
public:
    // MA 0x00124780 (unnamed; the constructor, inlined in Create):
    // MABehavior's, flag 0x8 set, no target, radius 50.
    MAFollow();
    // MA 0x001248b0 MAFollow::Create (0xa0 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x001247c0 MAFollow::ScalarDeletingDtor, MA
    // 0x00124600 (the destructor).
    ~MAFollow() override;
    // slot 4 (+0x10) MA 0x00124680: "AI Behavior - Follow".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00124620 (MABehavior::activateWithTarget): a
    // target that is no corporal is dropped.
    bool activate() override;
    // slot 14 (+0x38) MA 0x00124730 MAFollow::CopyFrom: the target and the
    // radius without keepIdentity, then MAEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x001245f0 MAFollow::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x00303e10) -----------------------
    // slot 0 MA 0x00124990 MAFollow::SaveProperties: FollowUID (uint32),
    // FollowRadius (float), then MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00124b10 MAFollow::LoadProperties: the same keys, the
    // current values by default, then MAEntity's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t followUid() const { return m_followUid; }
    float followRadius() const { return m_followRadius; }

private:
    std::uint32_t m_followUid = 0; // +0x98 FollowUID
    float m_followRadius = 50.0f;  // +0x9c FollowRadius
};

} // namespace ma::game
