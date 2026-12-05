// The DBNode databases (engine/core/ObjectDB.h): loading a stream into nodes
// pass by pass, the run-time ids, the links between the nodes of a load, the
// searches, the destruction of trees and the rollback of a failed load, and
// the factories unit E01 registers.
#include "core/Crc32.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/ObjectDB.h"
#include "moe/StreamBuilder.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::moe::test;

namespace ma::engine {
void registerE01(Registry& registry);
}

namespace {

std::vector<std::string>& events() {
    static std::vector<std::string> log;
    return log;
}

// A node that reports its Release and destruction, and fails to load when
// named "bad".
struct TestNode : DBNode {
    ~TestNode() override { events().push_back("delete " + description()); }
    void release() override { events().push_back("release " + description()); }
    bool loadProperties(const moe::DBPropertyBag& bag) override {
        DBNode::loadProperties(bag);
        return description() != "bad";
    }
};

// A database that makes a TestNode for every class.
struct TestDB : DBNodeDB {
    std::unique_ptr<RuntimeObj> instantiate(std::uint32_t) override { return std::make_unique<TestNode>(); }
};

const std::uint32_t kDBNode = crc32::hashString("DBNode");

struct NodeSpec {
    std::string name;
    std::uint32_t id;
    std::uint32_t parent;
    std::uint32_t child;
    std::uint32_t sibling;
    bool withId = true;
};

Bytes& u32Prop(Bytes& b, std::string_view key_, std::uint32_t v) {
    return dbProp(b, key(key_), 4, 6).u32(v);
}

std::vector<std::byte> makeStream(const std::vector<NodeSpec>& nodes, std::uint32_t streamType) {
    Bytes b;
    dbHeader(b, static_cast<std::uint32_t>(nodes.size()), streamType);
    for (const NodeSpec& n : nodes) {
        dbObject(b, kDBNode, n.withId ? 5 : 4);
        dbProp(b, key("Description"), static_cast<std::uint32_t>(n.name.size()), 9).raw(n.name);
        if (n.withId)
            u32Prop(b, "SerializeObj::ID", n.id);
        u32Prop(b, "CompParent", n.parent);
        u32Prop(b, "CompChild", n.child);
        u32Prop(b, "CompSibling", n.sibling);
    }
    return b.data();
}

const std::uint32_t kDBType = crc32::hashString("DB");

std::vector<NodeSpec> sampleTree() {
    // Root(10) { A(20), B(30) { C(40) } }
    return {
        {"Root", 10, 0, 20, 0},
        {"A", 20, 10, 0, 30},
        {"B", 30, 10, 40, 0},
        {"C", 40, 30, 0, 0},
    };
}

std::vector<std::string> listed(const DBNodeDB& db) {
    std::vector<std::string> names;
    for (const DBNode* n = db.firstNode(); n; n = n->nextNode())
        names.push_back(n->description());
    return names;
}

} // namespace

