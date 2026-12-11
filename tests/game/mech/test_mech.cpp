// Unit G05: MAMech without game data: the constructor's values, the
// factory, the animation table, the properties, heat, the air control, the
// jets, the throttle, the legs, the skins, the type-22 defense. Each test
// names the original function whose rule it checks; the expected values are
// worked out from the listing's operations by hand.
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/mech/MAMech.h"
#include "game/mech/MechArmor.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <limits>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::gameTimer;
using moe::Variant;

namespace {

// A mech with the body activation would give it (MACorporal::CreatePhysicsBody).
struct BodyMech : MAMech {
    BodyMech() { createPhysicsBody(); }
};

} // namespace

// MA 0x000f3cd0 MAMech::MAMech: type 12, the heat 20 / 20 / 2, the jets 3,
// 10 and 14 with 40 m/s both ways, the torso 60 deg/s and 1000 deg/s², the
// base turn 50, the death wait 5 s, every natural speed 1, the armour, the
// MoeEntity group flag, collision type 2; the torso body's rotation limits.
TEST(G05Mech, Constructor) {
    MAMech m;
    EXPECT_EQ(m.mechType(), 12);
    EXPECT_EQ(m.heatMax(), 20.0f);
    EXPECT_EQ(m.heat(), 0.0f);
    EXPECT_EQ(m.heatPercent(), 0);
    EXPECT_EQ(m.fuel(), 0.0f);
    EXPECT_EQ(m.jumpDuration(), 10.0f);
    EXPECT_EQ(m.turnRate(), 50.0f);
    EXPECT_FALSE(m.hasTorso());
    EXPECT_FALSE(m.isThrusting());
    EXPECT_FALSE(m.isJumping());
    EXPECT_FALSE(m.isDown());
    EXPECT_FALSE(m.running());
    EXPECT_EQ(m.skin(), "");
    EXPECT_EQ(m.leftArmLimb(), 0u);
    EXPECT_EQ(m.aiWeaponChange(), 0.0f);
    for (int i = 0; i < kMechAnimCount; ++i)
        EXPECT_EQ(m.animNaturalSpeed(i), 1.0f) << i;
    ASSERT_NE(m.armor(), nullptr);
    EXPECT_EQ(m.armor()->owner(), &m);
    EXPECT_NE(m.flags() & engine::moe_flag::Group, 0u);
    EXPECT_EQ(m.collisionType(), 2);
    EXPECT_EQ(m.torsoBody().maxRotationSpeed(), 60.0f);
    EXPECT_EQ(m.torsoBody().maxRotationAccel(), 1000.0f);
    EXPECT_TRUE(m.torsoBody().frozen());
    EXPECT_NE(m.brain(), nullptr) << "the embedded MAMechAIBrain (unit G11)";
    EXPECT_EQ(m.classInfo()->name, "MAMech");
    EXPECT_STREQ(m.typeName(), "Mech");
    EXPECT_TRUE(m.isKindOf(classId("MAMover")));
}

// MA 0x000f43b0 MAMech::Create through the registry (unit G05's registration).
TEST(G05Mech, Factory) {
    registerAll(engine::registry());
    engine::MoeEntityLibrary lib;
    engine::MoeEntity* e = lib.createEntity(classId("MAMech"));
    ASSERT_NE(e, nullptr);
    EXPECT_TRUE(e->isExactly(classId("MAMech")));
    EXPECT_NE(asMech(e), nullptr);
}

