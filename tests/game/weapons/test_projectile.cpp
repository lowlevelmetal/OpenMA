// Unit G09: MAProjectile and BlastDamage without game data: the
// constructor's values, the properties, templates, the fuse and barrel
// setters, the pitch helper, the message handler and the blast's filters.
// Each test names the original function whose rule it checks.
#include "core/Scalar.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeMsg.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/mech/MAMessages.h"
#include "game/weapons/BlastDamage.h"
#include "game/weapons/MAProjectile.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <limits>

using namespace ma;
using namespace ma::game;
using engine::classId;
using moe::Variant;

namespace {

// A projectile whose protected state the tests read.
struct TestProjectile : MAProjectile {
    std::uint32_t entityFlags() const { return m_flags; }
    std::int32_t collisionType() const { return m_collisionType; }
    std::int32_t throttled() const { return m_unknown11c; }
    std::uint32_t flags9c() const { return m_corporalFlags; }
};

} // namespace

// MA 0x00128ee0 MAProjectile::MAProjectile: straight, the swarm limits 8, 8,
// deltas 50, 50, 20, 20, swarm distance 20 and speed 200, the speed
// adjustments 1, no player; the group flag set, collision type 2, checked
// every frame, corporal flag 0x4000 off and 0x8000000 on.
TEST(G09Projectile, Constructor) {
    TestProjectile p;
    EXPECT_EQ(p.projectileType(), projectile_type::Straight);
    EXPECT_FALSE(p.seeker());
    EXPECT_FALSE(p.swarmer());
    EXPECT_EQ(p.playerIndex(), -1);
    EXPECT_EQ(p.swarmDistance(), 20.0f);
    EXPECT_EQ(p.swarmSpeed(), 200.0f);
    EXPECT_EQ(p.maxSpeedAdjust(), 1.0f);
    EXPECT_EQ(p.maxTorsoSpeedAdjust(), 1.0f);
    EXPECT_EQ(p.blast().radius(), 0.0f);
    EXPECT_EQ(p.splashDamage(), 0u);
    EXPECT_NE(p.entityFlags() & engine::moe_flag::Group, 0u);
    EXPECT_EQ(p.collisionType(), 2);
    EXPECT_EQ(p.throttled(), 0);
    EXPECT_EQ(p.flags9c() & 0x4000u, 0u);
    EXPECT_NE(p.flags9c() & 0x8000000u, 0u);
    EXPECT_STREQ(p.typeName(), "Projectile");
}

// MA 0x0012a1e0 MAProjectile::Create through the registry's factory (unit
// G09's registration).
TEST(G09Projectile, Factory) {
    registerAll(engine::registry());
    engine::MoeEntityLibrary lib;
    engine::MoeEntity* e = lib.createEntity(classId("MAProjectile"));
    ASSERT_NE(e, nullptr);
    EXPECT_TRUE(e->isExactly(classId("MAProjectile")));
    EXPECT_TRUE(e->isKindOf(classId("MAMover")));
    EXPECT_NE(asProjectile(e), nullptr);
}

// MA 0x0012c560 / 0x0012b170: the keys, the current values as defaults but
// CanKnockdown's (0), the bools as integers.
TEST(G09Projectile, Properties) {
    MAProjectile p;
    moe::PropertyBag bag;
    bag.set("ProjectileSeeker", Variant::makeInt32(1));
    bag.set("ProjectileType", Variant::makeInt32(2));
    bag.set("ProjectileHitEffectID", Variant::makeUInt32(0x101u));
    bag.set("ProjectileMissEffectID", Variant::makeUInt32(0x202u));
    bag.set("ProjectileDaage", Variant::makeUInt32(35u));
    bag.set("ProjectileSplashDamageRadius", Variant::makeFloat(6.5f));
    bag.set("ProjectileSDist", Variant::makeFloat(42.0f));
    bag.set("ProjectileSeekTurn", Variant::makeFloat(30.0f));
    bag.set("ProjectileIsLarge", Variant::makeInt32(1));
    bag.set("CanKnockdown", Variant::makeInt32(1));
    bag.set("MechTurnDegrees", Variant::makeFloat(12.0f));
    ASSERT_TRUE(p.loadProperties(bag));
    EXPECT_TRUE(p.seeker());
    EXPECT_EQ(p.projectileType(), projectile_type::Ballistic);
    EXPECT_EQ(p.hitEffect(), 0x101u);
    EXPECT_EQ(p.missEffect(), 0x202u);
    EXPECT_EQ(p.damage(), 35u);
    EXPECT_EQ(p.blast().radius(), 6.5f);
    EXPECT_EQ(p.swarmDistance(), 42.0f);
    EXPECT_EQ(p.swarmSpeed(), 200.0f) << "a missing key keeps the value";
    EXPECT_EQ(p.seekTurnRadius(), 30.0f);
    EXPECT_TRUE(p.isLarge());
    EXPECT_TRUE(p.canKnockdown());
    EXPECT_EQ(p.mechTurnDegrees(), 12.0f);

    moe::PropertyBag out;
    ASSERT_TRUE(p.saveProperties(out));
    EXPECT_EQ(out.get("ProjectileSeeker", Variant()).asInt32(), 1);
    EXPECT_EQ(out.get("ProjectileType", Variant()).asInt32(), 2);
    EXPECT_EQ(out.get("ProjectileDaage", Variant()).asUInt32(), 35u);
    EXPECT_EQ(out.get("ProjectileSSpeed", Variant()).asFloat(), 200.0f);
    EXPECT_EQ(out.get("ProjectileBarrel", Variant()).asUInt32(), 0u);
    EXPECT_EQ(out.get("CanKnockdown", Variant()).asInt32(), 1);

    // CanKnockdown's default is 0, not the current value.
    moe::PropertyBag empty;
    ASSERT_TRUE(p.loadProperties(empty));
    EXPECT_FALSE(p.canKnockdown());
    EXPECT_TRUE(p.seeker());
}

