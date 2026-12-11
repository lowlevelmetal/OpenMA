// Unit G25 on the retail data (docs/parity/G25-subobj-modifiers-c.md): every
// .mtb modifier tree of every archive on the disc loaded through the Moe
// runtime, the records of G25's seven classes made as their classes with the
// fields their loaders read; then Mission01's corporals given their trees,
// G25's sub-modifiers targeting their corporal, activated and run for a few
// game frames. Skips without OPENMA_GAME_DATA.
#include "SubObjTestSupport.h"
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeSystem.h"
#include "game/subobj/MAModSubObjectBlend.h"
#include "game/subobj/MAModSubObjectKillEntity.h"
#include "game/subobj/MAModSubObjectPosition.h"
#include "game/subobj/MAModSubObjectScale.h"
#include "game/subobj/MAModSubObjectState.h"
#include "game/subobj/MAModSubObjectTerrainHit.h"
#include "game/subobj/MAModSubObjectTreeRustle.h"
#include "moe/ClassRegistry.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/MgfArchive.h"
#include "vfs/StreamIO.h"
#include "vfs/Vfs.h"

#include <iostream>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::game;
using moe::Variant;

namespace {

const std::set<std::string> kG25Classes = {"MAModSubObjectTreeRustle", "MAModSubObjectTerrainHit",
                                           "MAModSubObjectPosition",   "MAModSubObjectKillEntity",
                                           "MAModSubObjectBlend",      "MAModSubObjectState",
                                           "MAModSubObjectScale"};

std::string className(std::uint32_t id) {
    const moe::ClassInfo* info = moe::findClass(moe::ClassFamily::Moe, id);
    return info ? std::string(info->name) : std::string();
}

std::string cString(const std::string& s) {
    return s.substr(0, s.find('\0'));
}

std::vector<MoeEntity*> listOf(const MoeEntityLibrary& library) {
    std::vector<MoeEntity*> out;
    for (MoeEntity* e = library.head(); e; e = e->next())
        out.push_back(e);
    return out;
}

void expectVec3(const Vec3& got, const Vec3& want, const char* what) {
    EXPECT_EQ(got.x, want.x) << what;
    EXPECT_EQ(got.y, want.y) << what;
    EXPECT_EQ(got.z, want.z) << what;
}

// The fields a record gives a modifier of G25's classes, as the loaders
// (MA 0x00158e30, 0x00159e80, 0x0015ae60, 0x0015b9d0, 0x0015cc40,
// 0x0015dd10, 0x0015f020, then 0x00122fe0, 0x00214bb0, 0x00213f30) read
// them, compared with the entity. The defaults are the constructors'.
void checkFields(const MoeEntity& e, const std::string& cls, const moe::PropertyBag& bag) {
    const auto u32 = [&](const char* key, std::uint32_t def) {
        return bag.get(key, Variant::makeUInt32(def)).asUInt32();
    };
    const auto i32 = [&](const char* key, std::int32_t def) {
        return bag.get(key, Variant::makeInt32(def)).asInt32();
    };
    const auto f32 = [&](const char* key, float def) {
        return bag.get(key, Variant::makeFloat(def)).asFloat();
    };
    const auto vec = [&](const char* key, const Vec3& def) {
        return bag.get(key, Variant::makeVec3(def)).asVec3();
    };
    const auto& sub = static_cast<const MAModSubObject&>(e);
    EXPECT_EQ(sub.subObjectName(), cString(bag.get("SubObjectName", Variant::makeString("")).asString()));
    EXPECT_EQ(sub.minDamagePercent(), i32("MinDamagePercent", 0));
    EXPECT_EQ(sub.maxDamagePercent(), i32("MaxDamagePercent", 100));
    EXPECT_EQ(sub.duration(), u32("Duration", 0));
    // The classes whose delay key moves into the schedule.
    const auto expectSchedule = [&](std::uint32_t delay) {
        EXPECT_EQ(sub.startTime(), delay != 0 ? delay : u32("StartTime", 0)) << cls;
        EXPECT_EQ(sub.timingFlags(), u32("TimingFlags", 0) | (delay != 0 ? 1u : 0u)) << cls;
    };

    if (cls == "MAModSubObjectTreeRustle") {
        const auto& m = static_cast<const MAModSubObjectTreeRustle&>(e);
        EXPECT_EQ(m.rustleFrequency(), f32("RustleFrequency", 2.5f));
        EXPECT_EQ(m.rustleStiffness(), f32("RustleStiffness", 40.0f));
        EXPECT_EQ(m.rustleScale().x, f32("RustleScaleX", 4.0f));
        EXPECT_EQ(m.rustleScale().y, f32("RustleScaleY", 0.1f));
        EXPECT_EQ(m.rustleScale().z, f32("RustleScaleZ", 4.0f));
        EXPECT_EQ(m.rampDistance(), f32("RampDistance", 3.0f));
        EXPECT_EQ(m.minBrightness(), f32("MinBrightness", 77.0f));
        EXPECT_EQ(m.maxBrightness(), f32("MaxBrightness", 128.0f));
    } else if (cls == "MAModSubObjectTerrainHit") {
        const auto& m = static_cast<const MAModSubObjectTerrainHit&>(e);
        const std::string file = cString(bag.get("EffectFile", Variant::makeString("")).asString());
        EXPECT_EQ(m.effectFile(), file);
        EXPECT_EQ(m.triggerHeight(), bag.get("TriggerHeight", Variant::makeString(file)).asFloat());
        EXPECT_EQ(m.effectResetTime(), u32("EffectResetTime", 300));
        EXPECT_EQ(m.rainOnly(), i32("RainOnly", 0) != 0);
    } else if (cls == "MAModSubObjectPosition") {
        const auto& m = static_cast<const MAModSubObjectPosition&>(e);
        expectVec3(m.offset(), vec("Position", Vec3{}), "Position");
        expectVec3(m.originalPosition(), vec("OriginalPosition", Vec3{}), "OriginalPosition");
        expectVec3(m.randMin(), vec("RandMin", Vec3{}), "RandMin");
        expectVec3(m.randMax(), vec("RandMax", Vec3{}), "RandMax");
        EXPECT_EQ(m.loop(), i32("Loop", 0) != 0);
        EXPECT_EQ(m.played(), i32("Played", 0) != 0);
        EXPECT_EQ(m.delay(), u32("Delay", 0));
        expectSchedule(m.delay());
    } else if (cls == "MAModSubObjectKillEntity") {
        const auto& m = static_cast<const MAModSubObjectKillEntity&>(e);
        EXPECT_EQ(m.killBranchOnly(), i32("KillBranchOnly", 0) != 0);
        EXPECT_EQ(m.delay(), u32("Delay", 0));
        expectSchedule(m.delay());
    } else if (cls == "MAModSubObjectBlend") {
        const auto& m = static_cast<const MAModSubObjectBlend&>(e);
        EXPECT_EQ(m.maxAlpha(), f32("MaxAlphaLevel", 1.0f));
        EXPECT_EQ(m.minAlpha(), f32("MinAlphaLevel", 0.0f));
        EXPECT_EQ(m.alphaDelta(), f32("AlphaLevelDelta", 0.0f));
        EXPECT_EQ(m.curAlpha(), f32("CurAlphaLevel", 1.0f));
        EXPECT_EQ(m.curSign(), f32("CurSign", 1.0f));
        EXPECT_EQ(m.randomModifier(), f32("RandomModifier", 0.0f));
        EXPECT_EQ(m.origAlpha(), f32("OrigAlpha", 1.0f));
        EXPECT_EQ(m.getOrigAlpha(), i32("GetOrigAlpha", 1) != 0);
        EXPECT_EQ(m.pingPong(), i32("PingPong", 0) != 0);
        EXPECT_EQ(m.loop(), i32("Loop", 0) != 0);
        EXPECT_EQ(m.useRandom(), i32("UseRandomModifier", 0) != 0);
        EXPECT_EQ(m.additive(), i32("Additive", 0) != 0);
        EXPECT_EQ(m.startDelay(), u32("StartDelay", 0));
        expectSchedule(m.startDelay());
    } else if (cls == "MAModSubObjectState") {
        const auto& m = static_cast<const MAModSubObjectState&>(e);
        EXPECT_EQ(m.subObjState(), u32("SubObjState", 0));
    } else if (cls == "MAModSubObjectScale") {
        const auto& m = static_cast<const MAModSubObjectScale&>(e);
        expectVec3(m.minScale(), vec("MinScale", Vec3{1.0f, 1.0f, 1.0f}), "MinScale");
        expectVec3(m.maxScale(), vec("MaxScale", Vec3{1.0f, 1.0f, 1.0f}), "MaxScale");
        expectVec3(m.scaleDelta(), vec("ScaleDelta", Vec3{}), "ScaleDelta");
        expectVec3(m.curSign(), vec("CurSign", Vec3{1.0f, 1.0f, 1.0f}), "CurSign");
        expectVec3(m.randomModifier(), vec("RandomModifier", Vec3{}), "RandomModifier");
        EXPECT_EQ(m.pingPong(), i32("PingPong", 0) != 0);
        EXPECT_EQ(m.loop(), i32("Loop", 0) != 0);
        EXPECT_EQ(m.useRandom(), i32("UseRandomModifier", 0) != 0);
        EXPECT_EQ(m.delay(), u32("Delay", 0));
        expectSchedule(m.delay());
    }
}

} // namespace