// MA 0x0034bf28: 26 entries; the walk's band 40..55 %, the run's 55..100 %,
// the backward walk negative, the turns at 100 %, the getups' shared key.
TEST(G05Mech, AnimationTable) {
    const auto& t = mechAnimTable();
    EXPECT_STREQ(t[0].name, "base");
    EXPECT_STREQ(t[0].key, "AnimStand");
    EXPECT_EQ(t[1].minPercent, 40.0f);
    EXPECT_EQ(t[1].maxPercent, 55.0f);
    EXPECT_EQ(t[2].maxPercent, 100.0f);
    EXPECT_EQ(t[6].minPercent, -55.0f);
    EXPECT_EQ(t[6].dir, -2);
    EXPECT_EQ(t[18].natural, 100.0f);
    EXPECT_EQ(t[21].legs, 4);
    EXPECT_EQ(t[21].link3, 23);
    EXPECT_STREQ(t[24].key, "AnimGetup");
    EXPECT_STREQ(t[25].key, "AnimGetup");
    EXPECT_STREQ(t[25].name, "getup right");
}

// MA 0x000f8f20 / 0x000f6b60: the keys round-trip; the armour through its
// setters; MechSkin defaults to "" (not the current skin); a type 22 never
// falls; the torso body takes its limits; RotateDuringFall and the AI's
// bytes as 0/1.
TEST(G05Mech, Properties) {
    MAMech a;
    a.setSkin("Red");
    moe::PropertyBag bag;
    bag.set("MechOrdinalType", Variant::makeInt32(7));
    bag.set("HeatMax", Variant::makeFloat(100.0f));
    bag.set("JumpjetDuration", Variant::makeFloat(4.0f));
    bag.set("FrontTorsoMaxHP", Variant::makeInt32(500));
    bag.set("FrontTorsoCurHP", Variant::makeInt32(400));
    bag.set("MaxSpeedTorsoRotation", Variant::makeFloat(90.0f));
    bag.set("MaxAccelTorsoRotation", Variant::makeFloat(500.0f));
    bag.set("KnockdownChance", Variant::makeFloat(25.0f));
    bag.set("AnimRun", Variant::makeFloat(12.5f));
    bag.set("AIWeaponChange", Variant::makeFloat(3.0f));
    ASSERT_TRUE(a.loadProperties(bag));
    EXPECT_EQ(a.mechType(), 7);
    EXPECT_EQ(a.skin(), "") << "MechSkin defaults to the empty string";
    EXPECT_EQ(a.jumpDuration(), 4.0f);
    EXPECT_EQ(a.armor()->maxHitPoints(0), 500);
    EXPECT_EQ(a.armor()->hitPoints(0), 400);
    EXPECT_EQ(a.armor()->percent(0), 80);
    EXPECT_EQ(a.torsoBody().maxRotationSpeed(), 90.0f);
    EXPECT_EQ(a.torsoBody().maxRotationAccel(), 500.0f);
    EXPECT_EQ(a.animNaturalSpeed(mech_anim::Run), 12.5f);
    EXPECT_EQ(a.aiWeaponChange(), 3.0f);

    moe::PropertyBag out;
    ASSERT_TRUE(a.saveProperties(out));
    MAMech b;
    ASSERT_TRUE(b.loadProperties(out));
    EXPECT_EQ(b.mechType(), 7);
    EXPECT_EQ(b.jumpDuration(), 4.0f);
    EXPECT_EQ(b.armor()->hitPoints(0), 400);
    EXPECT_EQ(b.animNaturalSpeed(mech_anim::Run), 12.5f);
    EXPECT_EQ(out.get("RotateDuringFall", Variant::makeInt32(-1)).asInt32(), 1);
    EXPECT_EQ(out.get("SlowToFire", Variant::makeInt32(-1)).asInt32(), 0);

    moe::PropertyBag special;
    special.set("MechOrdinalType", Variant::makeInt32(mech_type::Special22));
    special.set("KnockdownChance", Variant::makeFloat(25.0f));
    MAMech c;
    ASSERT_TRUE(c.loadProperties(special));
    moe::PropertyBag saved;
    c.saveProperties(saved);
    EXPECT_EQ(saved.get("KnockdownChance", Variant::makeFloat(-1.0f)).asFloat(), 0.0f);
}

