// Unit G07: MAPhysicsBody and MAGroundProbeFilter without game data. The
// terrain (units G17 and E13) is still pending, so its height is 0 and its
// zone data absent: the tests check the rules on flat ground, the push and
// slide arithmetic, the steep-slope resolution on a slope contact and the
// probe's filter. Each test names the original function whose rule it
// checks; expected values are worked by hand from the listing.
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/core/GameTimer.h"
#include "engine/physics/MoePhysics.h"
#include "engine/scene/SceneNode.h"
#include "game/entity/MACorporal.h"
#include "game/mech/MAMover.h"
#include "game/mech/MAPhysicsBody.h"

#include <gtest/gtest.h>

using namespace ma;
using namespace ma::game;

namespace {

// A corporal whose collidable bit and flags the tests set.
struct TestCorporal : MACorporal {
    void setCollidableBit(bool on) { m_collidable = on; }
};

} // namespace

// MA 0x001871a0 MAPhysicsBody::MAPhysicsBody: MoePhysicsBody's state, the
// owner, the game's fields cleared; MA 0x001870d0 SetOwner.
TEST(G07Body, Constructor) {
    MAMover owner;
    MAPhysicsBody body(nullptr);
    EXPECT_EQ(body.owner(), nullptr);
    body.setOwner(&owner);
    EXPECT_EQ(body.owner(), &owner);
    EXPECT_EQ(body.slideTime(), 0.0f);
    EXPECT_FALSE(body.resting());
    EXPECT_FALSE(body.onBridge());
    EXPECT_FALSE(body.slopeContact());
    EXPECT_FALSE(body.pushing());
    EXPECT_FALSE(body.zoneMaskValid());
    EXPECT_EQ(body.pushDirection(), (Vec3{0.0f, 0.0f, 0.0f}));
    EXPECT_TRUE(body.steerToAngle()) << "MoePhysicsBody's defaults";
    EXPECT_EQ(body.gravity(), (Vec3{0.0f, -10.0f, 0.0f}));
}

// MA 0x00187140 AddSlopeContact and MA 0x00187170 (SetPush): each sets its
// flag and the shared direction and clears the other flag.
TEST(G07Body, SlopeContactAndPushExclude) {
    MAPhysicsBody body(nullptr);
    body.setSlopeContact(true, Vec3{0.0f, 0.5f, 0.5f});
    EXPECT_TRUE(body.slopeContact());
    EXPECT_FALSE(body.pushing());
    body.setPush(true, Vec3{1.0f, 0.0f, 0.0f});
    EXPECT_TRUE(body.pushing());
    EXPECT_FALSE(body.slopeContact());
    EXPECT_EQ(body.pushDirection(), (Vec3{1.0f, 0.0f, 0.0f}));
    body.setSlopeContact(true, Vec3{0.0f, 1.0f, 0.0f});
    EXPECT_FALSE(body.pushing());
}

// MA 0x00187520 MAPhysicsBody::IsOnGround: strictly less than 0.05 above the
// terrain (0 while unit G17 is pending).
TEST(G07Body, IsOnGround) {
    EXPECT_TRUE(MAPhysicsBody::isOnGround(Vec3{0.0f, 0.0f, 0.0f}));
    EXPECT_TRUE(MAPhysicsBody::isOnGround(Vec3{3.0f, 0.049f, 1.0f}));
    EXPECT_FALSE(MAPhysicsBody::isOnGround(Vec3{3.0f, 0.05f, 1.0f}));
    EXPECT_TRUE(MAPhysicsBody::isOnGround(Vec3{0.0f, -4.0f, 0.0f}));
}

// MA 0x001873e0 MAPhysicsBody::TerrainSlopeNormal on flat ground: (0, 4d^2,
// 0) normalized.
TEST(G07Body, TerrainSlopeNormalFlat) {
    Vec3 n{9.0f, 9.0f, 9.0f};
    MAPhysicsBody::terrainSlopeNormal(Vec3{10.0f, 2.0f, -3.0f}, n, 6.0f);
    EXPECT_EQ(n, (Vec3{0.0f, 1.0f, 0.0f}));
}

