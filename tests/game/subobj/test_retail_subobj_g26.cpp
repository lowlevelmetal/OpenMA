// Unit G26 on the retail data (docs/parity/G26-subobj-modifiers-d.md): every
// .mtb modifier tree of Mission01.mgf loaded through the Moe runtime, the
// modifiers of G26's classes (physics, blink, orient, rotate, sound) made as
// their classes with the fields their records hold, then each tree's G26
// modifiers activated and updated for a few game frames against a stand-in
// target (no model: nothing binds). Skips without OPENMA_GAME_DATA.
#include "SubObjTestSupport.h"
#include "TestData.h"
#include "core/Crc32.h"
#include "core/StringUtil.h"
#include "engine/core/GameTimer.h"
#include "game/subobj/MAModSubObjectBlink.h"
#include "game/subobj/MAModSubObjectOrient.h"
#include "game/subobj/MAModSubObjectPhysics.h"
#include "game/subobj/MAModSubObjectRotate.h"
#include "game/subobj/MAModSubObjectSound.h"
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

const std::set<std::string> kG26Classes = {"MAModSubObjectPhysics", "MAModSubObjectBlink",
                                           "MAModSubObjectOrient", "MAModSubObjectRotate",
                                           "MAModSubObjectSound"};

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

// The values of Physics' records, for the census printed at the end.
struct PhysicsCensus {
    int records = 0;
    int useGravity = 0;
    int withDelay = 0;
    int withVelocity = 0;
    int withLimits = 0;
};

// The fields a record gives a modifier of G26's classes, as the loaders
// (MA 0x00160fa0, 0x00162150, 0x00162d60, 0x00164080, 0x001652b0 and the
// parents' MA 0x00122fe0, 0x00214bb0, 0x00213f30) read them.
void checkFields(const MoeEntity& e, const std::string& cls, const moe::PropertyBag& bag,
                 PhysicsCensus& census) {
    const auto u32 = [&](const char* key, std::uint32_t def) {
        return bag.get(key, Variant::makeUInt32(def)).asUInt32();
    };
    const auto i32 = [&](const char* key, std::int32_t def) {
        return bag.get(key, Variant::makeInt32(def)).asInt32();
    };
    const auto f32 = [&](const char* key, float def) {
        return bag.get(key, Variant::makeFloat(def)).asFloat();
    };
    const auto& sub = static_cast<const MAModSubObject&>(e);
    const std::string name = cString(bag.get("SubObjectName", Variant::makeString("")).asString());
    EXPECT_EQ(sub.subObjectName(), name);
    EXPECT_EQ(sub.nameHash(), crc32::hashStringNoCase(name, crc32::kSeed));
    EXPECT_EQ(sub.minDamagePercent(), i32("MinDamagePercent", 0));
    EXPECT_EQ(sub.maxDamagePercent(), i32("MaxDamagePercent", 100));
    EXPECT_EQ(sub.resourceType(), i32("ResourceType", 0));
    EXPECT_EQ(sub.duration(), u32("Duration", 0));

    // Physics and Sound: a non-zero Delay replaces StartTime and sets bit 0.
    const auto checkDelay = [&](std::uint32_t delay) {
        EXPECT_EQ(sub.startTime(), delay != 0 ? delay : u32("StartTime", 0));
        EXPECT_EQ(sub.timingFlags(), u32("TimingFlags", 0) | (delay != 0 ? 1u : 0u));
    };
    if (cls == "MAModSubObjectPhysics") {
        const auto& p = static_cast<const MAModSubObjectPhysics&>(e);
        const Vec3 v = bag.get("Velocity", Variant::makeVec3(Vec3{})).asVec3();
        EXPECT_EQ(p.velocity().x, v.x);
        EXPECT_EQ(p.velocity().y, v.y);
        EXPECT_EQ(p.velocity().z, v.z);
        EXPECT_EQ(p.maxHeading(), f32("MaxHeading", 0.0f));
        EXPECT_EQ(p.maxPitch(), f32("MaxPitch", 0.0f));
        EXPECT_EQ(p.maxRoll(), f32("MaxRoll", 0.0f));
        EXPECT_EQ(p.headingPercent(), i32("HeadingPercent", 0));
        EXPECT_EQ(p.pitchPercent(), i32("PitchPercent", 0));
        EXPECT_EQ(p.rollPercent(), i32("RollPercent", 0));
        EXPECT_EQ(p.angularSpeed(), f32("AngularSpeed", 0.0f));
        EXPECT_EQ(p.angularAccel(), f32("AngularAccel", 0.0f));
        EXPECT_EQ(p.useGravity(), i32("UseGravity", 0) != 0);
        EXPECT_EQ(p.started(), i32("IsRunning", 0) != 0);
        EXPECT_EQ(p.minimumY(), f32("MinimumY", -10.0f));
        const std::uint32_t delay = u32("Delay", 0);
        EXPECT_EQ(p.delay(), delay);
        checkDelay(delay);
        ++census.records;
        census.useGravity += p.useGravity() ? 1 : 0;
        census.withDelay += delay != 0 ? 1 : 0;
        census.withVelocity += (v.x != 0.0f || v.y != 0.0f || v.z != 0.0f) ? 1 : 0;
        census.withLimits += (p.maxHeading() != 0.0f || p.maxPitch() != 0.0f || p.maxRoll() != 0.0f) ? 1 : 0;
    } else if (cls == "MAModSubObjectBlink") {
        const auto& b = static_cast<const MAModSubObjectBlink&>(e);
        EXPECT_EQ(b.offTime(), u32("Blink Off Time", 2500));
        EXPECT_EQ(b.onTime(), u32("Blink On Time", 2500));
        EXPECT_EQ(b.offset(), u32("Blink Offset", 0));
        EXPECT_EQ(b.randOffset(), u32("Blink Rand Offset", 0));
        EXPECT_EQ(b.onWhenDisabled(), i32("BlinkOnWhenDisabled", 0) != 0);
    } else if (cls == "MAModSubObjectOrient") {
        const auto& o = static_cast<const MAModSubObjectOrient&>(e);
        EXPECT_EQ(o.setX(), i32("SetX", 0));
        EXPECT_EQ(o.setY(), i32("SetY", 0));
        EXPECT_EQ(o.setZ(), i32("SetZ", 0));
    } else if (cls == "MAModSubObjectRotate") {
        const auto& r = static_cast<const MAModSubObjectRotate&>(e);
        const Vec3 speed = bag.get("Rotation Speed", Variant::makeVec3(Vec3{})).asVec3();
        EXPECT_EQ(r.speed().x, speed.x);
        EXPECT_EQ(r.speed().y, speed.y);
        EXPECT_EQ(r.speed().z, speed.z);
        const char* const keys[3][3] = {{"ArcXStart", "ArcXEnd", "ArcXEnabled"},
                                        {"ArcYStart", "ArcYEnd", "ArcYEnabled"},
                                        {"ArcZStart", "ArcZEnd", "ArcZEnabled"}};
        for (int i = 0; i < 3; ++i) {
            EXPECT_EQ(r.arc(i).start, f32(keys[i][0], 0.0f));
            EXPECT_EQ(r.arc(i).end, f32(keys[i][1], 0.0f));
            EXPECT_EQ(r.arc(i).enabled, i32(keys[i][2], 0) != 0);
        }
    } else if (cls == "MAModSubObjectSound") {
        const auto& s = static_cast<const MAModSubObjectSound&>(e);
        EXPECT_EQ(s.soundResource(), cString(bag.get("SoundResource", Variant::makeString("")).asString()));
        EXPECT_EQ(s.minDist(), f32("SoundMinDist", 1.0f));
        EXPECT_EQ(s.maxDist(), f32("SoundMaxDist", 1000.0f));
        EXPECT_EQ(s.overrideDist(), i32("SoundOverrideDist", 1) != 0);
        EXPECT_EQ(s.loop(), i32("SoundLoop", 1) != 0);
        checkDelay(u32("Delay", 0));
    }
}

} // namespace

