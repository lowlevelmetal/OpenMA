// Unit G05 on the retail data: every 'Mech template of the global library
// loads its attributes (MA 0x000f8f20 MAMech::LoadProperties) to values in
// range, and Mission01's mechs run game frames through MA 0x000f3990
// MAMech::Update keeping their state finite. The references are read from
// the data itself (no executable-derived values).
#include "TestData.h"
#include "engine/gogui/GoGuiManager.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/app/AppTestSupport.h"
#include "game/mech/MAMech.h"
#include "game/mech/MechArmor.h"
#include "game/world/WorldTestSupport.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"

#include <cmath>
#include <functional>
#include <vector>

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

std::vector<MAMech*> mechsUnder(MoeEntity& root) {
    std::vector<MAMech*> out;
    std::function<void(MoeEntity&)> walk = [&](MoeEntity& e) {
        if (MAMech* m = asMech(&e))
            out.push_back(m);
        for (MoeEntity* c = e.child(); c; c = c->sibling())
            walk(*c);
    };
    walk(root);
    return out;
}

class RetailMech : public WorldTest {
protected:
    void TearDown() override {
        World::setFileManager(nullptr);
        WorldTest::TearDown();
    }
};

class RetailMechSession : public AppTest {
protected:
    void TearDown() override {
        World::setFileManager(nullptr);
        AppTest::TearDown();
    }
};

} // namespace

TEST_F(RetailMech, TemplatesLoadTheirAttributes) {
    MA_REQUIRE_GAME_DATA();
    auto files = bootFiles();
    ASSERT_TRUE(files);
    World::setFileManager(files.get());
    World& world = World::get();
    ASSERT_TRUE(world.mountCoreArchives(files.get()));
    ASSERT_TRUE(world.loadGlobalLibraries());
    ASSERT_NE(world.globalLibrary()->root(), nullptr);
    const std::vector<MAMech*> mechs = mechsUnder(*world.globalLibrary()->root());
    ASSERT_FALSE(mechs.empty()) << "the global library holds the 'Mech templates";
    for (const MAMech* m : mechs) {
        SCOPED_TRACE(m->description());
        EXPECT_GE(m->mechType(), 0);
        EXPECT_GE(m->jumpDuration(), 0.0f) << "some 'Mechs have no jets";
        EXPECT_GT(m->turnRate(), 0.0f);
        EXPECT_GE(m->heat(), 0.0f);
        const MechArmor* armor = m->armor();
        ASSERT_NE(armor, nullptr);
        for (int location = 0; location < 6; ++location) {
            EXPECT_GE(armor->maxHitPoints(location), 0) << location;
            EXPECT_LE(armor->hitPoints(location), armor->maxHitPoints(location)) << location;
        }
        for (int i = 0; i < kMechAnimCount; ++i)
            EXPECT_TRUE(std::isfinite(m->animNaturalSpeed(i))) << i;
    }
}

// Mission01 through App::LoadLevel (MA 0x00015190) and a second of game
// frames (GameSession::Frame): every mech with a body runs MAMech::Update
// and keeps a finite position, heat at or above 0 and the jets' charge
// within their duration.
TEST_F(RetailMechSession, Mission01MechsActivateAndRun) {
    MA_REQUIRE_GAME_DATA();
    auto files = bootFiles();
    ASSERT_TRUE(files);
    World::setFileManager(files.get());
    World& world = World::get();
    ASSERT_TRUE(world.initFileCache(nullptr));
    ASSERT_TRUE(world.mountCoreArchives(files.get()));
    ASSERT_TRUE(world.loadGlobalLibraries());
    App app;
    app.setMenus(std::make_unique<engine::GoGuiManager>());
    ASSERT_TRUE(app.game()->loadLevelFile("\\Missions\\Mission01.wdf"));
    EXPECT_TRUE(app.loadLevel());
    MoeEntity* root = app.game()->library()->root();
    ASSERT_NE(root, nullptr);
    const std::vector<MAMech*> mechs = mechsUnder(*root);
    ASSERT_FALSE(mechs.empty()) << "Mission01 places mechs";
    // The player's 'Mech (under its MAPlayer) is spawned from the profile's
    // loadout by the front end (units G03/G33, pending); the placeholder
    // stands in for it here and is activated as the level's activation would
    // (MAEntity::ActivateCB over its tree).
    for (MAMech* m : mechs) {
        if (m->parent() != nullptr && m->parent()->isExactly(engine::classId("MAPlayer")) &&
            !m->hasFlag(engine::moe_flag::ExecuteEnabled))
            engine::traversePreOrder(*m, &MAEntity::activateCB);
    }
    // Activation makes the body before the model (MACorporal::Activate); the
    // models themselves come from the resource cache, which does not make
    // them in this harness yet, so a mech may stop there (inactive).
    int bodies = 0;
    for (const MAMech* m : mechs) {
        if (m->physicsBody() == nullptr)
            continue;
        ++bodies;
        if (m->hasFlag(engine::moe_flag::ExecuteEnabled)) {
            SCOPED_TRACE(m->description());
            EXPECT_EQ(m->fuel(), m->jumpDuration()) << "Activate fills the jets";
        }
    }
    EXPECT_GT(bodies, 0) << "the player's 'Mech";
    app.setPhase(App::Phase::Session);
    double t = 100.0;
    for (int i = 0; i < 30; ++i, t += 1001.0 / 30000.0)
        app.gameFrame(t, false);
    for (const MAMech* m : mechsUnder(*root)) {
        if (m->physicsBody() == nullptr)
            continue;
        SCOPED_TRACE(m->description());
        const Vec3& p = m->physicsBody()->state().position;
        EXPECT_TRUE(std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z));
        EXPECT_GE(m->heat(), 0.0f);
        EXPECT_LE(m->fuel(), m->jumpDuration());
    }
    EXPECT_TRUE(app.game()->reset());
}
