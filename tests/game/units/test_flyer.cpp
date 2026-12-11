// Unit G10: MAFlyer without game data: the constructor's values, the
// properties, the crash, the helicopter's hover and height hold, the bank,
// the crash's slowdown, the control slots. Each test names the original
// function whose rule it checks.
#include "core/Scalar.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/ai/MAFlyerAIBrain.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/mech/MAMessages.h"
#include "game/units/MAFlyer.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::gameTimer;
using moe::Variant;

namespace {

// A flyer with a body, whose protected state the tests set. The corporal's
// flag 0x4 is cleared so that completing a crash does not swap the model
// (MACorporal::OnDestroyedMessage, unit G04).
struct TestFlyer : MAFlyer {
    TestFlyer() {
        createPhysicsBody();
        m_corporalFlags &= ~corporal_flag::Flag4;
    }
    void setHelicopter(bool on) { m_isHelicopter = on; }
    void setPlane(bool on) { m_isPlane = on; }
    void setCrashing(bool on) { m_crashing = on; }
};

// A corporal that answers as an MABuilding (unit G20's class).
struct FakeBuilding : MACorporal {
    const moe::ClassInfo* classInfo() const override { return engine::moeClassInfo("MABuilding"); }
};

} // namespace

// MA 0x001115f0 MAFlyer::MAFlyer: engagement radius 100, heights 30 and 15,
// fire speed 0 and time 0.01, no flags, an empty destroyed message;
// MoeEntity's flag 0x8; collision type 2.
TEST(G10Flyer, Constructor) {
    MAFlyer f;
    EXPECT_EQ(f.flyerEngageRadius(), 100.0f);
    EXPECT_FALSE(f.isHelicopter());
    EXPECT_FALSE(f.isDropShip());
    EXPECT_FALSE(f.isPlane());
    EXPECT_FALSE(f.slowToFire());
    EXPECT_EQ(f.maxHeight(), 30.0f);
    EXPECT_EQ(f.defaultHeight(), 15.0f);
    EXPECT_EQ(f.maxFireSpeed(), 0.0f);
    EXPECT_EQ(f.atSpeedTime(), 0.01f);
    EXPECT_FALSE(f.crashing());
    EXPECT_EQ(f.crashMessage().type(), MADestroyedMsg::kType);
    EXPECT_EQ(f.crashMessage().receiver(), nullptr);
    EXPECT_NE(f.flags() & engine::moe_flag::Group, 0u);
    EXPECT_EQ(f.collisionType(), 2);
    EXPECT_EQ(f.classInfo()->name, "MAFlyer");
    EXPECT_STREQ(f.typeName(), "Flyer");
    EXPECT_FALSE(f.isValidParent(nullptr)); // MA 0x00137910
}

// MA 0x001122e0 MAFlyer::Create through the registry's factory.
TEST(G10Flyer, Factory) {
    registerAll(engine::registry());
    engine::MoeEntityLibrary lib;
    engine::MoeEntity* e = lib.createEntity(classId("MAFlyer"));
    ASSERT_NE(e, nullptr);
    EXPECT_NE(asFlyer(e), nullptr);
}

// MA 0x00112b60 / 0x00112590: the flags default to 0, the floats keep their
// values; MA 0x00111520 copies all but the heights.
TEST(G10Flyer, PropertiesAndCopy) {
    TestFlyer f;
    f.setHelicopter(true);
    moe::PropertyBag empty;
    ASSERT_TRUE(f.loadProperties(empty));
    EXPECT_FALSE(f.isHelicopter()) << "the default is 0";
    moe::PropertyBag bag;
    bag.set("IsPlane", Variant::makeInt32(1));
    bag.set("MaxHeight", Variant::makeFloat(60.0f));
    bag.set("DefaultHeight", Variant::makeFloat(40.0f));
    bag.set("AtSpeedTime", Variant::makeFloat(2.0f));
    bag.set("EngageRadius", Variant::makeFloat(150.0f));
    ASSERT_TRUE(f.loadProperties(bag));
    EXPECT_TRUE(f.isPlane());
    EXPECT_EQ(f.maxHeight(), 60.0f);
    EXPECT_EQ(f.atSpeedTime(), 2.0f);
    EXPECT_EQ(f.flyerEngageRadius(), 150.0f);

    moe::PropertyBag out;
    ASSERT_TRUE(f.saveProperties(out));
    EXPECT_EQ(out.get("IsPlane", Variant()).asInt32(), 1);
    EXPECT_EQ(out.get("DefaultHeight", Variant()).asFloat(), 40.0f);

    MAFlyer copy;
    copy.copyFrom(f, false);
    EXPECT_TRUE(copy.isPlane());
    EXPECT_EQ(copy.atSpeedTime(), 2.0f);
    EXPECT_EQ(copy.flyerEngageRadius(), 150.0f);
    EXPECT_EQ(copy.maxHeight(), 30.0f) << "the heights are not copied";
    EXPECT_EQ(copy.defaultHeight(), 15.0f);
}

