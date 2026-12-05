#include "engine/moe/MoeTreeNode.h"

#include "engine/moe/MoeEntity.h"

namespace ma::engine {
namespace {

// The links name entities; their tree-node part is what these functions edit.
MoeTreeNode& node(MoeEntity* entity) {
    return *entity;
}

} // namespace

// MA 0x00070b00 (unnamed): the destructor of the tree node.
MoeTreeNode::~MoeTreeNode() {
    m_parent = nullptr;
    m_child = nullptr;
    m_sibling = nullptr;
    m_prev = nullptr;
    m_next = nullptr;
}

// MA 0x0006dc80 MoeEntity::SetExecuteEnabled
void MoeTreeNode::setExecuteEnabled(bool enabled) {
    if (!enabled) {
        m_flags &= ~0x800u;
        return;
    }
    m_flags |= 0x800u;
}

// MA 0x00070b60 MoeTreeNode::Unlink
void MoeTreeNode::unlink() {
    if (!m_parent)
        return;
    MoeTreeNode& parent = node(m_parent);
    MoeEntity* first = parent.m_child;
    if (first == m_owner) {
        parent.m_child = m_sibling;
        m_parent = nullptr;
        m_sibling = nullptr;
        return;
    }
    // The sibling before this node, which then skips it. A child list that
    // does not hold the node is left as it is. (OpenMA: a parent without
    // children, which the original would dereference, is passed over.)
    if (first && node(first).m_sibling) {
        MoeEntity* before = first;
        MoeEntity* at = nullptr;
        do {
            at = node(before).m_sibling;
            if (at == m_owner)
                break;
            before = at;
        } while (node(at).m_sibling);
        if (node(before).m_sibling)
            node(before).m_sibling = m_sibling;
    }
    m_parent = nullptr;
    m_sibling = nullptr;
}

// MA 0x00070bc0 MoeTreeNode::AttachTo(parent, atEnd)
void MoeTreeNode::attachTo(MoeEntity* parent, bool atEnd) {
    if (m_parent)
        unlink();
    MoeTreeNode& p = node(parent);
    MoeEntity* first = p.m_child;
    if (first) {
        if (atEnd) {
            MoeEntity* last = first;
            while (node(last).m_sibling)
                last = node(last).m_sibling;
            node(last).m_sibling = m_owner;
            m_parent = parent;
            return;
        }
        m_sibling = first;
    }
    p.m_child = m_owner;
    m_parent = parent;
}

// MA 0x00070c20 (unnamed): each child unlinked and appended to this node's
// parent (an inlined AttachTo(parent, true): the child has no parent left, so
// its second Unlink never runs), then no children.
void MoeTreeNode::moveChildrenToParent() {
    MoeEntity* parent = m_parent;
    if (!parent)
        return;
    MoeTreeNode& p = node(parent);
    for (MoeEntity* c = m_child; c;) {
        MoeTreeNode& cn = node(c);
        MoeEntity* next = cn.m_sibling;
        cn.unlink();
        if (cn.m_parent)
            cn.unlink();
        if (!p.m_child) {
            p.m_child = cn.m_owner;
        } else {
            MoeEntity* last = p.m_child;
            while (node(last).m_sibling)
                last = node(last).m_sibling;
            node(last).m_sibling = cn.m_owner;
        }
        cn.m_parent = parent;
        c = next;
    }
    m_child = nullptr;
}

// MA 0x00070c90 (unnamed)
void MoeTreeNode::detach() {
    if (!m_parent)
        return;
    moveChildrenToParent();
    unlink();
}

} // namespace ma::engine
