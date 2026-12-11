// Unit G10: MATurret and MATank without game data: the constructors' values,
// the properties' defaults, the bodies' angles posed onto the track nodes,
// the tank's tilt and the boat flag the chassis reads. Each test names the
// original function whose rule it checks.
#include "core/Transform.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneNode.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/mech/MAMessages.h"
#include "game/units/MATank.h"
#include "game/units/MATurret.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

using namespace ma;
using namespace ma::game;
using engine::classId;
using moe::Variant;

namespace {

constexpr float kDegToRad = 0.017453292f; // MA 0x002ea128

float radians(float degrees) {
    return static_cast<float>(static_cast<X87>(degrees) * kDegToRad);
}

struct Euler {
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
};

Euler eulerOf(engine::SceneNode& node) {
    Euler e;
    node.rotation().getEuler(&e.yaw, &e.pitch, &e.roll);
    return e;
}

// A turret whose model node and track nodes the test gives. The model node
// and the corporal's GameCritical flag let MACorporal's sync run
// (MAGameState::ShouldSyncVisual: a node, near the camera or critical).
struct TestTurret : MATurret {
    engine::SceneNode model;
    TestTurret() {
        m_node = &model;
        m_corporalFlags |= corporal_flag::GameCritical;
    }
    ~TestTurret() override {
        m_node = nullptr;
        m_turretNode = nullptr;
        m_barrelNode = nullptr;
    }
    void setNodes(engine::SceneNode* turret, engine::SceneNode* barrel) {
        m_turretNode = turret;
        m_barrelNode = barrel;
    }
};

struct TestTank : MATank {
    engine::SceneNode model;
    TestTank() {
        createPhysicsBody();
        m_node = &model;
        m_corporalFlags |= corporal_flag::GameCritical;
        m_corporalFlags &= ~corporal_flag::AlignToTerrain; // no terrain here
    }
    ~TestTank() override {
        m_node = nullptr;
        m_turretNode = nullptr;
        m_barrelNode = nullptr;
    }
    void setNodes(engine::SceneNode* turret, engine::SceneNode* barrel) {
        m_turretNode = turret;
        m_barrelNode = barrel;
    }
    void setBoat(bool on) { m_isBoat = on; }
};

} // namespace

// MA 0x001381b0 MATurret::MATurret: arcs 270, 90 and 10, times 1000, pitches
// +-20, no spotlight; both bodies 120 deg/s and 1000 deg/s^2; MoeEntity's
// flag 0x8; collision type 2. MA 0x00138130: its name.
TEST(G10Turret, Constructor) {
    MATurret t;
    EXPECT_EQ(t.turretArc(), 270.0f);
    EXPECT_EQ(t.acquireArc(), 90.0f);
    EXPECT_EQ(t.firingArc(), 10.0f);
    EXPECT_EQ(t.acquireTime(), 1000u);
    EXPECT_EQ(t.disengageTime(), 1000u);
    EXPECT_EQ(t.maxPitch(), 20.0f);
    EXPECT_EQ(t.minPitch(), -20.0f);
    EXPECT_FALSE(t.spotlight());
    EXPECT_EQ(t.turretBody().maxRotationSpeed(), 120.0f);
    EXPECT_EQ(t.turretBody().maxRotationAccel(), 1000.0f);
    EXPECT_EQ(t.barrelBody().maxRotationSpeed(), 120.0f);
    EXPECT_EQ(t.barrelBody().maxRotationAccel(), 1000.0f);
    EXPECT_NE(t.flags() & engine::moe_flag::Group, 0u);
    EXPECT_EQ(t.collisionType(), 2);
    EXPECT_STREQ(t.typeName(), "Turret");
    EXPECT_EQ(t.classInfo()->name, "MATurret");
    MACorporal roof;
    EXPECT_TRUE(t.isValidParent(&roof)) << "MA 0x00137f50";
    EXPECT_EQ(t.slot26(), 0) << "the brain's slot 10 (MA 0x00190620): not engaged";
}