// MA 0x00112560 and MA 0x00112390: a destroyed message starts the crash: no
// hit points, the message kept with the flyer as its sender, gravity (0,
// -20, 0) on, drive off, the horizontal velocity kept as free velocity.
TEST(G10Flyer, DestroyedStartsTheCrash) {
    TestFlyer f;
    f.setMaxHitPoints(50);
    f.setHitPoints(50);
    engine::MoePhysicsBody* body = f.physicsBody();
    ASSERT_NE(body, nullptr);
    body->setGravityDisabled(true);
    body->setPlanarHeading(true);
    body->state().velocity = Vec3{3.0f, -2.0f, 4.0f};
    MACorporal killer;
    MADestroyedMsg msg(&f, &killer);
    msg.flag18 = false;
    msg.impact.amount = 7.0f;
    f.handleMessage(msg);
    EXPECT_TRUE(f.crashing());
    EXPECT_EQ(f.hitPoints(), 0);
    EXPECT_EQ(f.hitPercent(), 0);
    EXPECT_EQ(f.crashMessage().sender(), static_cast<engine::MoeMsgReceiver*>(&f));
    EXPECT_EQ(f.crashMessage().receiver(), static_cast<engine::MoeMsgReceiver*>(&f));
    EXPECT_FALSE(f.crashMessage().flag18);
    EXPECT_EQ(f.crashMessage().impact.amount, 7.0f);
    EXPECT_EQ(body->gravity(), (Vec3{0.0f, -20.0f, 0.0f}));
    EXPECT_FALSE(body->gravityDisabled());
    EXPECT_FALSE(body->planarHeading());
    EXPECT_FALSE(body->driveEnabled());
    EXPECT_EQ(body->freeState().velocity, (Vec3{3.0f, 0.0f, 4.0f}));
}

// MA 0x00111c10: with no free velocity a helicopter bobs about the position
// it had: the first frame keeps it and starts at pi/2; each later frame y =
// the kept y + cos(phase), then the phase grows by the frame's seconds. The
// pitch steers to 5 degrees.
TEST(G10Flyer, HelicopterHoverBob) {
    gameTimer().reset(0.0);
    gameTimer().step(0.5, 1.0);
    TestFlyer f;
    f.setHelicopter(true);
    engine::MoePhysicsBody* body = f.physicsBody();
    body->state().position = Vec3{1.0f, 20.0f, 2.0f};
    f.updateHelicopter();
    EXPECT_TRUE(f.bobbing());
    EXPECT_EQ(f.bobPhase(), 1.5707964f);
    EXPECT_EQ(f.bobCentre(), (Vec3{1.0f, 20.0f, 2.0f}));
    EXPECT_EQ(body->targetState().pitch, 5.0f);

    f.updateHelicopter();
    EXPECT_EQ(body->state().position.y, static_cast<float>(20.0 + math::cos(1.5707964f)));
    EXPECT_EQ(f.bobPhase(), static_cast<float>(0.5 + 1.5707964f));
    f.updateHelicopter();
    EXPECT_EQ(body->state().position.y,
              static_cast<float>(20.0 + math::cos(static_cast<float>(0.5 + 1.5707964f))));
}

// MA 0x00111c10: moving, a helicopter steering to its angles that crossed
// the height its brain holds (brain +0x1ac, set to 0 here) stops at it; the roll steers to the yaw fraction
// times -40 above 5 degrees per second.
TEST(G10Flyer, HelicopterHeightHoldAndBank) {
    TestFlyer f;
    f.setHelicopter(true);
    static_cast<MAFlyerAIBrain*>(f.brain())->m_height = 0.0f;
    engine::MoePhysicsBody* body = f.physicsBody();
    body->setMaxRotationSpeed(90.0f);
    body->state().yawRate = 30.0f;
    body->freeState().velocity = Vec3{0.0f, -1.0f, 0.0f};
    body->prevState().position = Vec3{0.0f, 0.5f, 0.0f};
    body->state().position = Vec3{0.0f, -0.25f, 0.0f};
    f.updateHelicopter();
    EXPECT_EQ(body->state().position.y, 0.0f);
    EXPECT_EQ(body->freeState().velocity, (Vec3{}));
    const float fraction = static_cast<float>(30.0 / 90.0);
    EXPECT_EQ(body->targetState().roll, static_cast<float>(static_cast<double>(fraction) * -40.0));

    body->state().yawRate = 5.0f;
    f.updateHelicopter();
    EXPECT_EQ(body->targetState().roll, 0.0f) << "5 is not above 5";
}

