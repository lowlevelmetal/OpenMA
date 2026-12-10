// Unit G27 on the retail data (docs/parity/G27-mission.md): the root of
// every level file of Common.mgf loaded as an MARoot (MA 0x001007c0) and
// compared with its record, the mission state it fills, and a dump of
// Mission01's objectives; then every .mtb modifier tree of Mission01.mgf
// flattened into the ResourceCache (MA 0x000fd190, 0x000fd0e0) and cloned
// out of it (MA 0x000fd290). The reference values are read from the records
// themselves. Skips without OPENMA_GAME_DATA.
#include "TestData.h"
#include "engine/core/ResourceCache.h"
#include "core/StringUtil.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoeSubObject.h"
#include "game/mission/MARoot.h"
#include "game/mission/MissionState.h"
#include "game/mission/ResourceCache.h"
#include "game/world/MAEntityLibrary.h"
#include "game/world/WorldTestSupport.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/MgfArchive.h"

#include <format>
#include <iostream>
#include <set>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

std::string cString(const std::string& s) {
    return s.substr(0, s.find('\0'));
}

// The record of the stream's root (the header's root UID).
const moe::EntityRecord* rootRecord(const moe::EntityStream& stream) {
    for (const moe::EntityRecord& r : stream.entities) {
        if (r.makeBag().get("UID", Variant::makeUInt32(0)).asUInt32() == stream.header.rootUid)
            return &r;
    }
    return nullptr;
}

class RetailMission : public game::test::WorldTest {
protected:
    void SetUp() override {
        WorldTest::SetUp();
        MissionState::get().reset();
    }
    void TearDown() override {
        MissionState::get().reset();
        World::setFileManager(nullptr);
        WorldTest::TearDown();
    }
};

} // namespace

// Every level of Common.mgf: its root is an MARoot whose fields and mission
// state are what its record holds.
TEST_F(RetailMission, EveryLevelRootLoadsItsHeaderAndObjectives) {
    MA_REQUIRE_GAME_DATA();
    const auto archive = ma::test::gameArchive("Common.mgf");
    ASSERT_TRUE(archive);
    int levels = 0;
    int withObjectives = 0;
    for (std::size_t i = 0; i < archive->entries().size(); ++i) {
        const std::string path = archive->entryPath(i);
        if (!str::iendsWith(path, ".wdf") ||
            !(str::istartsWith(path, "\\Missions\\") || str::istartsWith(path, "\\Multiplay\\")))
            continue;
        SCOPED_TRACE(path);
        const auto data = archive->openEntry(archive->entries()[i])->readAll();
        std::string error;
        const auto stream = moe::readEntityStream(data, &error);
        ASSERT_TRUE(stream) << error;
        const moe::EntityRecord* record = rootRecord(*stream);
        ASSERT_NE(record, nullptr);
        ASSERT_EQ(record->classId, classId("MARoot"));
        ++levels;
        const moe::PropertyBag bag = record->makeBag();

        MissionState::get().reset();
        MARoot root;
        ASSERT_TRUE(root.loadProperties(bag));
        EXPECT_EQ(root.missionNumber(), bag.get("MissionNumber", Variant::makeUInt32(0)).asUInt32());
        EXPECT_EQ(root.titleText(), bag.get("TitleText", Variant::makeUInt32(0xffffffff)).asUInt32());
        EXPECT_EQ(root.missionImage(), cString(bag.get("MissionImage", Variant::makeString("")).asString()));
        std::vector<std::uint32_t> mechs;
        const std::int32_t mechCount = bag.get("AllowableMechs", Variant::makeInt32(0)).asInt32();
        for (std::int32_t m = 0; m < mechCount; ++m) {
            const std::uint32_t uid = bag.get(std::format("am{}", m), Variant::makeUInt32(0)).asUInt32();
            if (uid != 0)
                mechs.push_back(uid);
        }
        EXPECT_EQ(root.allowedMechs(), mechs);

        // The counts the shipped roots give stay within the state's arrays.
        const MissionState& s = MissionState::get();
        const std::int32_t flags = bag.get("NumMissionFlags", Variant::makeInt32(0)).asInt32();
        EXPECT_LE(flags, MissionState::kVariableCount);
        for (int f = 0; f < flags; ++f)
            EXPECT_EQ(s.variable(f) != 0,
                      bag.get(std::format("mf{}", f), Variant::makeUInt32(0)).asUInt32() != 0);
        const std::int32_t objectives = bag.get("NumObjectiveItems", Variant::makeInt32(0)).asInt32();
        EXPECT_LE(objectives, MissionState::kObjectiveCount);
        bool any = false;
        for (int o = 0; o < objectives; ++o) {
            const MissionObjective& obj = s.objective(o);
            EXPECT_LE(bag.get(std::format("NumObjectiveVars{}", o), Variant::makeInt32(0)).asInt32(),
                      MissionObjective::kVariableCount);
            EXPECT_EQ(obj.enabled,
                      bag.get(std::format("ObjectiveEnabledBool{}", o), Variant::makeUInt32(0)).asBool());
            any = any || obj.enabled;
        }
        withObjectives += any ? 1 : 0;

        if (str::iequals(path, "\\Missions\\Mission01.wdf")) {
            std::cout << "  " << path << ": mission " << root.missionNumber() << ", title text "
                      << root.titleText() << ", " << root.allowedMechs().size() << " allowed mechs\n";
            for (int o = 0; o < objectives; ++o) {
                const MissionObjective& obj = s.objective(o);
                std::string vars;
                for (std::int32_t v : obj.variables)
                    vars += std::format(" {}", v);
                std::cout << std::format(
                    "    objective {} '{}' enabled {} text {:#x} desc {:#x} vars{} objects {}\n", o,
                    obj.editorName, obj.enabled, obj.textId, obj.descId, vars, obj.objects.size());
            }
        }
    }
    EXPECT_GT(levels, 40);
    EXPECT_GT(withObjectives, 0);
}