// MA 0x000f63f0 MAMech::CopyFromTemplate: the settings and the armour come
// over; the skin only without keepIdentity.
TEST(G05Mech, CopyFromTemplate) {
    MAMech tmpl;
    moe::PropertyBag bag;
    bag.set("HeatMax", Variant::makeFloat(80.0f));
    bag.set("RightArmMaxHP", Variant::makeInt32(250));
    bag.set("RightArmCurHP", Variant::makeInt32(200));
    bag.set("MechRightArmLimb", Variant::makeUInt32(0x1234));
    tmpl.loadProperties(bag);
    tmpl.setSkin("Blue");
    MAMech kept;
    kept.setSkin("Mine");
    kept.copyFrom(tmpl, true);
    EXPECT_EQ(kept.heatMax(), 20.0f) << "the effective maximum (+0x590) is copied, HeatMax set by Activate";
    EXPECT_EQ(kept.armor()->maxHitPoints(5), 250);
    EXPECT_EQ(kept.armor()->hitPoints(5), 200);
    EXPECT_EQ(kept.rightArmLimb(), 0x1234u);
    EXPECT_EQ(kept.skin(), "Mine");
    MAMech fresh;
    fresh.copyFrom(tmpl, false);
    EXPECT_EQ(fresh.skin(), "Blue");
}

// MA 0x000ef050 MAMech::SetHeat: below 120 % kept, above capped; the
// percentage ftol(heat / maximum * 100); above 75 % the cloak's floor rises
// by (percent * 0.01f - 0.75f) * 1.0f.
TEST(G05Mech, SetHeat) {
    MAMech m; // maximum 20
    m.setHeat(10.0f);
    EXPECT_EQ(m.heat(), 10.0f);
    EXPECT_EQ(m.heatPercent(), 50);
    EXPECT_EQ(m.cloakFloorBonus(), 0.0f);
    m.setHeat(30.0f);
    EXPECT_EQ(m.heat(), static_cast<float>(static_cast<X87>(1.2f) * 20.0f)) << "capped at 120 %";
    EXPECT_EQ(m.heatPercent(), 120);
    const X87 fraction = static_cast<X87>(120) * static_cast<X87>(0.01f);
    EXPECT_EQ(m.cloakFloorBonus(), static_cast<float>((fraction - 0.75f) * 1.0f));
    m.setHeat(-1.0f);
    EXPECT_EQ(m.heat(), -1.0f) << "SetHeat itself does not clamp at 0 (UpdateHeat does)";
}

// MA 0x000f0b70 MAMech::UpdateHeat without terrain info: the mech cools by
// frame step * HeatCoolRate and never below 0.
TEST(G05Mech, UpdateHeatCools) {
    gameTimer().reset(0.0);
    gameTimer().step(0.5, 0.5);
    BodyMech m;
    m.setHeat(10.0f);
    m.updateHeat();
    EXPECT_EQ(m.heat(), static_cast<float>(10.0 - gameTimer().frameDt() * 2.0f));
    for (int i = 0; i < 20; ++i)
        m.updateHeat();
    EXPECT_EQ(m.heat(), 0.0f);
    EXPECT_EQ(m.heatPercent(), 0);
}

// MA 0x000f0a80 MAMech::ComputeAirControl (x87 review): at heading 0 the
// lateral input drives x and the forward input z, each at its maximum * the
// zone's jump scale (1) * the input.
TEST(G05Mech, AirControl) {
    BodyMech m;
    m.setAirLateral(0.5f);    // slot 52
    m.setJumpThrottle(0.25f); // slot 50
    Vec3 v;
    m.computeAirControl(v);
    EXPECT_EQ(v.x, 20.0f);
    EXPECT_EQ(v.y, 0.0f);
    EXPECT_EQ(v.z, 10.0f);
    m.clearAirInputs(); // slot 56
    m.computeAirControl(v);
    EXPECT_EQ(v.x, 0.0f);
    EXPECT_EQ(v.z, 0.0f);
}

