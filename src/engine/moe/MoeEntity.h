#pragma once

// MoeEntity, the root of the Moe entity classes (MoeClassInfo 0x00346580,
// 0x74 bytes, primary vtable 0x002ed780 with 21 slots, property interface
// 0x002ed778 at +0x20, message receiver 0x002ed770 at +0x24;
// local/re/maps/objects.md 6, vtables.md 5.1 and 5.3, gameobj.md 6-8).
//
// Every entity lives in a MoeEntityLibrary (its owner, +0x68) and in a tree
// (parent, next sibling, first child). The passes walk the tree: the Update
// pass calls slot 7 on every entity, the Execute pass slot 8 on the entities
// with flag 0x800, which the activation pass sets (slot 0) when Activate
// (slot 9) succeeds.
//
// Virtual slots are declared in slot order with their original. The editor
// slots 16-18 (DeclareAttributes, SetAttribute, GetAttribute: MA 0x0006d440,
// 0x0006e1c0, 0x0006d840) have no runtime caller and are not ported; slot 13
// is a no-op in every class and is not declared.

#include "engine/moe/MoeInterfaces.h"
#include "engine/moe/MoeTreeNode.h"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace ma::moe {
struct ClassInfo;
struct EntityStream;
} // namespace ma::moe

namespace ma::engine {

class MoeEntityLibrary;
class MoeEntitySet;

// The entity flags word (+0x04) as the original uses it.
namespace moe_flag {
inline constexpr std::uint32_t Loading = 0x2;           // set while a stream loads the entity
inline constexpr std::uint32_t Destroying = 0x4;        // cleared as the entity is destroyed
inline constexpr std::uint32_t Group = 0x8;             // cleared by MoeEntity, set by MoeGroupSet
inline constexpr std::uint32_t OverrideTemplate = 0x10; // key OverrideTemplate
inline constexpr std::uint32_t SetLike = 0x20;          // set by MoeEntity and MoeEntitySet (editor)
inline constexpr std::uint32_t Templated = 0x80; // set by MoeEntity, cleared by sets, modifiers, references
inline constexpr std::uint32_t Flag100 = 0x100;  // set by MoeEntity, modifiers, references (editor)
inline constexpr std::uint32_t PendingDelete = 0x200;  // MoeEntity::SetPendingDelete
inline constexpr std::uint32_t ExecuteEnabled = 0x800; // SetExecuteEnabled: Execute and messages
inline constexpr std::uint32_t Preserved = 0x8000;     // kept over a level reload; UID lookups skip it
// MA 0x0006dbb0 MoeEntity::MoeEntity: flags = (flags & ~0x8) | 0x1a0 over the
// tree node's 0.
inline constexpr std::uint32_t ConstructorDefault = 0x1a0;
} // namespace moe_flag

class MoeEntity : public MoeTreeNode, public MoePropertyInterface, public MoeMsgReceiver {
public:
    // MA 0x0006dbb0 MoeEntity::MoeEntity: UID, template id and creation time
    // 0; visible, children updated (+0x35), not collidable, draw helper on;
    // the owner is the entity itself; flags (flags & ~0x8) | 0x1a0.
    MoeEntity();

    // MA 0x0006dfc0 MoeEntity::Create: the class's create function (the
    // original allocates 0x74 bytes from the "Moe\MoeEntity" pool; the port
    // uses the C++ allocator).
    static std::unique_ptr<MoeEntity> create();

