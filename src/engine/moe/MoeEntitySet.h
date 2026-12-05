#pragma once

// MoeEntitySet and MoeGroupSet, the engine's grouping entities
// (local/re/maps/objects.md 6.4).
//
// A MoeEntitySet (MoeClassInfo 0x003465d0, 0x80 bytes, vtables 0x002ed988,
// 0x002ed980 at +0x20, 0x002ed978 at +0x24) is a list of entity UIDs: the
// actions', triggers' and AI's target sets. Each member records the set in
// its own memberships (SetMember%d), and activation (MoeEntity::Activate)
// makes every set list the entities that name it.
//
// A MoeGroupSet (MoeClassInfo 0x003465a8, 0x74 bytes, vtables 0x002ed908,
// 0x002ed900, 0x002ed8f8) is a plain grouping node directly under the root;
// the sets live below groups.

#include "engine/moe/MoeEntity.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace ma::engine {

class MoeEntitySet : public MoeEntity {
public:
    // MA 0x00070fb0 (unnamed; the constructor) and the copy inlined in MA
    // 0x00071050 MoeEntitySet::Create: MoeEntity's, no members, flags
    // (flags & ~0x80) | 0x20.
    MoeEntitySet();
    // MA 0x00071050 MoeEntitySet::Create (0x80 bytes from the "Moe\MoeEntity"
    // pool in the original).
    static std::unique_ptr<MoeEntity> create();

    // slot 1 MA 0x00071140 (scalar deleting), 0x00070ff0 (the destructor)
    ~MoeEntitySet() override;
    // slot 2: MA 0x00070e90, MoeEntity::Validate's answer.
    // slot 3 (+0x0c) MA 0x00070eb0 (unnamed): a set's parent must be a
    // MoeGroupSet (or kind of one); null is refused.
    bool isValidParent(MoeEntity* parent) override;
    // slot 4 (+0x10) MA 0x00070ed0: "Entity Set".
    const char* typeName() const override;
    // slot 7: MA 0x00127c00 (no-op). slot 9: MA 0x00070d10, MoeEntity's
    // ResolveSetMembers. slot 10: MA 0x00070d20 (no-op).
    // slot 12 (+0x30) MA 0x00070ee0 (unnamed): the first member naming
    // `oldUid` names `newUid` instead, then MoeEntity's.
    void replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid) override;
    // slot 14 (+0x38) MA 0x00070f70 (unnamed): without keepIdentity the
    // members are src's; then MoeEntity's. (The original also asks whether
    // src is a set and ignores the answer.)
    void copyFrom(const MoeEntity& src, bool keepIdentity) override;
    // slot 20 (+0x50) MA 0x00070e80 MoeEntitySet::GetClassInfo
    const moe::ClassInfo* classInfo() const override;

    // +0x20 slot 0: MA 0x000711d0 MoeEntitySet::SaveProperties:
    // MoeEntitySetCount (int32) and MoeEntitySetMember%d (uint32).
    bool saveProperties(moe::PropertyBag& bag) override;
    // +0x20 slot 1: MA 0x000713e0 MoeEntitySet::LoadProperties: the member
    // list emptied, then MoeEntitySetCount entries, zero UIDs skipped.
    bool loadProperties(const moe::PropertyBag& bag) override;

    // MA 0x00071160 (named MoeEntity::AddSetMembership; OpenMA:
    // MoeEntitySet::AddMember): appends the entity's UID unless listed.
    void addMember(const MoeEntity* entity);
    // MA 0x00070f20 (unnamed; OpenMA: RemoveMember): erases the first entry
    // with the entity's UID.
    void removeMember(const MoeEntity* entity);

    const std::vector<std::uint32_t>& members() const { return m_members; }
    std::vector<std::uint32_t>& members() { return m_members; }

    // The set an entity is, or null (OpenMA: the original casts without
    // checking; see MoeEntity::Activate).
    static MoeEntitySet* fromEntity(MoeEntity* entity);
    static const MoeEntitySet* fromEntity(const MoeEntity* entity);

protected:
    std::vector<std::uint32_t> m_members; // +0x74
};

class MoeGroupSet : public MoeEntity {
public:
    // MA 0x00070cc0 (unnamed; the constructor) and its copy inlined in MA
    // 0x00070d80 MoeGroupSet::Create: MoeEntity's, flags (flags & ~0xa0) | 0x8.
    MoeGroupSet();
    // MA 0x00070d80 MoeGroupSet::Create (0x74 bytes)
    static std::unique_ptr<MoeEntity> create();

    // slot 1 MA 0x00070e60 (scalar deleting), 0x00070cf0 (the destructor)
    ~MoeGroupSet() override;
    // slot 2: MA 0x00070e90. slot 3 (+0x0c) MA 0x00070d40 (unnamed): the
    // parent must be a root (an entity without a parent); null is refused.
    bool isValidParent(MoeEntity* parent) override;
    // slot 4: MA 0x0006d690 (the class name). slot 7: MA 0x00127c00. slot 9:
    // MA 0x00070d10. slot 10: MA 0x00070d20.
    // slot 20 (+0x50) MA 0x00070cb0 MoeGroupSet::GetClassInfo
    const moe::ClassInfo* classInfo() const override;
    // +0x20 slots 0 and 1: MA 0x00070d30 (true), as MoePropertyInterface's.
};

} // namespace ma::engine