// Every .mtb file of Mission01.mgf: the records of G26's classes become
// entities of those classes (no stand-ins), loaded as their loaders read
// them; then the modifiers are activated (slot 9) and updated (slot 7) for
// three game frames against a target without a model.
TEST(RetailSubObjG26, Mission01ModifierTreesLoadAndRun) {
    MA_REQUIRE_GAME_DATA();
    game::test::registerUnits();
    const auto archive = ma::test::gameArchive("Mission01.mgf");
    ASSERT_TRUE(archive);
    std::map<std::string, int> perClass;
    PhysicsCensus census;
    int files = 0;
    int ran = 0;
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
        MoeEntity* target = game::test::make(lib, "MoeEntity");
        std::vector<MAModSubObject*> modifiers;
        for (std::size_t r = 0; r < entities.size(); ++r) {
            const std::string cls = className(stream->entities[r].classId);
            if (!kG26Classes.contains(cls))
                continue;
            ++perClass[cls];
            MoeEntity* e = entities[r];
            EXPECT_TRUE(e->isExactly(classId(cls))) << cls;
            EXPECT_EQ(e->standInFor(), 0u) << cls;
            EXPECT_FALSE(e->hasFlag(moe_flag::Loading));
            checkFields(*e, cls, stream->entities[r].makeBag(), census);
            auto* sub = static_cast<MAModSubObject*>(e);
            sub->setTarget(target);
            modifiers.push_back(sub);
        }
        gameTimer().reset(100.0);
        for (MAModSubObject* sub : modifiers)
            EXPECT_TRUE(sub->activate());
        for (int frame = 0; frame < 3; ++frame) {
            gameTimer().step(0.033, 1.0 + frame);
            for (MAModSubObject* sub : modifiers)
                sub->update(33);
        }
        for (MAModSubObject* sub : modifiers) {
            ++ran;
            // The target has no model: GetNode never binds and disables the
            // modifier (a Physics, Blink, Rotate or Sound modifier asks on its
            // first update at the latest; an Orient one only inside its time
            // window).
            EXPECT_EQ(sub->boundNode(), nullptr);
            if (!sub->isExactly(classId("MAModSubObjectOrient"))) {
                EXPECT_FALSE(sub->bindPending());
            }
        }
        EXPECT_TRUE(lib.pendingDeletes().empty()) << "no modifier deleted itself";
    }
    EXPECT_EQ(files, 158);
    // The census of the shipped trees (units.json): Mission01's .mtb files
    // hold 532 physics, 22 blink and 41 rotate modifiers, no orient and no
    // sound modifier.
    EXPECT_EQ(perClass["MAModSubObjectPhysics"], 532);
    EXPECT_EQ(perClass["MAModSubObjectBlink"], 22);
    EXPECT_EQ(perClass["MAModSubObjectRotate"], 41);
    EXPECT_EQ(perClass.count("MAModSubObjectOrient"), 0u);
    EXPECT_EQ(perClass.count("MAModSubObjectSound"), 0u);
    EXPECT_GT(ran, 0);
    for (const auto& [cls, n] : perClass)
        std::cout << "  " << cls << ": " << n << " in " << files << " .mtb files\n";
    std::cout << "  physics records: " << census.records << ", UseGravity set in " << census.useGravity
              << ", a Delay in " << census.withDelay << ", a Velocity in " << census.withVelocity
              << ", angle limits in " << census.withLimits << "\n";
}