    // --- primary vtable 0x002ed780 ------------------------------------------
    // slot 0 setExecuteEnabled: MoeTreeNode (MA 0x0006dc80).
    // slot 1 (+0x04) MA 0x0006e070 MoeEntity::ScalarDeletingDtor, 0x0006dcd0
    // MoeEntity::~MoeEntity.
    virtual ~MoeEntity();
    // slot 2 (+0x08) Validate(context, error): MA 0x0006e300
    // MoeEntity::ResolveTemplate. With a template library and a template id,
    // the template must exist there (FindByUID through the UID map) and have
    // this entity's class name (compared without case); otherwise `error`
    // says why and the answer is false. Every implementation seen ignores
    // the first argument, whose type is not known. (OpenMA: a stand-in is
    // compared by the class it stands in for.)
    virtual bool validate(void* context, std::string& error);
    // slot 3 (+0x0c) IsValidParent(parent): MA 0x00071750 (true; the copies
    // MA 0x00070d30, 0x0012db10 and 0x00131af0 fill other classes' slot).
    virtual bool isValidParent(MoeEntity* parent);
    // slot 4 (+0x10) GetTypeName: MA 0x0006d690 MoeEntity::GetClassName, the
    // class info's name (most classes return a literal instead).
    virtual const char* typeName() const;
    // slot 5 (+0x14) MA 0x0006d820 MoeEntity::SetCollidable (+0x36)
    virtual void setCollidable(bool collidable);
    // slot 6 (+0x18) MA 0x0006d830 MoeEntity::IsCollidable
    virtual bool isCollidable() const;
    // slot 7 (+0x1c) Update(dtMs): MA 0x00011b30 (no-op). The Update pass
    // calls it on every entity, active or not (gameobj.md 6.1).
    virtual void update(std::uint32_t dtMs);
    // slot 8 (+0x20) Execute(dtMs): MA 0x00011b30 (no-op). The Execute pass
    // calls it on entities with flag 0x800 (MoeSystem::ExecuteEntityCB).
    virtual void execute(std::uint32_t dtMs);
    // slot 9 (+0x24) Activate: MA 0x0006daf0 MoeEntity::ResolveSetMembers.
    virtual bool activate();
    // slot 10 (+0x28) OnRemove: MA 0x000117e0 (no-op), called as the entity
    // is destroyed (MoeEntityLibrary::DestroyEntityCB, FlushPendingDeletes).
    virtual void onRemove();
    // slot 11 (+0x2c) PreActivate: MA 0x00011690 (true).
    virtual bool preActivate();
    // slot 12 (+0x30) MA 0x0006dac0 MoeEntity::ReplaceSetMember(old, new):
    // the first set membership naming `oldUid` names `newUid` instead.
    virtual void replaceSetMember(std::uint32_t oldUid, std::uint32_t newUid);
    // slot 13 (+0x34): MA 0x000117e0, a no-op in every class (not declared).
    // slot 14 (+0x38) MA 0x0006e430 MoeEntity::CopyFrom(src, keepIdentity):
    // without keepIdentity the template id, draw helper, creation time, set
    // memberships and description; always IsCollidable and Visible. (The
    // original's address 0x6e430 is classified as STL by the plan's index
    // and was in no unit; ported here with its class.)
    virtual void copyFrom(const MoeEntity& src, bool keepIdentity);
    // slot 15 (+0x3c) MA 0x0006dcb0 MoeEntity::SetVisible (+0x34)
    virtual void setVisible(bool visible);
    // slots 16-18: the editor's DeclareAttributes, SetAttribute and
    // GetAttribute (not ported; nor are their helpers MA 0x0006e100
    // MoeEntity::AddEntityChoices, 0x0006deb0 and 0x0006ddb0).
    // slot 19 (+0x4c) DrawHelper: MA 0x000117e0 (no-op); the radius triggers
    // (MA 0x00170cd0) draw their sphere in it.
    virtual void drawHelper();
    // slot 20 (+0x50) GetClassInfo: MA 0x0006d430 MoeEntity::GetClassInfo
    // (the class info 0x00346580; classified as STL by the plan's index and
    // in no unit, ported here with its class).
    virtual const moe::ClassInfo* classInfo() const;

    // --- property interface (+0x20, vtable 0x002ed778) ----------------------
    // Both slots are MA 0x00071750 (true): MoePropertyInterface's defaults.

    // --- message receiver (+0x24, vtable 0x002ed770) ------------------------
    // slot 0 (+0x00) HandleMessage(msg): MA 0x0006d990, which reads the
    // message's type (MA 0x00071640) and does nothing else.
    void handleMessage(MoeMsg& msg) override;
    // slot 1 (+0x04) MA 0x0006dcc0 MoeEntity::IsExecuteEnabled_adj: flag 0x800.
    bool isExecuteEnabled() const override;

