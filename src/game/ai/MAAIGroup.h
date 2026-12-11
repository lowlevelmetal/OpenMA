#pragma once

// MAAIGroup (MoeClassInfo 0x0034c9d8, 0xa4 bytes, primary vtable 0x00304498
// with 24 slots, property interface 0x00304490, message receiver 0x00304488;
// unit G13, local/re/maps/ai.md 2.6): a unit's orders ("AI Orders"), the
// MAEvent children among which one is active; the active event's first
// MABehavior child is the behaviour the unit's brain (MAAIBrain +0x174, unit
// G11) follows. The `changed` flag tells the brain the orders changed.
//
// Slots it keeps from MAEntity: 2 (MA 0x00133f70, G18), 10 (MA 0x00124670),
// both property slots (MA 0x00126800, 0x00126810) and the receiver's (MA
// 0x00126890). Slots 16-18 (MA 0x00126830 DeclareAttributes, 0x00126870,
// 0x00126880) are the editor's.

#include "game/entity/MAEntity.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAEvent;

class MAAIGroup : public MAEntity {
public:
    // MA 0x00126980 (unnamed; the constructor, inlined in Create): MAEntity's;
    // no active event or behaviour, not changed; flag 0x8 set.
    MAAIGroup();
    // MA 0x00126af0 MAAIGroup::Create (0xa4 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x001269c0 MAAIGroup::ScalarDeletingDtor, MA
    // 0x001267e0 (the destructor).
    ~MAAIGroup() override;
    // slot 3 (+0x0c) MA 0x0013ca90 (shared; unit G15's body): any parent
    // (then MA 0x00070d30, true), none without one.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00126820: "AI Orders".
    const char* typeName() const override;
    // slot 7 (+0x1c) MA 0x00126a40 MAAIGroup::Update: the first event child
    // whose trigger fired has its flag cleared and becomes active when no
    // event is (its first behaviour child, if any, the behaviour), or
    // replaces the active one when the active one's priority is not greater
    // (SetActiveEvent); then MAEntity's Update.
    void update(std::uint32_t dtMs) override;
    // slot 9 (+0x24) MA 0x001269e0 (named maybe_MAAIGroup::Activate):
    // MAEntity's; the initial event chosen (SelectInitialEvent); then a
    // parent that is kind of MAMover hands its first MAAIGroup child to its
    // brain (its slot 42) when it has one.
    bool activate() override;
    // slot 14 (+0x38) MA 0x001268e0 MAAIGroup::CopyFrom: MAEntity's (its kind
    // test is an assertion whose answer is dropped).
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x001267d0 MAAIGroup::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x001268a0 (unnamed; OpenMA: MAAIGroup::SetActiveEvent): a different
    // event becomes active, the changed flag is set, and the event's first
    // MABehavior child, when it has one, becomes the behaviour (otherwise the
    // previous behaviour stays).
    void setActiveEvent(MAEvent* event);
    // MA 0x00126910 (unnamed; OpenMA: MAAIGroup::SelectInitialEvent): the
    // first event child without a trigger has its flag cleared and becomes
    // active as in SetActiveEvent; nothing without one.
    void selectInitialEvent();

    MAEvent* activeEvent() const { return m_activeEvent; }
    engine::MoeEntity* behavior() const { return m_behavior; }
    bool changed() const { return m_changed; }
    void setChanged(bool on) { m_changed = on; }

private:
    MAEvent* m_activeEvent = nullptr;        // +0x98
    engine::MoeEntity* m_behavior = nullptr; // +0x9c an MABehavior
    bool m_changed = false;                  // +0xa0
};

} // namespace ma::game
