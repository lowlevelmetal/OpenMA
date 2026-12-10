// The gameplay frame's passes (MA 0x000cc380 Game::UpdateEntityTree, MA
// 0x000cc3f0 Game::Update, MA 0x000cc300 Game::ExecutePassFilter, MA
// 0x000ceb30 Game::PostUpdate; local/re/maps/gameobj.md 5, 6).
#include "WorldTestSupport.h"
#include "engine/moe/MoeMsg.h"
#include "game/world/MAEntityLibrary.h"
#include "game/world/MAGame.h"
#include "game/world/MAGameState.h"

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;
using engine::MoeEntity;

namespace {

class GameFrame : public WorldTest {};

} // namespace

// Game::Game: the pass mask gets 0x3f, the level library is an
// MAEntityLibrary shared with World+0x98, and the Game is published.
TEST_F(GameFrame, ConstructorSetsPassMaskAndLevelLibrary) {
    MAGame game;
    EXPECT_EQ(game_state::passMask() & 0x3fu, 0x3fu);
    EXPECT_EQ(Game::instance(), &game);
    ASSERT_NE(game.library(), nullptr);
    EXPECT_EQ(World::get().levelLibrary(), game.library());
    EXPECT_EQ(static_cast<MAEntityLibrary*>(game.library())->subObjectNodeId(),
              moe::PropertyBag::hashKey("CSubObjectNode"));
    EXPECT_EQ(engine::MoeEntityLibrary::lastConstructed(), game.library());
}

// The Update pass: pre-order, every entity whatever its flags, children only
// below entities with +0x35 set, the next sibling read before the recursion
// (an entity moved during its own Update does not break the walk).
TEST_F(GameFrame, UpdatePassIsPreOrderAndPrunedByUpdatesChildren) {
    MAGame game;
    std::vector<std::string> log;
    FakeTree tree;
    MoeEntity* root = tree.add("MoeEntity", "root", nullptr, &log);
    MoeEntity* a = tree.add("MoeEntity", "a", root, &log);
    tree.add("MoeEntity", "a1", a, &log);
    MoeEntity* b = tree.add("MoeEntity", "b", root, &log);
    tree.add("MoeEntity", "b1", b, &log);
    tree.add("MoeEntity", "c", root, &log);
    b->setUpdatesChildren(false);
    game.updateEntityTree(*root, 33);
    EXPECT_EQ(log, (std::vector<std::string>{"U:root:33", "U:a:33", "U:a1:33", "U:b:33", "U:c:33"}));
}

// ExecutePassFilter: no children without +0x35; with mask bit 2 none below
// roads, road groups, effects, references and weapon loadouts.
TEST_F(GameFrame, ExecutePassFilterPrunesTheListedClasses) {
    MAGame game;
    FakeTree tree;
    MoeEntity* plain = tree.add("MoeEntity", "plain", nullptr);
    EXPECT_TRUE(Game::executePassFilter(*plain));
    plain->setUpdatesChildren(false);
    EXPECT_FALSE(Game::executePassFilter(*plain));
    for (const char* cls : {"MARoad", "MARoadGroup", "MAEffect", "MoeEntityReference", "MAWeaponLoadout"}) {
        MoeEntity* e = tree.add(cls, cls, nullptr);
        EXPECT_FALSE(Game::executePassFilter(*e)) << cls;
    }
    MoeEntity* mech = tree.add("MAMech", "mech", nullptr);
    EXPECT_TRUE(Game::executePassFilter(*mech));
    // Without bit 2 only +0x35 counts.
    const std::uint32_t mask = game_state::passMask();
    game_state::setPassMask(mask & ~Game::kPassFilterClasses);
    MoeEntity* road = tree.add("MARoad", "road", nullptr);
    EXPECT_TRUE(Game::executePassFilter(*road));
    game_state::setPassMask(mask);
}

// Game::Update: false without a level root; otherwise the frame counter
// advances, MAGameState exists and starts its frame, and the Update pass ran.
TEST_F(GameFrame, UpdateRunsThePassAndCountsFrames) {
    MAGame game;
    EXPECT_FALSE(game.update(33, 100));
    std::vector<std::string> log;
    MoeEntity* root = game.library()->createEntity(engine::classId("MoeEntity"));
    game.library()->setRoot(root);
    FakeTree tree;
    tree.add("MoeEntity", "child", root, &log);
    const std::uint32_t frames = game_state::frameCounter();
    EXPECT_TRUE(game.update(33, 100));
    EXPECT_EQ(game_state::frameCounter(), frames + 1);
    EXPECT_EQ(log, std::vector<std::string>{"U:child:33"});
    ASSERT_NE(MAGameState::instance(), nullptr);
    EXPECT_EQ(MAGameState::instance()->collisionSlot(), 0);
    // Bit 4 clear: no Update pass.
    const std::uint32_t mask = game_state::passMask();
    game_state::setPassMask(mask & ~Game::kPassUpdate);
    log.clear();
    EXPECT_TRUE(game.update(33, 133));
    EXPECT_TRUE(log.empty());
    game_state::setPassMask(mask);
    root->setChild(nullptr); // the fake child is not the library's
    delete MAGameState::instance();
}

