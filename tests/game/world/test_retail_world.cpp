// Unit G02 on the retail data: the global template library, Mission01 loaded
// into the level library by Game::LoadLevelFile and activated by
// Game::InitLevel (MA 0x000ce460, 0x000cccd0), reshaped by PostLoadLevel
// (MA 0x000cbbc0), run for a frame and unloaded (MA 0x000ccec0); and the
// multiplayer mission table (MA 0x000cb830). The classes whose ports have
// not landed stand in as MoeEntity, so the reference is the stream itself:
// the tree after activation is the file's tree (gameobj.md 4.6), every
// entity whose parent activated is active, and the reshaping can only add
// the no-iteration list.
#include "TestData.h"
#include "WorldTestSupport.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "fmt/MissionTables.h"
#include "game/entity/MACorporal.h"
#include "game/world/MAGame.h"
#include "game/world/MAGameState.h"
#include "moe/EntityStream.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"

#include <algorithm>
#include <functional>

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;
using engine::MoeEntity;

namespace {

std::unique_ptr<vfs::FileManager> bootFiles() {
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    auto files = vfs::mountPackages(source, vfs::bootPackagePaths(), false, &error);
    EXPECT_TRUE(files) << error;
    return files;
}

std::vector<std::byte> readFile(vfs::FileManager& files, const char* path) {
    vfs::StreamIO s;
    EXPECT_TRUE(s.open(&files, path, vfs::StreamIO::kRead)) << path;
    std::vector<std::byte> data(s.size());
    EXPECT_EQ(s.read(data), data.size());
    return data;
}

int countTree(const MoeEntity& e) {
    int n = 1;
    for (const MoeEntity* c = e.child(); c; c = c->sibling())
        n += countTree(*c);
    return n;
}

// The entities of the tree the level file holds: all but the weapon
// loadouts (with their weapon groups and barrels) the units make from their
// templates when they activate (units G08, G43), counted in `loadouts`.
int countFileEntities(const MoeEntity& e, int& loadouts) {
    if (e.isKindOf(engine::classId("MAWeaponLoadout"))) {
        loadouts += countTree(e);
        return 0;
    }
    int n = 1;
    for (const MoeEntity* c = e.child(); c; c = c->sibling())
        n += countFileEntities(*c, loadouts);
    return n;
}

class RetailWorld : public WorldTest {
protected:
    void TearDown() override {
        World::setFileManager(nullptr);
        WorldTest::TearDown();
    }
};

} // namespace

