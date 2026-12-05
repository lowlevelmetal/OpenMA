// Unit G04 on the retail data: every MACorporal of the first mission
// (\Missions\Mission01.wdf, loaded through MoeSystem::LoadRoot as the game
// loads it, with the global library as its templates) is a real MACorporal
// whose fields are its record's values, or the constructor's where the record
// has no key (MA 0x000eb280 MACorporal::MACorporal, 0x000ecee0
// MACorporal::LoadProperties, 0x00103ff0 MAEntity's LoadProperties). The
// reference is computed here from the same file's records.
#include "TestData.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeSystem.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/entity/MACorporal.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::MoeEntity;
using moe::Variant;

namespace {

std::unique_ptr<vfs::FileManager> bootFiles() {
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    auto files = vfs::mountPackages(source, vfs::bootPackagePaths(), false, &error);
    EXPECT_TRUE(files) << error;
    return files;
}

moe::EntityStream readStream(vfs::FileManager& files, const char* path) {
    vfs::StreamIO s;
    EXPECT_TRUE(s.open(&files, path, vfs::StreamIO::kRead)) << path;
    std::vector<std::byte> data(s.size());
    EXPECT_EQ(s.read(data), data.size());
    std::string error;
    auto stream = moe::readEntityStream(data, &error);
    EXPECT_TRUE(stream) << path << ": " << error;
    return stream ? std::move(*stream) : moe::EntityStream{};
}

// The expected value of a flag key: the record's int32 (or the slot's byte
// for the keys read with AsBool) when present, else the fallback.
bool flagOf(const moe::PropertyBag& bag, const char* key, bool fallback, bool asBool = false) {
    const Variant v = bag.get(key, Variant::makeInt32(fallback ? 1 : 0));
    return asBool ? v.asBool() : v.asInt32() != 0;
}

} // namespace