// MA 0x00128c90: the template settings come over, the flight state and the
// splash amount do not.
TEST(G09Projectile, CopyFrom) {
    MAProjectile src;
    moe::PropertyBag bag;
    bag.set("ProjectileSwarmer", Variant::makeInt32(1));
    bag.set("ProjectileSLH", Variant::makeFloat(3.0f));
    bag.set("ProjectileSeekDist", Variant::makeFloat(250.0f));
    ASSERT_TRUE(src.loadProperties(bag));
    src.blast().setAmount(99u);
    src.setPlayerIndex(2);
    MAProjectile dst;
    dst.copyFrom(src, false);
    EXPECT_TRUE(dst.swarmer());
    EXPECT_EQ(dst.seekDistance(), 250.0f);
    EXPECT_EQ(dst.splashDamage(), 0u);
    EXPECT_EQ(dst.playerIndex(), -1);
}

// MA 0x0012afb0 MAProjectile::Update: a fused straight shot dies once the
// game time reaches its fuse time. The test is ordered (FCOMP, TEST AH,1):
// a NaN fuse time never burns down.
TEST(G09Projectile, FuseBurnsDownOrdered) {
    registerAll(engine::registry());
    const auto diesWithFuse = [](float fuseTime) {
        engine::MoeEntityLibrary lib;
        MAProjectile* p = asProjectile(lib.createEntity(classId("MAProjectile")));
        if (p == nullptr)
            return false;
        p->setFuse(true, fuseTime, 0.0f);
        p->update(33);
        return p->hasFlag(engine::moe_flag::PendingDelete);
    };
    const double now = engine::gameTimer().gameTime();
    EXPECT_TRUE(diesWithFuse(static_cast<float>(now) - 1.0f));
    EXPECT_FALSE(diesWithFuse(static_cast<float>(now) + 1.0e6f));
    EXPECT_FALSE(diesWithFuse(std::numeric_limits<float>::quiet_NaN()));
}

// MA 0x00128ea0 MAProjectile::SetFuse; MA 0x00129ea0: no barrel, nothing.
TEST(G09Projectile, FuseAndBarrel) {
    MAProjectile p;
    p.setFuse(true, 12.5f, 40.0f);
    EXPECT_TRUE(p.fused());
    EXPECT_EQ(p.fuseTime(), 12.5f);
    EXPECT_EQ(p.fuseDamage(), 40.0f);
    p.setSeekDistance(10.0f);
    p.setBarrel(nullptr);
    EXPECT_EQ(p.barrelUid(), 0u);
    EXPECT_EQ(p.seekDistance(), 10.0f);
}

// MA 0x0012a050: atan2(-y, horizontal length) in degrees; flipped, the
// horizontal length negated.
TEST(G09Projectile, PitchOf) {
    const Vec3 down{0.0f, -1.0f, 1.0f};
    const auto across = static_cast<float>(math::sqrtClamped(1.0f));
    EXPECT_EQ(MAProjectile::pitchOf(down, false), math::atan2(1.0f, across) * 57.295776f);
    EXPECT_EQ(MAProjectile::pitchOf(down, true), math::atan2(1.0f, -across) * 57.295776f);
    EXPECT_NEAR(MAProjectile::pitchOf(down, false), 45.0, 1e-4);
    EXPECT_NEAR(MAProjectile::pitchOf(down, true), 135.0, 1e-4);
}

// MA 0x0012af80: only a damage message (0x65) is an impact; anything else is
// ignored (the projectile stays).
TEST(G09Projectile, OnlyDamageMessagesAreImpacts) {
    MAProjectile p;
    MAProjectile shooter;
    MADestroyedMsg other(static_cast<engine::MoeMsgReceiver*>(&p), &shooter); // type 0x66
    p.handleMessage(other);
    EXPECT_FALSE(p.hasFlag(engine::moe_flag::PendingDelete));
    // A damage message without a sender does nothing either.
    MADamageMsg damage(static_cast<engine::MoeMsgReceiver*>(&p), nullptr);
    p.handleMessage(damage);
    EXPECT_FALSE(p.hasFlag(engine::moe_flag::PendingDelete));
}

// MA 0x0018ecf0 BlastDamage::BlastDamage; MA 0x0018ef00: no radius or no
// amount, no query; the centre and source are kept. MA 0x0018ed10: nothing
// for a null entity or one that is no MAEntity.
TEST(G09Projectile, BlastFilters) {
    BlastDamage blast;
    EXPECT_EQ(blast.radius(), 0.0f);
    EXPECT_EQ(blast.amount(), 0u);
    MAProjectile source;
    blast.fire(Vec3{1.0f, 2.0f, 3.0f}, &source);
    EXPECT_EQ(blast.center(), (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(blast.source(), &source);
    const std::size_t queued = engine::MoeMsgQueue::get().size();
    blast.setRadius(10.0f);
    blast.damageEntity(nullptr);
    engine::MoeEntity plain;
    blast.damageEntity(&plain);
    // A projectile is never damaged by a blast.
    MAProjectile other;
    blast.damageEntity(&other);
    EXPECT_EQ(engine::MoeMsgQueue::get().size(), queued);
}
