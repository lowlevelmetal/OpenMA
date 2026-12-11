// Unit G10 on the retail data: every unit of the first mission
// (\Missions\Mission01.wdf, loaded through MoeSystem::LoadRoot as the game
// loads it, with the global library as its templates) of the classes MAPerson,
// MAFlyer, MATurret, MATank, MAVehicle and MAElemental is a real object of its
// class whose fields are its record's values, or the defaults their
// LoadProperties give (MA 0x00111080, 0x00112b60, 0x001390c0, 0x0013a840,
// 0x0013b8e0). Then each gets its body (MACorporal::CreatePhysicsBody, as its
// activation would) and runs 300 game frames of 33 ms with its AI off: the
// bodies stay finite. The reference is computed here from the same file's
// records.
#include "TestData.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeSystem.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/units/MAElemental.h"
#include "game/units/MAFlyer.h"
#include "game/units/MAPerson.h"
#include "game/units/MATank.h"
#include "game/units/MATurret.h"
#include "game/units/MAVehicle.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <map>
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

constexpr std::array<const char*, 6> kUnitClasses = {"MAPerson", "MAFlyer",   "MATurret",
                                                     "MATank",   "MAVehicle", "MAElemental"};

float floatOf(const moe::PropertyBag& bag, const char* key, float fallback) {
    return bag.get(key, Variant::makeFloat(fallback)).asFloat();
}

bool flagOf(const moe::PropertyBag& bag, const char* key, bool fallback) {
    return bag.get(key, Variant::makeInt32(fallback ? 1 : 0)).asInt32() != 0;
}

bool finite(const Vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

} // namespace

TEST(G10Retail, Mission01UnitsLoadTheirRecordsAndRun) {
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

    std::vector<MoeEntity*> entities;
    for (MoeEntity* e = lib.head(); e; e = e->next())
        entities.push_back(e);
    ASSERT_EQ(entities.size(), stream.entities.size());

    // Every record of a unit class became an object of that class.
    std::map<std::string, int> records;
    std::map<std::string, int> objects;
    std::vector<MAMover*> units;
    for (std::size_t i = 0; i < entities.size(); ++i) {
        for (const char* name : kUnitClasses) {
            if (stream.entities[i].classId == classId(name))
                ++records[name];
            if (entities[i]->isExactly(classId(name))) {
                ++objects[name];
                units.push_back(static_cast<MAMover*>(entities[i]));
            }
        }
        const moe::PropertyBag bag = stream.entities[i].makeBag();
        SCOPED_TRACE(entities[i]->description());
        if (const MAPerson* p = asPerson(entities[i])) {
            EXPECT_EQ(p->isSoldier(), flagOf(bag, "PersonIsSoldier", false));
            EXPECT_EQ(p->personEngageRadius(), floatOf(bag, "EngageRadius", 100.0f));
            EXPECT_EQ(p->engageArc(), floatOf(bag, "EngageArc", 45.0f));
            EXPECT_EQ(p->pitchLimit(), floatOf(bag, "PitchLimit", 45.0f));
        } else if (const MAFlyer* f = asFlyer(entities[i])) {
            EXPECT_EQ(f->isHelicopter(), flagOf(bag, "IsHelicopter", false));
            EXPECT_EQ(f->isPlane(), flagOf(bag, "IsPlane", false));
            EXPECT_EQ(f->isDropShip(), flagOf(bag, "IsDropShip", false));
            EXPECT_EQ(f->maxHeight(), floatOf(bag, "MaxHeight", 30.0f));
            EXPECT_EQ(f->defaultHeight(), floatOf(bag, "DefaultHeight", 15.0f));
        } else if (MATurret* t = asTurret(entities[i])) {
            EXPECT_EQ(t->turretArc(), floatOf(bag, "TurretArc", 360.0f));
            EXPECT_EQ(t->turretBody().maxRotationSpeed(), floatOf(bag, "TurretSpeed", 120.0f));
            EXPECT_EQ(t->turretRadius(), floatOf(bag, "TurretRadius", 100.0f));
            EXPECT_EQ(t->acquireTime(), bag.get("AquireTime", Variant::makeUInt32(1000)).asUInt32());
            EXPECT_EQ(t->disengageTime(), bag.get("DisengageTime", Variant::makeUInt32(5000)).asUInt32());
            EXPECT_EQ(t->spotlight(), flagOf(bag, "SpotLightTurret", false));
        } else if (MATank* k = asTank(entities[i])) {
            EXPECT_EQ(k->turretArc(), floatOf(bag, "TurretArc", 360.0f));
            EXPECT_EQ(k->turretBody().maxRotationSpeed(), floatOf(bag, "TurretSpeed", 120.0f));
            EXPECT_EQ(k->isBoat(), flagOf(bag, "IsBoat", false));
            EXPECT_EQ(k->evasionArc(), floatOf(bag, "EvasionArc", 70.0f));
        } else if (const MAVehicle* v = asVehicle(entities[i])) {
            EXPECT_EQ(v->mechKickable(), bag.get("MechKickable", Variant::makeBool(true)).asBool());
        }
    }
    int total = 0;
    for (const char* name : kUnitClasses) {
        EXPECT_EQ(objects[name], records[name]) << name << ": none is a stand-in";
        total += records[name];
    }
    EXPECT_GT(records["MAPerson"], 0);
    EXPECT_GT(records["MATurret"], 0);
    EXPECT_GT(records["MATank"], 0);
    EXPECT_GT(records["MAVehicle"], 0);
    EXPECT_GT(records["MAFlyer"], 0);
    ASSERT_EQ(static_cast<int>(units.size()), total);

    // 300 game frames of 33 ms with the AI off (the brains, unit G11, are
    // pending anyway): MAMover's and each class's update run in tree order.
    for (MAMover* u : units) {
        u->setMoverFlags(u->moverFlags() & ~mover_flag::AiEnabled);
        u->createPhysicsBody();
    }
    engine::gameTimer().reset(0.0);
    for (int frame = 0; frame < 300; ++frame) {
        engine::gameTimer().step(0.033, 1.0);
        for (MAMover* u : units)
            u->update(33);
    }
    for (MAMover* u : units) {
        SCOPED_TRACE(u->description());
        ASSERT_NE(u->physicsBody(), nullptr);
        EXPECT_TRUE(finite(u->physicsBody()->state().position));
        EXPECT_TRUE(finite(u->physicsBody()->state().angles()));
    }
}