    // --- non-virtual ---------------------------------------------------------
    std::uint32_t uid() const { return m_uid; }
    // MA 0x0006d550 MoeEntity::SetUID
    void setUid(std::uint32_t uid) { m_uid = uid; }
    // MA 0x0006d530 (an ICF-folded "+0x2c" getter owned by unit E04, read
    // inline) and MA 0x0006d540 (unnamed; OpenMA: MoeEntity::SetTemplateID).
    std::uint32_t templateId() const { return m_templateId; }
    void setTemplateId(std::uint32_t id) { m_templateId = id; }
    std::uint32_t creationTime() const { return m_creationTime; }
    void setCreationTime(std::uint32_t t) { m_creationTime = t; }
    bool visible() const { return m_visible; }
    // +0x35: the Update pass visits the children only while it is set
    // (cleared by triggers, spawners, MANoIteration, MAPowerupDrop).
    bool updatesChildren() const { return m_updateChildren; }
    void setUpdatesChildren(bool on) { m_updateChildren = on; }
    // +0x38: the key of the library's map +0x50 (MoeEntityLibrary::AllocateKey).
    std::uint32_t key() const { return m_key; }
    void setKey(std::uint32_t key) { m_key = key; }
    // MA 0x0006d9a0 (an ICF-folded "+0x3c" getter owned by unit E04, read
    // inline): the description's characters.
    const std::string& description() const { return m_description; }
    // MA 0x0006e410 (unnamed; OpenMA: MoeEntity::SetDescription)
    void setDescription(const std::string& description);
    // +0x4c: the UIDs of the sets that list this entity (SetMember%d).
    const std::vector<std::uint32_t>& setMemberships() const { return m_setMemberships; }
    std::vector<std::uint32_t>& setMemberships() { return m_setMemberships; }
    bool drawsHelper() const { return m_drawHelper; }
    void setDrawsHelper(bool on) { m_drawHelper = on; }
    // +0x5c: the UID the entity had in the stream it was loaded from.
    std::uint32_t fileUid() const { return m_fileUid; }
    void setFileUid(std::uint32_t uid) { m_fileUid = uid; }
    MoeEntityLibrary* library() const { return m_library; }
    void setLibrary(MoeEntityLibrary* library) { m_library = library; }

    // OpenMA: the registered class this entity stands in for when the class
    // is not ported yet (the library then creates a plain MoeEntity, see
    // MoeEntityLibrary::createEntity); 0 otherwise. Game logic never reads it.
    std::uint32_t standInFor() const { return m_standInFor; }
    void setStandInFor(std::uint32_t classId) { m_standInFor = classId; }

    // MA 0x0006d630 MoeEntity::IsKindOf: this class or one of its ancestors
    // has the id (walking the class infos' parents).
    bool isKindOf(std::uint32_t classId) const;
    // MA 0x0006d670 MoeEntity::IsExactly
    bool isExactly(std::uint32_t classId) const;

    // MA 0x0006d6a0 MoeEntity::SetPendingDelete(pending): when the state
    // changes, toggles flag 0x200 and queues the UID in the owner library
    // (QueueDelete) or takes it out again (UnqueueDelete).
    void setPendingDelete(bool pending);

    // MA 0x0006d6f0 (named MoeEntity::FindChildOfClass): the first child that
    // is kind of the class.
    MoeEntity* findChildOfClass(std::uint32_t classId) const;
    // MA 0x0006d760 (named MoeEntity::FindNextChildOfClass; OpenMA:
    // FindNextSiblingOfClass): the first later sibling, from the next one on,
    // that is kind of the class.
    MoeEntity* findNextSiblingOfClass(std::uint32_t classId) const;
    // MA 0x0006d7d0 (unnamed; OpenMA: FindPrevSiblingOfClass): among the
    // siblings before this entity, the last that is kind of the class; null
    // without a parent or when this entity is the first child.
    MoeEntity* findPrevSiblingOfClass(std::uint32_t classId) const;
    // MA 0x0006bd70 (unnamed; OpenMA: FindChildExactly): the first child
    // whose class info has exactly this id.
    MoeEntity* findChildExactly(std::uint32_t classId) const;
    // MA 0x0006bdf0 (unnamed; OpenMA: FindChildByClassName): the first child
    // whose class name equals `name` without regard to case.
    MoeEntity* findChildByClassName(std::string_view name) const;

    // MA 0x0006d940 (unnamed; OpenMA: CountDescendants): the entities below
    // this one, counted post-order with the counting callback 0x001aa040.
    int countDescendants() const;
    // MA 0x0006bbe0 MoeEntity::CountTree: this entity and its descendants.
    int countTree() const;

    // MA 0x0006e570 MoeEntity::LoadBaseProperties(bag, withLinks): the keys
    // every entity carries (Description, OverrideTemplate, TemplateID,
    // CreationTime, VisibleEntity, IsCollidable, SetCount and SetMember%d)
    // and, for a stream load, the tree links parent/child/sibling, file UIDs
    // resolved through the library's file-UID map. Returns true.
    bool loadBaseProperties(const moe::PropertyBag& bag, bool withLinks);