// MA 0x001390c0 / 0x00138a70: the defaults of a record without the keys are
// not the constructor's (TurretArc 360, TurretSpeed 120, TurretRadius 100,
// AquireArc 120, AquireTime 1000, DisengageTime 5000); the pitches and
// FiringArc keep theirs. MA 0x00138910 copies them and the turret speed.
TEST(G10Turret, PropertiesAndCopy) {
    MATurret t;
    moe::PropertyBag empty;
    ASSERT_TRUE(t.loadProperties(empty));
    EXPECT_EQ(t.turretArc(), 360.0f);
    EXPECT_EQ(t.turretBody().maxRotationSpeed(), 120.0f);
    EXPECT_EQ(t.turretRadius(), 100.0f);
    EXPECT_EQ(t.acquireArc(), 120.0f);
    EXPECT_EQ(t.acquireTime(), 1000u);
    EXPECT_EQ(t.disengageTime(), 5000u);
    EXPECT_EQ(t.minPitch(), -20.0f);
    EXPECT_EQ(t.firingArc(), 10.0f);

    moe::PropertyBag bag;
    bag.set("TurretSpeed", Variant::makeFloat(45.0f));
    bag.set("TurretRadius", Variant::makeFloat(250.0f));
    bag.set("SpotLightTurret", Variant::makeInt32(1));
    bag.set("MaxPitch", Variant::makeFloat(60.0f));
    ASSERT_TRUE(t.loadProperties(bag));
    EXPECT_EQ(t.turretBody().maxRotationSpeed(), 45.0f);
    EXPECT_TRUE(t.spotlight());
    moe::PropertyBag out;
    ASSERT_TRUE(t.saveProperties(out));
    EXPECT_EQ(out.get("TurretSpeed", Variant()).asFloat(), 45.0f);
    EXPECT_EQ(out.get("DisengageTime", Variant()).asUInt32(), 5000u);
    EXPECT_EQ(out.get("SpotLightTurret", Variant()).asInt32(), 1);

    MATurret copy;
    copy.copyFrom(t, false);
    EXPECT_EQ(copy.turretRadius(), 250.0f);
    EXPECT_EQ(copy.maxPitch(), 60.0f);
    EXPECT_TRUE(copy.spotlight());
    EXPECT_EQ(copy.turretBody().maxRotationSpeed(), 45.0f);
}

// MA 0x001387c0: the turret node takes the turret body's three angles; the
// barrel node, when its body steers to its angles, the barrel body's; one
// node for both takes the turret's yaw and roll and the barrel's pitch.
TEST(G10Turret, PosesTheTrackNodes) {
    TestTurret t;
    engine::SceneNode turret;
    engine::SceneNode barrel;
    t.setNodes(&turret, &barrel);
    t.turretBody().state().setAngles(Vec3{30.0f, 5.0f, 1.0f});
    t.barrelBody().state().setAngles(Vec3{2.0f, -12.0f, 3.0f});
    t.barrelBody().setSteerToAngle(true);
    ASSERT_TRUE(t.syncModelToBody(33));
    Euler e = eulerOf(turret);
    EXPECT_EQ(e.yaw, radians(30.0f));
    EXPECT_EQ(e.pitch, radians(5.0f));
    EXPECT_EQ(e.roll, radians(1.0f));
    e = eulerOf(barrel);
    EXPECT_EQ(e.yaw, radians(2.0f));
    EXPECT_EQ(e.pitch, radians(-12.0f));
    EXPECT_EQ(e.roll, radians(3.0f));

    engine::SceneNode both;
    t.setNodes(&both, &both);
    ASSERT_TRUE(t.syncModelToBody(33));
    e = eulerOf(both);
    EXPECT_EQ(e.yaw, radians(30.0f));
    EXPECT_EQ(e.pitch, radians(-12.0f));
    EXPECT_EQ(e.roll, radians(1.0f));
}

// MA 0x001399e0 MATank::MATank (assembly read): engage radius 100, firing
// arc 15, evasion arc 70, fire speed 0 and time 0.01, turret arc 270; the
// turret body 120 deg/s, the barrel's 10; the corporal's AlignToTerrain.
TEST(G10Tank, Constructor) {
    MATank t;
    EXPECT_EQ(t.tankEngageRadius(), 100.0f);
    EXPECT_EQ(t.firingArc(), 15.0f);
    EXPECT_EQ(t.evasionArc(), 70.0f);
    EXPECT_EQ(t.maxFireSpeed(), 0.0f);
    EXPECT_EQ(t.atSpeedTime(), 0.01f);
    EXPECT_EQ(t.turretArc(), 270.0f);
    EXPECT_FALSE(t.isBoat());
    EXPECT_FALSE(t.slowToFire());
    EXPECT_FALSE(t.evasionShot());
    EXPECT_EQ(t.turretBody().maxRotationSpeed(), 120.0f);
    EXPECT_EQ(t.barrelBody().maxRotationSpeed(), 10.0f);
    EXPECT_EQ(t.barrelBody().maxRotationAccel(), 1000.0f);
    EXPECT_NE(t.corporalFlags() & corporal_flag::AlignToTerrain, 0u);
    EXPECT_STREQ(t.typeName(), "Tank");
    EXPECT_EQ(t.classInfo()->name, "MATank");
}