// MA 0x000f0d60 MAMech::SetJumpJets: no fuel, no thrust; with fuel the jets
// thrust; MA 0x000ef4c0 (slot 47) fills or empties the jets.
TEST(G05Mech, JumpJets) {
    BodyMech m;
    EXPECT_FALSE(m.setJumpJets(true)) << "no fuel";
    m.setJumpRecharge(true);
    EXPECT_EQ(m.fuel(), m.jumpDuration());
    EXPECT_TRUE(m.setJumpJets(true));
    EXPECT_TRUE(m.isThrusting());
    EXPECT_TRUE(m.resourceInUse(7)) << "the jets' resource byte follows";
    EXPECT_FALSE(m.setJumpJets(false));
    m.setJumpRecharge(false);
    EXPECT_EQ(m.fuel(), 0.0f);
}

// MA 0x000f1110: no fuel, no height.
TEST(G05Mech, JumpReference) {
    BodyMech m;
    float t = -1.0f;
    EXPECT_EQ(m.computeJumpReference(0.0f, &t), 0.0);
    EXPECT_EQ(t, -1.0f) << "untouched without a step";
    // With the default jets and the body's gravity (-10) a full charge climbs.
    const X87 peak = m.computeJumpReference(m.jumpDuration(), &t);
    EXPECT_GT(peak, 1.0);
    EXPECT_GT(t, 0.0f);
}

// MA 0x000f0ec0 MAMech::SetThrottle (slot 49): on the ground and not steering
// to an angle, running from 70 %; the previous flag kept (MA 0x000eecd0).
TEST(G05Mech, GroundThrottleRunning) {
    BodyMech m;
    m.physicsBody()->setSteerToAngle(false);
    m.setGroundThrottle(0.8f);
    EXPECT_TRUE(m.running());
    m.setGroundThrottle(0.5f);
    EXPECT_FALSE(m.running());
    m.physicsBody()->setSteerToAngle(true);
    m.setGroundThrottle(0.9f);
    EXPECT_FALSE(m.running()) << "an AI-steered mech takes no throttle";
    // MA 0x000ef140 (slot 45): not thrusting, the ground's.
    m.physicsBody()->setSteerToAngle(false);
    m.setThrottle(1.0f);
    EXPECT_TRUE(m.running());
    // The listing's ordered compare (FCOM 70; TEST AH,1): NaN is not running.
    m.setGroundThrottle(std::numeric_limits<float>::quiet_NaN());
    EXPECT_FALSE(m.running());
}

// MA 0x000f01e0: the wanted animation follows the drive's target speed
// (the body's +0x8c state), not the speed the body has reached.
TEST(G05Mech, WantedAnimationFollowsTargetSpeed) {
    BodyMech m;
    engine::MoePhysicsBody* body = m.physicsBody();
    body->setMaxSpeed(10.0f);
    body->targetState().setSpeed(6.0f);
    body->state().setSpeed(0.0f);
    EXPECT_EQ(m.wantedAnimation(), mech_anim::Walk);
    body->targetState().setSpeed(-6.0f);
    EXPECT_EQ(m.wantedAnimation(), mech_anim::Back);
    body->targetState().setSpeed(0.0f);
    body->state().setSpeed(6.0f);
    EXPECT_EQ(m.wantedAnimation(), mech_anim::Base);
    // A NaN ratio stands (FCOMP 0.01; TEST AH,0x41: not greater).
    body->targetState().setSpeed(std::numeric_limits<float>::quiet_NaN());
    EXPECT_EQ(m.wantedAnimation(), mech_anim::Base);
}

// MA 0x000f2050: a NaN direction falls to the left, as the listing's
// ordered comparisons decide (sideways unless |x| < |z|, right only for x > 0).
TEST(G05Mech, FallDirectionNaN) {
    BodyMech m;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    EXPECT_EQ(m.chooseFallDirection(Vec3{nan, nan, nan}), 0);
}