// MA 0x00111c10 and MA 0x00111f40: a crashing flyer's horizontal free speed
// loses dt * 0.03 of itself (FastLength3), its y kept; its pitch steers to
// 75 degrees.
TEST(G10Flyer, CrashSlowdown) {
    gameTimer().reset(0.0);
    gameTimer().step(0.25, 1.0);
    TestFlyer f;
    f.setHelicopter(true);
    f.setCrashing(true);
    engine::MoePhysicsBody* body = f.physicsBody();
    body->freeState().velocity = Vec3{3.0f, -7.0f, 4.0f};
    f.updateHelicopter();
    const double length = math::fastLength3(3.0f, 0.0f, 4.0f);
    const auto k = static_cast<float>(-(0.25 * 0.03f * length) + length);
    Vec3 dir{3.0f, 0.0f, 4.0f};
    (void)dir.normalize();
    EXPECT_EQ(body->freeState().velocity, (Vec3{static_cast<float>(static_cast<double>(dir.x) * k), -7.0f,
                                                static_cast<float>(static_cast<double>(dir.z) * k)}));
    EXPECT_EQ(body->targetState().pitch, 75.0f);
}

// MA 0x00112190, 0x00112200, 0x00112270: the turn and throttle reach the
// body only in the air and not steering to an angle; the climb sets the free
// velocity to (0, 10 * value, 0) when not steering to an angle.
TEST(G10Flyer, ControlSlots) {
    TestFlyer f;
    engine::MoePhysicsBody* body = f.physicsBody();
    body->setMaxSpeed(20.0f);
    body->setSteerToAngle(false);
    f.setThrottle(0.5f);
    EXPECT_EQ(body->targetState().speed, 0.0f) << "on the ground";
    body->state().position.y = 10.0f;
    ASSERT_TRUE(body->isAirborne(body->state()));
    f.setThrottle(0.5f);
    EXPECT_EQ(body->targetState().speed, 10.0f);
    f.setClimb(0.5f);
    EXPECT_EQ(body->freeState().velocity, (Vec3{0.0f, 5.0f, 0.0f}));
    body->setSteerToAngle(true);
    f.setClimb(1.0f);
    EXPECT_EQ(body->freeState().velocity, (Vec3{0.0f, 5.0f, 0.0f}));
}

// MA 0x00111a80 MAFlyer::PostDamage: a crashing flyer that hits a building
// sends it a damage message carrying the impact with (5, 20, 0) at +0x04 and
// its own position at +0x20.
TEST(G10Flyer, CrashIntoBuilding) {
    engine::MoeMsgQueue::get().clear();
    TestFlyer f;
    f.setCrashing(true);
    f.physicsBody()->state().position = Vec3{4.0f, 5.0f, 6.0f};
    FakeBuilding building;
    MADamageMsg msg(&f, &building);
    msg.impact.amount = 12.0f;
    f.postDamage(msg);
    auto& queue = engine::MoeMsgQueue::get();
    ASSERT_EQ(queue.size(), 1u);
    const MADamageMsg* sent = MADamageMsg::from(*queue.front());
    ASSERT_NE(sent, nullptr);
    EXPECT_EQ(sent->receiver(), static_cast<engine::MoeMsgReceiver*>(&building));
    EXPECT_EQ(sent->sender(), static_cast<engine::MoeMsgReceiver*>(&f));
    EXPECT_EQ(sent->impact.invInertia, (Vec3{5.0f, 20.0f, 0.0f}));
    EXPECT_EQ(sent->impact.leverArm, (Vec3{4.0f, 5.0f, 6.0f}));
    EXPECT_EQ(sent->impact.amount, 12.0f);
    queue.clear();
}

// MA 0x00111f40: a plane's yaw fraction is of the turn limit at its velocity
// (TurnRateLimit with radius 5: the maximum rotation speed when it stands
// still); in the air the roll steers to -(70 * fraction) above 5 degrees per
// second of yaw, to 0 otherwise; on the ground the roll is left alone; a
// crashing plane pitches to 75 degrees.
TEST(G10Flyer, PlaneBank) {
    TestFlyer f;
    f.setPlane(true);
    engine::MoePhysicsBody* body = f.physicsBody();
    ASSERT_NE(body, nullptr);
    body->setMaxRotationSpeed(60.0f);
    body->state().position = Vec3{0.0f, 50.0f, 0.0f};
    body->state().groundHeight = 0.0f;
    ASSERT_TRUE(body->isAirborne(body->state()));
    body->state().yawRate = 30.0f;
    f.updatePlane();
    EXPECT_EQ(body->targetState().roll, -35.0f);
    EXPECT_EQ(body->targetState().pitch, 0.0f) << "no pitch target unless crashing";

    body->state().position = Vec3{0.0f, 0.0f, 0.0f};
    ASSERT_FALSE(body->isAirborne(body->state()));
    body->state().yawRate = -30.0f;
    f.updatePlane();
    EXPECT_EQ(body->targetState().roll, -35.0f) << "on the ground the roll is left alone";

    body->state().position = Vec3{0.0f, 50.0f, 0.0f};
    body->state().yawRate = -5.0f;
    f.updatePlane();
    EXPECT_EQ(body->targetState().roll, 0.0f) << "5 is not above 5";

    f.setCrashing(true);
    f.updatePlane();
    EXPECT_EQ(body->targetState().pitch, 75.0f);
}
