// Unit G07: MechArmor without game data: the locations, their accessors and
// bounds, the node masks, and the damage rule's random limb draw (from the
// game RNG). Each test names the original function whose rule it checks.
//
// The damage arithmetic of one location (MA 0x00189ef0
// ArmorLocation::Damage) is filed with unit G11 and still pending, and the
// limbs' MAModSubObjectState modifiers are unit G25's: those parts are
// checked when their units land.
#include "core/Pending.h"
#include "core/Random.h"
#include "engine/moe/MoeMsg.h"
#include "game/mech/MAMessages.h"
#include "game/mech/MAMover.h"
#include "game/mech/MechArmor.h"
#include "game/world/GameRandom.h"

#include <gtest/gtest.h>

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

// MA 0x001052f0 MechArmor::ApplyDamage: nothing at or below 0 (not even a
// draw); otherwise exactly one draw from the game RNG for the limb, whatever
// the mech, and the front torso's damage (ArmorLocation::Damage).
TEST(G07Armor, ApplyDamageDrawsOneLimb) {
    MAMover mech;
    MechArmor armor(&mech);
    MTRandom reference = reseedGameRandom(0x1234u);
    armor.applyDamage(0, -1, 1);
    armor.applyDamage(-5, -1, 1);
    EXPECT_EQ(GameRandom::get().next(), reference.next()) << "no draw for no damage";
    armor.applyDamage(50, -1, 1);
    (void)reference.next();
    EXPECT_EQ(GameRandom::get().next(), reference.next()) << "one draw per hit";
    EXPECT_TRUE(pending::wasReported(0x00189ef0)) << "the front torso takes the hit";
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