// Every .mtb of Mission01.mgf: in the shipped trees every modifier sits
// directly under a sub-object node (so FlattenCallback's OpenMA guard never
// applies); the cache flattens each tree into one MoeSubObject per node name
// holding all the modifiers, keeps it, and clones it into a level library.
TEST_F(RetailMission, Mission01ModifierTreesFlattenIntoTheCache) {
    MA_REQUIRE_GAME_DATA();
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    std::vector<std::string> packages = vfs::bootPackagePaths();
    packages.push_back("D:\\Mission01.mgf");
    const auto files = vfs::mountPackages(source, packages, false, &error);
    ASSERT_TRUE(files) << error;
    World::setFileManager(files.get());
    ResourceCache& cache = *World::get().resourceCache();

    const auto archive = ma::test::gameArchive("Mission01.mgf");
    ASSERT_TRUE(archive);
    int trees = 0;
    int modifiers = 0;
    std::set<std::uint32_t> contents; // File::GetCrc: identical files share one cache entry
    for (std::size_t i = 0; i < archive->entries().size(); ++i) {
        const std::string path = archive->entryPath(i);
        if (!str::iendsWith(path, ".mtb"))
            continue;
        SCOPED_TRACE(path);
        ++trees;
        contents.insert(engine::fileContentCrc(files.get(), path));

        // The source tree, loaded as the cache loads it (an MAEntityLibrary
        // remaps CSubObjectNode to MoeSubObject).
        MAEntityLibrary sourceLibrary;
        MoeEntity* loaded = ResourceCache::loadFile(path, false, &sourceLibrary);
        ASSERT_NE(loaded, nullptr);
        int inTree = 0;
        std::set<std::string> names;
        engine::traversePreOrder(*loaded, [&](MoeEntity& e) {
            if (e.isKindOf(classId("MoeEntityModifier"))) {
                ++inTree;
                EXPECT_TRUE(e.parent() != nullptr && e.parent()->isExactly(classId("MoeSubObject")))
                    << "a modifier outside a sub-object node";
                if (e.parent() != nullptr && e.parent()->isExactly(classId("MoeSubObject")))
                    names.insert(str::lower(static_cast<engine::MoeSubObject*>(e.parent())->name()));
            }
            return true;
        });
        modifiers += inTree;

        ASSERT_TRUE(cache.loadMtb(path));
        ASSERT_TRUE(cache.loadMtb(path)) << "cached";
        MAEntityLibrary level;
        MoeEntity* clone = cache.instantiateMtb(path, &level);
        ASSERT_NE(clone, nullptr);
        EXPECT_TRUE(clone->isExactly(classId("MoeEntityReference")));
        int flattened = 0;
        std::set<std::string> subNames;
        for (MoeEntity* sub = clone->child(); sub; sub = sub->sibling()) {
            ASSERT_TRUE(sub->isExactly(classId("MoeSubObject")));
            EXPECT_TRUE(subNames.insert(str::lower(static_cast<engine::MoeSubObject*>(sub)->name())).second)
                << "one sub-object per name";
            for (MoeEntity* m = sub->child(); m; m = m->sibling()) {
                EXPECT_TRUE(m->isKindOf(classId("MoeEntityModifier")));
                ++flattened;
            }
        }
        EXPECT_EQ(flattened, inTree) << "every modifier directly under its sub-object";
        EXPECT_EQ(subNames, names);
        int clonedModifiers = 0;
        engine::traversePreOrder(*clone, [&](MoeEntity& e) {
            clonedModifiers += e.isKindOf(classId("MoeEntityModifier")) ? 1 : 0;
            return true;
        });
        EXPECT_EQ(clonedModifiers, inTree);
    }
    EXPECT_EQ(trees, 158);
    EXPECT_EQ(cache.cachedMtbCount(), contents.size()); // 154: four trees repeat another's bytes
    EXPECT_GT(modifiers, 0);
    std::cout << "  " << trees << " .mtb trees, " << modifiers << " modifiers flattened\n";
    cache.clear();
    EXPECT_EQ(cache.cachedMtbCount(), 0u);
}
