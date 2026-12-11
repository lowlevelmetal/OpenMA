#pragma once

// MAAttack (MoeClassInfo 0x0034c938, 0xa8 bytes, primary vtable 0x00304058
// with 24 slots, property interface 0x00304050, message receiver 0x00304048;
// unit G13, local/re/maps/ai.md 2.6): orders to attack a corporal, the
// members of a set, or the player ("AI Behavior - Attack").
//
// Slots it keeps from MABehavior: 2, 3, 7, 10 and the receiver's (MA
// 0x00126890). Slots 16-18 (MA 0x00125390 DeclareAttributes, 0x00125560
// SetAttribute, 0x00125620 GetAttribute) are the editor's.

#include "game/ai/MABehavior.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAAttack : public MABehavior {
public:
    // MA 0x001254f0 (unnamed; the constructor, inlined in Create):
    // MABehavior's; no target, set or player; flag 0x8 set; timeout 3.
    MAAttack();
    // MA 0x001256c0 MAAttack::Create (0xa8 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00125540 MAAttack::ScalarDeletingDtor, MA
    // 0x00125360 (the destructor).
    ~MAAttack() override;
    // slot 4 (+0x10) MA 0x00125380: "AI Behavior - Attack".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00124620 (MABehavior::activateWithTarget): a
    // target that is no corporal is dropped.
    bool activate() override;
    // slot 14 (+0x38) MA 0x00125490 MAAttack::CopyFrom: without
    // keepIdentity the target, the set, the player, then the timeout; then
    // MAEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00125350 MAAttack::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x00304050) -----------------------
    // slot 0 MA 0x001257b0 MAAttack::SaveProperties: AttackUID, AttackSet
    // (uint32), AttackTimeout (float), AttackPlayer (uint32), then
    // MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00125a50 MAAttack::LoadProperties: the same keys, the
    // current values by default, then MAEntity's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t attackUid() const { return m_attackUid; }
    std::uint32_t attackSet() const { return m_attackSet; }
    // The AI brain clears +0x9c once it has taken the set (MA 0x0018af20, unit G11).
    void setAttackSet(std::uint32_t uid) { m_attackSet = uid; }
    float attackTimeout() const { return m_attackTimeout; }
    std::uint32_t attackPlayer() const { return m_attackPlayer; }

private:
    std::uint32_t m_attackUid = 0;    // +0x98 AttackUID
    std::uint32_t m_attackSet = 0;    // +0x9c AttackSet (a set's UID)
    float m_attackTimeout = 3.0f;     // +0xa0 AttackTimeout
    std::uint32_t m_attackPlayer = 0; // +0xa4 AttackPlayer
};

} // namespace ma::game
