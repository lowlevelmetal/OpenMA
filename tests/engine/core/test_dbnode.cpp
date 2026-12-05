// DBNode and its tree (engine/core/DBNode.h): the class, the defaults of the
// constructor, the properties it loads and saves, attaching and detaching,
// and the order of the two tree walks.
#include "core/Crc32.h"
#include "engine/core/DBNode.h"
#include "engine/core/RefCountedResource.h"
#include "engine/core/SerializeObj.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

// The names of the nodes a walk visited, in order.
std::vector<std::string>& visited() {
    static std::vector<std::string> names;
    return names;
}

bool record(DBNode* node, std::uintptr_t) {
    visited().push_back(node->description());
    return true;
}

bool stopAtC(DBNode* node, std::uintptr_t) {
    visited().push_back(node->description());
    return node->description() != "C";
}

bool notIntoA(DBNode* node, std::uintptr_t) {
    return node->description() != "A";
}

struct Tree {
    std::vector<std::unique_ptr<DBNode>> nodes;

    DBNode* add(const char* name, DBNode* parent) {
        nodes.push_back(std::make_unique<DBNode>());
        DBNode* n = nodes.back().get();
        n->setDescription(name);
        if (parent)
            n->attachTo(parent, true);
        return n;
    }
};

std::vector<std::string> childrenOf(const DBNode* node) {
    std::vector<std::string> out;
    for (const DBNode* c = node->child(); c; c = c->sibling())
        out.push_back(c->description());
    return out;
}

struct CountingNode : DBNode {
    bool initialize() override {
        visited().push_back("init " + description());
        return false; // ignored by initializeTree
    }
    void release() override { visited().push_back("release " + description()); }
};

} // namespace

// MA 0x0002c760 DBNode::DBNode, MA 0x0002c690, MA 0x0002c6a0
TEST(DBNode, ClassAndDefaults) {
    DBNode node;
    EXPECT_EQ(node.className(), "DBNode");
    EXPECT_EQ(node.classId(), crc32::hashString("DBNode"));
    EXPECT_EQ(node.classId(), DBNode::staticClassId());
    EXPECT_EQ(node.runtimeClass().parentName, "SerializeObj");
    EXPECT_TRUE(node.isKindOf(SerializeObj::staticClassId()));
    EXPECT_TRUE(node.isKindOf(DBNode::staticClassId()));
    EXPECT_FALSE(node.isKindOf(0));
    EXPECT_STREQ(node.typeDescription(), "Base Node Object");
    EXPECT_EQ(node.id(), 0u);
    EXPECT_EQ(node.fileId(), 0u);
    EXPECT_EQ(node.flags(), 0u);
    EXPECT_TRUE(node.hasComponentLinks());
    EXPECT_EQ(node.owner(), nullptr);
    EXPECT_EQ(node.parent(), nullptr);
    EXPECT_TRUE(node.initialize());
    EXPECT_TRUE(node.isValidChild(nullptr));

    const auto made = DBNode::create();
    ASSERT_TRUE(made);
    EXPECT_EQ(made->className(), "DBNode");
    const auto plain = SerializeObj::create();
    EXPECT_EQ(plain->className(), "SerializeObj");
    EXPECT_FALSE(plain->isKindOf(DBNode::staticClassId()));
}

// MA 0x0002c910: the name and its hash without case.
TEST(DBNode, Description) {
    DBNode node;
    node.setDescription("Main Menu");
    EXPECT_EQ(node.description(), "Main Menu");
    EXPECT_EQ(node.descriptionHash(), crc32::hashStringNoCase("Main Menu"));
    node.setDescription("");
    EXPECT_EQ(node.descriptionHash(), 0u);
}

// MA 0x0002cbc0 / MA 0x0002cdf0 on a node of no database: the name is read
// (the current one by default), the links need a database to resolve.
TEST(DBNode, LoadAndSaveProperties) {
    DBNode node;
    node.setDescription("Old");
    moe::DBPropertyBag empty;
    EXPECT_TRUE(node.loadProperties(empty));
    EXPECT_EQ(node.description(), "Old");
    moe::DBPropertyBag bag;
    bag.set("Description", moe::Variant::makeString("New"));
    EXPECT_TRUE(node.loadProperties(bag));
    EXPECT_EQ(node.description(), "New");
    EXPECT_EQ(node.descriptionHash(), crc32::hashStringNoCase("New"));

    DBNode parent;
    parent.setId(7);
    node.attachTo(&parent, false);
    moe::DBPropertyBag saved;
    EXPECT_TRUE(node.saveProperties(saved));
    EXPECT_EQ(saved.get("Description", {}).asString(), "New");
    EXPECT_EQ(saved.get("CompParent", {}).asUInt32(), 7u);
    EXPECT_EQ(saved.get("CompChild", {}).asUInt32(), 0u);
    EXPECT_EQ(saved.get("CompSibling", {}).asUInt32(), 0u);
    node.setHasComponentLinks(false);
    moe::DBPropertyBag noLinks;
    node.saveProperties(noLinks);
    EXPECT_EQ(noLinks.size(), 1u);
    node.detach();
}

