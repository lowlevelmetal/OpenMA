#pragma once

// MAPatrol (MoeClassInfo 0x0034c960, 0x98 bytes, primary vtable 0x00304280
// with 24 slots, property interface 0x00304278, message receiver 0x00304270;
// unit G13, local/re/maps/ai.md 2.6): orders to patrol; the route is the
// unit's waypoint groups ("AI Behavior - Patrol"). No fields of its own.
//
// Slots it keeps from MABehavior: 2, 3, 7, 9 (MA 0x00122280, MAEntity's
// Activate), 10, both property slots and the receiver's. Slots 16-18 (MA
// 0x001204e0, 0x00126870, 0x00126880) are the editor's.

#include "game/ai/MABehavior.h"

#include <memory>

namespace ma::game {

class MAPatrol : public MABehavior {
public:
    // MA 0x00125d90 (unnamed; the constructor, inlined in Create):
    // MABehavior's, flag 0x8 set.
    MAPatrol();
    // MA 0x00125de0 MAPatrol::Create (0x98 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00125dc0 MAPatrol::ScalarDeletingDtor, MA
    // 0x00125d30 (the destructor).
    ~MAPatrol() override;
    // slot 4 (+0x10) MA 0x00125d50: "AI Behavior - Patrol".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x00125d60 MAPatrol::CopyFrom: MAEntity's (its kind
    // test is an assertion whose answer is dropped).
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00125d20 MAPatrol::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
};

} // namespace ma::game
