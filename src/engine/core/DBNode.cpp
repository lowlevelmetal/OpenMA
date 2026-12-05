#include "engine/core/DBNode.h"

#include "core/Crc32.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/ObjectDB.h"
#include "moe/PropertyBag.h"

namespace ma::engine {

namespace {

// MA 0x00022840: Initialize (slot 6) when `arg` is non-zero, else Release
// (slot 7); always true, whatever Initialize answers.
bool initializeOrRelease(DBNode* node, std::uintptr_t arg) {
    if (arg == 0)
        node->release();
    else
        node->initialize();
    return true;
}

// The run-time id of a linked node, 0 for none (DBNode::SaveProperties).
std::uint32_t idOf(const DBNode* node) {
    return node ? node->id() : 0;
}

} // namespace

// MA 0x0002c760 DBNode::DBNode
DBNode::DBNode() = default;

// MA 0x0002c820, MA 0x0002c8f0
DBNode::~DBNode() = default;

// MA 0x0002c890 DBNode::Create
std::unique_ptr<RuntimeObj> DBNode::create() {
    return std::make_unique<DBNode>();
}

std::uint32_t DBNode::staticClassId() {
    static const std::uint32_t id = engine::classId("DBNode");
    return id;
}

// MA 0x0002c690 DBNode::GetRuntimeClass
const moe::ClassInfo& DBNode::runtimeClass() const {
    static const moe::ClassInfo& info = runtimeClassNamed("DBNode");
    return info;
}

// MA 0x0002cbc0 DBNode::LoadProperties
bool DBNode::loadProperties(const moe::DBPropertyBag& bag) {
    // MA 0x0002c950 makes the default: a string Variant of the current name.
    const moe::Variant currentName = moe::Variant::makeString(m_description);
    setDescription(bag.get("Description", currentName).asString());
    if (m_hasComponentLinks) {
        // Each default is a uint32 Variant of 0, so a missing link looks up
        // stream id 0.
        const moe::Variant none = moe::Variant::makeUInt32(0);
        const auto resolve = [&](std::string_view key) -> DBNode* {
            const std::uint32_t fileId = bag.get(key, none).asUInt32();
            return m_owner ? m_owner->findLoadingNode(fileId) : nullptr; // OpenMA: no owner, no node
        };
        m_parent = resolve("CompParent");
        m_child = resolve("CompChild");
        m_sibling = resolve("CompSibling");
    }
    // The parent's LoadProperties, MA 0x00071750: true.
    return true;
}

// MA 0x0002cdf0 DBNode::SaveProperties
bool DBNode::saveProperties(moe::DBPropertyBag& bag) {
    bag.set("Description", moe::Variant::makeString(m_description));
    if (m_hasComponentLinks) {
        bag.set("CompParent", moe::Variant::makeUInt32(idOf(m_parent)));
        bag.set("CompChild", moe::Variant::makeUInt32(idOf(m_child)));
        bag.set("CompSibling", moe::Variant::makeUInt32(idOf(m_sibling)));
    }
    return true;
}

// MA 0x0002c910
void DBNode::setDescription(std::string_view text) {
    // The original takes a C string: it ends at the first NUL.
    if (const auto nul = text.find('\0'); nul != std::string_view::npos)
        text = text.substr(0, nul);
    m_description.assign(text);
    m_descriptionHash = crc32::hashName(text, true);
}

// MA 0x00022960
void DBNode::detach() {
    DBNode* parent = m_parent;
    if (!parent)
        return;
    DBNode* first = parent->m_child;
    if (first == this) {
        parent->m_child = m_sibling;
        m_parent = nullptr;
        m_sibling = nullptr;
        return;
    }
    if (first && first->m_sibling) {
        // The sibling before this one; the last child when this one is not
        // among them, whose link is then left alone.
        DBNode* before = first;
        for (;;) {
            DBNode* next = before->m_sibling;
            if (next == this)
                break;
            before = next;
            if (!next->m_sibling)
                break;
        }
        if (before->m_sibling)
            before->m_sibling = m_sibling;
    }
    m_parent = nullptr;
    m_sibling = nullptr;
}

// MA 0x00022a30
void DBNode::attachTo(DBNode* parent, bool append) {
    if (m_parent)
        detach();
    DBNode* first = parent->m_child;
    if (!first) {
        parent->m_child = this;
        m_parent = parent;
        return;
    }
    if (!append) {
        m_sibling = first;
        parent->m_child = this;
        m_parent = parent;
        return;
    }
    DBNode* last = first;
    while (last->m_sibling)
        last = last->m_sibling;
    last->m_sibling = this;
    m_parent = parent;
}

// MA 0x00022ae0
void DBNode::giveChildrenToParent() {
    DBNode* parent = m_parent;
    if (!parent)
        return;
    DBNode* node = m_child;
    while (node) {
        DBNode* next = node->m_sibling;
        node->detach();
        if (node->m_parent)
            node->detach();
        if (!parent->m_child) {
            parent->m_child = node;
        } else {
            DBNode* last = parent->m_child;
            while (last->m_sibling)
                last = last->m_sibling;
            last->m_sibling = node;
        }
        node->m_parent = parent;
        node = next;
    }
    m_child = nullptr;
}

// MA 0x000229c0
bool DBNode::traversePreOrder(DBNode* node, std::uintptr_t arg, Visitor visit, Visitor filter) {
    if (!node)
        return true; // OpenMA: the original calls the visitor with null
    if (!visit(node, arg))
        return false;
    if (filter && !filter(node, arg))
        return true;
    DBNode* child = node->m_child;
    while (child) {
        DBNode* next = child->m_sibling;
        if (!traversePreOrder(child, arg, visit, filter))
            return false;
        child = next;
    }
    return true;
}

// MA 0x000128d0 DBNode::TraversePostOrder
bool DBNode::traversePostOrder(DBNode* node, std::uintptr_t arg, Visitor visit, Visitor filter) {
    if (!node)
        return true; // OpenMA: the original calls the visitor with null
    if (!filter || filter(node, arg)) {
        DBNode* child = node->m_child;
        while (child) {
            DBNode* next = child->m_sibling;
            if (!traversePostOrder(child, arg, visit, filter))
                return false;
            child = next;
        }
    }
    return visit(node, arg);
}

// MA 0x00022c10
void DBNode::initializeTree(DBNode* node) {
    traversePreOrder(node, 1, &initializeOrRelease, nullptr);
}

// MA 0x00022c40
void DBNode::releaseTree(DBNode* node) {
    traversePreOrder(node, 0, &initializeOrRelease, nullptr);
}

} // namespace ma::engine
