// MoePhysicsBody (MA 0x00219d60 Step) with a retail mech's physics: the
// Uller template of \Templates\GlobalEntities.wdf (its Corporal* keys, as
// MACorporal::CreatePhysicsBody, MA 0x000e6350, hands them to the body:
// SetMass, SetMaxSpeed, SetMaxAccel, SetMaxRotationSpeed,
// SetMaxRotationAccel, gravity (0, g, 0), SetCollisionCoeff) dropped from 20
// units, driving at full throttle and turning at half rate for 300 game
// frames of 33 ms, against the reference model worked out from the listing.
// The base body stands on the flat ground y = 0 (MA 0x00212420): the
// terrain probe is MAPhysicsBody's (unit G07, terrain from unit E13).
#include "PhysicsReference.h"
#include "TestData.h"
#include "engine/bootstrap/Registry.h"
#include "engine/physics/MoePhysicsBody.h"
#include "moe/EntityStream.h"
#include "moe/PropertyBag.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"

#include <gtest/gtest.h>

#include <optional>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

std::optional<moe::PropertyBag> findTemplate(const char* className, const char* description) {
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    auto files = vfs::mountPackages(source, vfs::bootPackagePaths(), false, &error);
    EXPECT_TRUE(files) << error;
    if (!files)
        return std::nullopt;
    vfs::StreamIO s;
    if (!s.open(files.get(), "\\Templates\\GlobalEntities.wdf", vfs::StreamIO::kRead))
        return std::nullopt;
    std::vector<std::byte> data(s.size());
    EXPECT_EQ(s.read(data), data.size());
    auto stream = moe::readEntityStream(data, &error);
    EXPECT_TRUE(stream) << error;
    if (!stream)
        return std::nullopt;
    for (const auto& record : stream->entities) {
        if (record.classId != classId(className))
            continue;
        moe::PropertyBag bag = record.makeBag();
        if (bag.get("Description", moe::Variant::makeString("")).asString() == description)
            return bag;
    }
    return std::nullopt;
}

float key(const moe::PropertyBag& bag, const char* name) {
    const moe::Variant* v = bag.find(moe::PropertyBag::hashKey(name));
    EXPECT_TRUE(v) << name;
    return v ? v->asFloat() : 0.0f;
}

TEST(RetailPhysics, UllerDropsTurnsAndDrivesForTenSeconds) {
    MA_REQUIRE_GAME_DATA();
    const auto uller = findTemplate("MAMech", "Uller");
    ASSERT_TRUE(uller);
    const float mass = key(*uller, "CorporalMass");
    const float maxSpeed = key(*uller, "CorporalMaxSpeed");
    const float maxAccel = key(*uller, "CorporalMaxAccel");
    const float maxRot = key(*uller, "CorporalMaxAngularSpeed");
    const float maxRotAccel = key(*uller, "CorporalMaxAngularAccel");
    const float gravity = key(*uller, "CorporalGravity");
    const float coeff = key(*uller, "CorporalCollision");
    ASSERT_GT(maxSpeed, 0.0f);
    ASSERT_LT(gravity, 0.0f);

    MoePhysicsBody body;
    body.setMass(mass);
    body.setMaxSpeed(maxSpeed);
    body.setMaxAccel(maxAccel);
    body.setMaxRotationSpeed(maxRot);
    body.setMaxRotationAccel(maxRotAccel);
    body.setGravity({0.0f, gravity, 0.0f});
    body.setCollisionCoeff(coeff);
    body.setSteerToAngle(false);
    body.state().position.y = 20.0f;
    body.setThrottlePercent(100, true);
    body.setTurnPercent(50, 0, 0, true);

    engine::test::ReferenceGroundBody ref;
    ref.maxAccel = maxAccel;
    ref.maxRotAccel = maxRotAccel;
    ref.maxRot = maxRot;
    ref.gravityY = gravity;
    ref.targetSpeed = body.targetState().speed;
    ref.targetYawRate = body.targetState().yawRate;
    ref.y = 20.0f;

    int landedAt = -1;
    for (int frame = 0; frame < 300; ++frame) {
        body.step(33);
        ref.step(33);
        SCOPED_TRACE(frame);
        const MoeMotionState& s = body.state();
        ASSERT_EQ(s.position, Vec3(ref.x, ref.y, ref.z));
        ASSERT_EQ(s.velocity, Vec3(ref.vx, ref.vy, ref.vz));
        ASSERT_EQ(s.heading, ref.heading);
        ASSERT_EQ(s.yawRate, ref.yawRate);
        ASSERT_EQ(s.speed, ref.speed);
        ASSERT_EQ(body.freeState().velocity.y, ref.freeY);
        ASSERT_GE(s.position.y, 0.0f);
        if (landedAt < 0 && !body.isAirborne(s))
            landedAt = frame;
    }
    // A fall of 20 units at g = CorporalGravity takes sqrt(40 / -g) seconds.
    EXPECT_GT(landedAt, 0);
    EXPECT_LT(landedAt, 300);
    EXPECT_EQ(body.state().velocity.y, 0.0f);
    EXPECT_EQ(body.state().yawRate, body.targetState().yawRate);
    EXPECT_NEAR(body.state().speed, body.targetState().speed, 1e-3f);
}

} // namespace
