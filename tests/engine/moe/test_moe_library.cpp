// MoeEntityLibrary: creation, UIDs, the stream load order, templates, clones
// and the deferred deletes (MA 0x0006c790 CreateEntity, 0x0006c030
// AllocateUID, 0x00070270 MoeEntityStream::Read's instantiation, 0x0006c120
// ApplyTemplate, 0x0006c870 InstantiateByUID, 0x0006cd10 CloneTree,
// 0x0006ca60 FlushPendingDeletes, 0x0006cc30 Clear).
#include "MoeTestSupport.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntitySet.h"
#include "moe/PropertyBag.h"

#include <algorithm>
#include <format>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::moe::test;

namespace {

// Records the library's hooks in order.
class RecordingLibrary : public MoeEntityLibrary {
public:
    void onEntityRemoved(MoeEntity* e) override {
        log.push_back("removed " + e->description());
        MoeEntityLibrary::onEntityRemoved(e);
    }
    void onEntityLoaded(MoeEntity& e, const moe::PropertyBag& bag) override {
        log.push_back(std::format("loaded {} parent={:#x} key={}", e.description(),
                                  e.parent() ? e.parent()->uid() : 0u,
                                  bag.get("Extra", moe::Variant::makeString("")).asString()));
    }
    std::vector<std::string> log;
};

class MoeLibrary : public ::testing::Test {
protected:
    void SetUp() override {
        test::registerMoeRuntime();
        MoeEntityLibrary::setEditorMode(false);
        MoeEntityLibrary::setLoadFirstEntityOnly(false);
    }

