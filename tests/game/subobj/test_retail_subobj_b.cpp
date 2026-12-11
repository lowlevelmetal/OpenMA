// Unit G24 on the retail data (docs/parity/G24-subobj-modifiers-b.md): every
// .mtb modifier tree of every level archive loaded through the Moe runtime,
// the modifiers of G24's classes made as their classes (no stand-ins) with
// the fields their records hold, as their LoadProperties read them. Skips
// without OPENMA_GAME_DATA.
#include "SubObjTestSupport.h"
#include "TestData.h"
#include "core/StringUtil.h"
#include "game/subobj/MAModMechHeatSink.h"
#include "game/subobj/MAModSubObjPosRecoil.h"
#include "game/subobj/MAModSubObjPosSnap.h"
#include "game/subobj/MAModSubObjRotRecoil.h"
#include "game/subobj/MAModSubObjectAlphaFalloff.h"
#include "game/subobj/MAModSubObjectDiffuse.h"
#include "game/subobj/MAModSubObjectElevator.h"
#include "moe/ClassRegistry.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/MgfArchive.h"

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

const std::set<std::string> kG24Classes = {
    "MAModSubObjectElevator", "MAModSubObjectDiffuse", "MAModSubObjPosRecoil",      "MAModSubObjRotRecoil",
    "MAModSubObjPosSnap",     "MAModMechHeatSink",     "MAModSubObjectAlphaFalloff"};

std::string className(std::uint32_t id) {
    const moe::ClassInfo* info = moe::findClass(moe::ClassFamily::Moe, id);
    return info ? std::string(info->name) : std::string();
}

std::vector<MoeEntity*> listOf(const MoeEntityLibrary& library) {
    std::vector<MoeEntity*> out;
    for (MoeEntity* e = library.head(); e; e = e->next())
        out.push_back(e);
    return out;
}

void expectVec3(const Vec3& got, const Vec3& want) {
    EXPECT_EQ(got.x, want.x);
    EXPECT_EQ(got.y, want.y);
    EXPECT_EQ(got.z, want.z);
}

