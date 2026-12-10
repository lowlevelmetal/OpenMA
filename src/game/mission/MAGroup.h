#pragma once

// MAGroup (MoeClassInfo 0x0034c848, 0x98 bytes, primary vtable 0x003037f8
// with 24 slots, property interface 0x003037ec, message receiver 0x003037e4;
// unit G27): the editor's folder of entities. World::PostLoadLevel dissolves
// every group after the level loads (FlattenGroups, gameobj.md 4.5), so a
// group lives through one frame at most.
//
// It keeps every slot of MAEntity's but 1, 3, 4 and 20: slot 2 MA 0x00133f70
// (G18) and 7 MA 0x00124720 (G13) are forwards to MAEntity's Validate and
// Update, 9 MA 0x00122280 (named MAEntityShared_Activate) is MAEntity's
// Activate, 10 MA 0x00124670 a no-op, 14 MA 0x00103380 MAEntity's CopyFrom;
// the property slots MA 0x00126800 and 0x00126810 jump to MAEntity's
// SaveProperties and LoadProperties; the receiver's slot 0 MA 0x00120500
// (G13) is MoeEntity's HandleMessage. Slots 16-18 (MA 0x001204e0,
// 0x00126870, 0x00126880) are the editor's.

#include "game/entity/MAEntity.h"

#include <memory>

namespace ma::game {

class MAGroup : public MAEntity {
public:
    // MA 0x001222a0 (unnamed; the constructor, inlined in Create): flag 0x80
    // cleared, the group flag 0x8 set.
    MAGroup();
    // MA 0x00122350 MAGroup::Create (0x98 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x001222d0 MAGroup::ScalarDeletingDtor, MA 0x00122260
    // (the destructor).
    ~MAGroup() override;
    // slot 3 (+0x0c) MA 0x001222f0 MAGroup::IsValidParent: a parent there
    // must be; a group with children may go anywhere, an empty one only under
    // an MARoot, an MAGroup or an MATerrain.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00122290: "Entity Group".
    const char* typeName() const override;
    // slot 20 (+0x50) MA 0x00122250 MAGroup::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
};

} // namespace ma::game
