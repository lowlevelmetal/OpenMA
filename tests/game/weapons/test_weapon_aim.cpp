// Unit G43: the weapon group's aim and targeting helpers (MA 0x00114070-
// 0x00115f0f): the lead computations, the range and arc tests, the
// line-of-fire filter, the path-link choice and the obstacle probes on
// synthetic targets. The reference values are worked out by hand from the
// listing's formulas.

#include "core/Scalar.h"
#include "engine/ai/MoePathNode.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneNode.h"
#include "engine/spatial/DummySDS.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/entity/MACorporal.h"
#include "game/weapons/MAWpnGrp.h"
#include "game/world/World.h"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>

namespace ma::game {
namespace {

using engine::MoePathNode;

// A corporal with a body (made as activation makes it) at a position.
struct BodyCorporal : MACorporal {
    explicit BodyCorporal(const Vec3& at, float heading = 0.0f) {
        createPhysicsBody();
        physicsBody()->state().position = at;
        physicsBody()->state().heading = heading;
    }
};

class WeaponAim : public ::testing::Test {
protected:
    void SetUp() override {
        game::registerAll();
        World::destroy();
    }
    void TearDown() override { World::destroy(); }
};

// MA 0x001140a0: (sqrt(v^2 + 2ad) - v) / a, and its guards.
TEST_F(WeaponAim, TimeToReach) {
    EXPECT_EQ(MAWpnGrp::timeToReach(10.0f, 2.0f, 24.0f), 2.0); // (14 - 10) / 2
    EXPECT_EQ(MAWpnGrp::timeToReach(0.0f, 2.0f, 16.0f), 4.0);
    EXPECT_EQ(MAWpnGrp::timeToReach(-5.0f, 2.0f, 16.0f), 4.0); // a negative speed counts as 0
    EXPECT_EQ(MAWpnGrp::timeToReach(10.0f, 0.0f, 24.0f), 0.0);
    EXPECT_EQ(MAWpnGrp::timeToReach(10.0f, -1.0f, 24.0f), 0.0);
    EXPECT_EQ(MAWpnGrp::timeToReach(10.0f, 2.0f, 0.0f), 0.0);
}

// MA 0x00114070, 0x00114100, 0x00114120
TEST_F(WeaponAim, AnglesHeadingsAndFlatRanges) {
    EXPECT_EQ(MAWpnGrp::angleDifference(350.0f, 10.0f), -20.0);
    EXPECT_EQ(MAWpnGrp::angleDifference(10.0f, 350.0f), 20.0);
    EXPECT_EQ(MAWpnGrp::angleDifference(90.0f, 0.0f), 90.0);
    EXPECT_EQ(MAWpnGrp::headingOf({0.0f, 5.0f, 1.0f}), 0.0);
    EXPECT_NEAR(MAWpnGrp::headingOf({1.0f, 0.0f, 0.0f}), 1.5707963, 1e-7);
    EXPECT_TRUE(MAWpnGrp::withinRangeXZ({3.0f, 100.0f, 4.0f}, {}, 5.0f)); // the height is ignored
    EXPECT_FALSE(MAWpnGrp::withinRangeXZ({3.0f, 0.0f, 4.0f}, {}, 4.99f));
    // The listing's `TEST AH,1` after FCOMPP: an unordered comparison is out of
    // range.
    EXPECT_FALSE(MAWpnGrp::withinRangeXZ({3.0f, 0.0f, 4.0f}, {}, std::nanf("")));
    EXPECT_FALSE(MAWpnGrp::withinRangeXZ({std::nanf(""), 0.0f, 4.0f}, {}, 5.0f));
}

// MA 0x00114160: the best aligned link wins (the first of equals); the link
// to exclude only when it is the only one.
TEST_F(WeaponAim, PickNeighbourScoresTheLinks) {
    MoePathNode centre;
    MoePathNode east;
    MoePathNode north;
    MoePathNode northEast;
    centre.m_position = {10.0f, 0.0f, 10.0f};
    east.m_position = {20.0f, 0.0f, 10.0f};
    north.m_position = {10.0f, 0.0f, 30.0f};
    northEast.m_position = {20.0f, 0.0f, 20.0f};
    float dot = 7.0f;
    EXPECT_EQ(MAWpnGrp::pickNeighbour(&centre, {0.0f, 0.0f, 1.0f}, &dot, nullptr), nullptr);
    EXPECT_EQ(dot, 7.0f); // untouched without links
    centre.m_neighbours = {&east, &north, &northEast};
    EXPECT_EQ(MAWpnGrp::pickNeighbour(&centre, {0.0f, 0.0f, 5.0f}, &dot, nullptr), &north);
    EXPECT_EQ(dot, 1.0f);
    EXPECT_EQ(MAWpnGrp::pickNeighbour(&centre, {0.0f, 0.0f, 5.0f}, &dot, &north), &northEast);
    EXPECT_NEAR(dot, 0.70710678f, 1e-6f);
    EXPECT_EQ(MAWpnGrp::pickNeighbour(&centre, {1.0f, 0.0f, 0.0f}, &dot, nullptr), &east);
    centre.m_neighbours = {&north};
    EXPECT_EQ(MAWpnGrp::pickNeighbour(&centre, {1.0f, 0.0f, 0.0f}, &dot, &north), &north);
    EXPECT_EQ(dot, 0.0f);
    centre.m_neighbours.clear();
}

// MA 0x00114310, 0x001143b0: the range (with and without the height) and
// the arc about the shooter's heading (+Z at 0 degrees, +X at 90).
TEST_F(WeaponAim, RangeAndArc) {
    BodyCorporal shooter({0.0f, 0.0f, 0.0f}, 0.0f);
    BodyCorporal ahead({0.0f, 30.0f, 40.0f});
    BodyCorporal right({50.0f, 0.0f, 0.0f});
    MACorporal noBody;
    EXPECT_TRUE(MAWpnGrp::inRange(&ahead, &shooter, 50.0f, false));
    EXPECT_FALSE(MAWpnGrp::inRange(&ahead, &shooter, 49.9f, false));
    EXPECT_TRUE(MAWpnGrp::inRange(&ahead, &shooter, 40.0f, true));
    EXPECT_FALSE(MAWpnGrp::inRange(&noBody, &shooter, 1000.0f, false));
    // Unordered (`TEST AH,1` after FCOMPP): out of range.
    EXPECT_FALSE(MAWpnGrp::inRange(&ahead, &shooter, std::nanf(""), false));
    EXPECT_TRUE(MAWpnGrp::inArc(&ahead, &shooter, 40.0f)); // 36.9 degrees off the heading
    EXPECT_FALSE(MAWpnGrp::inArc(&ahead, &shooter, 30.0f));
    EXPECT_FALSE(MAWpnGrp::inArc(&right, &shooter, 80.0f)); // 90 degrees off
    shooter.physicsBody()->state().heading = 90.0f;
    EXPECT_TRUE(MAWpnGrp::inArc(&right, &shooter, 1.0f));
    // The shooter is neither a 'Mech with a torso nor a vehicle with a
    // turret: the torso and turret arcs are the body's.
    EXPECT_TRUE(MAWpnGrp::inTorsoArc(&right, &shooter, 1.0f));
    EXPECT_TRUE(MAWpnGrp::inTurretArc(&right, &shooter, 1.0f));
}

// MA 0x00114c40, 0x00114f90 on a hand-worked case: a muzzle at the origin, a
// target 16 ahead, an accelerating projectile (a = 2) from a still shooter
// (maximum speed 0) arrives after sqrt(2 * 2 * 16) / 2 = 4 s. The shooter's
// sideways velocity (3, 0, 0) against the line (0, 0, 1) gives k = -3 along
// (-1, 0, 0), so the sideways part is (3, 0, 0).
TEST_F(WeaponAim, LeadForEntitiesAndPoints) {
    BodyCorporal shooter({0.0f, 0.0f, 0.0f});
    BodyCorporal target({0.0f, 0.0f, 16.0f});
    target.physicsBody()->state().velocity = {0.0f, 0.0f, 5.0f};
    MAWpnGrp group;
    group.setFlight(false, false, false, 100.0f, 2.0f, 100.0f, 0.0f);
    const Vec3 muzzle{0.0f, 0.0f, 0.0f};

    Vec3 lead = MAWpnGrp::aimAtEntity(&shooter, muzzle, &target, &group, 0.5f, false);
    EXPECT_EQ(lead, (Vec3{0.0f, 0.0f, 10.0f})); // (0, 0, 5) * 4 * 0.5

    shooter.physicsBody()->state().velocity = {3.0f, 0.0f, 0.0f};
    lead = MAWpnGrp::aimAtEntity(&shooter, muzzle, &target, &group, 1.0f, false);
    EXPECT_EQ(lead, (Vec3{-12.0f, 0.0f, 20.0f}));
    // A locked seeker keeps the shooter's motion.
    group.setFlight(true, false, false, 100.0f, 2.0f, 100.0f, 0.0f);
    lead = MAWpnGrp::aimAtEntity(&shooter, muzzle, &target, &group, 1.0f, true);
    EXPECT_EQ(lead, (Vec3{0.0f, 0.0f, 20.0f}));
    // A swarmer without a swarm speed has no time of flight.
    group.setFlight(false, false, true, 100.0f, 2.0f, 0.0f, 0.0f);
    lead = MAWpnGrp::aimAtEntity(&shooter, muzzle, &target, &group, 1.0f, false);
    EXPECT_EQ(lead, (Vec3{0.0f, 0.0f, 0.0f}));
    // Swarmers: the swarm leg (4 at a = 2: 2 s) plus the rest at the
    // projectile's speed (12 / 6 = 2 s).
    group.setFlight(false, false, true, 6.0f, 2.0f, 10.0f, 4.0f);
    shooter.physicsBody()->state().velocity = {};
    lead = MAWpnGrp::aimAtEntity(&shooter, muzzle, &target, &group, 1.0f, false);
    EXPECT_EQ(lead, (Vec3{0.0f, 0.0f, 20.0f}));

    // Without a group the target's position; without a target nothing.
    EXPECT_EQ(MAWpnGrp::aimAtEntity(&shooter, muzzle, &target, nullptr, 1.0f, false),
              (Vec3{0.0f, 0.0f, 16.0f}));
    EXPECT_EQ(MAWpnGrp::aimAtEntity(&shooter, muzzle, nullptr, &group, 1.0f, false), Vec3{});

    // A point only corrects for the shooter's own sideways motion.
    group.setFlight(false, false, false, 100.0f, 2.0f, 100.0f, 0.0f);
    shooter.physicsBody()->state().velocity = {3.0f, 0.0f, 0.0f};
    EXPECT_EQ(MAWpnGrp::aimAtPoint(&shooter, muzzle, {0.0f, 0.0f, 16.0f}, &group, 1.0f),
              (Vec3{-12.0f, 0.0f, 0.0f}));
    EXPECT_EQ(MAWpnGrp::aimAtPoint(&shooter, muzzle, {1.0f, 2.0f, 3.0f}, nullptr, 1.0f),
              (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(MAWpnGrp::aimAtPoint(nullptr, muzzle, {1.0f, 2.0f, 3.0f}, &group, 1.0f), Vec3{});
}

// MA 0x00114ab0: the shooter, the target and the ignored entity never
// block; a collidable corporal does; an ownerless node does not.
TEST_F(WeaponAim, LineOfFireFilter) {
    MACorporal shooter;
    MACorporal target;
    MACorporal wall;
    MACorporal ghost;
    wall.setCollidable(true);
    LineOfFireFilter filter(&shooter, &target, &ghost);
    engine::SceneNode node;
    EXPECT_FALSE(filter.accept(&node));
    node.setOwner(static_cast<engine::MoeEntity*>(&shooter));
    EXPECT_FALSE(filter.accept(&node));
    node.setOwner(static_cast<engine::MoeEntity*>(&target));
    EXPECT_FALSE(filter.accept(&node));
    node.setOwner(static_cast<engine::MoeEntity*>(&ghost));
    EXPECT_FALSE(filter.accept(&node));
    node.setOwner(static_cast<engine::MoeEntity*>(&wall));
    EXPECT_TRUE(filter.accept(&node));
    wall.setCollidable(false);
    EXPECT_FALSE(filter.accept(&node)); // a plain corporal that is not collidable
    node.setOwner(nullptr);
}

// MA 0x00114b40 without a scene manager, 0x00115270 with an identity
// world matrix, 0x00115200 on a corporal that is no 'Mech.
TEST_F(WeaponAim, LineOfFireDirectionsAndCloaks) {
    BodyCorporal shooter({0.0f, 0.0f, 0.0f});
    BodyCorporal target({0.0f, 0.0f, 10.0f});
    EXPECT_TRUE(MAWpnGrp::hasLineOfFire({0.0f, 1.0f, 0.0f}, {0.0f, 1.0f, 10.0f}, &shooter, &target, 3));
    engine::SceneNode node;
    EXPECT_EQ(MAWpnGrp::worldToLocalDirection({1.0f, 2.0f, 3.0f}, &node), (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_FALSE(MAWpnGrp::isTargetCloaked(&shooter, &target));
}

// MA 0x00115300, 0x00115ac0 without a spatial database nor terrain info:
// nothing blocks, so the wanted direction is clear and comes back
// normalized; a zero-length probe finds nothing either.
TEST_F(WeaponAim, ClearDirectionWithoutObstacles) {
    BodyCorporal mover({0.0f, 0.0f, 0.0f});
    ObstacleHit hit;
    hit.flags = 0xffu;
    EXPECT_FALSE(MAWpnGrp::probeObstacles(&mover, {0.0f, 0.0f, 0.0f}, hit, 2.0f, true));
    EXPECT_EQ(hit.flags, 0xffu); // untouched by a zero-length probe
    EXPECT_FALSE(MAWpnGrp::probeObstacles(&mover, {0.0f, 0.0f, 20.0f}, hit, 2.0f, true));
    EXPECT_EQ(hit.flags, 0u);
    ClearDirectionRequest request;
    request.corporal = &mover;
    request.dir = {0.0f, 0.0f, 3.0f};
    request.probeLength = 20.0f;
    request.angleMax = 45.0f;
    request.tryBackward = true;
    Vec3 dir;
    EXPECT_TRUE(MAWpnGrp::findClearDirection(2.0f, request, dir, hit));
    EXPECT_EQ(dir, (Vec3{0.0f, 0.0f, 1.0f}));
}

// A scene node that reports a hit at a set distance along any ray, with a
// set normal (the query's details).
struct WallNode : engine::SceneNode {
    float at = 0.0f;
    Vec3 normal{0.0f, 0.0f, -1.0f};
    bool intersect(const engine::SceneQuery& query, engine::SceneQueryResult& result) override {
        if (query.length < at)
            return false;
        result.distance = at;
        result.point = normal;
        return true;
    }
};

// MA 0x00115300 on a synthetic set: the nearest candidate the corporal
// collides with blocks (its point along the ray, the ray's bit, 0x10 for a
// mover); one it does not collide with, a power-up or the corporal itself
// is skipped; FindClearDirection (MA 0x00115ac0) then turns away, or keeps
// the farthest blocked candidate beyond the minimum.
TEST_F(WeaponAim, ProbesScoreASyntheticObstacleSet) {
    engine::DummySDS sds;
    MAWpnGrp::setSpatialDatabaseForTests(&sds);
    BodyCorporal mover({0.0f, 0.0f, 0.0f});
    BodyCorporal wall({0.0f, 0.0f, 10.0f});
    wall.setCollidable(true);
    // MACorporal::ShouldCollideWith (slot 33) wants an executing corporal;
    // the probe skips its own UID and the one it passes through (0).
    wall.setFlags(wall.flags() | engine::moe_flag::ExecuteEnabled);
    mover.setUid(1);
    wall.setUid(2);
    WallNode wallNode;
    wallNode.at = 8.0f;
    wallNode.setOwner(static_cast<engine::MoeEntity*>(&wall));
    WallNode selfNode;
    selfNode.at = 1.0f;
    selfNode.setOwner(static_cast<engine::MoeEntity*>(&mover));
    engine::SceneNode ownerless;
    sds.insert(&ownerless, {}, 1.0f, 0);
    sds.insert(&selfNode, {}, 1.0f, 0);
    sds.insert(&wallNode, {0.0f, 0.0f, 10.0f}, 1.0f, 0);

    ObstacleHit hit;
    ASSERT_TRUE(MAWpnGrp::probeObstacles(&mover, {0.0f, 0.0f, 20.0f}, hit, 2.0f, false));
    EXPECT_EQ(hit.entity, &wall);
    EXPECT_EQ(hit.flags, 1u);
    EXPECT_EQ(hit.distance, 8.0f);
    EXPECT_EQ(hit.normal, (Vec3{0.0f, 0.0f, -1.0f}));
    // The ray starts 1.5 above the body.
    EXPECT_EQ(hit.point, (Vec3{0.0f, 1.5f, 8.0f}));
    // A probe shorter than the wall's distance passes.
    EXPECT_FALSE(MAWpnGrp::probeObstacles(&mover, {0.0f, 0.0f, 5.0f}, hit, 2.0f, false));
    // A wall the corporal does not collide with does not block.
    wall.setCollidable(false);
    EXPECT_FALSE(MAWpnGrp::probeObstacles(&mover, {0.0f, 0.0f, 20.0f}, hit, 2.0f, false));
    wall.setCollidable(true);

    // Every candidate meets the wall at 8 (the node answers any ray): with a
    // minimum below 8 the first farthest candidate is kept, above it nothing.
    ClearDirectionRequest request;
    request.corporal = &mover;
    request.dir = {0.0f, 0.0f, 1.0f};
    request.probeLength = 20.0f;
    request.angleMax = 30.0f;
    request.minDistance = 5.0f;
    Vec3 dir;
    EXPECT_TRUE(MAWpnGrp::findClearDirection(2.0f, request, dir, hit));
    EXPECT_EQ(dir, (Vec3{0.0f, 0.0f, 1.0f}));
    EXPECT_EQ(hit.distance, 8.0f);
    request.minDistance = 9.0f;
    EXPECT_FALSE(MAWpnGrp::findClearDirection(2.0f, request, dir, hit));
    // Shorter probes clear the wall: the wanted direction is free.
    request.probeLength = 5.0f;
    EXPECT_TRUE(MAWpnGrp::findClearDirection(2.0f, request, dir, hit));
    EXPECT_EQ(dir, (Vec3{0.0f, 0.0f, 1.0f}));

    // Every candidate blocked at 0: no candidate is the farthest. With a
    // negative minimum the original copies the stack slot before the first
    // candidate, where it built the last probe: probeLength times the last
    // candidate (the second turn, -30 * -0.017453292 radians), per float.
    wallNode.at = 0.0f;
    request.probeLength = 20.0f;
    request.minDistance = -1.0f;
    EXPECT_TRUE(MAWpnGrp::findClearDirection(2.0f, request, dir, hit));
    const Vec3 last =
        rotateY({0.0f, 0.0f, 1.0f}, static_cast<float>(-30.0 * std::bit_cast<float>(0xbc8efa35u)));
    EXPECT_EQ(dir, (Vec3{static_cast<float>(20.0 * last.x), static_cast<float>(20.0 * last.y),
                         static_cast<float>(20.0 * last.z)}));
    request.minDistance = 0.0f;
    EXPECT_FALSE(MAWpnGrp::findClearDirection(2.0f, request, dir, hit));

    MAWpnGrp::setSpatialDatabaseForTests(nullptr);
    wallNode.setOwner(nullptr);
    selfNode.setOwner(nullptr);
}

} // namespace
} // namespace ma::game
