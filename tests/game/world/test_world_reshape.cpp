// The level-load reshaping of the World (MA 0x000c7c20 World::FlattenGroup
// and its callers, MA 0x000c8350 World::BuildNoIterationList with MA
// 0x000c6fc0 / 0x000c6f70, MA 0x000c7b50 World::RemoveRedundantEntityCB;
// local/re/maps/gameobj.md 4.5) and the World's construction.
#include "WorldTestSupport.h"
#include "engine/ai/MoeAStar.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/world/GameRandom.h"

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;
using engine::MoeEntity;

namespace {

class WorldReshape : public WorldTest {};

int g_windowsMade = 0;
const char* g_countedClass = "MAWindow";
std::unique_ptr<MoeEntity> makeCountedWindow() {
    ++g_windowsMade;
    return std::make_unique<FakeEntity>(g_countedClass, "counted");
}

} // namespace

// World::Get makes the singleton; World::Destroy deletes it, and with it
// the path solver (0x384984) and the game RNG (0x384980).
TEST_F(WorldReshape, SingletonLifetime) {
    EXPECT_EQ(World::instance(), nullptr);
    World& w = World::get();
    EXPECT_EQ(World::instance(), &w);
    EXPECT_EQ(w.itPlayer(), -1);
    EXPECT_EQ(w.ownership(), 0u);
    engine::MoeAStar::get();
    GameRandom::get();
    World::destroy();
    EXPECT_EQ(World::instance(), nullptr);
    EXPECT_EQ(engine::MoeAStar::instance(), nullptr);
    EXPECT_EQ(GameRandom::instance(), nullptr);
}

// World::World constructs (and destroys at once) one object of every class
// of its list that has a factory.
TEST_F(WorldReshape, ConstructorInstantiatesEachClassOnce) {
    engine::Registry& registry = engine::registry();
    // The first class of the World's list that has no factory yet (the units
    // that port them attach theirs).
    bool counted = false;
    for (const char* name : {"MAWindow", "MAPathDB", "MAEnvState", "MATerrainInfo", "MACameraPan", "MAPatrol",
                             "MAEvent", "MABehavior", "MAAIGroup", "MAEffectCluster"}) {
        if (registry.moeFactory(engine::classId(name)) != nullptr)
            continue;
        g_countedClass = name;
        counted = registry.setFactory(engine::classId(name), &makeCountedWindow);
        if (counted)
            break;
    }
    if (!counted)
        GTEST_SKIP() << "every candidate class has a factory already";
    g_windowsMade = 0;
    World::get();
    EXPECT_EQ(g_windowsMade, 1);
    World::destroy();
    registry.reset();
    registerAll(registry);
}

// Groups dissolve: each group is marked for deletion and its children,
// nested groups' first, are appended to the group's parent in order.
TEST_F(WorldReshape, FlattenGroupsAppendsChildrenToTheParent) {
    engine::MoeEntityLibrary lib;
    FakeTree tree;
    MoeEntity* root = tree.add("MoeEntity", "root", nullptr);
    root->setLibrary(&lib);
    tree.add("MoeEntity", "a", root);
    MoeEntity* g1 = tree.add("MAGroup", "G1", root);
    tree.add("MoeEntity", "e", root);
    tree.add("MoeEntity", "b", g1);
    MoeEntity* g2 = tree.add("MAGroup", "G2", g1);
    tree.add("MoeEntity", "d", g1);
    tree.add("MoeEntity", "c", g2);
    for (MoeEntity* g : {g1, g2})
        g->setLibrary(&lib);
    lib.setRoot(root);
    World::flattenGroups(&lib);
    EXPECT_EQ(childNames(*root), (std::vector<std::string>{"a", "G1", "e", "b", "G2", "d", "c"}));
    EXPECT_TRUE(childNames(*g1).empty());
    EXPECT_TRUE(childNames(*g2).empty());
    EXPECT_TRUE(g1->hasFlag(engine::moe_flag::PendingDelete));
    EXPECT_TRUE(g2->hasFlag(engine::moe_flag::PendingDelete));
    EXPECT_EQ(lib.pendingDeletes().size(), 2u);
    lib.setRoot(nullptr);
}

