#pragma once

// MoeTreeNode, the unregistered base of every Moe entity (vtable 0x002ed8e8,
// one slot; local/re/maps/objects.md 6.1, vtables.md 7.10): the flags word,
// the tree links (parent, next sibling, first child), the owner pointer and
// the links of the entity library's list.
//
// The links name entities: every tree node of the original is the base of a
// MoeEntity, and the owner (+0x14) is the entity itself, which is what the
// tree and the library's list link (MoeEntity::MoeEntity stores it with
// SetOwner(this)). The traversals are in MoeEntity.h.

#include <cstdint>

namespace ma::engine {

class MoeEntity;

class MoeTreeNode {
public:
    MoeTreeNode(const MoeTreeNode&) = delete;
    MoeTreeNode& operator=(const MoeTreeNode&) = delete;

    // slot 0 (+0x00) SetExecuteEnabled(enabled): MA 0x0006dc80
    // MoeEntity::SetExecuteEnabled, the tree node's own slot: sets or clears
    // flag 0x800, which gates Execute and message delivery.
    virtual void setExecuteEnabled(bool enabled);

    std::uint32_t flags() const { return m_flags; }
    void setFlags(std::uint32_t flags) { m_flags = flags; }
    bool hasFlag(std::uint32_t flag) const { return (m_flags & flag) != 0; }

    // MA 0x00071640 MoeTreeNode::GetParent .. 0x00071690 SetChild (folded
    // "+8 / +0xc / +0x10" accessors, also used on other objects).
    MoeEntity* parent() const { return m_parent; }
    void setParent(MoeEntity* parent) { m_parent = parent; }     // MA 0x00071650
    MoeEntity* sibling() const { return m_sibling; }             // MA 0x00071660
    void setSibling(MoeEntity* sibling) { m_sibling = sibling; } // MA 0x00071670
    MoeEntity* child() const { return m_child; }                 // MA 0x00071680
    void setChild(MoeEntity* child) { m_child = child; }         // MA 0x00071690

    // MA 0x00070b20 MoeTreeNode::SetOwner: the entity this node is the base of.
    MoeEntity* owner() const { return m_owner; }
    void setOwner(MoeEntity* owner) { m_owner = owner; }

    // The library list's links. MA 0x00070b30 (an ICF-folded "+0x18" getter,
    // owned by unit E04, read inline here), 0x00070b50 MoeTreeNode::SetPrev,
    // 0x00070b40 MoeTreeNode::SetNext.
    MoeEntity* prev() const { return m_prev; }
    void setPrev(MoeEntity* prev) { m_prev = prev; }
    MoeEntity* next() const { return m_next; }
    void setNext(MoeEntity* next) { m_next = next; }

    // MA 0x00070b60 MoeTreeNode::Unlink: removes the node from its parent's
    // child list (the first child or the sibling before it) and clears its
    // parent and sibling. Its own children stay.
    void unlink();
    // MA 0x00070bc0 MoeTreeNode::AttachTo(parent, atEnd): unlinks the node if
    // it has a parent, then makes it the parent's first child (atEnd false:
    // its sibling becomes the old first child) or its last (atEnd true).
    void attachTo(MoeEntity* parent, bool atEnd);
    // MA 0x00070c20 (unnamed; OpenMA: MoeTreeNode::MoveChildrenToParent):
    // when the node has a parent, each child in turn is unlinked and appended
    // to the parent's children; the node is left without children.
    void moveChildrenToParent();
    // MA 0x00070c90 (unnamed; OpenMA: MoeTreeNode::Detach): with a parent,
    // MoveChildrenToParent then Unlink. The step every destruction takes.
    void detach();

protected:
    // MA 0x00070ae0 MoeTreeNode::MoeTreeNode: links, owner and flags 0.
    MoeTreeNode() = default;
    // MA 0x00070b00 (unnamed; the destructor): clears the links (not the
    // flags or the owner).
    ~MoeTreeNode();

    std::uint32_t m_flags = 0;      // +0x04
    MoeEntity* m_parent = nullptr;  // +0x08
    MoeEntity* m_sibling = nullptr; // +0x0c next sibling
    MoeEntity* m_child = nullptr;   // +0x10 first child
    MoeEntity* m_owner = nullptr;   // +0x14 the entity itself
    MoeEntity* m_prev = nullptr;    // +0x18 library list
    MoeEntity* m_next = nullptr;    // +0x1c library list
};

} // namespace ma::engine