// Game::PostUpdate: the Execute pass (pre-order, only entities with flag
// 0x800, the filter applied after the callback) and the deferred deletes
// without a pause; while paused neither, but the message queue still runs.
TEST_F(GameFrame, PostUpdateExecutesAndFlushesUnlessPaused) {
    MAGame game;
    std::vector<std::string> log;
    engine::MoeEntityLibrary* lib = game.library();
    MoeEntity* root = lib->createEntity(engine::classId("MoeEntity"));
    lib->setRoot(root);
    root->setExecuteEnabled(true);
    FakeTree tree;
    MoeEntity* active = tree.add("MoeEntity", "active", root, &log);
    active->setExecuteEnabled(true);
    tree.add("MoeEntity", "inactive", root, &log);
    MoeEntity* road = tree.add("MARoad", "road", root, &log);
    road->setExecuteEnabled(true);
    MoeEntity* underRoad = tree.add("MoeEntity", "underRoad", road, &log);
    underRoad->setExecuteEnabled(true);
    MoeEntity* doomed = lib->createEntity(engine::classId("MoeEntity"));
    doomed->attachTo(root, true);
    doomed->setUid(lib->allocateUid());
    lib->registerUid(*doomed); // FlushPendingDeletes resolves UIDs through the map
    doomed->setPendingDelete(true);

    EXPECT_TRUE(game.postUpdate(33, 100, true, 0));
    EXPECT_TRUE(log.empty());
    EXPECT_EQ(lib->pendingDeletes().size(), 1u);

    EXPECT_TRUE(game.postUpdate(33, 100, false, 0));
    // The road executes (the filter runs after the callback) but not below it.
    EXPECT_EQ(log, (std::vector<std::string>{"X:active:33", "X:road:33"}));
    EXPECT_TRUE(lib->pendingDeletes().empty());
    EXPECT_EQ(childNames(*root), (std::vector<std::string>{"active", "inactive", "road"}));
    for (MoeEntity* e : {active, road})
        e->setParent(nullptr);
    root->setChild(nullptr);
}

// The activation pass's pre-hook (MA 0x000cc840): the total is taken once,
// from CountTree on the entity's library (+0x68) read as an entity (its
// newest entity's tree and that entity's later siblings, plus one), not
// from the entity's own tree.
TEST_F(GameFrame, InitProgressPreHookCountsTheLibraryAsTheOriginalDoes) {
    Game game;
    game.beginLevelTransition();
    engine::MoeEntityLibrary lib;
    MoeEntity* a = lib.createEntity(engine::classId("MoeEntity"));
    MoeEntity* b = lib.createEntity(engine::classId("MoeEntity"));
    MoeEntity* c = lib.createEntity(engine::classId("MoeEntity"));
    b->attachTo(a, true);
    c->attachTo(a, true);
    // a's own tree is 3; the newest entity (c) has no children or later
    // sibling: 1 + 1.
    ASSERT_EQ(a->countTree(), 3);
    Game::initProgressPreHook(*a, 0);
    EXPECT_EQ(game.initTotal(), 2);
    // Taken once.
    MoeEntity* d = lib.createEntity(engine::classId("MoeEntity"));
    d->attachTo(c, true);
    Game::initProgressPreHook(*a, 0);
    EXPECT_EQ(game.initTotal(), 2);
    game.endLevelTransition();
}

// The activation pass's progress hooks (slots 11 and 12 of Game): the
// percentage of the entities done, clamped, -1 without a total.
TEST_F(GameFrame, InitProgressPostHookCountsAndClamps) {
    Game game;
    game.beginLevelTransition();
    FakeTree tree;
    MoeEntity* e = tree.add("MoeEntity", "e", nullptr);
    Game::initProgressPostHook(*e, 1);
    EXPECT_EQ(game.initPercent(), -1); // no total yet
    EXPECT_EQ(game.initDone(), 0);
    game.endLevelTransition();
}
