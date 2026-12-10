// Unit G28 on the retail data (docs/parity/G28-triggers.md): Mission01 loaded
// into the level library (Game::LoadLevelFile, unit G02), every entity whose
// record is of a trigger class made as that class with the fields its record
// holds (the loaders MA 0x00176340, 0x001755d0, 0x00102c70, 0x001723c0,
// 0x00172f50, 0x001747f0, 0x001713b0, 0x00170550, 0x00171a80), then the
// level activated and run for a while of game time: every timer that fired
// had run its duration, and none fired while idle. The reference is the
// stream itself. Skips without OPENMA_GAME_DATA.
#include "TestData.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/mission/triggers/MATrigger.h"
#include "game/mission/triggers/MATriggerDestroyed.h"
#include "game/mission/triggers/MATriggerRadius.h"
#include "game/mission/triggers/MATriggerTimer.h"
#include "game/world/Game.h"
#include "game/world/MAGame.h"
#include "game/world/World.h"
#include "moe/ClassRegistry.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"

#include <gtest/gtest.h>

#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::MoeEntity;
using moe::Variant;

namespace {

const std::set<std::string> kG28Classes = {"MATrigger",
                                           "MATriggerPoint",
                                           "MATriggerTimer",
                                           "MATriggerStatCompare",
                                           "MATriggerNationRadius",
                                           "MATriggerGameTime",
                                           "MATriggerHeight",
                                           "MATriggerDestroyed",
                                           "MATriggerRadius"};

std::string className(std::uint32_t id) {
    const moe::ClassInfo* info = moe::findClass(moe::ClassFamily::Moe, id);
    return info ? std::string(info->name) : std::string();
}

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

// The fields a record gives a trigger, as the loaders read them, compared
// with the entity.
void checkFields(const MoeEntity& e, const std::string& cls, const moe::PropertyBag& bag) {
    const auto i32 = [&](const char* key, std::int32_t def) {
        return bag.get(key, Variant::makeInt32(def)).asInt32();
    };
    const auto u32 = [&](const char* key, std::uint32_t def) {
        return bag.get(key, Variant::makeUInt32(def)).asUInt32();
    };
    const auto f32 = [&](const char* key, float def) {
        return bag.get(key, Variant::makeFloat(def)).asFloat();
    };
    const auto& t = static_cast<const MATrigger&>(e);
    EXPECT_EQ(t.fired(), i32("TriggerFired", 0) != 0) << e.description();
    EXPECT_EQ(t.autoReset(), i32("TriggerAutoReset", 0) != 0) << e.description();
    EXPECT_EQ(t.enabled(), i32("TriggerEnabled", 1) != 0) << e.description();
    EXPECT_EQ(t.missionVariable(), i32("MissionVariable", -1)) << e.description();
    EXPECT_EQ(t.variableState(), i32("VariableState", 0) != 0) << e.description();
    EXPECT_FALSE(t.updatesChildren()) << e.description();
    if (cls == "MATriggerTimer") {
        const auto& timer = static_cast<const MATriggerTimer&>(e);
        EXPECT_EQ(timer.duration(), f32("TrgTimerDuration", 2.5f)) << e.description();
        EXPECT_EQ(timer.displayOnHud(), i32("TrgTimerDisplayOnHUD", 0) != 0) << e.description();
    } else if (cls == "MATriggerDestroyed") {
        const auto& d = static_cast<const MATriggerDestroyed&>(e);
        EXPECT_EQ(d.combineMethod(), i32("CombineMethod", 1)) << e.description();
        EXPECT_EQ(d.destroySet(), u32("DestroySet", 0)) << e.description();
        EXPECT_EQ(d.damageLevel(), u32("DamageLevel", 0)) << e.description();
    } else if (cls == "MATriggerRadius") {
        const auto& r = static_cast<const MATriggerRadius&>(e);
        EXPECT_EQ(r.radius(), f32("EncounterRadius", 50.0f)) << e.description();
        EXPECT_EQ(r.combineMethod(), i32("CombineMethod", 1)) << e.description();
        EXPECT_EQ(r.radiusSet(), u32("RadiusSet", 0)) << e.description();
        EXPECT_EQ(r.inRadiusCheck(), i32("InRadiusCheck", 1)) << e.description();
        EXPECT_EQ(r.nationCompare(), i32("NationCompare", -1)) << e.description();
        EXPECT_EQ(r.radiusEntity(), u32("RadiusEntity", 0)) << e.description();
        EXPECT_EQ(r.point(), bag.get("TriggerPoint", Variant::makeVec3(Vec3{})).asVec3()) << e.description();
        // MA 0x00175150 leaves the point unset; every record gives it, so the
        // port's origin default is never seen.
        EXPECT_NE(bag.find(moe::PropertyBag::hashKey("TriggerPoint")), nullptr) << e.description();
    }
}

class RetailTriggers : public ::testing::Test {
protected:
    void SetUp() override {
        registerAll(engine::registry());
        World::destroy();
        game_state::reset();
        engine::gameTimer().reset(0.0);
    }
    void TearDown() override {
        engine::MoeMsgQueue::get().clear();
        World::setFileManager(nullptr);
        World::destroy();
        game_state::reset();
        engine::gameTimer().reset(0.0);
        MATriggerTimer::setHudTimeLeft(MATriggerTimer::kNoHudTime);
    }
};

} // namespace

