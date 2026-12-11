// Unit G13's AI entities on the retail data (docs/parity/G13-ai-roads.md):
// every AI and waypoint entity of every campaign level loaded from its
// record; and the waypoint routes and AI orders of every campaign level
// after its activation (the "waypoint graph dump"). Reference values come
// from the files themselves. Skips without OPENMA_GAME_DATA.
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/ai/MAAIGroup.h"
#include "game/ai/MAAttack.h"
#include "game/ai/MADefend.h"
#include "game/ai/MAEvent.h"
#include "game/ai/MAFollow.h"
#include "game/ai/MAWaypoint.h"
#include "game/ai/MAWaypointGroup.h"
#include "game/world/MAGame.h"
#include "game/world/WorldTestSupport.h"
#include "game/world/roads/MARoad.h"
#include "moe/ClassRegistry.h"
#include "moe/ClassTables.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/MgfArchive.h"
#include "vfs/StreamIO.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <iostream>
#include <map>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

std::unique_ptr<vfs::FileManager> mount(std::vector<std::string> packages) {
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    auto files = vfs::mountPackages(source, packages, false, &error);
    EXPECT_TRUE(files) << error;
    return files;
}

void forEachEntity(MoeEntity& e, const std::function<void(MoeEntity&)>& f) {
    f(e);
    for (MoeEntity* c = e.child(); c; c = c->sibling())
        forEachEntity(*c, f);
}

class RetailAi : public game::test::WorldTest {
protected:
    void SetUp() override {
        WorldTest::SetUp();
        MARoad::clearDefinitionCache();
    }
    void TearDown() override {
        MARoad::clearDefinitionCache();
        World::setFileManager(nullptr);
        WorldTest::TearDown();
    }
};

} // namespace
// Every MAAIGroup, MAEvent, behaviour, MAWaypointGroup and MAWaypoint record
// of every campaign level loads into its class with the record's values.
TEST_F(RetailAi, EveryCampaignAiEntityLoadsItsRecord) {
    MA_REQUIRE_GAME_DATA();
    const auto archive = ma::test::gameArchive("Common.mgf");
    ASSERT_TRUE(archive);
    std::map<std::string, int> counts;
    engine::MoeEntityLibrary lib;
    const auto u32 = [](const moe::PropertyBag& bag, const char* key, std::uint32_t def) {
        return bag.get(key, Variant::makeUInt32(def)).asUInt32();
    };
    const auto f32 = [](const moe::PropertyBag& bag, const char* key, float def) {
        return bag.get(key, Variant::makeFloat(def)).asFloat();
    };
    for (std::size_t i = 0; i < archive->entries().size(); ++i) {
        const std::string path = archive->entryPath(i);
        if (!str::istartsWith(path, "\\Missions\\") || !str::iendsWith(path, ".wdf"))
            continue;
        SCOPED_TRACE(path);
        const auto stream = moe::readEntityStream(archive->openEntry(archive->entries()[i])->readAll());
        ASSERT_TRUE(stream);
        for (const moe::EntityRecord& record : stream->entities) {
            const moe::ClassInfo* info = moe::findClass(moe::ClassFamily::Moe, record.classId);
            if (info == nullptr)
                continue;
            const std::string name(info->name);
            static const std::vector<std::string> mine = {"MAAIGroup",  "MAEvent",    "MAFollow",
                                                          "MADefend",   "MAAttack",   "MAPatrol",
                                                          "MABehavior", "MAWaypoint", "MAWaypointGroup"};
            if (std::ranges::find(mine, name) == mine.end())
                continue;
            ++counts[name];
            const moe::PropertyBag bag = record.makeBag();
            MoeEntity* e = lib.createEntity(record.classId); // owned by the library
            ASSERT_TRUE(e);
            ASSERT_TRUE(e->isExactly(record.classId)) << name;
            ASSERT_TRUE(e->loadProperties(bag)) << name;
            if (name == "MAEvent") {
                const auto* ev = static_cast<const MAEvent*>(e);
                EXPECT_EQ(ev->triggerId(), u32(bag, "TriggerID", 0));
                EXPECT_EQ(ev->priority(), static_cast<std::int32_t>(u32(bag, "Priority", 0)));
            } else if (name == "MAFollow") {
                const auto* f = static_cast<const MAFollow*>(e);
                EXPECT_EQ(f->followUid(), u32(bag, "FollowUID", 0));
                EXPECT_EQ(f->followRadius(), f32(bag, "FollowRadius", 50.0f));
            } else if (name == "MADefend") {
                const auto* d = static_cast<const MADefend*>(e);
                EXPECT_EQ(d->defendUid(), u32(bag, "DefendUID", 0));
                EXPECT_EQ(d->defendRadius(), f32(bag, "Radius", 100.0f));
            } else if (name == "MAAttack") {
                const auto* a = static_cast<const MAAttack*>(e);
                EXPECT_EQ(a->attackUid(), u32(bag, "AttackUID", 0));
                EXPECT_EQ(a->attackSet(), u32(bag, "AttackSet", 0));
                EXPECT_EQ(a->attackTimeout(), f32(bag, "AttackTimeout", 3.0f));
                EXPECT_EQ(a->attackPlayer(), u32(bag, "AttackPlayer", 0));
            } else if (name == "MAWaypoint") {
                auto* w = static_cast<MAWaypoint*>(e);
                EXPECT_EQ(w->pathNode().m_position, w->position());
                EXPECT_EQ(w->pauseTime(), f32(bag, "WptPauseTime", 0.0f));
                EXPECT_EQ(w->speed(), f32(bag, "WptSpeed", 0.0f));
                EXPECT_EQ(w->jump(), bag.get("Jump", Variant::makeInt32(0)).asInt32() != 0);
            } else if (name == "MAWaypointGroup") {
                const auto* g = static_cast<const MAWaypointGroup*>(e);
                EXPECT_EQ(g->traverseType(), bag.get("TraverseType", Variant::makeInt32(1)).asInt32());
                EXPECT_GE(g->traverseType(), 0);
                EXPECT_LE(g->traverseType(), 4);
            }
        }
    }
    for (const auto& [name, n] : counts)
        std::cout << name << ": " << n << "\n";
    EXPECT_GT(counts["MAAIGroup"], 0);
    EXPECT_GT(counts["MAEvent"], 0);
    EXPECT_GT(counts["MAWaypoint"], 0);
    EXPECT_GT(counts["MAWaypointGroup"], 0);
}