// The loading passes of MA 0x0002c1f0 with DBNodeDB's slots: the first
// object comes back, the links resolve by stream id, every node gets a fresh
// run-time id (its own stream id is always taken by then, MA 0x00022c70),
// and the loading flag is gone at the end.
TEST(ObjectDB, LoadsATree) {
    TestDB db;
    EXPECT_EQ(db.streamType(), kDBType);
    const auto data = makeStream(sampleTree(), kDBType);
    SerializeObj* first = db.read(data);
    ASSERT_TRUE(first);
    EXPECT_EQ(listed(db), (std::vector<std::string>{"Root", "A", "B", "C"}));
    auto* root = static_cast<DBNode*>(first);
    EXPECT_EQ(root->description(), "Root");
    EXPECT_EQ(root->owner(), &db);
    DBNode* a = root->child();
    ASSERT_TRUE(a);
    EXPECT_EQ(a->description(), "A");
    EXPECT_EQ(a->parent(), root);
    DBNode* b = a->sibling();
    ASSERT_TRUE(b);
    EXPECT_EQ(b->description(), "B");
    EXPECT_EQ(b->child()->description(), "C");
    EXPECT_EQ(b->child()->parent(), b);
    EXPECT_EQ(root->parent(), nullptr);
    EXPECT_EQ(root->sibling(), nullptr);

    std::vector<std::uint32_t> ids, fileIds;
    for (const DBNode* n = db.firstNode(); n; n = n->nextNode()) {
        ids.push_back(n->id());
        fileIds.push_back(n->fileId());
        EXPECT_EQ(n->flags() & DBNode::kLoading, 0u);
    }
    EXPECT_EQ(ids, (std::vector<std::uint32_t>{1, 2, 3, 4}));
    EXPECT_EQ(fileIds, (std::vector<std::uint32_t>{10, 20, 30, 40}));
    EXPECT_EQ(db.findById(3), b);
    EXPECT_EQ(db.idMapSize(), 4u);
    EXPECT_EQ(db.records().size(), 4u);
    EXPECT_EQ(db.records()[2].object, b);

    // MA 0x00022b50: by list, and through the tree once it has a root.
    EXPECT_EQ(db.findNode(4, false), b->child());
    EXPECT_EQ(db.findNode(4, true), nullptr);
    db.setRoot(root);
    EXPECT_EQ(db.findNode(4, true), b->child());
    EXPECT_EQ(db.findNode(1, true), root);
    EXPECT_EQ(db.findNode(9, true), nullptr);

    // A second load continues the ids where the free ones are.
    events().clear();
    const auto more = makeStream({{"D", 5, 0, 0, 0}}, kDBType);
    SerializeObj* d = db.read(more);
    ASSERT_TRUE(d);
    // The counter stood at 4, which C has; 5 is D's own stream id, which D
    // holds as its run-time id until then.
    EXPECT_EQ(d->id(), 6u);
}

// The stream type must be the database's (HashName("DB") here; GoGuiForm
// sets 0, ChatterBoxDB "ChatterBox").
TEST(ObjectDB, StreamTypeMustMatch) {
    TestDB db;
    const auto data = makeStream(sampleTree(), 0);
    EXPECT_EQ(db.read(data), nullptr);
    EXPECT_EQ(db.firstNode(), nullptr);
}

// Without "SerializeObj::ID" every stream id is 0, so every missing or zero
// link resolves to the first node of the load.
TEST(ObjectDB, ZeroIdsLinkToTheFirstNode) {
    TestDB db;
    std::vector<NodeSpec> nodes = {{"P", 0, 0, 0, 0, false}, {"Q", 0, 0, 0, 0, false}};
    SerializeObj* first = db.read(makeStream(nodes, kDBType));
    ASSERT_TRUE(first);
    auto* p = static_cast<DBNode*>(first);
    DBNode* q = p->nextNode();
    EXPECT_EQ(p->parent(), p);
    EXPECT_EQ(q->parent(), p);
    EXPECT_EQ(q->sibling(), p);
    EXPECT_EQ(p->id(), 1u);
    EXPECT_EQ(q->id(), 2u);
}

// MA 0x000234a0: the root's tree destroyed children first, the root last or
// kept; the nodes leave the list and the id map; the counter starts again.
TEST(ObjectDB, DestroyTree) {
    for (const bool keepRoot : {false, true}) {
        SCOPED_TRACE(keepRoot);
        TestDB db;
        auto* root = static_cast<DBNode*>(db.read(makeStream(sampleTree(), kDBType)));
        ASSERT_TRUE(root);
        db.setRoot(root);
        events().clear();
        db.destroyTree(keepRoot);
        std::vector<std::string> expect = {"release A", "delete A",  "release C",
                                           "delete C",  "release B", "delete B"};
        if (!keepRoot) {
            expect.push_back("release Root");
            expect.push_back("delete Root");
        }
        EXPECT_EQ(events(), expect);
        EXPECT_EQ(db.root(), keepRoot ? root : nullptr);
        EXPECT_EQ(listed(db), keepRoot ? std::vector<std::string>{"Root"} : std::vector<std::string>{});
        EXPECT_EQ(db.idMapSize(), keepRoot ? 1u : 0u);
        if (keepRoot) {
            EXPECT_EQ(root->child(), nullptr);
        }
        EXPECT_EQ(db.nextFreeId(), keepRoot ? 2u : 1u);
    }
}