// MA 0x000f0960 MAMech::UpdateLegDamageSpeed and MA 0x000eee80: a lost leg
// gimps the mech (75 % of its speed cap) and maps the walk set.
TEST(G05Mech, LegDamage) {
    BodyMech m;
    m.physicsBody()->setMaxSpeed(20.0f);
    m.armor()->setMaxHitPoints(2, 100);
    m.armor()->setHitPoints(2, 0);
    m.armor()->setMaxHitPoints(0, 100);
    m.armor()->setHitPoints(0, 100);
    m.armor()->setMaxHitPoints(1, 100);
    m.armor()->setHitPoints(1, 100);
    m.armor()->setMaxHitPoints(3, 100);
    m.armor()->setHitPoints(3, 100);
    m.updateLegDamageSpeed();
    EXPECT_TRUE(m.leftLegGimp());
    EXPECT_FALSE(m.rightLegGimp());
    EXPECT_EQ(m.physicsBody()->speedCap(), 15.0f);
    EXPECT_EQ(m.gimpAnimation(mech_anim::Base), mech_anim::LeftPoseGimp);
    EXPECT_EQ(m.gimpAnimation(mech_anim::Turn), mech_anim::LeftGimpTurn);
    EXPECT_EQ(m.gimpAnimation(mech_anim::Run), mech_anim::LeftGimp);
    m.updateLegDamageSpeed();
    EXPECT_EQ(m.physicsBody()->speedCap(), 15.0f) << "only the first loss";
    // A destroyed torso leaves no hit points.
    m.setHitPoints(50);
    m.armor()->setHitPoints(0, 0);
    m.updateLegDamageSpeed();
    EXPECT_EQ(m.hitPoints(), 0);
}

// MA 0x000f4eb0 MAMech::GetMultiplayerSkinName: "MP0n" up to 9, then "MPn".
TEST(G05Mech, MultiplayerSkin) {
    MAMech m;
    m.setMultiplayerSkin(0);
    EXPECT_EQ(m.skin(), "MP01");
    m.setMultiplayerSkin(8);
    EXPECT_EQ(m.skin(), "MP09");
    m.setMultiplayerSkin(9);
    EXPECT_EQ(m.skin(), "MP10");
    m.setMultiplayerSkin(11);
    EXPECT_EQ(m.skin(), "MP12");
}

// MA 0x000ef4f0 (slot 43): the type-22 mech's defense takes all its hit
// points (no network game, nothing sent).
TEST(G05Mech, SpecialMechDefenseDestroysIt) {
    MAMech m;
    moe::PropertyBag bag;
    bag.set("MechOrdinalType", Variant::makeInt32(mech_type::Special22));
    m.loadProperties(bag);
    m.setMaxHitPoints(300);
    m.setHitPoints(300);
    m.setDefense(true, false);
    EXPECT_EQ(m.hitPoints(), 0);
}

// MA 0x000ef5c0, 0x000ef5f0, 0x000ef620: without an MAPlayer parent the
// rumble is on, there is no port and no player.
TEST(G05Mech, PlayerHelpersWithoutAPlayer) {
    MAMech m;
    EXPECT_TRUE(m.playerRumbleOn());
    EXPECT_EQ(m.playerPort(), -1);
    EXPECT_EQ(m.playerIndex(), -1);
}

// MA 0x000f1290 MAMech::UpdateTerrainZone without terrain info: both scales
// 1, the speed cap the body's maximum.
TEST(G05Mech, TerrainZoneWithoutInfo) {
    BodyMech m;
    m.physicsBody()->setMaxSpeed(18.0f);
    m.physicsBody()->setSpeedCap(5.0f);
    m.updateTerrainZone(Vec3{});
    EXPECT_EQ(m.physicsBody()->speedCap(), 18.0f);
}
