// Unit G07: MechArmor without game data: the locations, their accessors and
// bounds, the node masks, and the damage rule's random limb draw (from the
// game RNG). Each test names the original function whose rule it checks.
//
// The limbs' MAModSubObjectState modifiers are unit G25's: the limb's share
// of a hit is checked with them in tests/game/subobj/test_g25_modifiers.cpp.
#include "core/Random.h"
#include "engine/moe/MoeMsg.h"
#include "game/mech/MAMessages.h"
#include "game/mech/MAMover.h"
#include "game/mech/MechArmor.h"
#include "game/world/GameRandom.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <limits>

using namespace ma;
using namespace ma::game;

namespace {

// The game RNG reseeded with `seed` (GameRandom's constructor takes the
// override), and a reference stream in the same state.
MTRandom reseedGameRandom(std::uint32_t seed) {
    GameRandom::setSeedOverride(seed);
    GameRandom::destroy();
    (void)GameRandom::get();
    GameRandom::setSeedOverride(std::nullopt);
    MTRandom reference;
    reference.seed(seed);
    return reference;
}

} // namespace

// MA 0x00104bb0 MechArmor::MechArmor: six locations of 1/1 hit points
// (100%) with their masks (the constructor MA 0x00189ed0's values first).
TEST(G07Armor, Constructor) {
    MAMover mech;
    const MechArmor armor(&mech);
    EXPECT_EQ(armor.owner(), &mech);
    const std::uint32_t masks[6] = {0x800, 0x800, 0x1000, 0x2000, 0x4000, 0x8000};
    for (int i = 0; i < 6; ++i) {
        EXPECT_EQ(armor.location(i).maxHitPoints, 1) << i;
        EXPECT_EQ(armor.location(i).hitPoints, 1) << i;
        EXPECT_EQ(armor.location(i).percent, 100) << i;
        EXPECT_EQ(armor.location(i).nodeMask, masks[i]) << i;
        EXPECT_FALSE(armor.location(i).ignoresDamage) << i;
    }
}

// MA 0x00104e00 SetMaxHP, 0x00104e30 SetCurHP, 0x00104e70 GetMaxHP,
// 0x00104e90 GetPercent, 0x00104eb0 GetCurHP: within 0..5 only; the
// percentage in 32-bit integers; -1, 0, -1 outside.
TEST(G07Armor, Accessors) {
    MechArmor armor(nullptr);
    armor.setMaxHitPoints(MechArmor::LeftArm, 300);
    EXPECT_EQ(armor.maxHitPoints(4), 300);
    EXPECT_EQ(armor.percent(4), 0) << "1 * 100 / 300";
    armor.setHitPoints(4, 200);
    EXPECT_EQ(armor.hitPoints(4), 200);
    EXPECT_EQ(armor.percent(4), 66);
    armor.setHitPoints(6, 5);
    armor.setMaxHitPoints(-1, 5);
    EXPECT_EQ(armor.maxHitPoints(6), -1);
    EXPECT_EQ(armor.hitPoints(-1), -1);
    EXPECT_EQ(armor.percent(6), 0);
    EXPECT_EQ(armor.percent(-1), 0);
}

// MA 0x00104f80 IsLocationDestroyed (below 1; outside 0..5 too, as -1) and
// MA 0x00104fb0 IsDestroyed (either torso).
TEST(G07Armor, Destroyed) {
    MechArmor armor(nullptr);
    EXPECT_FALSE(armor.isDestroyed());
    EXPECT_FALSE(armor.isLocationDestroyed(2));
    EXPECT_TRUE(armor.isLocationDestroyed(7));
    armor.setHitPoints(MechArmor::LeftLeg, 0);
    EXPECT_TRUE(armor.isLocationDestroyed(2));
    EXPECT_FALSE(armor.isDestroyed()) << "a leg is not the mech";
    armor.setHitPoints(MechArmor::BackTorso, 0);
    EXPECT_TRUE(armor.isDestroyed());
    armor.setHitPoints(MechArmor::BackTorso, 5);
    armor.setHitPoints(MechArmor::FrontTorso, -3);
    EXPECT_TRUE(armor.isDestroyed());
}

// MA 0x00104cd0 MechArmor::LocationFromNodeMask: the first bit of 0x800,
// 0x1000, 0x2000, 0x4000, 0x8000 (the back torso shares the front's bit).
TEST(G07Armor, LocationFromNodeMask) {
    EXPECT_EQ(MechArmor::locationFromNodeMask(0x800), 0);
    EXPECT_EQ(MechArmor::locationFromNodeMask(0x8800), 0);
    EXPECT_EQ(MechArmor::locationFromNodeMask(0x1000), 2);
    EXPECT_EQ(MechArmor::locationFromNodeMask(0x3000), 2);
    EXPECT_EQ(MechArmor::locationFromNodeMask(0x2000), 3);
    EXPECT_EQ(MechArmor::locationFromNodeMask(0x4000), 4);
    EXPECT_EQ(MechArmor::locationFromNodeMask(0x8000), 5);
    EXPECT_EQ(MechArmor::locationFromNodeMask(0x0), -1);
    EXPECT_EQ(MechArmor::locationFromNodeMask(0x400), -1);
    EXPECT_EQ(MechArmor::locationFromNodeMask(0x10000), -1);
}

// MA 0x00104f30 LocationFromHitNode: -1 without a mech or a node.
TEST(G07Armor, LocationFromHitNodeNeedsBoth) {
    MechArmor ownerless(nullptr);
    EXPECT_EQ(ownerless.locationFromHitNode(nullptr), -1);
    MAMover mech;
    MechArmor armor(&mech);
    EXPECT_EQ(armor.locationFromHitNode(nullptr), -1);
}