// MA 0x00023530: a subtree, children first; the rest of the tree stays.
TEST(ObjectDB, DestroySubtree) {
    TestDB db;
    auto* root = static_cast<DBNode*>(db.read(makeStream(sampleTree(), kDBType)));
    ASSERT_TRUE(root);
    DBNode* b = root->child()->sibling();
    events().clear();
    DBNodeDB::destroySubtree(b);
    EXPECT_EQ(events(), (std::vector<std::string>{"release C", "delete C", "release B", "delete B"}));
    EXPECT_EQ(listed(db), (std::vector<std::string>{"Root", "A"}));
    EXPECT_EQ(root->child()->sibling(), nullptr);
    EXPECT_EQ(db.findById(3), nullptr);
}

// MA 0x00022d50 on a node with a parent: its children go to the parent.
TEST(ObjectDB, DestroyNodeHandsChildrenOver) {
    TestDB db;
    auto* root = static_cast<DBNode*>(db.read(makeStream(sampleTree(), kDBType)));
    ASSERT_TRUE(root);
    DBNode* b = root->child()->sibling();
    DBNode* c = b->child();
    EXPECT_TRUE(DBNodeDB::destroyNode(b, reinterpret_cast<std::uintptr_t>(b))); // kept
    EXPECT_EQ(listed(db).size(), 4u);
    EXPECT_TRUE(DBNodeDB::destroyNode(b, 0));
    EXPECT_EQ(c->parent(), root);
    EXPECT_EQ(root->child()->sibling(), c);
    EXPECT_EQ(listed(db), (std::vector<std::string>{"Root", "A", "C"}));
}

// MA 0x00023590: a LoadProperties that fails destroys every node of the load
// (they are still loading) and nothing loaded before.
TEST(ObjectDB, FailedLoadRollsBack) {
    TestDB db;
    ASSERT_TRUE(db.read(makeStream({{"kept", 1, 0, 0, 0}}, kDBType)));
    auto nodes = sampleTree();
    nodes[2].name = "bad";
    events().clear();
    EXPECT_EQ(db.read(makeStream(nodes, kDBType)), nullptr);
    EXPECT_EQ(listed(db), std::vector<std::string>{"kept"});
    EXPECT_EQ(db.idMapSize(), 1u);
    EXPECT_EQ(events().size(), 8u); // four nodes released and deleted, in list order
    EXPECT_EQ(events()[0], "release Root");
    EXPECT_EQ(events()[1], "delete Root");
    for (const ObjectDB::Record& r : db.records())
        EXPECT_EQ(r.object, nullptr);
}

// The default factory is the registry's: E01 registers DBNode and
// SerializeObj (MA 0x00234440, MA 0x00234460). A class the registry cannot
// make, or that is no DBNode, fails the load.
TEST(ObjectDB, RegistryFactories) {
    Registry r;
    registerE01(r);
    EXPECT_EQ(r.runtimeFactory(DBNode::staticClassId()), &DBNode::create);
    EXPECT_EQ(r.runtimeFactory(SerializeObj::staticClassId()), &SerializeObj::create);

    registerE01(registry());
    DBNodeDB db;
    SerializeObj* first = db.read(makeStream(sampleTree(), kDBType));
    ASSERT_TRUE(first);
    EXPECT_EQ(first->className(), "DBNode");

    Bytes b;
    dbHeader(b, 1, kDBType);
    dbObject(b, crc32::hashString("SerializeObj"), 0);
    EXPECT_EQ(db.read(b.data()), nullptr);
    Bytes unknown;
    dbHeader(unknown, 1, kDBType);
    dbObject(unknown, 0x94204817u, 0); // the unregistered id in TacticalMap.ggf
    EXPECT_EQ(db.read(unknown.data()), nullptr);
    EXPECT_EQ(listed(db).size(), 4u);
}

// MA 0x00022be0: the counter is left at the id it gives.
TEST(ObjectDB, NextFreeId) {
    TestDB db;
    EXPECT_EQ(db.nextFreeId(), 1u);
    EXPECT_EQ(db.nextFreeId(), 1u);
    db.read(makeStream({{"x", 1, 0, 0, 0}}, kDBType)); // gets 2: its own stream id 1 is taken by itself
    EXPECT_EQ(db.firstNode()->id(), 2u);
    EXPECT_EQ(db.nextFreeId(), 3u);
}