// MA 0x00187aa0 (ApplyPush): along the normalized push at min(50 * slide
// time, 70) per second for dt; the x step rounded before its sum, y and z
// not; the slide time grows by dt; the push is cleared.
TEST(G07Body, ApplyPush) {
    MAPhysicsBody body(nullptr);
    body.setPush(true, Vec3{3.0f, 0.0f, 4.0f});
    Vec3 pos{1.0f, 2.0f, 3.0f};
    Vec3 vel;
    body.applyPush(pos, vel, 1.0f, 0.1f);
    // normalized (0.6f, 0, 0.8f); speed 50.
    const float dx = 0.6f;
    const float dz = 0.8f;
    const auto tx = static_cast<float>(static_cast<X87>(dx) * 50.0f * 0.1f);
    const auto az = static_cast<float>(static_cast<X87>(dz) * 50.0f);
    EXPECT_EQ(pos.x, static_cast<float>(static_cast<X87>(tx) + 1.0f));
    EXPECT_EQ(pos.y, 2.0f);
    EXPECT_EQ(pos.z, static_cast<float>(static_cast<X87>(az) * 0.1f + 3.0f));
    EXPECT_FALSE(body.pushing());
    EXPECT_EQ(body.slideTime(), static_cast<float>(static_cast<X87>(0.1f) + 1.0f));

    // The ramp's cap: 50 * 2 = 100 becomes 70.
    MAPhysicsBody capped(nullptr);
    capped.setPush(true, Vec3{0.0f, 0.0f, 1.0f});
    Vec3 p2;
    capped.applyPush(p2, vel, 2.0f, 1.0f);
    EXPECT_EQ(p2.z, 70.0f);
    // Without the push nothing moves and the slide time is left.
    MAPhysicsBody idle(nullptr);
    Vec3 p3{5.0f, 5.0f, 5.0f};
    idle.applyPush(p3, vel, 2.0f, 1.0f);
    EXPECT_EQ(p3, (Vec3{5.0f, 5.0f, 5.0f}));
    EXPECT_EQ(idle.slideTime(), 0.0f);
}

// MA 0x00187790 MAPhysicsBody::ResolveSteepSlope: flat ground (slope 0) and
// no contact change nothing; a slope contact whose normal leans towards +x
// slides the position down the slope (+x and down) at the ramped speed,
// keeps the height (no terrain drop on a contact) and clears the contact.
TEST(G07Body, ResolveSteepSlope) {
    MAMover owner;
    MAPhysicsBody flat(&owner);
    Vec3 pos{0.0f, 10.0f, 0.0f};
    Vec3 vel;
    flat.resolveSteepSlope(pos, vel, 1.0f, 0.1f);
    EXPECT_EQ(pos, (Vec3{0.0f, 10.0f, 0.0f}));
    EXPECT_EQ(flat.slideTime(), 0.0f);

    MAPhysicsBody body(&owner);
    body.setSlopeContact(true, Vec3{0.6f, 0.8f, 0.0f});
    body.resolveSteepSlope(pos, vel, 1.0f, 0.1f);
    // Downhill (0.8, -0.6, ~0) at 50 per second for 0.1 s.
    EXPECT_NEAR(pos.x, 4.0f, 1e-4f);
    EXPECT_NEAR(pos.y, 7.0f, 1e-4f);
    EXPECT_NEAR(pos.z, 0.0f, 1e-4f);
    EXPECT_FALSE(body.slopeContact());
    EXPECT_EQ(body.slideTime(), static_cast<float>(static_cast<X87>(0.1f) + 1.0f));

    // A velocity already going down the slope would keep the position; on a
    // slope contact the body slides anyway.
    MAPhysicsBody downhill(&owner);
    downhill.setSlopeContact(true, Vec3{0.6f, 0.8f, 0.0f});
    Vec3 p2{0.0f, 0.0f, 0.0f};
    Vec3 down{5.0f, 0.0f, 0.0f};
    downhill.resolveSteepSlope(p2, down, 1.0f, 0.1f);
    EXPECT_NEAR(p2.x, 4.0f, 1e-4f);
}