// MA 0x00105200: location 0 needs no modifier; a location with hit points
// takes the value and its percentage; one at 0 stays (false either way when
// the mech has no node).
TEST(G07Armor, SetLocationHitPoints) {
    MAMover mech;
    MechArmor armor(&mech);
    armor.setMaxHitPoints(0, 400);
    EXPECT_FALSE(armor.setLocationHitPoints(100, 0));
    EXPECT_EQ(armor.hitPoints(0), 100);
    EXPECT_EQ(armor.percent(0), 25);
    EXPECT_FALSE(armor.setLocationHitPoints(0, 0)) << "destroyed, but no node to cut";
    EXPECT_EQ(armor.hitPoints(0), 0);
    EXPECT_FALSE(armor.setLocationHitPoints(50, 0)) << "a location at 0 keeps 0";
    EXPECT_EQ(armor.hitPoints(0), 0);
    EXPECT_FALSE(armor.setLocationHitPoints(50, 4)) << "an arm needs its state modifier";
    EXPECT_EQ(armor.hitPoints(4), 1);
}

// MA 0x00189ef0 ArmorLocation::Damage: the hit points drop by the amount
// (a negative amount raises them), stop at 0 (also when the subtraction
// wraps), and the percentage follows in integers; a location that ignores
// damage answers false and keeps everything.
TEST(G07Armor, LocationDamage) {
    ArmorLocation l;
    l.maxHitPoints = 400;
    l.hitPoints = 400;
    EXPECT_TRUE(l.damage(50));
    EXPECT_EQ(l.hitPoints, 350);
    EXPECT_EQ(l.percent, 87) << "350 * 100 / 400, truncated";
    EXPECT_TRUE(l.damage(-20));
    EXPECT_EQ(l.hitPoints, 370);
    EXPECT_EQ(l.percent, 92);
    EXPECT_TRUE(l.damage(1000));
    EXPECT_EQ(l.hitPoints, 0);
    EXPECT_EQ(l.percent, 0);
    l.hitPoints = 1;
    EXPECT_TRUE(l.damage(std::numeric_limits<std::int32_t>::min()));
    EXPECT_EQ(l.hitPoints, 0) << "1 - INT32_MIN wraps negative: 0";
    l.hitPoints = 100;
    l.percent = 25;
    l.ignoresDamage = true;
    EXPECT_FALSE(l.damage(50));
    EXPECT_EQ(l.hitPoints, 100);
    EXPECT_EQ(l.percent, 25);
}

// MA 0x001052f0 MechArmor::ApplyDamage: nothing at or below 0 (not even a
// draw); otherwise exactly one draw from the game RNG for the limb, whatever
// the mech, and the front torso takes the amount in full (the limb's share
// needs its MAModSubObjectState, unit G25).
TEST(G07Armor, ApplyDamageDrawsOneLimb) {
    MAMover mech;
    MechArmor armor(&mech);
    for (std::int32_t i = 0; i < MechArmor::LocationCount; ++i) {
        armor.setMaxHitPoints(i, 400);
        armor.setHitPoints(i, 400);
    }
    MTRandom reference = reseedGameRandom(0x1234u);
    armor.applyDamage(0, -1, 1);
    armor.applyDamage(-5, -1, 1);
    EXPECT_EQ(GameRandom::get().next(), reference.next()) << "no draw for no damage";
    EXPECT_EQ(armor.hitPoints(0), 400);
    armor.applyDamage(50, -1, 1);
    (void)reference.next();
    EXPECT_EQ(GameRandom::get().next(), reference.next()) << "one draw per hit";
    EXPECT_EQ(armor.hitPoints(0), 350) << "the front torso takes the hit";
    EXPECT_EQ(armor.percent(0), 87);
    for (std::int32_t i = 1; i < MechArmor::LocationCount; ++i)
        EXPECT_EQ(armor.hitPoints(i), 400) << i;
    armor.applyDamage(500, -1, 1);
    EXPECT_EQ(armor.hitPoints(0), 0);
    EXPECT_TRUE(armor.isDestroyed());
}

// The limb ApplyDamage picks: {left arm, right arm, left leg, right leg}
// indexed by the draw's low two bits (MA 0x001052f0, the table built on its
// stack), checked against the reference stream for a run of hits.
TEST(G07Armor, LimbTable) {
    MTRandom reference(77u);
    int counts[6] = {};
    for (int i = 0; i < 400; ++i) {
        static constexpr int kLimbs[4] = {MechArmor::LeftArm, MechArmor::RightArm, MechArmor::LeftLeg,
                                          MechArmor::RightLeg};
        ++counts[kLimbs[reference.next() & 3u]];
    }
    EXPECT_EQ(counts[0] + counts[1], 0) << "the torsos are never drawn";
    EXPECT_EQ(counts[2] + counts[3] + counts[4] + counts[5], 400);
    for (int i = 2; i < 6; ++i)
        EXPECT_GT(counts[i], 50) << i;
}

// MA 0x00105530 (named MAMover::PreDamageLocations): a sender of no special
// class hands the impact's amount (truncated) to ApplyDamage, which draws
// once; an amount of 0 draws nothing.
TEST(G07Armor, DamageFromMessage) {
    MAMover mech;
    MAMover attacker;
    MechArmor armor(&mech);
    MTRandom reference = reseedGameRandom(99u);
    MADamageMsg none(&mech, &attacker);
    none.impact.amount = 0.75f; // truncated to 0
    armor.damageFromMessage(none);
    EXPECT_EQ(GameRandom::get().next(), reference.next());
    MADamageMsg some(&mech, &attacker);
    some.impact.amount = 12.9f;
    armor.damageFromMessage(some);
    (void)reference.next();
    EXPECT_EQ(GameRandom::get().next(), reference.next());
}