TEST_F(RetailWorld, LoadActivateRunAndUnloadMission01) {
    MA_REQUIRE_GAME_DATA();
    auto files = bootFiles();
    ASSERT_TRUE(files);
    World::setFileManager(files.get());
    World& world = World::get();
    ASSERT_TRUE(world.mountCoreArchives(files.get()));
    ASSERT_TRUE(world.loadGlobalLibraries());
    ASSERT_NE(world.globalLibrary(), nullptr);
    ASSERT_NE(world.globalLibrary()->root(), nullptr);
    EXPECT_TRUE(world.globalLibrary()->uidMapLookups());

    const auto data = readFile(*files, "\\Missions\\Mission01.wdf");
    std::string error;
    const auto stream = moe::readEntityStream(data, &error);
    ASSERT_TRUE(stream) << error;

    MAGame game;
    ASSERT_TRUE(game.loadLevelFile("\\Missions\\Mission01.wdf"));
    engine::MoeEntityLibrary* lib = game.library();
    EXPECT_EQ(lib->templateLibrary(), world.globalLibrary());
    MoeEntity* root = lib->root();
    ASSERT_NE(root, nullptr);
    EXPECT_EQ(root->description(), "Root Node");
    EXPECT_EQ(static_cast<std::size_t>(countTree(*root)), stream->entities.size());

    ASSERT_TRUE(game.initLevel());
    EXPECT_FALSE(game_state::activating());
    EXPECT_EQ(game_state::respawnMask(), 0u);
    EXPECT_FALSE(game_state::levelChangeRequested());
    // Activation: an entity is active exactly when Activate succeeded and its
    // parent was active (the filter does not descend below an inactive one).
    int active = 0;
    std::function<void(const MoeEntity&, bool)> check = [&](const MoeEntity& e, bool parentActive) {
        if (!parentActive) {
            EXPECT_FALSE(e.hasFlag(engine::moe_flag::ExecuteEnabled)) << e.description();
        }
        if (e.hasFlag(engine::moe_flag::ExecuteEnabled))
            ++active;
        for (const MoeEntity* c = e.child(); c; c = c->sibling())
            check(*c, e.hasFlag(engine::moe_flag::ExecuteEnabled));
    };
    check(*root, true);
    EXPECT_GT(active, 1);
    EXPECT_TRUE(root->hasFlag(engine::moe_flag::ExecuteEnabled));

    // The reshaping: under the no-iteration list appended to the root move,
    // in pre-order, the group sets (E15's MoeGroupSet), the road groups and
    // pieces (unit G13's MARoadGroup, MARoad) and the static corporals (unit
    // G04's MACorporal, exactly) that are collidable or flagged bit 30; the
    // other classes still stand in.
    const auto movesWhole = [](const MoeEntity& e) {
        return e.isKindOf(engine::classId("MoeGroupSet")) || e.isKindOf(engine::classId("MARoadGroup")) ||
               e.isKindOf(engine::classId("MARoad"));
    };
    std::vector<const MoeEntity*> sets;
    std::function<void(const MoeEntity&)> findSets = [&](const MoeEntity& e) {
        for (const MoeEntity* c = e.child(); c; c = c->sibling()) {
            if (movesWhole(*c))
                sets.push_back(c);
            else
                findSets(*c);
        }
    };
    findSets(*root);
    EXPECT_FALSE(sets.empty());
    EXPECT_TRUE(std::ranges::any_of(
        sets, [](const MoeEntity* e) { return e->isExactly(engine::classId("MARoadGroup")); }));
    std::vector<std::string> expected;
    for (const MoeEntity* c = root->child(); c; c = c->sibling()) {
        if (!movesWhole(*c))
            expected.push_back(c->description());
    }
    expected.push_back("No Iteration list");
    game.postLoadLevel();
    EXPECT_EQ(childNames(*root), expected);
    const MoeEntity* list = root->child();
    while (list->sibling())
        list = list->sibling();
    std::vector<const MoeEntity*> movedSets;
    std::size_t movedCorporals = 0;
    for (const MoeEntity* c = list->child(); c; c = c->sibling()) {
        if (movesWhole(*c)) {
            movedSets.push_back(c);
            continue;
        }
        ASSERT_TRUE(c->isExactly(engine::classId("MACorporal"))) << c->description();
        const auto* corporal = static_cast<const MACorporal*>(c);
        EXPECT_TRUE(corporal->isCollidable() || (corporal->corporalFlags() & 0x40000000u) != 0)
            << c->description();
        ++movedCorporals;
    }
    // The same entities; their order follows the tree after FlattenGroups,
    // not the file's.
    std::ranges::sort(movedSets);
    std::ranges::sort(sets);
    EXPECT_EQ(movedSets, sets);
    EXPECT_GT(movedCorporals, 0u);

    // One frame: Update, then PostUpdate (Execute pass, messages, deletes).
    const std::uint32_t frames = game_state::frameCounter();
    EXPECT_TRUE(game.update(33, 33));
    EXPECT_TRUE(game.postUpdate(33, 33, false, 0));
    EXPECT_EQ(game_state::frameCounter(), frames + 1);

    // A level change (RestartLevel(-1, 0) from PostUpdate): the level is
    // loaded and activated again, without PostLoadLevel's reshaping.
    Game::requestLevelChange("\\Missions\\Mission01.wdf", nullptr);
    EXPECT_TRUE(game_state::levelChangeRequested());
    EXPECT_TRUE(game.postUpdate(33, 66, false, 0));
    EXPECT_FALSE(game_state::levelChangeRequested());
    root = lib->root();
    ASSERT_NE(root, nullptr);
    int loadouts = 0;
    EXPECT_EQ(static_cast<std::size_t>(countFileEntities(*root, loadouts)), stream->entities.size());
    EXPECT_GT(loadouts, 0) << "the units' weapon loadouts, made at activation";
    EXPECT_TRUE(root->hasFlag(engine::moe_flag::ExecuteEnabled));

    // Unload (slot 6): the tree goes, MAGameState with it.
    EXPECT_TRUE(game.reset());
    EXPECT_EQ(lib->root(), nullptr);
    EXPECT_EQ(MAGameState::instance(), nullptr);
}

TEST_F(RetailWorld, MissionHeaderReadsOnlyTheRoot) {
    MA_REQUIRE_GAME_DATA();
    auto files = bootFiles();
    ASSERT_TRUE(files);
    World::setFileManager(files.get());
    MAGame game;
    ASSERT_TRUE(game.loadMissionHeader("\\Missions\\Mission01.wdf"));
    ASSERT_NE(game.headerRoot(), nullptr);
    EXPECT_EQ(game.headerRoot()->description(), "Root Node");
    EXPECT_EQ(game.headerRoot()->child(), nullptr);
    EXPECT_FALSE(engine::MoeEntityLibrary::loadFirstEntityOnly());
}

TEST_F(RetailWorld, MultiplayerMissionTable) {
    MA_REQUIRE_GAME_DATA();
    auto files = bootFiles();
    ASSERT_TRUE(files);
    World& world = World::get();
    ASSERT_TRUE(world.mountCoreArchives(files.get()));
    const auto data = readFile(*files, "Multiplay\\MissionEntryTable.ini");
    const auto rows = fmt::readMissionEntryTable(data);
    ASSERT_TRUE(rows);
    ASSERT_FALSE(rows->empty());
    EXPECT_EQ(world.loadMpMissionTable(), static_cast<int>(rows->size()));
    ASSERT_EQ(world.mpMissions().size(), rows->size());
    for (std::size_t i = 0; i < rows->size(); ++i) {
        EXPECT_EQ(world.mpMissions()[i].path, "\\Multiplay\\" + (*rows)[i].file);
        EXPECT_EQ(world.mpMissions()[i].gameType, (*rows)[i].gameType);
        EXPECT_TRUE(world.hasMpMissionOfType((*rows)[i].gameType));
    }
}
