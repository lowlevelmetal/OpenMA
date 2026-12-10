#pragma once

// MAAction (MoeClassInfo 0x0034d64c, 0x74 bytes, vtables 0x0030e4a0 with 22
// slots, 0x0030e494 at +0x20, 0x0030e48c at +0x24; local/re/maps/objects.md 7,
// ai.md 3.3): the base of the 19 MAAction* classes, the "then" half of the
// level scripts. A trigger that fires (MATrigger::Fire, unit G28) calls slot
// 21, Perform, on each child that is kind of MAAction, passing itself; the
// action then acts on the entities and sets its fields name (by UID, looked up
// in its own library) or on the trigger's triggering entity.
//
// The 19 subclasses share one set of copies of the base's slot bodies: their
// slot 2 is MA 0x0016dee0 (MoeEntity's Validate, MA 0x00070e90), slot 3 MA
// 0x00104520 (a copy of IsValidParent below), slot 7 MA 0x00104630 (no-op),
// slot 9 MA 0x001044c0 (MoeEntity's Activate, MA 0x00070d10), slot 10 MA
// 0x00124670 (no-op), slot 11 MA 0x001025c0 (true) and +0x24 slot 0 MA
// 0x00126890 (the message's type read, as MoeEntity's); MAAction itself has
// MA 0x00070e90, 0x00127c00, 0x00070d10, 0x00070d20, 0x001433e0 and 0x00127bf0
// there. All behave as MoeEntity's, so the port inherits them.
//
// Every subclass's constructor sets flag 0x8 (moe_flag::Group, which MoeEntity
// clears); MAAction's own does not.

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntity.h"

#include <cstdint>
#include <memory>
#include <string>

namespace ma::engine {
class MoeEntitySet;
}

namespace ma::game {

class MAAction : public engine::MoeEntity {
public:
    // MA 0x0016f220 (unnamed; the constructor): MoeEntity's, nothing of its own.
    MAAction();
    // MA 0x0016f2a0 MAAction::Create (0x74 bytes from the "Moe\MoeEntity" pool
    // in the original).
    static std::unique_ptr<engine::MoeEntity> create();

    // slot 1 MA 0x0016f370 MAAction::ScalarDeletingDtor, MA 0x0016f240 (the
    // destructor: MoeEntity's).
    ~MAAction() override;
    // slot 3 (+0x0c) MA 0x0016f390 MAAction::IsValidParent and its copy MA
    // 0x00104520 (the subclasses' slot): a parent that is kind of MAGroup or
    // of MATrigger (MA 0x0006ddb0 compares the class names of the parent's
    // class chain without case; the class ids give the same answer); null is
    // refused.
    bool isValidParent(engine::MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x0016f290: "Action (Generic)".
    const char* typeName() const override;
    // slot 14 (+0x38) MA 0x0016f260 MAAction::CopyFrom: MoeEntity's. (The
    // original asks whether src is an MAAction and ignores the answer.)
    void copyFrom(const engine::MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x0016f210 MAAction::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // slot 21 (+0x54) Perform(source): MA 0x00011b30 (no-op) in MAAction.
    // MATrigger::Fire (MA 0x00175c10) passes the trigger; the subclasses that
    // read the source test its class first.
    virtual void perform(engine::MoeEntity* source);

    // +0x20 slots 0 and 1: MA 0x00070d30 (true), MoePropertyInterface's.

protected:
    // The entity of a UID in the action's own library (MA 0x0006bf50
    // MoeEntityLibrary::FindByUID(uid, true) on +0x68); null without a
    // library (OpenMA: the original always has one).
    engine::MoeEntity* findInLibrary(std::uint32_t uid) const;
    // The set an entity is. The original asks IsKindOf(MoeEntitySet), ignores
    // the answer and reads the member vector (+0x74) of whatever the UID
    // names; OpenMA: an entity that is no set has no members.
    static engine::MoeEntitySet* asSet(engine::MoeEntity* entity);
    // MA 0x00169a00 (named maybe_MAEntityShared_RemapEntityUID; the slot 12 of
    // MAActionRemoveEntity and MAActionAttribute, whose +0x74 and +0x78 are a
    // set's and an entity's UID): each field naming `oldUid` names `newUid`,
    // then MoeEntity's ReplaceSetMember.
    void replaceTargetUids(std::uint32_t& setUid, std::uint32_t& entityUid, std::uint32_t oldUid,
                           std::uint32_t newUid);
    // The subclasses' constructors: flag 0x8 set over MAAction's.
    void markAsSubclass();
};

} // namespace ma::game
