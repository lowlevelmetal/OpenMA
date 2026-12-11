// Unit G22 on the retail data (docs/parity/G22-subobj-modifiers.md): every
// .mtb modifier tree of Mission01.mgf loaded through the Moe runtime, the
// modifiers of G22's classes made as their classes with the fields their
// records hold; then Mission01's corporals given the trees their CorporalMTB
// names, each sub-modifier targeting its corporal, activated and updated for
// a few game frames. The flattening into one sub-object per node name and the
// per-entity cloning are units G27's and G02's (MTB cache, attach), so the
// trees are attached as loaded. Skips without OPENMA_GAME_DATA.
#include "SubObjTestSupport.h"
#include "TestData.h"
#include "core/Crc32.h"
#include "core/StringUtil.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeSystem.h"
#include "game/subobj/MAModSubObjectEffect.h"
#include "game/subobj/MASubObjRespondRotate.h"
#include "game/subobj/MASubObjRespondTranslate.h"
#include "moe/ClassRegistry.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/MgfArchive.h"
#include "vfs/StreamIO.h"

#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::game;
using moe::Variant;

namespace {

const std::set<std::string> kG22Classes = {
    "MAModSubObject",        "MAModSubObjectEffect",     "MASubObjRespondEffect", "MASubObjRespondSound",
    "MASubObjRespondRotate", "MASubObjRespondTranslate", "MAModModelReplace"};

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

// The fields a record gives a modifier of G22's classes, as the loaders
// (MA 0x00121b50, 0x00122fe0, 0x00214bb0, 0x00213f30, 0x001457d0,
// 0x00144b40) read them, compared with the entity.
void checkFields(const MoeEntity& e, const std::string& cls, const moe::PropertyBag& bag) {
    const auto u32 = [&](const char* key, std::uint32_t def) {
        return bag.get(key, Variant::makeUInt32(def)).asUInt32();
    };
    const auto i32 = [&](const char* key, std::int32_t def) {
        return bag.get(key, Variant::makeInt32(def)).asInt32();
    };
    if (cls == "MAModModelReplace")
        return;
    const auto& sub = static_cast<const MAModSubObject&>(e);
    const std::string name = cString(bag.get("SubObjectName", Variant::makeString("")).asString());
    EXPECT_EQ(sub.subObjectName(), name);
    EXPECT_EQ(sub.nameHash(), crc32::hashStringNoCase(name, crc32::kSeed));
    EXPECT_EQ(sub.minDamagePercent(), i32("MinDamagePercent", 0));
    EXPECT_EQ(sub.maxDamagePercent(), i32("MaxDamagePercent", 100));
    EXPECT_EQ(sub.respondState(), i32("RespondState", 0));
    EXPECT_EQ(sub.resourceType(), i32("ResourceType", 0));
    EXPECT_EQ(sub.minHeating(), i32("MinHeating", 0));
    EXPECT_EQ(sub.maxHeating(), i32("MaxHeating", 100));
    EXPECT_EQ(sub.duration(), u32("Duration", 0));

    if (cls == "MAModSubObjectEffect") {
        const auto& fx = static_cast<const MAModSubObjectEffect&>(e);
        EXPECT_EQ(fx.effectFile(), cString(bag.get("EffectFile", Variant::makeString("")).asString()));
        const Vec3 offset = bag.get("Offset", Variant::makeVec3(Vec3{})).asVec3();
        EXPECT_EQ(fx.offset().x, offset.x);
        EXPECT_EQ(fx.offset().y, offset.y);
        EXPECT_EQ(fx.offset().z, offset.z);
        EXPECT_EQ(fx.rainOnly(), i32("RainOnly", 0) != 0);
        EXPECT_EQ(fx.kill(), i32("Kill", 0) != 0);
        EXPECT_EQ(fx.aliveTimeMin(), u32("AliveTimeMin", 0));
        EXPECT_EQ(fx.aliveTimeMax(), u32("AliveTimeMax", 0));
        EXPECT_EQ(fx.deadTimeMin(), u32("DeadTimeMin", 0));
        EXPECT_EQ(fx.deadTimeMax(), u32("DeadTimeMax", 0));
        // The schedule: a non-zero Delay replaces StartTime and sets bit 0.
        const std::uint32_t delay = u32("Delay", 0);
        EXPECT_EQ(fx.delay(), delay);
        EXPECT_EQ(fx.startTime(), delay != 0 ? delay : u32("StartTime", 0));
        EXPECT_EQ(fx.timingFlags(), u32("TimingFlags", 0) | (delay != 0 ? 1u : 0u));
    } else if (cls == "MASubObjRespondTranslate") {
        const auto& t = static_cast<const MASubObjRespondTranslate&>(e);
        const Vec3 offset = bag.get("TranslateOffset", Variant::makeVec3(Vec3{})).asVec3();
        EXPECT_EQ(t.offset().x, offset.x);
        EXPECT_EQ(t.offset().y, offset.y);
        EXPECT_EQ(t.offset().z, offset.z);
        EXPECT_EQ(t.translateTime(), u32("TranslateTime", 1));
        EXPECT_EQ(t.translateDelay(), u32("TranslateDelay", 0));
        EXPECT_TRUE(t.respondCapable());
    } else if (cls == "MASubObjRespondRotate") {
        const auto& r = static_cast<const MASubObjRespondRotate&>(e);
        EXPECT_EQ(r.translateTime(), u32("TranslateTime", 1));
        EXPECT_EQ(r.translateDelay(), u32("TranslateDelay", 0));
        EXPECT_TRUE(r.respondCapable());
        // TranslateRotation is a type-14 value whose conversion is unit G13's
        // (pending): the stored Euler words are still checked against the
        // record.
        const Variant rotation = bag.get("TranslateRotation", Variant());
        EXPECT_EQ(rotation.type(), moe::VariantType::Rotation);
    }
}

} // namespace

