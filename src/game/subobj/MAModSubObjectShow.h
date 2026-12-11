#pragma once

// MAModSubObjectShow (MoeClassInfo 0x0034cfec, 0xe4 bytes, vtables
// 0x00309260, 0x00309258 at +0x20, 0x00309250 at +0x24, the node listener
// 0x00309248 at +0xc4; local/re/maps/subobj.md 5.3): shows or hides the
// bound node (and, with EnableTree, its children) when its damage window is
// reached. At activation the node is put in the opposite state, so damage
// geometry appears (or intact geometry disappears) as the target is hit. The
// second most common modifier of the shipped .mtb files.

#include "game/subobj/MAModSubObject.h"

#include <memory>

namespace ma::game {

class MAModSubObjectShow : public MAModSubObject {
public:
    // MA 0x0014e440 MAModSubObjectShow::MAModSubObjectShow: MAModSubObject's;
    // Enable and EnableTree on.
    MAModSubObjectShow();
    // MA 0x0014e610 MAModSubObjectShow::Create (0xe4 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0014e6f0 MAModSubObjectShow::`scalar deleting dtor', MA
    // 0x0014e480 (the destructor); the listener's slot 0 MA 0x0014e600.
    ~MAModSubObjectShow() override;
    // slot 2: MA 0x001647d0 MAModSubObject::ResolveTemplate (the parent's
    // answer, inherited). slot 3: MA 0x00120790 (true). slot 4: MA
    // 0x00122450 ("MAModSubObject", inherited).
    // slot 9 (+0x24) MA 0x0014e4b0 MAModSubObjectShow::Reset: the parent's;
    // then the bound node (slot 29) is shown when Enable is off and hidden
    // when it is on (its children too with EnableTree).
    bool activate() override;
    // slot 10: MA 0x001440e0 MAModSubObject::OnRemoveShared (inherited).
    // slot 14 (+0x38) MA 0x0014e5b0 MAModSubObjectShow::CopyFrom: Enable and
    // EnableTree unless keepIdentity, then the parent's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0014e430 MAModSubObjectShow::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) MA 0x0014e560 (unnamed): "Show/Hide".
    const char* targetLabel() const override;
    // slot 22: MA 0x00069c50 (no description, inherited).
    // slot 23 (+0x5c) MA 0x0014e570 MAModSubObjectShow::Update: inside the
    // time window (MA 0x00122590) the bound node is shown when Enable is on
    // and hidden when it is off (its children too with EnableTree). True.
    bool isActiveNow() override;
    // +0x24 slot 0: MA 0x0015f970 (MoeEntity's HandleMessage, inherited).

    // +0x20 slot 0: MA 0x0014e7f0 MAModSubObjectShow::SaveProperties (Enable,
    // EnableTree; int32), then the parent's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x0014e970 MAModSubObjectShow::LoadProperties.
    bool loadProperties(const moe::PropertyBag& bag) override;

    bool show() const { return m_show; }
    bool enableTree() const { return m_enableTree; }

protected:
    bool m_show = true;       // +0xe0 (key Enable)
    bool m_enableTree = true; // +0xe1 (key EnableTree)
};

} // namespace ma::game