    MoeEntity* make(MoeEntityLibrary& lib, const char* name, std::uint32_t uid = 0) {
        MoeEntity* e = lib.createEntity(classId("MoeEntity"));
        e->setDescription(name);
        if (uid) {
            e->setUid(uid);
            lib.registerUid(*e);
        }
        return e;
    }
};

TEST_F(MoeLibrary, CreateEntityAppendsAndStamps) {
    MoeEntityLibrary lib;
    EXPECT_EQ(MoeEntityLibrary::lastConstructed(), &lib);
    EXPECT_EQ(lib.uidCounter(), 0x100u);
    gameTimer().reset(2.5); // gameTimeMs 2500
    bool unknown = true;
    MoeEntity* a = lib.createEntity(classId("MoeEntitySet"), &unknown);
    EXPECT_FALSE(unknown);
    EXPECT_STREQ(a->typeName(), "Entity Set");
    EXPECT_EQ(a->library(), &lib);
    EXPECT_EQ(a->creationTime(), 2500u);
    EXPECT_EQ(a->uid(), 0u);
    EXPECT_EQ(a->flags(), (moe_flag::ConstructorDefault & ~moe_flag::Templated) | moe_flag::SetLike);

    // An id no class has: a MoeEntity, reported unknown.
    MoeEntity* b = lib.createEntity(0x12345678u, &unknown);
    EXPECT_TRUE(unknown);
    EXPECT_TRUE(b->isExactly(classId("MoeEntity")));
    EXPECT_EQ(b->standInFor(), 0u);
    // A registered class whose port has not landed: a MoeEntity standing in.
    MoeEntity* c = lib.createEntity(classId("MAMech"), &unknown);
    EXPECT_FALSE(unknown);
    EXPECT_TRUE(c->isExactly(classId("MoeEntity")));
    EXPECT_EQ(c->standInFor(), classId("MAMech"));

    EXPECT_EQ(test::listOf(lib), (std::vector<MoeEntity*>{a, b, c}));
    EXPECT_EQ(a->prev(), nullptr);
    EXPECT_EQ(c->prev(), b);
    EXPECT_EQ(lib.tail(), c);
    gameTimer().reset(0.0);
}

// AllocateUID: pre-increment, skip UIDs in use, never 0. Listing walks skip
// entities with flag 0x8000; the UID map does not.
TEST_F(MoeLibrary, AllocateUidSkipsUsedUids) {
    MoeEntityLibrary lib;
    MoeEntity* a = make(lib, "a", 0x101);
    make(lib, "b", 0x102);
    EXPECT_EQ(lib.allocateUid(), 0x103u);
    EXPECT_EQ(lib.uidCounter(), 0x103u);

    a->setFlags(a->flags() | moe_flag::Preserved);
    lib.setUidCounter(0x100);
    EXPECT_EQ(lib.allocateUid(), 0x101u) << "list walk: a preserved entity's UID is free";
    lib.setUidCounter(0x100);
    lib.setUidMapLookups(true);
    EXPECT_EQ(lib.allocateUid(), 0x103u) << "UID map: it is not";
    EXPECT_EQ(lib.findByUid(0x101, false), nullptr);
    EXPECT_EQ(lib.findByUid(0x101, true), a);

    lib.setUidCounter(0xffffffffu);
    EXPECT_EQ(lib.allocateUid(), 1u) << "0 is skipped";

    // The editor's mode restarts from the highest UID.
    MoeEntityLibrary::setEditorMode(true);
    lib.setUidCounter(5);
    EXPECT_EQ(lib.allocateUid(), 0x103u);
    MoeEntityLibrary::setEditorMode(false);
}

// The stream load order of MoeEntityStream::Read: UIDs below 0x100 and UIDs
// in use are reallocated; links name file UIDs; every entity's base
// properties are in before any LoadProperties; the hook follows each
// LoadProperties; flag 0x2 is cleared at the end.
TEST_F(MoeLibrary, InstantiatesStreamsInTheOriginalOrder) {
    RecordingLibrary lib;
    MoeEntity* old = make(lib, "old", 0x200);
    (void)old;

    const std::uint32_t moeEntity = classId("MoeEntity");
    const std::uint32_t entitySet = classId("MoeEntitySet");
    Bytes b;
    entityHeader(b, 4, 0x10);
    // root: file UID 0x10 (< 0x100: reallocated), first child 0x200 (in use: reallocated).
    entity(b, moeEntity, 3);
    propU32(b, "UID", 0x10);
    propString(b, "Description", "root");
    propU32(b, "child", 0x200, 3);
    // 0x200: a set listing 0x300, next sibling 0x300.
    entity(b, entitySet, 7);
    propU32(b, "UID", 0x200);
    propString(b, "Description", "set");
    propU32(b, "parent", 0x10, 3);
    propU32(b, "sibling", 0x300, 3);
    propU32(b, "MoeEntitySetCount", 2, 3);
    propU32(b, "MoeEntitySetMember0", 0x300);
    propU32(b, "MoeEntitySetMember1", 0);
    // 0x300: a member of the set; keeps its UID.
    entity(b, moeEntity, 6);
    propU32(b, "UID", 0x300);
    propString(b, "Description", "member");
    propU32(b, "parent", 0x10, 3);
    propU32(b, "SetCount", 1, 3);
    propU32(b, "SetMember0", 0x200);
    propString(b, "Extra", "x");
    // an unregistered class without links.
    entity(b, 0x0badc0deu, 2);
    propU32(b, "UID", 0x301);
    propString(b, "Description", "loose");

    const auto stream = test::parseStream(b);
    MoeEntity* root = lib.instantiate(stream);
    ASSERT_NE(root, nullptr);
    EXPECT_EQ(root->description(), "root");
    EXPECT_EQ(root->fileUid(), 0x10u);
    EXPECT_EQ(root->uid(), 0x101u);
    MoeEntity* set = root->child();
    ASSERT_NE(set, nullptr);
    EXPECT_EQ(set->description(), "set");
    EXPECT_EQ(set->uid(), 0x102u) << "0x200 was taken by an older entity";
    MoeEntity* member = set->sibling();
    ASSERT_NE(member, nullptr);
    EXPECT_EQ(member->uid(), 0x300u);
    EXPECT_EQ(member->parent(), root);
    EXPECT_EQ(lib.findByUid(0x300, true), member);
    EXPECT_EQ(lib.findByFileUid(0x10), nullptr) << "the file-UID map is emptied after the load";
    for (MoeEntity* e : test::listOf(lib))
        EXPECT_FALSE(e->hasFlag(moe_flag::Loading));

    // The set's members, the zero skipped; the member's set membership names
    // the set's file UID (the data's UIDs are not remapped).
    const auto* s = MoeEntitySet::fromEntity(set);
    ASSERT_NE(s, nullptr);
    EXPECT_EQ(s->members(), std::vector<std::uint32_t>{0x300});
    EXPECT_EQ(member->setMemberships(), std::vector<std::uint32_t>{0x200});

    EXPECT_EQ(lib.log,
              (std::vector<std::string>{"loaded root parent=0x0 key=", "loaded set parent=0x101 key=",
                                        "loaded member parent=0x101 key=x", "loaded loose parent=0x0 key="}));
}

// LoadRoot's mode: list lookups while loading. A stream's UIDs and the
// collisions it has with itself.
TEST_F(MoeLibrary, StreamUidCollisionsWithinTheStream) {
    MoeEntityLibrary lib;
    const std::uint32_t moeEntity = classId("MoeEntity");
    Bytes b;
    entityHeader(b, 2, 0x400);
    entity(b, moeEntity, 1);
    propU32(b, "UID", 0x400);
    entity(b, moeEntity, 1);
    propU32(b, "UID", 0x400);
    MoeEntity* root = lib.instantiate(test::parseStream(b));
    ASSERT_NE(root, nullptr);
    const auto list = test::listOf(lib);
    ASSERT_EQ(list.size(), 2u);
    EXPECT_EQ(list[0]->uid(), 0x400u);
    EXPECT_EQ(list[1]->uid(), 0x101u) << "the second 0x400 collides with the first";
    EXPECT_EQ(root, list[1]) << "the later duplicate owns the file UID";
}

// Templates: ApplyTemplate copies in identity-keeping mode; InstantiateByUID
// makes an entity of the template's class; Validate checks the template.
TEST_F(MoeLibrary, Templates) {
    MoeEntityLibrary global;
    MoeEntityLibrary level;
    level.setTemplateLibrary(&global);
    MoeEntity* tpl = global.createEntity(classId("MoeEntitySet"));
    tpl->setUid(0x500);
    global.registerUid(*tpl);
    tpl->setVisible(false);
    tpl->setCollidable(true);
    tpl->setDescription("template");
    MoeEntitySet::fromEntity(tpl)->members() = {7, 8};

    MoeEntity* e = level.createEntity(classId("MoeEntitySet"));
    e->setDescription("mine");
    EXPECT_FALSE(level.applyTemplate(*e)) << "no template id";
    e->setTemplateId(0x500);
    EXPECT_TRUE(level.applyTemplate(*e));
    EXPECT_FALSE(e->visible());
    EXPECT_TRUE(e->isCollidable());
    EXPECT_EQ(e->description(), "mine") << "identity kept";
    EXPECT_TRUE(MoeEntitySet::fromEntity(e)->members().empty());

    std::string error;
    EXPECT_TRUE(e->validate(nullptr, error));
    MoeEntity* wrong = level.createEntity(classId("MoeEntity"));
    wrong->setTemplateId(0x500);
    EXPECT_FALSE(wrong->validate(nullptr, error));
    EXPECT_EQ(error, "Entity template does not match class");
    wrong->setTemplateId(0x501);
    EXPECT_FALSE(wrong->validate(nullptr, error));
    EXPECT_EQ(error, "Entity has a missing template (check global library)");

    // Stand-ins compare by the classes they stand in for, not as MoeEntity.
    MoeEntity* mechTpl = global.createEntity(classId("MAMech"));
    mechTpl->setUid(0x502);
    global.registerUid(*mechTpl);
    MoeEntity* mech = level.createEntity(classId("MAMech"));
    mech->setTemplateId(0x502);
    EXPECT_TRUE(mech->validate(nullptr, error));
    MoeEntity* tank = level.createEntity(classId("MATank"));
    tank->setTemplateId(0x502);
    EXPECT_FALSE(tank->validate(nullptr, error));
    EXPECT_EQ(error, "Entity template does not match class");

    MoeEntity* made = level.instantiateByUid(0x500, true);
    ASSERT_NE(made, nullptr);
    EXPECT_STREQ(made->typeName(), "Entity Set");
    EXPECT_EQ(made->templateId(), 0x500u);
    EXPECT_EQ(made->uid(), 0x101u);
    EXPECT_EQ(level.findByUid(0x101, true), made);
    EXPECT_FALSE(made->visible());
    EXPECT_TRUE(made->hasFlag(moe_flag::ExecuteEnabled)) << "activated";
    EXPECT_EQ(level.instantiateByUid(0x999, true), nullptr);
}

// CloneTree: the clone of the top, its descendants appended in order below
// it; the clone takes everything (CopyFrom without identity).
TEST_F(MoeLibrary, CloneTree) {
    MoeEntityLibrary lib;
    MoeEntity* top = make(lib, "top", 0x200);
    MoeEntity* a = make(lib, "a", 0x201);
    MoeEntity* b = make(lib, "b", 0x202);
    MoeEntity* a1 = make(lib, "a1", 0x203);
    a->attachTo(top, true);
    b->attachTo(top, true);
    a1->attachTo(a, true);
    MoeEntity* copy = lib.cloneTree(*top);
    ASSERT_NE(copy, nullptr);
    EXPECT_EQ(copy->description(), "top");
    EXPECT_EQ(copy->parent(), nullptr);
    std::string seen;
    traversePreOrder(*copy, [&](MoeEntity& e) {
        seen += e.description() + ",";
        return true;
    });
    EXPECT_EQ(seen, "top,a,a1,b,");
    EXPECT_EQ(copy->uid(), 0x101u);
    EXPECT_EQ(lib.findByUid(copy->uid(), true), copy);
}

// Deferred deletes: queued by SetPendingDelete, flushed children first, the
// UID map and the list updated; a UID queued during the flush is flushed
// too; an unqueued entity survives.
TEST_F(MoeLibrary, DeferredDeleteOfASubtree) {
    RecordingLibrary lib;
    MoeEntity* root = make(lib, "root", 0x200);
    lib.setRoot(root);
    MoeEntity* x = make(lib, "x", 0x201);
    MoeEntity* y = make(lib, "y", 0x202);
    MoeEntity* x1 = make(lib, "x1", 0x203);
    MoeEntity* x2 = make(lib, "x2", 0x204);
    MoeEntity* z = make(lib, "z", 0x205);
    x->attachTo(root, true);
    y->attachTo(root, true);
    z->attachTo(root, true);
    x1->attachTo(x, true);
    x2->attachTo(x, true);

    x->setPendingDelete(true);
    x->setPendingDelete(true); // no change: queued once
    EXPECT_TRUE(x->hasFlag(moe_flag::PendingDelete));
    y->setPendingDelete(true);
    y->setPendingDelete(false);
    EXPECT_EQ(lib.pendingDeletes(), std::vector<std::uint32_t>{0x201});
    EXPECT_NE(lib.findByUid(0x201, true), nullptr) << "nothing happens before the flush";

    lib.flushPendingDeletes();
    EXPECT_EQ(lib.log, (std::vector<std::string>{"removed x1", "removed x2", "removed x"}));
    EXPECT_TRUE(lib.pendingDeletes().empty());
    EXPECT_EQ(lib.findByUid(0x201, true), nullptr);
    EXPECT_EQ(lib.findByUid(0x203, true), nullptr);
    EXPECT_EQ(root->child(), y);
    EXPECT_EQ(y->sibling(), z);
    EXPECT_EQ(test::listOf(lib).size(), 3u);

    // A UID that no longer resolves is skipped.
    lib.log.clear();
    z->setPendingDelete(true);
    lib.destroyEntity(*z);
    lib.flushPendingDeletes();
    EXPECT_EQ(lib.log, std::vector<std::string>{"removed z"});

    // Clear(true) keeps the root and resets the UID counter.
    lib.log.clear();
    lib.setUidCounter(0x400);
    lib.clear(true);
    EXPECT_EQ(lib.log, std::vector<std::string>{"removed y"});
    EXPECT_EQ(lib.root(), root);
    EXPECT_EQ(lib.uidCounter(), 0x100u);
    lib.clear(false);
    EXPECT_EQ(lib.root(), nullptr);
    EXPECT_EQ(lib.head(), nullptr);
}

// Destroying an entity alone hands its children to its parent.
TEST_F(MoeLibrary, DestroyEntityKeepsChildren) {
    MoeEntityLibrary lib;
    MoeEntity* root = make(lib, "root", 0x200);
    MoeEntity* x = make(lib, "x", 0x201);
    MoeEntity* x1 = make(lib, "x1", 0x202);
    x->attachTo(root, true);
    x1->attachTo(x, true);
    lib.destroyEntity(*x);
    EXPECT_EQ(root->child(), x1);
    EXPECT_EQ(x1->parent(), root);
    lib.destroyEntityTree(*root);
    EXPECT_EQ(lib.head(), nullptr);
}

// Activation: the template applied, Activate (which makes the sets list their
// members), then flag 0x800 exactly when it succeeded.
TEST_F(MoeLibrary, ActivationResolvesSetMemberships) {
    MoeEntityLibrary lib;
    MoeEntity* set = lib.createEntity(classId("MoeEntitySet"));
    set->setUid(0x300);
    lib.registerUid(*set);
    MoeEntity* e = make(lib, "e", 0x301);
    e->setMemberships() = {0x999, 0x300, 0x998};
    EXPECT_TRUE(MoeEntityLibrary::activateEntityCB(*e));
    EXPECT_TRUE(e->hasFlag(moe_flag::ExecuteEnabled));
    EXPECT_EQ(e->setMemberships(), std::vector<std::uint32_t>{0x300}) << "unresolved UIDs are dropped";
    EXPECT_EQ(MoeEntitySet::fromEntity(set)->members(), std::vector<std::uint32_t>{0x301});
    // Twice: no second entry.
    e->activate();
    EXPECT_EQ(MoeEntitySet::fromEntity(set)->members(), std::vector<std::uint32_t>{0x301});
}

} // namespace