// Every .mtb file of Mission01.mgf: the records of G22's classes become
// entities of those classes (no stand-ins), loaded as their loaders read
// them.
TEST(RetailSubObj, Mission01ModifierTreesLoadAsTheirClasses) {
    MA_REQUIRE_GAME_DATA();
    game::test::registerUnits();
    const auto archive = ma::test::gameArchive("Mission01.mgf");
    ASSERT_TRUE(archive);
    std::map<std::string, int> perClass;
    int files = 0;
    int records = 0;
    for (std::size_t i = 0; i < archive->entries().size(); ++i) {
        const std::string path = archive->entryPath(i);
        if (!str::iendsWith(path, ".mtb"))
            continue;
        SCOPED_TRACE(path);
        const auto file = archive->openEntry(archive->entries()[i]);
        ASSERT_TRUE(file);
        const std::vector<std::byte> data = file->readAll();
        std::string error;
        const auto stream = moe::readEntityStream(data, &error);
        ASSERT_TRUE(stream) << error;
        ++files;
        MoeEntityLibrary lib;
        MoeEntity* root = lib.instantiate(*stream);
        ASSERT_TRUE(root);
        const auto entities = listOf(lib);
        ASSERT_EQ(entities.size(), stream->entities.size());
        for (std::size_t r = 0; r < entities.size(); ++r) {
            ++records;
            const std::string cls = className(stream->entities[r].classId);
            if (!kG22Classes.contains(cls))
                continue;
            ++perClass[cls];
            const MoeEntity* e = entities[r];
            EXPECT_TRUE(e->isExactly(classId(cls))) << cls;
            EXPECT_EQ(e->standInFor(), 0u) << cls;
            EXPECT_FALSE(e->hasFlag(moe_flag::Loading));
            checkFields(*e, cls, stream->entities[r].makeBag());
        }
    }
    EXPECT_EQ(files, 158);
    EXPECT_GT(records, 0);
    // The census of the shipped trees (subobj.md 1, units.json): Mission01's
    // .mtb files hold no MAModSubObject itself, no respond effect or sound
    // and no model replacement.
    EXPECT_GT(perClass["MAModSubObjectEffect"], 0);
    EXPECT_EQ(perClass["MASubObjRespondRotate"], 4);
    EXPECT_EQ(perClass["MASubObjRespondTranslate"], 8);
    EXPECT_EQ(perClass.count("MASubObjRespondEffect"), 0u);
    EXPECT_EQ(perClass.count("MASubObjRespondSound"), 0u);
    for (const auto& [cls, n] : perClass)
        std::cout << "  " << cls << ": " << n << " in " << files << " .mtb files\n";
}