// Every .mtb file of every archive on the disc: the records of G25's classes
// become entities of those classes (no stand-ins), with the fields their
// loaders read. Mission01's counts are the census of the shipped trees
// (local/re/port/units.json, subobj.md 1).
TEST(RetailG25, EveryModifierTreeLoadsG25sClasses) {
    MA_REQUIRE_GAME_DATA();
    game::test::registerUnits();
    std::vector<std::string> archives;
    for (const vfs::EntryInfo& entry : ma::test::gameData()->listFiles()) {
        if (!entry.isDirectory && str::iendsWith(entry.path, ".mgf"))
            archives.push_back(entry.path);
    }
    ASSERT_FALSE(archives.empty());
    std::map<std::string, int> perClass;
    std::map<std::string, int> mission01;
    int files = 0;
    for (const std::string& name : archives) {
        const auto archive = ma::test::gameArchive(name);
        ASSERT_TRUE(archive) << name;
        const bool isMission01 = str::iendsWith(name, "Mission01.mgf");
        for (std::size_t i = 0; i < archive->entries().size(); ++i) {
            const std::string path = archive->entryPath(i);
            if (!str::iendsWith(path, ".mtb"))
                continue;
            SCOPED_TRACE(name + ": " + path);
            const auto file = archive->openEntry(archive->entries()[i]);
            ASSERT_TRUE(file);
            const std::vector<std::byte> data = file->readAll();
            std::string error;
            const auto stream = moe::readEntityStream(data, &error);
            ASSERT_TRUE(stream) << error;
            ++files;
            MoeEntityLibrary lib;
            ASSERT_TRUE(lib.instantiate(*stream));
            const auto entities = listOf(lib);
            ASSERT_EQ(entities.size(), stream->entities.size());
            for (std::size_t r = 0; r < entities.size(); ++r) {
                const std::string cls = className(stream->entities[r].classId);
                if (!kG25Classes.contains(cls))
                    continue;
                ++perClass[cls];
                if (isMission01)
                    ++mission01[cls];
                const MoeEntity* e = entities[r];
                ASSERT_TRUE(e->isExactly(classId(cls))) << cls;
                EXPECT_EQ(e->standInFor(), 0u) << cls;
                checkFields(*e, cls, stream->entities[r].makeBag());
            }
        }
    }
    EXPECT_GT(files, 0);
    for (const std::string& cls : kG25Classes)
        EXPECT_GT(perClass[cls], 0) << cls << " is in the shipped trees";
    // Every archive's copy counted, as the census does.
    EXPECT_EQ(perClass["MAModSubObjectBlend"], 1574);
    EXPECT_EQ(perClass["MAModSubObjectKillEntity"], 8463);
    EXPECT_EQ(perClass["MAModSubObjectPosition"], 3);
    EXPECT_EQ(perClass["MAModSubObjectScale"], 6750);
    EXPECT_EQ(perClass["MAModSubObjectState"], 11209);
    EXPECT_EQ(perClass["MAModSubObjectTerrainHit"], 2836);
    EXPECT_EQ(perClass["MAModSubObjectTreeRustle"], 15);
    EXPECT_EQ(mission01["MAModSubObjectBlend"], 45);
    EXPECT_EQ(mission01["MAModSubObjectKillEntity"], 80);
    EXPECT_EQ(mission01["MAModSubObjectScale"], 57);
    EXPECT_EQ(mission01["MAModSubObjectState"], 58);
    EXPECT_EQ(mission01["MAModSubObjectTerrainHit"], 8);
    EXPECT_EQ(mission01["MAModSubObjectTreeRustle"], 1);
    EXPECT_EQ(mission01.count("MAModSubObjectPosition"), 0u);
    std::cout << "  " << files << " .mtb files in " << archives.size() << " archives:\n";
    for (const auto& [cls, n] : perClass)
        std::cout << "    " << cls << ": " << n << " (Mission01 " << mission01[cls] << ")\n";
}