// MA 0x0013a840 / 0x0013a1e0: TurretArc 360 and TurretSpeed 120 by default,
// IsBoat, SlowToFire and EvasionShot 0; MA 0x0013a080 copies them.
TEST(G10Tank, PropertiesAndCopy) {
    TestTank t;
    t.setBoat(true);
    moe::PropertyBag empty;
    ASSERT_TRUE(t.loadProperties(empty));
    EXPECT_EQ(t.turretArc(), 360.0f);
    EXPECT_FALSE(t.isBoat()) << "the default is 0";
    moe::PropertyBag bag;
    bag.set("IsBoat", Variant::makeInt32(1));
    bag.set("TurretSpeed", Variant::makeFloat(30.0f));
    bag.set("EvasionArc", Variant::makeFloat(40.0f));
    ASSERT_TRUE(t.loadProperties(bag));
    EXPECT_TRUE(t.isBoat());
    EXPECT_EQ(t.turretBody().maxRotationSpeed(), 30.0f);
    moe::PropertyBag out;
    ASSERT_TRUE(t.saveProperties(out));
    EXPECT_EQ(out.get("IsBoat", Variant()).asInt32(), 1);
    EXPECT_EQ(out.get("EvasionArc", Variant()).asFloat(), 40.0f);
    MATank copy;
    copy.copyFrom(t, false);
    EXPECT_TRUE(copy.isBoat());
    EXPECT_EQ(copy.evasionArc(), 40.0f);
    EXPECT_EQ(copy.turretBody().maxRotationSpeed(), 30.0f);
}

// MA 0x00139fa0 (assembly read): the turret node keeps its pitch and roll
// and takes the turret body's heading; the barrel node keeps its yaw and
// roll and takes the barrel body's pitch.
TEST(G10Tank, PosesTheTrackNodes) {
    TestTank t;
    engine::SceneNode turret;
    engine::SceneNode barrel;
    Transform tilt;
    tilt.setEuler(0.25f, 0.5f, 0.75f);
    turret.setRotation(tilt);
    barrel.setRotation(tilt);
    t.setNodes(&turret, &barrel);
    t.turretBody().state().heading = 40.0f;
    t.barrelBody().state().pitch = 8.0f;
    ASSERT_TRUE(t.syncModelToBody(33));
    Euler e = eulerOf(turret);
    EXPECT_EQ(e.yaw, radians(40.0f));
    EXPECT_EQ(e.pitch, 0.5f);
    EXPECT_EQ(e.roll, 0.75f);
    e = eulerOf(barrel);
    EXPECT_EQ(e.yaw, 0.25f);
    EXPECT_EQ(e.pitch, radians(8.0f));
    EXPECT_EQ(e.roll, 0.75f);
}

// MA 0x00139eb0: a projectile's hit tilts a tank once a frame (the flag MA
// 0x00139920 clears), never a boat; a person's hit does not move the body.
TEST(G10Tank, ProjectileTiltOncePerFrame) {
    struct FakeProjectile : MACorporal {
        const moe::ClassInfo* classInfo() const override { return engine::moeClassInfo("MAProjectile"); }
    } shot;
    TestTank t;
    MADamageMsg msg(&t, &shot);
    msg.impact.velocity = Vec3{0.0f, 1.0f, 0.0f};
    t.postDamage(msg);
    EXPECT_TRUE(t.tiltedThisFrame());
    t.update(33);
    EXPECT_FALSE(t.tiltedThisFrame());
    t.setBoat(true);
    t.postDamage(msg);
    EXPECT_FALSE(t.tiltedThisFrame()) << "a boat is not tilted";
}

// MA 0x0013a130 MATank::Create and MA 0x001389c0 MATurret::Create through
// the registry's factories.
TEST(G10Tank, Factories) {
    registerAll(engine::registry());
    engine::MoeEntityLibrary lib;
    EXPECT_NE(asTank(lib.createEntity(classId("MATank"))), nullptr);
    EXPECT_NE(asTurret(lib.createEntity(classId("MATurret"))), nullptr);
}