// The waypoint graph of every campaign level that has AI orders, after its
// activation: each group's route starts at its first waypoint and visits
// every waypoint once in order on a Normal route; each AI group with an
// event without a trigger has it active, with its first behaviour.
TEST_F(RetailAi, CampaignWaypointGraphsAndOrders) {
    MA_REQUIRE_GAME_DATA();
    const auto common = ma::test::gameArchive("Common.mgf");
    ASSERT_TRUE(common);
    std::vector<std::string> missions;
    for (std::size_t i = 0; i < common->entries().size(); ++i) {
        const std::string path = common->entryPath(i);
        if (str::istartsWith(path, "\\Missions\\") && str::iendsWith(path, ".wdf"))
            missions.push_back(path);
    }
    ASSERT_FALSE(missions.empty());
    const vfs::GameSource* source = ma::test::gameSource();
    ASSERT_TRUE(source && source->files);
    const std::vector<std::string> packages = vfs::packagePaths(*source->files);
    int levels = 0;
    for (const std::string& mission : missions) {
        SCOPED_TRACE(mission);
        // The level's own archive (D:\MissionNN.mgf) after the boot ones.
        const std::string name = mission.substr(mission.rfind('\\') + 1);
        const std::string archive = "D:\\" + name.substr(0, name.size() - 4) + ".mgf";
        if (std::ranges::none_of(packages, [&](const std::string& p) { return str::iequals(p, archive); }))
            continue;
        World::setFileManager(nullptr);
        World::destroy();
        game_state::reset();
        std::vector<std::string> mounted = vfs::bootPackagePaths();
        mounted.push_back(archive);
        auto files = mount(mounted);
        ASSERT_TRUE(files);
        World::setFileManager(files.get());
        World& world = World::get();
        ASSERT_TRUE(world.mountCoreArchives(files.get()));
        ASSERT_TRUE(world.loadGlobalLibraries());
        MAGame game;
        ASSERT_TRUE(game.loadLevelFile(mission));
        ASSERT_TRUE(game.initLevel());
        MoeEntity* root = game.library()->root();
        ASSERT_NE(root, nullptr);
        int groups = 0;
        int waypoints = 0;
        int aiGroups = 0;
        int withOrders = 0;
        std::map<std::int32_t, int> byType;
        forEachEntity(*root, [&](MoeEntity& e) {
            if (e.isExactly(classId("MAWaypointGroup"))) {
                auto& g = static_cast<MAWaypointGroup&>(e);
                ++groups;
                ++byType[g.traverseType()];
                std::vector<MoeEntity*> children;
                for (MoeEntity* c = g.child(); c; c = c->sibling()) {
                    if (c->isKindOf(classId("MAWaypoint"))) {
                        children.push_back(c);
                        auto* w = static_cast<MAWaypoint*>(c);
                        EXPECT_EQ(w->pathNode().m_position, w->position());
                    }
                }
                waypoints += static_cast<int>(children.size());
                if (g.hasFlag(engine::moe_flag::ExecuteEnabled) && !children.empty()) {
                    EXPECT_EQ(g.currentWaypoint(), children.front());
                    EXPECT_TRUE(g.forward());
                }
                // A Normal route visits the waypoints in order (the group's
                // state is restored afterwards by StartRoute).
                if (g.traverseType() == MAWaypointGroup::Normal && !children.empty()) {
                    std::vector<MoeEntity*> route;
                    ASSERT_TRUE(g.startRoute());
                    route.push_back(g.currentWaypoint());
                    while (g.nextWaypoint())
                        route.push_back(g.currentWaypoint());
                    EXPECT_EQ(route, children);
                    g.startRoute();
                }
            } else if (e.isExactly(classId("MAAIGroup"))) {
                auto& g = static_cast<MAAIGroup&>(e);
                ++aiGroups;
                MoeEntity* initial = nullptr;
                for (MoeEntity* c = g.child(); c; c = c->sibling()) {
                    if (MAEvent* ev = asEvent(c); ev && ev->triggerId() == 0) {
                        initial = ev;
                        break;
                    }
                }
                if (g.hasFlag(engine::moe_flag::ExecuteEnabled) && initial != nullptr) {
                    EXPECT_EQ(g.activeEvent(), initial);
                    EXPECT_EQ(g.behavior(), initial->findChildOfClass(classId("MABehavior")));
                    ++withOrders;
                }
            }
        });
        std::cout << mission << ": " << groups << " waypoint groups (";
        for (const auto& [type, n] : byType)
            std::cout << " type " << type << ": " << n;
        std::cout << " ), " << waypoints << " waypoints, " << aiGroups << " AI groups (" << withOrders
                  << " with initial orders)\n";
        if (groups > 0)
            ++levels;
        EXPECT_TRUE(game.reset());
    }
    EXPECT_GT(levels, 0);
}