// MA 0x00188150 MAPhysicsBody::Move on flat ground: a mover on the ground
// moves the velocity's length along the terrain (horizontally) from its
// state's position; no zones are known, so nothing blocks.
TEST(G07Body, MoveOnFlatGround) {
    MAMover owner;
    MAPhysicsBody body(&owner);
    body.state().position = Vec3{0.0f, 0.0f, 0.0f};
    Vec3 pos = body.state().position;
    Vec3 vel{10.0f, 0.0f, 0.0f};
    body.move(pos, vel, 100);
    const float dts = static_cast<float>(engine::MoePhysics::msToSeconds(100));
    const X87 length = static_cast<X87>(10.0f) * dts;
    EXPECT_EQ(pos.x, static_cast<float>(length));
    EXPECT_EQ(pos.y, 0.0f);
    EXPECT_EQ(pos.z, 0.0f);
    EXPECT_EQ(vel, (Vec3{10.0f, 0.0f, 0.0f}));
    EXPECT_EQ(body.slideTime(), 0.0f) << "Move clears the slide time";

    // A projectile keeps MoePhysicsBody's move.
    // (MAProjectile is unit G09's; a body without gravity keeps it too.)
    MAPhysicsBody floating(&owner);
    floating.setGravityDisabled(true);
    Vec3 p2{1.0f, 5.0f, 1.0f};
    Vec3 v2{0.0f, 0.0f, 10.0f};
    floating.move(p2, v2, 100);
    EXPECT_EQ(p2.y, 5.0f);
    EXPECT_EQ(p2.z,
              static_cast<float>(
                  static_cast<X87>(static_cast<float>(engine::MoePhysics::msToSeconds(100) * 10.0f)) + 1.0f));
}

// MA 0x00187d60 MAPhysicsBody::GetGroundHeight: the terrain's height for a
// corporal that is no mover; for a mover without a scene the probe finds
// nothing, so it rests on the terrain, and while resting near the terrain
// without contacts the probe is skipped.
TEST(G07Body, GroundHeight) {
    TestCorporal plain;
    MAPhysicsBody still(&plain);
    EXPECT_EQ(still.groundHeight(Vec3{0.0f, 3.0f, 0.0f}), 0.0);
    EXPECT_FALSE(still.resting());

    MAMover mover;
    MAPhysicsBody body(&mover);
    EXPECT_EQ(body.groundHeight(Vec3{0.0f, 0.2f, 0.0f}), 0.0);
    EXPECT_TRUE(body.resting());
    EXPECT_FALSE(body.onBridge());
    EXPECT_EQ(body.groundHeight(Vec3{0.0f, 0.3f, 0.0f}), 0.0);
    EXPECT_TRUE(body.resting());
}

// MA 0x00187210 MAGroundProbeFilter::Accept: not the prober itself, not an
// ownerless node, not a corporal that is not collidable or is a tree group;
// a collidable mover that does not crush is accepted.
TEST(G07Body, ProbeFilter) {
    MAMover self;
    MAMover other;
    TestCorporal corporal;
    MAGroundProbeFilter filter(&self);
    engine::SceneNode node;
    EXPECT_FALSE(filter.accept(&node)) << "no owner";
    node.setOwner(static_cast<engine::MoeEntity*>(&self));
    EXPECT_FALSE(filter.accept(&node)) << "the prober";
    node.setOwner(static_cast<engine::MoeEntity*>(&other));
    EXPECT_TRUE(filter.accept(&node));
    other.setCorporalFlags(other.corporalFlags() | corporal_flag::MechCrush);
    EXPECT_FALSE(filter.accept(&node)) << "a crushing mover";
    node.setOwner(static_cast<engine::MoeEntity*>(&corporal));
    EXPECT_FALSE(filter.accept(&node)) << "not collidable";
    corporal.setCollidableBit(true);
    EXPECT_TRUE(filter.accept(&node));
    corporal.setCorporalFlags(corporal.corporalFlags() | corporal_flag::TreeGroup);
    EXPECT_FALSE(filter.accept(&node)) << "a tree group";
}
