// Unit G10: MAVehicle without game data: the constructor's values, the
// property, the 'Mech's kick and its landing. Each test names the original
// function whose rule it checks.
#include "core/Random.h"
#include "core/Vector.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/mech/MAMessages.h"
#include "game/units/MAVehicle.h"
#include "game/world/GameRandom.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

using namespace ma;
using namespace ma::game;
using engine::classId;
using moe::Variant;

namespace {

// A vehicle with a body; the corporal's flag 0x4 is cleared so that being
// destroyed does not swap the model (MACorporal::OnDestroyedMessage, G04).
struct TestVehicle : MAVehicle {
    TestVehicle() {
        createPhysicsBody();
        m_corporalFlags &= ~corporal_flag::Flag4;
    }
    void setKickable(bool on) { m_mechKickable = on; }
};

// A corporal that answers as an MAMech (unit G05's class), with a body.
struct FakeMech : MACorporal {
    FakeMech() { createPhysicsBody(); }
    const moe::ClassInfo* classInfo() const override { return engine::moeClassInfo("MAMech"); }
};

} // namespace

// MA 0x0013b090 MAVehicle::MAVehicle: kickable, not kicked, the corporal's
// 0x1800, MoeEntity's 0x8, collision type 2; MA 0x0013b010 its name.
TEST(G10Vehicle, Constructor) {
    MAVehicle v;
    EXPECT_TRUE(v.mechKickable());
    EXPECT_FALSE(v.kicked());
    EXPECT_EQ(v.corporalFlags() & 0x1800u, 0x1800u);
    EXPECT_NE(v.flags() & engine::moe_flag::Group, 0u);
    EXPECT_EQ(v.collisionType(), 2);
    EXPECT_STREQ(v.typeName(), "Vehicle");
    EXPECT_EQ(v.classInfo()->name, "MAVehicle");
    EXPECT_EQ(v.kickMessage().type(), MADestroyedMsg::kType);
}

// MA 0x0013b8e0 / 0x0013b800: MechKickable is a bool whose default is the
// current value; MA 0x0013b040 copies it; MA 0x0013b420 through the factory.
TEST(G10Vehicle, PropertyCopyAndFactory) {
    TestVehicle v;
    moe::PropertyBag empty;
    ASSERT_TRUE(v.loadProperties(empty));
    EXPECT_TRUE(v.mechKickable());
    moe::PropertyBag bag;
    bag.set("MechKickable", Variant::makeBool(false));
    ASSERT_TRUE(v.loadProperties(bag));
    EXPECT_FALSE(v.mechKickable());
    moe::PropertyBag out;
    ASSERT_TRUE(v.saveProperties(out));
    EXPECT_FALSE(out.get("MechKickable", Variant::makeBool(true)).asBool());
    MAVehicle copy;
    copy.copyFrom(v, false);
    EXPECT_FALSE(copy.mechKickable());

    registerAll(engine::registry());
    engine::MoeEntityLibrary lib;
    EXPECT_NE(asVehicle(lib.createEntity(classId("MAVehicle"))), nullptr);
}

// MA 0x0013b7d0 and MA 0x0013b4d0: a 'Mech's kick keeps the message with the
// vehicle as its sender, takes the hit points, and throws the vehicle along
// the 'Mech's velocity times 0.04 of its mass, lifted by 0.03 of the mass
// times its speed, under a gravity of -100, tumbling. The velocity is first
// turned about Y (Vec3::RotateY) by a game RNG draw in [-pi/4, pi/4].
TEST(G10Vehicle, MechKick) {
    TestVehicle v;
    v.setMaxHitPoints(40);
    v.setHitPoints(40);
    FakeMech mech;
    engine::MoePhysicsBody* kicker = mech.physicsBody();
    kicker->setMass(50.0f);
    kicker->state().velocity = Vec3{4.0f, 0.0f, 2.0f};
    kicker->state().speed = 6.0f;
    MADestroyedMsg msg(&v, &mech);
    // The draw the kick will make, from a copy of the game RNG's state.
    MTRandom rng = static_cast<const MTRandom&>(GameRandom::get());
    const auto turn = static_cast<float>(rng.randFloatRange(-0.7853982f, 0.7853982f));
    const Vec3 turned = rotateY(Vec3{4.0f, 0.0f, 2.0f}, turn);
    v.handleMessage(msg);
    EXPECT_TRUE(v.kicked());
    EXPECT_EQ(v.hitPoints(), 0);
    EXPECT_EQ(v.kickMessage().sender(), static_cast<engine::MoeMsgReceiver*>(&v));
    engine::MoePhysicsBody* body = v.physicsBody();
    EXPECT_EQ(body->gravity(), (Vec3{0.0f, -100.0f, 0.0f}));
    EXPECT_FALSE(body->driveEnabled());
    EXPECT_FALSE(body->steerToAngle());
    const X87 share = static_cast<X87>(50.0f) * 0.04f;
    const X87 lift = static_cast<X87>(50.0f) * 0.03f * 6.0;
    EXPECT_EQ(body->freeState().velocity,
              (Vec3{static_cast<float>(turned.x * share),
                    static_cast<float>(static_cast<float>(turned.y * share) + lift),
                    static_cast<float>(turned.z * share)}));
    EXPECT_EQ(body->maxRotationSpeed(), 2000.0f);
    EXPECT_EQ(body->maxRotationAccel(), 4000.0f);
    EXPECT_TRUE(body->axisLocked(0));
    EXPECT_TRUE(body->axisLocked(1));
    EXPECT_FALSE(body->axisLocked(2));
    EXPECT_EQ(v.corporalFlags() & corporal_flag::AlignToTerrain, 0u);

    // A second destroyed message does nothing: the vehicle is kicked.
    v.setHitPoints(5);
    v.handleMessage(msg);
    EXPECT_EQ(v.hitPoints(), 5);
}

// MA 0x0013b4d0: a vehicle that is not kickable, or destroyed by something
// other than a 'Mech, is not kicked (MACorporal::OnDestroyedMessage).
TEST(G10Vehicle, NotKicked) {
    TestVehicle v;
    v.setKickable(false);
    FakeMech mech;
    MADestroyedMsg msg(&v, &mech);
    v.handleMessage(msg);
    EXPECT_FALSE(v.kicked());

    TestVehicle w;
    MACorporal other;
    MADestroyedMsg byOther(&w, &other);
    w.handleMessage(byOther);
    EXPECT_FALSE(w.kicked());
}

// MA 0x0013b4d0: a slow 'Mech's kick (a lift of 3 or less) destroys the
// vehicle at once; it still counts as kicked.
TEST(G10Vehicle, SlowKick) {
    TestVehicle v;
    FakeMech mech;
    mech.physicsBody()->setMass(10.0f);
    mech.physicsBody()->state().speed = 10.0f; // lift 10 * 0.03 * 10 = 3
    MADestroyedMsg msg(&v, &mech);
    v.handleMessage(msg);
    EXPECT_TRUE(v.kicked());
    EXPECT_EQ(v.physicsBody()->freeState().velocity, (Vec3{})) << "not thrown";
}