TEST_F(RetailTriggers, Mission01TriggersLoadAndRun) {
    MA_REQUIRE_GAME_DATA();
    auto files = bootFiles();
    ASSERT_TRUE(files);
    World::setFileManager(files.get());
    World& world = World::get();
    ASSERT_TRUE(world.mountCoreArchives(files.get()));
    ASSERT_TRUE(world.loadGlobalLibraries());

    const auto data = readFile(*files, "\\Missions\\Mission01.wdf");
    std::string error;
    const auto stream = moe::readEntityStream(data, &error);
    ASSERT_TRUE(stream) << error;
    struct Record {
        std::string cls;
        moe::PropertyBag bag;
    };
    std::map<std::uint32_t, Record> records; // by stream UID
    std::map<std::string, int> recordCounts;
    for (const moe::EntityRecord& r : stream->entities) {
        std::string cls = className(r.classId);
        if (!kG28Classes.contains(cls))
            continue;
        moe::PropertyBag bag = r.makeBag();
        ++recordCounts[cls];
        const std::uint32_t uid = bag.get("UID", Variant::makeInt32(0)).asUInt32();
        records.emplace(uid, Record{std::move(cls), std::move(bag)});
    }
    ASSERT_FALSE(records.empty());
    EXPECT_GT(recordCounts["MATriggerTimer"], 0);
    EXPECT_GT(recordCounts["MATriggerRadius"], 0);
    EXPECT_GT(recordCounts["MATriggerDestroyed"], 0);

    MAGame game;
    ASSERT_TRUE(game.loadLevelFile("\\Missions\\Mission01.wdf"));
    engine::MoeEntityLibrary* lib = game.library();
    ASSERT_NE(lib->root(), nullptr);
    std::vector<MoeEntity*> tree;
    engine::traversePreOrder(*lib->root(), [&](MoeEntity& e) {
        tree.push_back(&e);
        return true;
    });
    std::map<std::string, int> entityCounts;
    std::vector<MATrigger*> triggers;
    for (MoeEntity* e : tree) {
        const auto it = records.find(e->fileUid());
        if (it == records.end())
            continue;
        ASSERT_TRUE(e->isExactly(engine::classId(it->second.cls))) << e->description();
        MATrigger* t = asTrigger(e);
        ASSERT_NE(t, nullptr) << e->description();
        ++entityCounts[it->second.cls];
        checkFields(*e, it->second.cls, it->second.bag);
        triggers.push_back(t);
    }
    EXPECT_EQ(entityCounts, recordCounts);

    // Activated and run: a frame every two seconds of game time for ten
    // minutes. Nothing enables a trigger yet (MAActionAI, unit G29, is
    // pending), so one disabled at the start stays as it was; a timer that
    // fired had run its duration.
    ASSERT_TRUE(game.initLevel());
    std::map<const MATrigger*, bool> firedBefore;
    for (const MATrigger* t : triggers)
        firedBefore[t] = t->fired();
    std::uint32_t timeMs = 0;
    for (int frame = 0; frame < 300; ++frame) {
        timeMs += 2000;
        engine::gameTimer().reset(timeMs / 1000.0);
        EXPECT_TRUE(game.update(2000, timeMs));
        EXPECT_TRUE(game.postUpdate(2000, timeMs, false, 0));
    }
    const double now = engine::gameTimer().gameTime();
    int fired = 0;
    for (const MATrigger* t : triggers) {
        if (!t->enabled()) {
            EXPECT_EQ(t->fired(), firedBefore[t]) << t->description();
        }
        if (t->fired() && !firedBefore[t])
            ++fired;
        if (!t->isExactly(engine::classId("MATriggerTimer")) || !t->fired() || firedBefore[t])
            continue;
        const auto* timer = static_cast<const MATriggerTimer*>(t);
        EXPECT_LE(static_cast<double>(timer->duration()) * 60.0, now - timer->startTime())
            << t->description();
    }
    std::cout << "[ info ] Mission01: " << triggers.size() << " triggers, " << fired << " fired in " << now
              << " s of game time\n";
}