// MA 0x00022a30 (prepend, append), MA 0x00022960, MA 0x00022ae0
TEST(DBNode, AttachDetachAndHandOver) {
    Tree t;
    DBNode* root = t.add("root", nullptr);
    DBNode* a = t.add("A", root);
    DBNode* b = t.add("B", root);
    DBNode* c = t.add("C", root);
    EXPECT_EQ(childrenOf(root), (std::vector<std::string>{"A", "B", "C"}));
    DBNode* first = t.add("first", nullptr);
    first->attachTo(root, false);
    EXPECT_EQ(childrenOf(root), (std::vector<std::string>{"first", "A", "B", "C"}));
    EXPECT_EQ(first->parent(), root);

    b->detach();
    EXPECT_EQ(childrenOf(root), (std::vector<std::string>{"first", "A", "C"}));
    EXPECT_EQ(b->parent(), nullptr);
    EXPECT_EQ(b->sibling(), nullptr);
    first->detach();
    EXPECT_EQ(childrenOf(root), (std::vector<std::string>{"A", "C"}));
    c->detach();
    EXPECT_EQ(childrenOf(root), (std::vector<std::string>{"A"}));

    // Moving a node detaches it first.
    DBNode* x = t.add("x", a);
    DBNode* y = t.add("y", a);
    x->attachTo(root, true);
    EXPECT_EQ(childrenOf(a), (std::vector<std::string>{"y"}));
    EXPECT_EQ(childrenOf(root), (std::vector<std::string>{"A", "x"}));

    // A's children go to the end of its parent's children.
    t.add("z", a);
    a->giveChildrenToParent();
    EXPECT_EQ(childrenOf(a), std::vector<std::string>{});
    EXPECT_EQ(childrenOf(root), (std::vector<std::string>{"A", "x", "y", "z"}));
    EXPECT_EQ(y->parent(), root);
    // Without a parent nothing moves.
    DBNode* lone = t.add("lone", nullptr);
    t.add("kid", lone);
    lone->giveChildrenToParent();
    EXPECT_EQ(childrenOf(lone), (std::vector<std::string>{"kid"}));
}

// MA 0x000229c0 (pre-order) and MA 0x000128d0 DBNode::TraversePostOrder, with
// the filter and an early stop.
TEST(DBNode, WalkOrder) {
    Tree t;
    DBNode* root = t.add("R", nullptr);
    DBNode* a = t.add("A", root);
    t.add("A1", a);
    t.add("A2", a);
    DBNode* b = t.add("B", root);
    t.add("B1", b);
    t.add("C", root);

    visited().clear();
    EXPECT_TRUE(DBNode::traversePreOrder(root, 0, &record, nullptr));
    EXPECT_EQ(visited(), (std::vector<std::string>{"R", "A", "A1", "A2", "B", "B1", "C"}));
    visited().clear();
    EXPECT_TRUE(DBNode::traversePostOrder(root, 0, &record, nullptr));
    EXPECT_EQ(visited(), (std::vector<std::string>{"A1", "A2", "A", "B1", "B", "C", "R"}));

    // The filter keeps a walk out of a node's children, not off the node.
    visited().clear();
    DBNode::traversePreOrder(root, 0, &record, &notIntoA);
    EXPECT_EQ(visited(), (std::vector<std::string>{"R", "A", "B", "B1", "C"}));
    visited().clear();
    DBNode::traversePostOrder(root, 0, &record, &notIntoA);
    EXPECT_EQ(visited(), (std::vector<std::string>{"A", "B1", "B", "C", "R"}));
    // ... and a visit that returns false stops it.
    visited().clear();
    EXPECT_FALSE(DBNode::traversePostOrder(root, 0, &stopAtC, nullptr));
    EXPECT_EQ(visited(), (std::vector<std::string>{"A1", "A2", "A", "B1", "B", "C"}));
}

// MA 0x00022c10 / MA 0x00022c40 through MA 0x00022840: pre-order, results
// ignored.
TEST(DBNode, InitializeAndReleaseTree) {
    std::vector<std::unique_ptr<CountingNode>> nodes;
    for (const char* name : {"R", "A", "B", "A1"}) {
        nodes.push_back(std::make_unique<CountingNode>());
        nodes.back()->setDescription(name);
    }
    nodes[1]->attachTo(nodes[0].get(), true);
    nodes[2]->attachTo(nodes[0].get(), true);
    nodes[3]->attachTo(nodes[1].get(), true);
    visited().clear();
    DBNode::initializeTree(nodes[0].get());
    EXPECT_EQ(visited(), (std::vector<std::string>{"init R", "init A", "init A1", "init B"}));
    visited().clear();
    DBNode::releaseTree(nodes[1].get());
    EXPECT_EQ(visited(), (std::vector<std::string>{"release A", "release A1"}));
}

namespace {

struct Resource : RefCountedResource {
    explicit Resource(bool* deleted) : m_deleted(deleted) {}
    ~Resource() override { *m_deleted = true; }
    bool* m_deleted;
};

} // namespace

// MA 0x0002d760, MA 0x0002d770, MA 0x0002d780: a count from 0, deleted when
// a release leaves it below one.
TEST(RefCountedResource, AddRefRelease) {
    bool deleted = false;
    auto* r = new Resource(&deleted);
    EXPECT_EQ(r->refCount(), 0);
    r->addRef();
    r->addRef();
    EXPECT_EQ(r->refCount(), 2);
    EXPECT_EQ(r->release(), 1);
    EXPECT_FALSE(deleted);
    EXPECT_EQ(r->release(), 0);
    EXPECT_TRUE(deleted);
}