// The fields a record gives a modifier of G24's classes, as the loaders
// (MA 0x0014f7f0, 0x00150490, 0x00151630, 0x00153450, 0x00154200,
// 0x00155620, 0x001575b0) read them over the constructors' defaults.
void checkFields(const MoeEntity& e, const std::string& cls, const moe::PropertyBag& bag) {
    const auto f32 = [&](const char* key, float def) {
        return bag.get(key, Variant::makeFloat(def)).asFloat();
    };
    const auto u32 = [&](const char* key, std::uint32_t def) {
        return bag.get(key, Variant::makeUInt32(def)).asUInt32();
    };
    const auto i32 = [&](const char* key, std::int32_t def) {
        return bag.get(key, Variant::makeInt32(def)).asInt32();
    };
    const auto b = [&](const char* key, bool def) { return bag.get(key, Variant::makeBool(def)).asBool(); };
    const auto u8 = [&](const char* key, std::uint8_t def) {
        return bag.get(key, Variant::makeUInt8(def)).asUInt8();
    };
    const auto v3 = [&](const char* key) { return bag.get(key, Variant::makeVec3(Vec3{})).asVec3(); };
    const auto& sub = static_cast<const MAModSubObject&>(e);
    EXPECT_EQ(sub.minDamagePercent(), i32("MinDamagePercent", 0));
    EXPECT_EQ(sub.maxDamagePercent(), i32("MaxDamagePercent", 100));
    EXPECT_EQ(sub.resourceType(), i32("ResourceType", 0));
    if (cls == "MAModSubObjectElevator") {
        const auto& m = static_cast<const MAModSubObjectElevator&>(e);
        EXPECT_EQ(m.yOffset(), f32("ElevatorYOffset", 0.0f));
        EXPECT_EQ(m.floorStops(), i32("ElevatorFloorStop", 3));
        EXPECT_EQ(m.maxSpeed(), f32("ElevatorMaxSpeed", 10.0f));
        EXPECT_EQ(m.minSpeed(), f32("ElevatorMinSpeed", 0.05f));
        EXPECT_EQ(m.nextStop(), f32("ElevatorNextStop", 0.0f));
        EXPECT_EQ(m.curOffset(), f32("ElevatorCurOffset", 0.0f));
        EXPECT_EQ(m.floorDelay(), u32("ElevatorFloorDelay", 1500));
        EXPECT_EQ(m.axis(), i32("ElevatorAxis", 1));
    } else if (cls == "MAModSubObjectDiffuse") {
        const auto& m = static_cast<const MAModSubObjectDiffuse&>(e);
        EXPECT_EQ(m.startColor(), u32("DiffuseStartColor", 0));
        EXPECT_EQ(m.endColor(), u32("DiffuseEndColor", 0));
        EXPECT_EQ(m.rndOffset(), u32("DiffuseRndOffset", 0));
        EXPECT_EQ(m.pingPong(), i32("DiffusePingPong", 0) != 0);
    } else if (cls == "MAModSubObjPosRecoil") {
        const auto& m = static_cast<const MAModSubObjPosRecoil&>(e);
        expectVec3(m.snapTo(), v3("SnapTo"));
        EXPECT_EQ(m.snapSpeed(), f32("SnapSpeed", 4.0f));
        EXPECT_EQ(m.snapSpeed2(), f32("SnapSpeed2", 4.0f));
        EXPECT_EQ(m.snapInstant1(), b("SnapInstant1", false));
        EXPECT_EQ(m.snapInstant2(), b("SnapInstant2", true));
        EXPECT_EQ(m.barrelBits(), u32("BarrelBits", 0));
    } else if (cls == "MAModSubObjRotRecoil") {
        const auto& m = static_cast<const MAModSubObjRotRecoil&>(e);
        expectVec3(m.snapTo(), v3("SnapTo"));
        EXPECT_EQ(m.snapSpeed(), f32("SnapSpeed", 4.0f));
        EXPECT_EQ(m.snapSpeed2(), f32("SnapSpeed2", 4.0f));
        EXPECT_EQ(m.snapInstant1(), b("SnapInstant1", false));
        EXPECT_EQ(m.snapInstant2(), b("SnapInstant2", true));
        EXPECT_EQ(m.enableX(), b("EnableX", true));
        EXPECT_EQ(m.enableY(), b("EnableY", true));
        EXPECT_EQ(m.enableZ(), b("EnableZ", true));
        EXPECT_EQ(m.barrelBits(), u32("BarrelBits", 0));
    } else if (cls == "MAModSubObjPosSnap") {
        const auto& m = static_cast<const MAModSubObjPosSnap&>(e);
        expectVec3(m.snapTo(), v3("SnapTo"));
        EXPECT_EQ(m.snapSpeed(), f32("SnapSpeed", 4.0f));
    } else if (cls == "MAModMechHeatSink") {
        const auto& m = static_cast<const MAModMechHeatSink&>(e);
        EXPECT_EQ(m.specularPower(), f32("Specular Power", 1.0f));
        EXPECT_EQ(m.maxScalingFactor(), f32("MaxScalingFactor", 1.0f));
        EXPECT_EQ(m.minHeatColor()[2], u8("MinimumHeatColorRed", 0xe0));
        EXPECT_EQ(m.minHeatColor()[1], u8("MinimumHeatColorGreen", 0x70));
        EXPECT_EQ(m.minHeatColor()[0], u8("MinimumHeatColorBlue", 0x00));
        EXPECT_EQ(m.maxHeatColor()[2], u8("MaximumHeatColorRed", 0xe0));
        EXPECT_EQ(m.maxHeatColor()[1], u8("MaximumHeatColorGreen", 0x00));
        EXPECT_EQ(m.maxHeatColor()[0], u8("MaximumHeatColorBlue", 0x00));
        EXPECT_EQ(m.heatScalingDelta(), f32("HeatScalingDelta", 0.25f));
        EXPECT_EQ(m.pulseSign(), f32("HeatCurrentScaleDeltaSign", 1.0f));
        EXPECT_EQ(m.heatScalingRate(), f32("HeatScalingRate", 0.5f));
        EXPECT_EQ(m.testHeatPercent(), f32("Test Heat Percent", 0.3f));
    } else if (cls == "MAModSubObjectAlphaFalloff") {
        const auto& m = static_cast<const MAModSubObjectAlphaFalloff&>(e);
        const float max = f32("MaxScalingFactor", f32("ScalingFactor", 1.0f));
        EXPECT_EQ(m.specularPower(), f32("Specular Power", 4.0f));
        EXPECT_EQ(m.maxScalingFactor(), max);
        EXPECT_EQ(m.minScalingFactor(), f32("MinScalingFactor", 0.0f));
        EXPECT_EQ(m.origScalingFactor(), f32("OrigScalingFactor", 1.0f));
        EXPECT_EQ(m.currentScalingFactor(), f32("CurrentScalingFactor", max));
        EXPECT_EQ(m.scalingDelta(), f32("ScalingDelta", 0.0f));
        EXPECT_EQ(m.scaleDeltaSign(), f32("CurrentScaleDeltaSign", 1.0f));
        EXPECT_EQ(m.pingPong(), i32("ScalingPingPong", 0) != 0);
        EXPECT_EQ(m.loop(), i32("ScalingLoop", 0) != 0);
        EXPECT_EQ(m.changeScalingStartTime(), u32("ChangeScalingStartTime", 0));
        EXPECT_EQ(m.coneAxis(), i32("ConeAxis", 0));
        EXPECT_EQ(m.posDPPower(), f32("PosDPPower", 2.0f));
        EXPECT_EQ(m.posDPFactor(), f32("PosDPFactor", 1.0f));
        EXPECT_EQ(m.negDPPower(), f32("NegDPPower", 2.0f));
        EXPECT_EQ(m.negDPFactor(), f32("NegDPFactor", 0.5f));
    }
}

