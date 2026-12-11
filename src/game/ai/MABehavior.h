#pragma once

// MABehavior (MoeClassInfo 0x0034c9b0, 0x98 bytes, primary vtable 0x00304410
// with 24 slots, property interface 0x00304404, message receiver 0x003043fc;
// unit G13, local/re/maps/ai.md 2.6): a squad's orders, the base of
// MAFollow, MADefend, MAAttack and MAPatrol. An MAAIGroup's active MAEvent
// names its orders by holding a behaviour as its first MABehavior child; the
// brains' states (units G11, G12, G42) read the behaviour's class and fields.
// The data holds none of the base class itself.
//
// It keeps every slot of MAEntity's but 1, 3, 4, 14 and 20: slot 2 MA
// 0x00133f70 (G18) forwards to MAEntity's Validate, 7 MA 0x00124720 is
// MAEntity's Update, 9 MA 0x00122280 (G27) MAEntity's Activate, 10 MA
// 0x00124670 a no-op; the property slots MA 0x00126800 (G08) and 0x00126810
// jump to MAEntity's SaveProperties and LoadProperties; the receiver's slot
// 0 MA 0x00126890 is MoeEntity's HandleMessage. Slots 16-18 (MA 0x001204e0,
// 0x00126870, 0x00126880) are the editor's.

#include "game/entity/MAEntity.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MABehavior : public MAEntity {
public:
    // MA 0x00126620 (unnamed; the constructor, inlined in Create): MAEntity's.
    MABehavior();
    // MA 0x001266e0 MABehavior::Create (0x98 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x001267b0 MABehavior::ScalarDeletingDtor, MA
    // 0x00126640 (the destructor).
    ~MABehavior() override;
    // slot 3 (+0x0c) MA 0x00126660 (named MAEntityShared_IsValidParent; the
    // subclasses share it): a parent that is kind of MAEvent (then MA
    // 0x00070d30, true).
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x001266a0: "AI Behavior".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x001266b0 MABehavior::CopyFrom: MAEntity's (its
    // kind test is an assertion whose answer is dropped).
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00126610 MABehavior::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

protected:
    // MA 0x00124620 (named MAEntityShared_Activate_124620; OpenMA:
    // MABehavior::ActivateTarget), the Activate (slot 9) of MAFollow,
    // MADefend and MAAttack with their target UID (+0x98): MAEntity's; then
    // a UID that names no entity of the library, or one that is not kind of
    // MACorporal, becomes 0. True whenever MAEntity's is.
    bool activateWithTarget(std::uint32_t& targetUid);
};

} // namespace ma::game
