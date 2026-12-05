#pragma once

// DBNode (RuntimeClass, parent SerializeObj; vtable 0x2e9a0c, 12 slots, 0x48
// bytes; objects map 4.3, 8 and Appendix B, vtables map 6.2): an object of a
// DBNode database (.ggf GoGui forms, .cbx Chatter sound databases). The GoGui
// components and the Chatter objects derive from it.
//
// A node has a name ("Description", hashed without case), sits in its
// database's list of nodes and, when it is a component (+0x38, set by the
// constructor), in a tree: parent, next sibling, first child, read from the
// stream as the stream ids "CompParent", "CompSibling", "CompChild". The
// tree links live in a secondary sub-object at +0x10 whose vtable has only a
// destructor; the port keeps them in the node (the destructor interface is
// omitted, PLAN 4.6). The editor's attribute interface at +0xc (Declare /
// Set / GetAttribute) is not ported.

#include "engine/core/SerializeObj.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

namespace ma::engine {

class DBNodeDB;

class DBNode : public SerializeObj {
public:
    // Flag bits (+0x34).
    static constexpr std::uint32_t kLoading = 0x2; // between DBNodeDB::registerObject and finishObject
    static constexpr std::uint32_t kFlag4 = 0x4;   // cleared when the node is destroyed; meaning unknown

    // A tree walk's callback: the node and the walk's argument (an id, a
    // node, a bool: one 32-bit value in the original). Returns false to
    // stop the walk.
    using Visitor = bool (*)(DBNode* node, std::uintptr_t arg);

    // MA 0x0002c760 DBNode::DBNode: no links, no name, flags 0, owner none,
    // a component (+0x38 = 1).
    DBNode();
    // MA 0x0002c820 (the destructor body), MA 0x0002c8f0 (deleting), and the
    // secondary interfaces' thunks MA 0x0002c800 and MA 0x0002c810 and the
    // tree interface's own MA 0x0002c730 / MA 0x0002c740. It unlinks
    // nothing: DBNodeDB::destroyNode does.
    ~DBNode() override;

    // MA 0x0002c890 DBNode::Create (the class's factory).
    static std::unique_ptr<RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00367420).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x0002c690 DBNode::GetRuntimeClass (descriptor 0x33dac4)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x0002cbc0 DBNode::LoadProperties: "Description"
    // (the current name by default) sets the name and its hash; a component
    // then reads "CompParent", "CompChild" and "CompSibling" (uint32 stream
    // ids, 0 by default) and resolves each among its database's nodes being
    // loaded (DBNodeDB::findLoadingNode). Returns true.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x0002cdf0 DBNode::SaveProperties: the mirror image,
    // the links written as the run-time ids of the linked nodes (0 for none).
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18): Initialize, MA 0x00011690 `return true`.
    virtual bool initialize() { return true; }
    // slot 7 (+0x1c): Release, MA 0x000117e0 (nothing).
    virtual void release() {}
    // slot 8 (+0x20) MA 0x0002c6a0: the type description the editor shows.
    virtual const char* typeDescription() const { return "Base Node Object"; }
    // slot 9 (+0x24) MA 0x0002c7f0: the database the node belongs to.
    virtual void setOwner(DBNodeDB* owner) { m_owner = owner; }
    // slot 10 (+0x28): IsValidChild, MA 0x00071750 `return true` (the
    // Chatter classes override it).
    virtual bool isValidChild(DBNode* /*child*/) { return true; }
    // slot 11 (+0x2c): MA 0x00071750 `return true` with one argument in
    // every class; never overridden, not declared.

    // MA 0x0002c910: sets the name and its hash (HashName without case).
    void setDescription(std::string_view text);
    const std::string& description() const { return m_description; }
    std::uint32_t descriptionHash() const { return m_descriptionHash; }

    // The tree (the interface at +0x10).
    DBNode* parent() const { return m_parent; }
    DBNode* sibling() const { return m_sibling; }
    DBNode* child() const { return m_child; }
    // MA 0x00022960: off its parent's children (nothing without a parent);
    // parent and sibling cleared.
    void detach();
    // MA 0x00022a30: detached first, then the first child of `parent`, or
    // with `append` its last (keeping its own sibling link when it had no
    // parent before).
    void attachTo(DBNode* parent, bool append);
    // MA 0x00022ae0: when the node has a parent, each of its children in
    // turn is detached and appended to the parent's children; the node is
    // left without children.
    void giveChildrenToParent();

    // MA 0x000229c0: `visit` on the node, then (unless `filter` returns
    // false for it) on each child's subtree in order, the next sibling read
    // before the child is walked. False as soon as a visit returns false.
    static bool traversePreOrder(DBNode* node, std::uintptr_t arg, Visitor visit, Visitor filter);
    // MA 0x000128d0 DBNode::TraversePostOrder: each child's subtree first
    // (unless `filter` returns false for the node; the next sibling read
    // before the child is walked, so a visit may destroy it), then `visit`
    // on the node.
    static bool traversePostOrder(DBNode* node, std::uintptr_t arg, Visitor visit, Visitor filter);
    // MA 0x00022c10: Initialize (slot 6) on the subtree, pre-order (via
    // MA 0x00022840); the results are ignored.
    static void initializeTree(DBNode* node);
    // MA 0x00022c40: Release (slot 7) on the subtree, pre-order.
    static void releaseTree(DBNode* node);

    std::uint32_t flags() const { return m_flags; }
    void setFlags(std::uint32_t flags) { m_flags = flags; }
    bool hasComponentLinks() const { return m_hasComponentLinks; }
    void setHasComponentLinks(bool on) { m_hasComponentLinks = on; }
    DBNodeDB* owner() const { return m_owner; }
    // The database's list of nodes.
    DBNode* previousNode() const { return m_prev; }
    DBNode* nextNode() const { return m_next; }

protected:
    friend class DBNodeDB;

    DBNode* m_parent = nullptr;          // +0x14
    DBNode* m_sibling = nullptr;         // +0x18
    DBNode* m_child = nullptr;           // +0x1c
    std::uint32_t m_unknown20 = 0;       // +0x20, set 0 by the constructor; nothing here reads it
    std::string m_description;           // +0x24
    std::uint32_t m_descriptionHash = 0; // +0x30
    std::uint32_t m_flags = 0;           // +0x34
    bool m_hasComponentLinks = true;     // +0x38
    DBNode* m_prev = nullptr;            // +0x3c
    DBNode* m_next = nullptr;            // +0x40
    DBNodeDB* m_owner = nullptr;         // +0x44
};

} // namespace ma::engine