// The level archives' .mtb files (every .mgf but Common.mgf), the records of
// G24's classes counted by class, per archive and in all.
struct Census {
    std::map<std::string, std::map<std::string, int>> perArchive;
    std::map<std::string, int> total;
    int files = 0;
};

void loadArchive(const std::string& name, Census& census) {
    const auto archive = ma::test::gameArchive(name);
    ASSERT_TRUE(archive) << name;
    for (std::size_t i = 0; i < archive->entries().size(); ++i) {
        const std::string path = archive->entryPath(i);
        if (!str::iendsWith(path, ".mtb"))
            continue;
        SCOPED_TRACE(name + path);
        const auto file = archive->openEntry(archive->entries()[i]);
        ASSERT_TRUE(file);
        const std::vector<std::byte> data = file->readAll();
        std::string error;
        const auto stream = moe::readEntityStream(data, &error);
        ASSERT_TRUE(stream) << error;
        ++census.files;
        MoeEntityLibrary lib;
        ASSERT_TRUE(lib.instantiate(*stream));
        const auto entities = listOf(lib);
        ASSERT_EQ(entities.size(), stream->entities.size());
        for (std::size_t r = 0; r < entities.size(); ++r) {
            const std::string cls = className(stream->entities[r].classId);
            if (!kG24Classes.contains(cls))
                continue;
            ++census.perArchive[name][cls];
            ++census.total[cls];
            const MoeEntity* e = entities[r];
            EXPECT_TRUE(e->isExactly(classId(cls))) << cls;
            EXPECT_EQ(e->standInFor(), 0u) << cls;
            checkFields(*e, cls, stream->entities[r].makeBag());
        }
    }
}

} // namespace

// Every level archive's .mtb files: the records of G24's classes become
// entities of those classes, loaded as their loaders read them. The data
// census (local/re/port/units.json, Mission01.mgf: 3 heat sinks, 5 rotation
// recoils, 22 alpha falloffs).
TEST(RetailSubObjB, ModifierTreesLoadAsTheirClasses) {
    MA_REQUIRE_GAME_DATA();
    game::test::registerUnits();
    std::vector<std::string> archives;
    for (const vfs::EntryInfo& e : ma::test::gameData()->listFiles()) {
        if (e.isDirectory || !str::iendsWith(e.path, ".mgf"))
            continue;
        const std::string name = e.path.substr(e.path.find_last_of('/') + 1);
        if (str::iequals(name, "common.mgf") || str::iequals(name, "movies.mgf"))
            continue;
        archives.push_back(name);
    }
    ASSERT_FALSE(archives.empty());
    Census census;
    for (const std::string& name : archives)
        loadArchive(name, census);
    EXPECT_GT(census.files, 0);
    std::map<std::string, int> mission01;
    for (const auto& [name, counts] : census.perArchive) {
        if (str::iequals(name, "mission01.mgf"))
            mission01 = counts;
    }
    EXPECT_EQ(mission01["MAModMechHeatSink"], 3);
    EXPECT_EQ(mission01["MAModSubObjRotRecoil"], 5);
    EXPECT_EQ(mission01["MAModSubObjectAlphaFalloff"], 22);
    EXPECT_GT(census.total["MAModSubObjectElevator"], 0);
    EXPECT_GT(census.total["MAModMechHeatSink"], 0);
    EXPECT_GT(census.total["MAModSubObjRotRecoil"], 0);
    EXPECT_GT(census.total["MAModSubObjectAlphaFalloff"], 0);
    // No level uses the diffuse, position recoil or position snap modifiers.
    EXPECT_EQ(census.total.count("MAModSubObjectDiffuse"), 0u);
    EXPECT_EQ(census.total.count("MAModSubObjPosRecoil"), 0u);
    EXPECT_EQ(census.total.count("MAModSubObjPosSnap"), 0u);
    std::cout << "  " << archives.size() << " archives, " << census.files << " .mtb files; G24's records:\n";
    for (const auto& [cls, n] : census.total)
        std::cout << "    " << cls << ": " << n << "\n";
}