// The no-iteration list: created under the root ("No Iteration list", a new
// UID), roads, road groups and group sets move under it, other entities stay;
// the walk does not descend into what moved.
TEST_F(WorldReshape, BuildNoIterationListMovesRoadsAndSets) {
    engine::MoeEntityLibrary lib;
    MoeEntity* root = lib.createEntity(engine::classId("MoeEntity"));
    lib.setRoot(root);
    FakeTree tree;
    tree.add("MoeEntity", "plain", root)->setLibrary(&lib);
    MoeEntity* road = tree.add("MARoad", "road", root);
    road->setLibrary(&lib);
    tree.add("MoeEntity", "roadChild", road)->setLibrary(&lib);
    tree.add("MARoadGroup", "roads", root)->setLibrary(&lib);
    tree.add("MoeGroupSet", "sets", root)->setLibrary(&lib);
    tree.add("MoeEntity", "last", root)->setLibrary(&lib);
    World::buildNoIterationList(&lib);
    const auto names = childNames(*root);
    ASSERT_EQ(names.size(), 3u);
    EXPECT_EQ(names[0], "plain");
    EXPECT_EQ(names[1], "last");
    EXPECT_EQ(names[2], "No Iteration list");
    MoeEntity* list = root->child()->sibling()->sibling();
    EXPECT_EQ(childNames(*list), (std::vector<std::string>{"road", "roads", "sets"}));
    EXPECT_EQ(childNames(*road), std::vector<std::string>{"roadChild"});
    EXPECT_GE(list->uid(), engine::MoeEntityLibrary::kFirstUidCounter + 1);
    EXPECT_EQ(lib.findInUidMap(list->uid()), list);
    // The fake entities leave the tree before they are freed.
    for (MoeEntity* c = list->child(); c;) {
        MoeEntity* next = c->sibling();
        c->unlink();
        c = next;
    }
    for (MoeEntity* c = root->child(); c;) {
        MoeEntity* next = c->sibling();
        if (c != list)
            c->unlink();
        c = next;
    }
}

// NoIterationFilter: never into the three holder classes.
TEST_F(WorldReshape, NoIterationFilterSkipsHolders) {
    FakeTree tree;
    for (const char* cls : {"MASeldomIterate", "MAModifierHolder", "MANoIteration"})
        EXPECT_FALSE(World::noIterationFilter(*tree.add(cls, cls, nullptr))) << cls;
}

// RemoveRedundantEntityCB: under a spawner, the references and weapon
// loadouts of its corporal templates go.
TEST_F(WorldReshape, RemoveRedundantEntitiesUnderSpawners) {
    engine::MoeEntityLibrary lib;
    FakeTree tree;
    MoeEntity* root = tree.add("MoeEntity", "root", nullptr);
    MoeEntity* spawner = tree.add("MASpawner", "spawner", root);
    MoeEntity* tpl = tree.add("MACorporal", "template", spawner);
    MoeEntity* ref = tree.add("MoeEntityReference", "ref", tpl);
    MoeEntity* loadout = tree.add("MAWeaponLoadout", "loadout", tpl);
    MoeEntity* other = tree.add("MoeEntity", "other", tpl);
    for (MoeEntity* e : {root, spawner, tpl, ref, loadout, other})
        e->setLibrary(&lib);
    lib.setRoot(root);
    World::removeRedundantEntities(&lib);
    EXPECT_TRUE(ref->hasFlag(engine::moe_flag::PendingDelete));
    EXPECT_TRUE(loadout->hasFlag(engine::moe_flag::PendingDelete));
    EXPECT_FALSE(other->hasFlag(engine::moe_flag::PendingDelete));
    EXPECT_FALSE(tpl->hasFlag(engine::moe_flag::PendingDelete));
    lib.setRoot(nullptr);
    for (MoeEntity* e : {ref, loadout})
        lib.unqueueDelete(*e);
}

// The MP mission table's type test (MA 0x000c7d80).
TEST_F(WorldReshape, MpMissionTableStartsEmpty) {
    World& w = World::get();
    EXPECT_TRUE(w.mpMissions().empty());
    EXPECT_FALSE(w.hasMpMissionOfType(1));
    // Without a file manager nothing loads.
    EXPECT_EQ(w.loadMpMissionTable(), 0);
}

// The error screen returns at once without records or without pads; the
// allowed-mech helpers give 0 without a mission header.
TEST_F(WorldReshape, ScreenHelpersWithoutData) {
    EXPECT_TRUE(World::showEntityInitErrors({}, "t:\\Mission01.txt"));
    World::setInputLayer(nullptr);
    EXPECT_TRUE(World::showEntityInitErrors({EntityInitError{"MAMech", "", 1, 2}}, "t:\\Mission01.txt"));
    EXPECT_EQ(World::firstAllowedMech(0), 0u);
    EXPECT_EQ(World::adjacentAllowedMech(0, true, 0), 0u);
    EXPECT_EQ(World::adjacentAllowedMech(5, false, -1), 0u);
}
