#pragma once

// MADefend (MoeClassInfo 0x0034c910, 0xa0 bytes, primary vtable 0x00303f48
// with 24 slots, property interface 0x00303f40, message receiver 0x00303f38;
// unit G13, local/re/maps/ai.md 2.6): orders to defend a corporal within a
// radius of it ("AI Behavior - Defend").
//
// Slots it keeps from MABehavior: 2, 3, 7, 10 and the receiver's (MA
// 0x00126890). Slots 16-18 (MA 0x00124ce0 DeclareAttributes, 0x00124e20
// SetAttribute, 0x00124e90 GetAttribute) are the editor's.

#include "game/ai/MABehavior.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MADefend : public MABehavior {
public:
    // MA 0x00124dc0 (unnamed; the constructor, inlined in Create):
    // MABehavior's, flag 0x8 set, no target, radius 100.
    MADefend();
    // MA 0x00124f60 MADefend::Create (0xa0 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00124e00 MADefend::ScalarDeletingDtor, MA
    // 0x00124cb0 (the destructor).
    ~MADefend() override;
    // slot 4 (+0x10) MA 0x00124cd0: "AI Behavior - Defend".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00124620 (MABehavior::activateWithTarget): a
    // target that is no corporal is dropped.
    bool activate() override;
    // slot 14 (+0x38) MA 0x00124d70 MADefend::CopyFrom: the radius, then
    // the target, whatever keepIdentity says; then MAEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 19 (+0x4c) MA 0x00124ef0 (unnamed): with a target that exists, a
    // sphere of the radius around it (20 segments, the colour bytes ff 00 00
    // 40), through the render helper.
    void drawHelper() override;
    // slot 20 (+0x50) MA 0x00124ca0 MADefend::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x00303f40) -----------------------
    // slot 0 MA 0x00125040 MADefend::SaveProperties: DefendUID (uint32),
    // Radius (float), then MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x001251c0 MADefend::LoadProperties: the same keys, the
    // current values by default, then MAEntity's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    std::uint32_t defendUid() const { return m_defendUid; }
    float defendRadius() const { return m_radius; }

private:
    std::uint32_t m_defendUid = 0; // +0x98 DefendUID
    float m_radius = 100.0f;       // +0x9c Radius
};

} // namespace ma::game
