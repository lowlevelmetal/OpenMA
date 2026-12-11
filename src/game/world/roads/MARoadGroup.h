#pragma once

// MARoadGroup (MoeClassInfo 0x0034c7f4, 0x98 bytes, primary vtable 0x00303400
// with 24 slots, property interface 0x003033f4, message receiver 0x003033ec;
// unit G13, local/re/maps/world.md 9.2): the folder MARoad pieces must sit
// in ("Road Group"); nothing else.
//
// It keeps every slot of MAEntity's but 1, 3, 4 and 20: slot 2 MA 0x00133f70
// (G18) forwards to MAEntity's Validate, 7 MA 0x00124720 is MAEntity's
// Update, 9 MA 0x00122280 (G27) MAEntity's Activate, 10 MA 0x00124670 a
// no-op; the property slots MA 0x00126800 (G08) and 0x00126810 jump to
// MAEntity's SaveProperties and LoadProperties; the receiver's slot 0 MA
// 0x00120500 is MoeEntity's HandleMessage. Slots 16-18 (MA 0x001204e0,
// 0x00126870, 0x00126880) are the editor's.

#include "game/entity/MAEntity.h"

#include <memory>

namespace ma::game {

class MARoadGroup : public MAEntity {
public:
    // MA 0x00120530 (unnamed; the constructor, inlined in Create): flag 0x80
    // cleared.
    MARoadGroup();
    // MA 0x00120580 MARoadGroup::Create (0x98 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x00120560 MARoadGroup::ScalarDeletingDtor, MA
    // 0x00120460 (the destructor).
    ~MARoadGroup() override;
    // slot 3 (+0x0c) MA 0x00120480 MARoadGroup::IsValidParent: a parent that
    // is kind of MATerrain, MARoadGroup or MAGroup (then MA 0x00070d30,
    // true).
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00120520: "Road Group".
    const char* typeName() const override;
    // slot 20 (+0x50) MA 0x00120450 MARoadGroup::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
};

} // namespace ma::game