    // MA 0x0006e090 (unnamed; OpenMA: AddSetMembership(set)): unless this
    // entity already names the set, the set lists this entity
    // (MoeEntitySet::AddMember) and this entity records the set's UID.
    void addSetMembership(MoeEntitySet* set);
    // MA 0x0006db50 (unnamed; OpenMA: RemoveSetMembership(set, notify)): the
    // first record of the set's UID is erased; with `notify` the set drops
    // this entity first (MoeEntitySet::RemoveMember).
    void removeSetMembership(MoeEntity* set, bool notify);

protected:
    std::uint32_t m_uid = 0;                     // +0x28
    std::uint32_t m_templateId = 0;              // +0x2c
    std::uint32_t m_creationTime = 0;            // +0x30
    bool m_visible = true;                       // +0x34
    bool m_updateChildren = true;                // +0x35
    bool m_collidable = false;                   // +0x36
    std::uint32_t m_key = 0;                     // +0x38
    std::string m_description;                   // +0x3c
    std::uint32_t m_unknown48 = 0;               // +0x48 (0; no reader found)
    std::vector<std::uint32_t> m_setMemberships; // +0x4c
    bool m_drawHelper = true;                    // +0x58
    std::uint32_t m_fileUid = 0;                 // +0x5c
    std::uint32_t m_unknown60 = 0;               // +0x60 (0; no reader found)
    std::uint32_t m_unknown64 = 0;               // +0x64 (0; no reader found)
    MoeEntityLibrary* m_library = nullptr;       // +0x68
    // +0x6c (owns) and +0x70: a stream reader the destructor frees when the
    // entity owns one (MA 0x0006f7a0 then operator delete). No writer found.
    std::unique_ptr<moe::EntityStream> m_ownedStream;
    std::uint32_t m_standInFor = 0; // OpenMA
};

// The class info of a registered Moe class, by name (the class tables of the
// moe module). Used by the GetClassInfo slots.
const moe::ClassInfo* moeClassInfo(std::string_view name);

// --- traversals ---------------------------------------------------------------
//
// The callbacks take the entity and answer whether to go on; a filter
// answers whether to descend into the entity's children. A filter may be
// noFilter, a callable, or a function pointer that may be null (the
// original passes a null filter for "no filter").

struct NoFilter {};
inline constexpr NoFilter noFilter{};

namespace detail {
template <class Filter>
bool passesFilter(Filter& filter, MoeEntity& node) {
    if constexpr (std::is_same_v<std::remove_cvref_t<Filter>, NoFilter>) {
        (void)filter;
        (void)node;
        return true;
    } else if constexpr (std::is_pointer_v<std::remove_cvref_t<Filter>>) {
        return !filter || filter(node);
    } else {
        return filter(node);
    }
}
} // namespace detail

// MA 0x0006d560 MoeTreeNode::TraversePreOrder(node, ctx, callback, filter)
// and its thiscall wrapper MA 0x0006d920 MoeTreeNode::TraversePreOrderThis:
// the callback first (false aborts the whole walk); then the filter (false
// skips the children but the walk goes on); then each child, the next sibling
// read before the child is visited. Returns false when aborted.
template <class Callback, class Filter = NoFilter>
bool traversePreOrder(MoeEntity& node, Callback&& callback, Filter&& filter = {}) {
    if (!callback(node))
        return false;
    if (!detail::passesFilter(filter, node))
        return true;
    for (MoeEntity* c = node.child(); c;) {
        MoeEntity* next = c->sibling();
        if (!traversePreOrder(*c, callback, filter))
            return false;
        c = next;
    }
    return true;
}

// MA 0x0006d5d0 MoeTreeNode::TraversePostOrder and its wrapper MA 0x0006d900
// MoeTreeNode::TraversePostOrderThis: the filter first (false skips the
// children), then each child (the next sibling read first; a child's false
// aborts), then the callback, whose answer is returned.
template <class Callback, class Filter = NoFilter>
bool traversePostOrder(MoeEntity& node, Callback&& callback, Filter&& filter = {}) {
    if (detail::passesFilter(filter, node)) {
        for (MoeEntity* c = node.child(); c;) {
            MoeEntity* next = c->sibling();
            if (!traversePostOrder(*c, callback, filter))
                return false;
            c = next;
        }
    }
    return callback(node);
}

} // namespace ma::engine
