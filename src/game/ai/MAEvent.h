#pragma once

// MAEvent (MoeClassInfo 0x0034c988, 0xa4 bytes, primary vtable 0x00304310
// with 24 slots, property interface 0x00304308, message receiver 0x00304300;
// unit G13, local/re/maps/ai.md 2.6): one set of orders of an MAAIGroup ("AI
// Event"): its first MABehavior child. An event without a trigger is the
// group's initial orders; one with a trigger takes over when the trigger
// fires (an MATriggerMsg sets its flag) and its priority is at least the
// active event's (MAAIGroup::Update).
//
// Slots it keeps from MAEntity: 2 (MA 0x00133f70, G18), 7 (MA 0x00124720),
// 10 (MA 0x00124670). Slots 16-18 (MA 0x00125f30 DeclareAttributes,
// 0x00126150 SetAttribute, 0x001261c0 GetAttribute) are the editor's.

#include "game/entity/MAEntity.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAEvent : public MAEntity {
public:
    // MA 0x001260a0 (unnamed; the constructor, inlined in Create):
    // MAEntity's; not triggered, no trigger, priority 0; flag 0x8 set.
    MAEvent();
    // MA 0x00126220 MAEvent::Create (0xa4 bytes)
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 (+0x04) MA 0x001260e0 MAEvent::ScalarDeletingDtor, MA 0x00125ec0
    // (the destructor).
    ~MAEvent() override;
    // slot 3 (+0x0c) MA 0x00125ee0 MAEvent::IsValidParent: a parent that is
    // kind of MAAIGroup (then MA 0x00070d30, true).
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00125f20: "AI Event".
    const char* typeName() const override;
    // slot 9 (+0x24) MA 0x00126100 (named maybe_MAEvent::Activate):
    // MAEntity's; then a trigger UID that names an MATrigger of the library
    // makes this event one of the trigger's targets (MA 0x00175f90).
    bool activate() override;
    // slot 12 (+0x30) MA 0x00126070 MAEvent::RemapEntityUID: the trigger UID
    // follows a renumbered entity, then MoeEntity's (the set memberships).
    void replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) override;
    // slot 14 (+0x38) MA 0x00126020 MAEvent::CopyFrom: the trigger and the
    // priority without keepIdentity, then MAEntity's.
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00125eb0 MAEvent::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // --- property interface (+0x20, vtable 0x00304308) -----------------------
    // slot 0 MA 0x00126300 MAEvent::SaveProperties: TriggerID, Priority
    // (uint32), then MAEntity's.
    bool saveProperties(moe::PropertyBag& bag) override;
    // slot 1 MA 0x00126480 MAEvent::LoadProperties: the same keys, the
    // current values by default, then MAEntity's.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // --- message receiver (+0x24, vtable 0x00304300) -------------------------
    // slot 0 MA 0x00125ff0 (unnamed): MoeEntity's, then a trigger message
    // (MATriggerMsg, type 0x6a) sets the triggered flag.
    void handleMessage(engine::MoeMsg& msg) override;

    bool triggered() const { return m_triggered; }
    void setTriggered(bool on) { m_triggered = on; }
    std::uint32_t triggerId() const { return m_triggerId; }
    // The priority as MAAIGroup::Update compares it (signed).
    std::int32_t priority() const { return static_cast<std::int32_t>(m_priority); }

private:
    bool m_triggered = false;      // +0x98
    std::uint32_t m_triggerId = 0; // +0x9c TriggerID
    std::uint32_t m_priority = 0;  // +0xa0 Priority
};

// The entity as an MAEvent: null when it is none.
MAEvent* asEvent(engine::MoeEntity* entity);

} // namespace ma::game