// Mission01's corporals with their trees attached as the last child, G25's
// sub-modifiers targeting their corporal (World::AttachModifierTree's
// SetTarget, unit G02), activated (slot 9) and run through three game frames
// of the Update pass (slot 7). The corporals' models are not loaded here, so
// no modifier binds a node: the gate and the updates run on their
// node-less paths without deleting anything.
TEST(RetailG25, Mission01CorporalsRunTheirG25Modifiers) {
    MA_REQUIRE_GAME_DATA();
    game::test::registerUnits();
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    std::vector<std::string> packages = vfs::bootPackagePaths();
    packages.push_back("D:\\Mission01.mgf");
    const auto files = vfs::mountPackages(source, packages, false, &error);
    ASSERT_TRUE(files) << error;

    MoeSystem global;
    ASSERT_TRUE(global.createLibrary());
    global.setFileManager(files.get());
    ASSERT_TRUE(global.loadRoot("\\Templates\\GlobalEntities.wdf"));
    MoeSystem level;
    ASSERT_TRUE(level.createLibrary());
    level.setFileManager(files.get());
    MoeEntityLibrary& lib = *level.library();
    lib.setTemplateLibrary(global.library());
    ASSERT_TRUE(level.loadRoot("\\Missions\\Mission01.wdf"));

    vfs::StreamIO s;
    ASSERT_TRUE(s.open(files.get(), "\\Missions\\Mission01.wdf", vfs::StreamIO::kRead));
    std::vector<std::byte> data(s.size());
    ASSERT_EQ(s.read(data), data.size());
    const auto stream = moe::readEntityStream(data, &error);
    ASSERT_TRUE(stream) << error;
    std::map<std::uint32_t, std::string> mtbByFileUid;
    for (const auto& record : stream->entities) {
        const moe::PropertyBag bag = record.makeBag();
        const std::string mtb = cString(bag.get("CorporalMTB", Variant::makeString("")).asString());
        if (!mtb.empty())
            mtbByFileUid[bag.get("UID", Variant::makeInt32(0)).asUInt32()] = mtb;
    }

    std::map<std::string, int> perClass;
    std::vector<MAModSubObject*> modifiers;
    for (MoeEntity* corporal : listOf(lib)) {
        const auto it = mtbByFileUid.find(corporal->fileUid());
        if (it == mtbByFileUid.end() || !files->exists(it->second))
            continue;
        SCOPED_TRACE(it->second);
        MoeEntity* tree = lib.load(files.get(), it->second, false);
        ASSERT_TRUE(tree);
        tree->attachTo(corporal, true);
        traversePreOrder(*tree, [&](MoeEntity& e) {
            const std::string cls = className(e.classInfo()->id);
            if (kG25Classes.contains(cls)) {
                auto& sub = static_cast<MAModSubObject&>(e);
                sub.setTarget(corporal);
                modifiers.push_back(&sub);
                ++perClass[cls];
            }
            return true;
        });
    }
    ASSERT_FALSE(modifiers.empty());

    gameTimer().reset(100.0);
    for (MAModSubObject* sub : modifiers)
        (void)sub->activate(); // TerrainHit's needs its effect from the World's cache
    for (int frame = 0; frame < 3; ++frame) {
        gameTimer().step(0.033, 1.0 + frame);
        for (MAModSubObject* sub : modifiers)
            sub->update(33);
    }
    for (MAModSubObject* sub : modifiers)
        EXPECT_EQ(sub->boundNode(), nullptr);
    EXPECT_TRUE(lib.pendingDeletes().empty()) << "without nodes nothing is killed";
    std::cout << "  " << modifiers.size() << " sub-modifiers of unit G25 on Mission01's corporals:\n";
    for (const auto& [cls, n] : perClass)
        std::cout << "    " << cls << ": " << n << "\n";
}