TEST(G04Retail, Mission01CorporalsLoadTheirRecords) {
    MA_REQUIRE_GAME_DATA();
    game::registerAll();
    const auto files = bootFiles();
    ASSERT_TRUE(files);

    engine::MoeSystem global;
    ASSERT_TRUE(global.createLibrary());
    global.setFileManager(files.get());
    ASSERT_TRUE(global.loadRoot("\\Templates\\GlobalEntities.wdf"));

    engine::MoeSystem level;
    ASSERT_TRUE(level.createLibrary());
    level.setFileManager(files.get());
    engine::MoeEntityLibrary& lib = *level.library();
    lib.setTemplateLibrary(global.library());
    ASSERT_TRUE(level.loadRoot("\\Missions\\Mission01.wdf"));
    const moe::EntityStream stream = readStream(*files, "\\Missions\\Mission01.wdf");

    // The entities in the library's list are the records in order.
    std::vector<MoeEntity*> entities;
    for (MoeEntity* e = lib.head(); e; e = e->next())
        entities.push_back(e);
    ASSERT_EQ(entities.size(), stream.entities.size());

    namespace cf = corporal_flag;
    const MACorporal defaults;
    int corporals = 0;
    for (std::size_t i = 0; i < entities.size(); ++i) {
        if (!entities[i]->isExactly(classId("MACorporal")))
            continue;
        ++corporals;
        const auto& c = static_cast<const MACorporal&>(*entities[i]);
        const moe::PropertyBag bag = stream.entities[i].makeBag();
        SCOPED_TRACE(c.description());

        // MAEntity's keys.
        EXPECT_EQ(c.hitPoints(), bag.get("MACurHitPoints", Variant::makeInt32(1)).asInt32());
        EXPECT_EQ(c.maxHitPoints(), bag.get("MAMaxHitPoints", Variant::makeInt32(1)).asInt32());
        EXPECT_EQ(c.nation(), bag.get("Nation", Variant::makeInt32(0)).asInt32());
        EXPECT_EQ(c.indestructible(), bag.get("Indestructible", Variant::makeInt32(0)).asInt32() != 0);
        EXPECT_EQ(c.shadowDiffuseFactor(),
                  bag.get("ShadowDiffuseFactor", Variant::makeFloat(1.0f)).asFloat());

        // The strings, the templates, the shadow type.
        EXPECT_EQ(c.modelPath(), bag.get("Corporal3DObj", Variant::makeString("")).asString());
        EXPECT_EQ(c.mtbPath(), bag.get("CorporalMTB", Variant::makeString("")).asString());
        EXPECT_EQ(c.soundEvent(), bag.get("SoundEvent", Variant::makeString("")).asString());
        EXPECT_EQ(c.decalMaterial(),
                  bag.get("CorporalDecalMaterial", Variant::makeString(defaults.decalMaterial())).asString());
        EXPECT_EQ(c.destroyedTemplate(), bag.get("CorporalDestroyed", Variant::makeUInt32(0)).asUInt32());
        EXPECT_EQ(c.hitEffect(), bag.get("HitEffect", Variant::makeUInt32(0)).asUInt32());
        EXPECT_EQ(c.destroyedEffect(), bag.get("DestroyedEffect", Variant::makeUInt32(0)).asUInt32());
        EXPECT_EQ(c.weaponLoadoutUid(), bag.get("WeaponLoadout", Variant::makeUInt32(0)).asUInt32());
        EXPECT_EQ(c.modelSwapDelay(), bag.get("ModelSwapDelay", Variant::makeFloat(0.0f)).asFloat());
        const std::int32_t shadowType = bag.get("CorporalShadowType", Variant::makeInt32(0)).asInt32();
        EXPECT_EQ(c.shadowType(), shadowType);

        // The physics info (no body before Activate).
        ASSERT_NE(c.physicsInfo(), nullptr);
        const CorporalPhysicsInfo& p = *c.physicsInfo();
        EXPECT_EQ(p.position, bag.get("CorporalPos", Variant::makeVec3(Vec3{})).asVec3());
        EXPECT_EQ(p.heading, bag.get("CorporalHeading", Variant::makeFloat(0.0f)).asFloat());
        EXPECT_EQ(p.mass, bag.get("CorporalMass", Variant::makeFloat(0.0f)).asFloat());
        EXPECT_EQ(p.maxSpeed, bag.get("CorporalMaxSpeed", Variant::makeFloat(0.0f)).asFloat());
        EXPECT_EQ(p.maxAccel, bag.get("CorporalMaxAccel", Variant::makeFloat(0.0f)).asFloat());
        EXPECT_EQ(p.maxAngularSpeed, bag.get("CorporalMaxAngularSpeed", Variant::makeFloat(0.0f)).asFloat());
        EXPECT_EQ(p.maxAngularAccel, bag.get("CorporalMaxAngularAccel", Variant::makeFloat(0.0f)).asFloat());
        EXPECT_EQ(p.gravity, bag.get("CorporalGravity", Variant::makeFloat(-10.0f)).asFloat());
        EXPECT_EQ(p.collision, bag.get("CorporalCollision", Variant::makeFloat(0.0f)).asFloat());
        EXPECT_EQ(c.initialHeight(), p.position.y);

        // The flag word, key by key over the constructor's 0x8008c424.
        std::uint32_t f = cf::ConstructorDefault;
        const auto set = [&](std::uint32_t mask, bool on) { f = on ? (f | mask) : (f & ~mask); };
        set(cf::LightsDisabled, flagOf(bag, "LightsDisabled", false));
        set(cf::LightsOn, flagOf(bag, "LightsOn", true));
        set(cf::ForceLandHeight, flagOf(bag, "CorporalForceLandHeight", false));
        set(cf::GameCritical, flagOf(bag, "CorporalGameCritical", false));
        set(cf::CastShadows, flagOf(bag, "CorporalCastShadows", true));
        if (shadowType == 0)
            f &= ~cf::CastShadows;
        set(cf::ForcesCameraUp, flagOf(bag, "ForcesCameraUp", false));
        set(cf::TransparentBlockingCamera, flagOf(bag, "TransparentBlockingCamera", false));
        set(cf::MechCrush, flagOf(bag, "MechStepDestroy", false));
        set(cf::TreeGroup, flagOf(bag, "TreeGroup", false));
        set(cf::MechTopples, flagOf(bag, "MechTopples", false, true));
        set(cf::IsFlammable, flagOf(bag, "IsFlammable", false));
        set(cf::IsCombustible, flagOf(bag, "IsCombustible", false, true));
        set(cf::Removed, flagOf(bag, "DontExecuteOrPoseExecute", false, true));
        EXPECT_EQ(c.corporalFlags(), f);
        EXPECT_EQ(c.forceLandHeight(), (f & cf::ForceLandHeight) != 0);

        // The constructor's values nothing loads.
        EXPECT_EQ(c.lastAttacker(), -1);
        EXPECT_EQ(c.respondState(), 2);
        EXPECT_EQ(c.damageThreshold(), 0u);
        EXPECT_EQ(c.byte80(), 1);
    }
    // Every record of class MACorporal became one (none is a stand-in).
    int records = 0;
    for (const auto& r : stream.entities)
        records += r.classId == classId("MACorporal") ? 1 : 0;
    EXPECT_GT(records, 0);
    EXPECT_EQ(corporals, records);
}
