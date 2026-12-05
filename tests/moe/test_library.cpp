// The entity library: CreateEntity, AllocateUID and the stream load order.
#include "StreamBuilder.h"
#include "moe/ClassRegistry.h"
#include "moe/EntityLibrary.h"

#include <gtest/gtest.h>

#include <format>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::moe;
using namespace ma::moe::test;

namespace {

constexpr std::uint32_t kMARoot = 0x0feabf6eu;
constexpr std::uint32_t kMAGroup = 0xe968712du;

// A record of the calls the loader makes, to check its order.
std::vector<std::string>* g_log = nullptr;

class LoggingEntity : public Entity {
public:
    using Entity::Entity;
    bool loadProperties(const PropertyBag& bag) override {
        // Every entity's base properties (and links) are in before any
        // LoadProperties runs.
        if (g_log)
            g_log->push_back(std::format("load {} parent={}", description(), parent() ? parent()->uid() : 0));
        m_value = bag.get("Value", Variant::makeInt32(m_value)).asInt32();
        return true;
    }
    int m_value = -1;
};

class TestLibrary : public EntityLibrary {
public:
    using EntityLibrary::EntityLibrary;

protected:
    std::uint32_t remapClassId(std::uint32_t id) const override {
        return id == kSubObjectNodeId ? kMoeSubObjectClassId : id;
    }
    void onEntityLoaded(Entity& e, const PropertyBag& bag) override {
        if (g_log)
            g_log->push_back(std::format("loaded {} {}", e.description(),
                                         bag.get("SceneNode", Variant::makeString("")).asString()));
    }
};

std::unique_ptr<Entity> loggingFactory(std::uint32_t classId) {
    if (!findClass(ClassFamily::Moe, classId))
        return nullptr;
    return std::make_unique<LoggingEntity>(classId);
}

} // namespace

// MA 0x0006c030: the counter starts at 0x100 and is pre-incremented past
// UIDs in use.
TEST(EntityLibrary, AllocateUidSkipsUsedUids) {
    EntityLibrary lib;
    Entity* a = lib.createEntity(kMoeEntityClassId);
    lib.setUid(*a, 0x102);
    EXPECT_EQ(lib.allocateUid(), 0x101u);
    EXPECT_EQ(lib.allocateUid(), 0x103u);
    EXPECT_EQ(lib.findByUid(0x102), a);
    a->setFlags(a->flags() | entity_flag::PendingDelete);
    EXPECT_EQ(lib.findByUid(0x102), nullptr);
}

// With the library's UID-map flag (+0x1c, set after a level load) AllocateUID
// asks the UID map, which still holds entities pending deletion; the list
// walk skips them.
TEST(EntityLibrary, AllocateUidThroughTheUidMap) {
    EntityLibrary lib;
    EXPECT_FALSE(lib.uidMapLookups());
    Entity* a = lib.createEntity(kMoeEntityClassId);
    lib.setUid(*a, 0x101);
    a->setFlags(a->flags() | entity_flag::PendingDelete);
    EXPECT_EQ(lib.findByUid(0x101), nullptr);
    EXPECT_EQ(lib.findByUid(0x101, true), a);
    lib.setUidMapLookups(true);
    EXPECT_EQ(lib.allocateUid(), 0x102u);
    lib.setUidMapLookups(false);
    EntityLibrary other;
    Entity* b = other.createEntity(kMoeEntityClassId);
    other.setUid(*b, 0x101);
    b->setFlags(b->flags() | entity_flag::PendingDelete);
    EXPECT_EQ(other.allocateUid(), 0x101u);
    // A destroyed entity leaves the map.
    lib.destroy(a);
    EXPECT_EQ(lib.findByUid(0x101, true), nullptr);
}

// MA 0x0006c790: unknown ids become MoeEntity; the owner and creation time
// are stamped.
TEST(EntityLibrary, CreateEntityFallsBackToMoeEntity) {
    EntityLibrary lib;
    lib.setCreationTime(1234);
    bool unknown = false;
    Entity* e = lib.createEntity(0x5ecd12e7u, &unknown); // MAVariantTable, not registered
    EXPECT_TRUE(unknown);
    EXPECT_EQ(e->classId(), kMoeEntityClassId);
    EXPECT_EQ(e->library(), &lib);
    EXPECT_EQ(e->creationTime(), 1234u);
    EXPECT_EQ(e->flags(), entity_flag::ConstructorDefault);
    Entity* g = lib.createEntity(kMAGroup, &unknown);
    EXPECT_FALSE(unknown);
    EXPECT_EQ(g->classId(), kMAGroup);
    EXPECT_TRUE(g->isKindOf(crc32::hashString("MAEntity")));
    EXPECT_EQ(lib.entities().size(), 2u);
}

