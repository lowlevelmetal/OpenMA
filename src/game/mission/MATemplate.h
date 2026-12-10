#pragma once

// MATemplate (MoeClassInfo 0x0034d92c, 0x98 bytes, primary vtable 0x00310330
// with 24 slots, property interface 0x00310328, message receiver 0x00310320;
// unit G27): a marker the template database's editor places once under the
// root. No shipped level holds one.
//
// Slots it keeps: 4 MoeEntity's (the class name), 7, 9, 14 and 21-23
// MAEntity's, 10 MA 0x00070d20 and 11 MA 0x00011690; the property slots MA
// 0x00126800 and 0x00126810 jump to MAEntity's; the receiver's slot 0 MA
// 0x00127bf0 (G43) is MoeEntity's HandleMessage. Slots 16-18 are MAEntity's
// editor slots.

#include "game/entity/MAEntity.h"

#include <memory>

namespace ma::game {

class MATemplate : public MAEntity {
public:
    // MA 0x0017be80 (unnamed; the constructor, inlined in Create): flags 0x80
    // and 0x20 cleared.
    MATemplate();
    // MA 0x0017bed0 MATemplate::Create (0x98 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x0017beb0 MATemplate::ScalarDeletingDtor, MA
    // 0x0017be60 (the destructor).
    ~MATemplate() override;
    // slot 2 (+0x08) MA 0x0017c050 (named maybe_MATemplate::PostLoad):
    // MAEntity's check, then at most one MATemplate in the library ("Only one
    // MATemplate can exist in the database").
    bool validate(void* context, std::string& error) override;
    // slot 3 (+0x0c) MA 0x0017bfa0 MATemplate::IsValidParent: only the root of
    // the parent's library, and only while that library has no MATemplate;
    // then MoeEntity's answer (MA 0x00070d30, true).
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 20 (+0x50) MA 0x0017be50 MATemplate::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
};

} // namespace ma::game