// Mission01's corporals (the entities whose record names a CorporalMTB) with
// their trees attached as the last child, every sub-modifier targeting the
// corporal (World::AttachModifierTree's SetTarget, unit G02), activated
// (slot 9) and run through three game frames of the Update pass (slot 7).
TEST(RetailSubObj, Mission01CorporalsRunTheirModifierTrees) {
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

    // The level's records by stream UID, for their CorporalMTB.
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
    std::vector<std::pair<MoeEntity*, std::string>> corporals;
    for (MoeEntity* e : listOf(lib)) {
        if (const auto it = mtbByFileUid.find(e->fileUid()); it != mtbByFileUid.end())
            corporals.emplace_back(e, it->second);
    }
    ASSERT_FALSE(corporals.empty());

    // Every modifier record, by class (the classes of other units stand in as
    // MoeEntity); G22's are real sub-modifiers and get their target.
    // Some corporals name a tree their level does not ship (MACorporal::LoadMTB
    // only prints then); they are counted.
    std::map<std::string, int> perClass;
    std::vector<std::pair<MAModSubObject*, MoeEntity*>> modifiers;
    int loaded = 0;
    std::set<std::string> missing;
    for (const auto& [corporal, path] : corporals) {
        SCOPED_TRACE(path);
        if (!files->exists(path)) {
            missing.insert(path);
            continue;
        }
        MoeEntity* tree = lib.load(files.get(), path, false);
        ASSERT_TRUE(tree) << "the tree loads";
        ++loaded;
        tree->attachTo(corporal, true);
        MoeEntity* last = corporal->child();
        while (last && last->sibling())
            last = last->sibling();
        EXPECT_EQ(last, tree) << "the last child";
        traversePreOrder(*tree, [&](MoeEntity& e) {
            const std::string cls = className(e.standInFor() ? e.standInFor() : e.classInfo()->id);
            if (cls.starts_with("MAMod") || cls.starts_with("MASubObj"))
                ++perClass[cls];
            // The other units' modifier classes (G23-G26) have their own
            // tests: their Reset need not bind the node.
            if (e.isKindOf(classId("MAModSubObject")) && kG22Classes.contains(cls)) {
                auto& sub = static_cast<MAModSubObject&>(e);
                sub.setTarget(corporal);
                modifiers.emplace_back(&sub, corporal);
            }
            return true;
        });
    }
    ASSERT_FALSE(modifiers.empty());

    // Activation (the modifiers' Reset, slot 9), then three game frames.
    gameTimer().reset(100.0);
    int g22 = 0;
    for (const auto& [sub, corporal] : modifiers) {
        ++g22;
        EXPECT_EQ(sub->target(), corporal);
        EXPECT_TRUE(sub->activate());
        // The model is MACorporal's (pending): nothing binds, and GetNode
        // disables the modifier. The heat sink and the alpha falloff (unit
        // G24) do not ask for their node in Reset.
        EXPECT_EQ(sub->boundNode(), nullptr);
        if (!sub->isExactly(classId("MAModMechHeatSink")) &&
            !sub->isExactly(classId("MAModSubObjectAlphaFalloff"))) {
            EXPECT_FALSE(sub->bindPending());
            EXPECT_FALSE(sub->enabled());
        }
    }
    for (int frame = 0; frame < 3; ++frame) {
        gameTimer().step(0.033, 1.0 + frame);
        for (const auto& [sub, corporal] : modifiers)
            sub->update(33);
    }
    EXPECT_GT(g22, 0);
    EXPECT_TRUE(lib.pendingDeletes().empty()) << "no modifier deleted itself";

    EXPECT_GT(loaded, 0);
    EXPECT_LT(missing.size(), corporals.size() / 4);
    std::cout << "  " << corporals.size() << " corporals, " << loaded << " trees attached (" << missing.size()
              << " named trees not in the level's files), " << modifiers.size()
              << " sub-modifiers of unit G22; the trees' modifiers by class:\n";
    for (const auto& [cls, n] : perClass)
        std::cout << "    " << cls << ": " << n << "\n";
}