// MA 0x00070270 phases 2-6 and MA 0x0006e570 LoadBaseProperties.
TEST(EntityLibrary, LoadRemapsUidsAndLinks) {
    Bytes b;
    entityHeader(b, 3, 1);
    // Root: file UID 1 (< 0x100: reallocated), child 0x500.
    entity(b, kMARoot, 5);
    propU32(b, "UID", 1);
    propString(b, "Description", "Root Node");
    propU32(b, "child", 0x500);
    propU32(b, "VisibleEntity", 0, 3);
    propU32(b, "Value", 10, 3);
    // A group with file UID 0x500 (kept), parent 1, sibling 0x600, sets.
    entity(b, kMAGroup, 8);
    propU32(b, "UID", 0x500);
    propString(b, "Description", "Group");
    propU32(b, "parent", 1);
    propU32(b, "sibling", 0x600);
    propU32(b, "SetCount", 3, 3);
    propU32(b, "SetMember0", 0x700);
    propU32(b, "SetMember1", 0);
    prop(b, 1, key("OverrideTemplate"), 1).u8(1);
    // An unregistered class with a UID that collides with the group's.
    entity(b, kSubObjectNodeId, 4);
    propU32(b, "UID", 0x500);
    propString(b, "Description", "Node");
    propString(b, "SceneNode", "joint_hip");
    propU32(b, "IsCollidable", 1, 3);

    std::vector<std::string> log;
    g_log = &log;
    EntityLibrary lib(loggingFactory);
    std::string error;
    const auto r = lib.load(b.data(), &error);
    g_log = nullptr;
    ASSERT_TRUE(r) << error;
    ASSERT_EQ(r->entities.size(), 3u);
    Entity* root = r->entities[0];
    Entity* group = r->entities[1];
    Entity* node = r->entities[2];
    EXPECT_EQ(r->root, root);

    EXPECT_EQ(root->uid(), 0x101u); // reallocated
    EXPECT_EQ(root->fileUid(), 1u);
    EXPECT_EQ(group->uid(), 0x500u); // kept
    EXPECT_EQ(node->uid(), 0x102u);  // collided with the group
    EXPECT_EQ(node->fileUid(), 0x500u);
    EXPECT_FALSE(r->unknownClass[0]);
    EXPECT_TRUE(r->unknownClass[2]);
    EXPECT_EQ(node->classId(), kMoeEntityClassId);

    // Links resolve through the file-UID map; the later duplicate (the node)
    // owns file UID 0x500, so the root's child is the node.
    EXPECT_EQ(root->child(), node);
    EXPECT_EQ(group->parent(), root);
    EXPECT_EQ(group->sibling(), nullptr); // 0x600 is not in the stream
    EXPECT_EQ(node->parent(), nullptr);

    EXPECT_FALSE(root->visible()); // VisibleEntity 0
    EXPECT_TRUE(group->visible()); // default 1
    EXPECT_TRUE(node->collidable());
    EXPECT_TRUE(group->hasFlag(entity_flag::OverrideTemplate));
    EXPECT_EQ(group->setMembers(), (std::vector<std::uint32_t>{0x700})); // zero UIDs skipped
    EXPECT_EQ(group->description(), "Group");
    for (Entity* e : r->entities)
        EXPECT_FALSE(e->hasFlag(entity_flag::Loading));

    EXPECT_EQ(static_cast<LoggingEntity*>(root)->m_value, 10);
    EXPECT_EQ(static_cast<LoggingEntity*>(group)->m_value, -1);
    EXPECT_EQ(log, (std::vector<std::string>{"load Root Node parent=0", "load Group parent=257"}));

    // The file-UID map is gone after the load.
    EXPECT_EQ(lib.findByFileUid(0x500), nullptr);
}

TEST(EntityLibrary, RemapClassIdAndOnEntityLoaded) {
    Bytes b;
    entityHeader(b, 1, 0x300);
    entity(b, kSubObjectNodeId, 3);
    propU32(b, "UID", 0x300);
    propString(b, "Description", "n");
    propString(b, "SceneNode", "joint_hip");
    std::vector<std::string> log;
    g_log = &log;
    TestLibrary lib(loggingFactory);
    const auto r = lib.load(b.data());
    g_log = nullptr;
    ASSERT_TRUE(r);
    EXPECT_FALSE(r->unknownClass[0]);
    EXPECT_EQ(r->root->classId(), kMoeSubObjectClassId);
    EXPECT_EQ(log, (std::vector<std::string>{"load n parent=0", "loaded n joint_hip"}));
}

TEST(EntityLibrary, MalformedStreamCreatesNothing) {
    Bytes b;
    entityHeader(b, 2, 1);
    entity(b, kMARoot, 1);
    propU32(b, "UID", 1);
    entity(b, kMARoot, 1);
    prop(b, 6, key("UID"), 3).u8(0).u8(0).u8(0);
    EntityLibrary lib;
    EXPECT_FALSE(lib.load(b.data()));
    EXPECT_TRUE(lib.entities().empty());
    EXPECT_EQ(lib.uidCounter(), EntityLibrary::kFirstUidCounter);
}

TEST(EntityLibrary, RootIsNullWhenTheRootUidIsMissing) {
    Bytes b;
    entityHeader(b, 1, 0x999);
    entity(b, kMARoot, 1);
    propU32(b, "UID", 0x400);
    EntityLibrary lib;
    const auto r = lib.load(b.data());
    ASSERT_TRUE(r);
    EXPECT_EQ(r->root, nullptr);
    EXPECT_EQ(r->entities[0]->uid(), 0x400u);
}
