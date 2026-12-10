// Unit G07: MAMover without game data: the constructor's values, the
// properties, templates, parents, the defensive system's state machine and
// timing, the defense meter. Each test names the original function whose
// rule it checks.
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/mech/MAMover.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <limits>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::gameTimer;
using moe::Variant;

namespace {

// A mover whose protected state the tests set.
struct TestMover : MAMover {
    void configureDefense(std::int32_t type, float duration, float recharge) {
        m_defenseType = type;
        m_defenseDuration = duration;
        m_defenseRechargeTime = recharge;
    }
    void setHits(std::int32_t hp) { m_hitPoints = hp; }
};

} // namespace

// MA 0x00105ca0 MAMover::MAMover: flags 0x13, accuracy 100, accuracy radius
// 20 and override radius 10, cloak alpha 0.5, jammer pulse 1; MoeEntity's
// group flag cleared; collidable.
TEST(G07Mover, Constructor) {
    MAMover m;
    EXPECT_EQ(m.moverFlags(), 0x13u);
    EXPECT_EQ(m.baseAccuracy(), 100.0f);
    EXPECT_EQ(m.accuracyBonus(), 0.0f);
    EXPECT_EQ(m.accuracyTimeout(), 0.0f);
    EXPECT_EQ(m.accuracyRadius(), 20.0f);
    EXPECT_EQ(m.accuracyOverrideRadius(), 10.0f);
    EXPECT_EQ(m.engageRadius(), 0.0f);
    EXPECT_EQ(m.defenseType(), 0);
    EXPECT_EQ(m.defenseEndTime(), 0.0f);
    EXPECT_EQ(m.cloakAlpha(), 0.5f);
    EXPECT_EQ(m.cloakFloorBonus(), 0.0f);
    EXPECT_EQ(m.shieldUid(), 0u);
    EXPECT_EQ(m.jammerPulse(), 1.0f);
    EXPECT_FALSE(m.jammerRising());
    EXPECT_EQ(m.flags() & engine::moe_flag::Group, 0u);
    EXPECT_TRUE(m.isCollidable());
    EXPECT_EQ(m.classInfo()->name, "MAMover");
    EXPECT_TRUE(m.isKindOf(classId("MACorporal")));
}

// MA 0x00107040 MAMover::Create through the registry's factory (unit G07's
// registration).
TEST(G07Mover, Factory) {
    registerAll(engine::registry());
    engine::MoeEntityLibrary lib;
    engine::MoeEntity* e = lib.createEntity(classId("MAMover"));
    ASSERT_NE(e, nullptr);
    EXPECT_TRUE(e->isExactly(classId("MAMover")));
    EXPECT_NE(asMover(e), nullptr);
}

// MA 0x00105740 MAMover::IsValidParent: never without a parent.
TEST(G07Mover, IsValidParent) {
    MAMover m;
    EXPECT_FALSE(m.isValidParent(nullptr));
}

// MA 0x00107fe0 / 0x00107570: the keys, the current values as defaults, the
// two flag bits through m_bAIEnabled and OverrideEnable.
TEST(G07Mover, Properties) {
    MAMover m;
    moe::PropertyBag bag;
    bag.set("BaseAccuracy", Variant::makeFloat(75.0f));
    bag.set("AccuracyRadius", Variant::makeFloat(8.0f));
    bag.set("m_bAIEnabled", Variant::makeInt32(0));
    bag.set("EngageRadius", Variant::makeFloat(300.0f));
    bag.set("ShieldUID", Variant::makeUInt32(0x1234u));
    bag.set("DefensiveDuration", Variant::makeFloat(6.0f));
    bag.set("DefenseRechargeTime", Variant::makeFloat(20.0f));
    bag.set("DefenseType", Variant::makeInt32(2));
    bag.set("FireTime", Variant::makeFloat(1.5f));
    ASSERT_TRUE(m.loadProperties(bag));
    EXPECT_EQ(m.baseAccuracy(), 75.0f);
    EXPECT_EQ(m.accuracyRadius(), 8.0f);
    EXPECT_EQ(m.accuracyOverrideRadius(), 10.0f) << "a missing key keeps the value";
    EXPECT_EQ(m.moverFlags(), 0x12u) << "AI off, OverrideEnable kept";
    EXPECT_EQ(m.engageRadius(), 300.0f);
    EXPECT_EQ(m.shieldUid(), 0x1234u);
    EXPECT_EQ(m.defenseDuration(), 6.0f);
    EXPECT_EQ(m.defenseRechargeTime(), 20.0f);
    EXPECT_EQ(m.defenseType(), 2);
    EXPECT_EQ(m.fireTime(), 1.5f);

    moe::PropertyBag out;
    ASSERT_TRUE(m.saveProperties(out));
    EXPECT_EQ(out.get("BaseAccuracy", Variant()).asFloat(), 75.0f);
    EXPECT_EQ(out.get("m_bAIEnabled", Variant()).asInt32(), 0);
    EXPECT_EQ(out.get("OverrideEnable", Variant()).asInt32(), 1);
    EXPECT_EQ(out.get("ShieldUID", Variant()).asUInt32(), 0x1234u);
    EXPECT_EQ(out.get("DefenseType", Variant()).asInt32(), 2);
    EXPECT_EQ(out.get("AccuracyOverrideRadius", Variant()).asFloat(), 10.0f);
}

// MA 0x00105aa0 MAMover::CopyFrom: the settings and the defense's on and
// recharging bits always; the AI and override bits only without
// keepIdentity.
TEST(G07Mover, CopyFrom) {
    MAMover src;
    moe::PropertyBag bag;
    bag.set("BaseAccuracy", Variant::makeFloat(40.0f));
    bag.set("m_bAIEnabled", Variant::makeInt32(0));
    bag.set("OverrideEnable", Variant::makeInt32(0));
    bag.set("DefenseType", Variant::makeInt32(4));
    ASSERT_TRUE(src.loadProperties(bag));
    src.setMoverFlags(src.moverFlags() | mover_flag::DefenseOn);
    MAMover kept;
    kept.copyFrom(src, true);
    EXPECT_EQ(kept.baseAccuracy(), 40.0f);
    EXPECT_EQ(kept.defenseType(), 4);
    EXPECT_EQ(kept.moverFlags(), 0x13u | mover_flag::DefenseOn);
    MAMover taken;
    taken.copyFrom(src, false);
    EXPECT_EQ(taken.moverFlags(), 0x10u | mover_flag::DefenseOn);
}

// MA 0x00105bd0: [0, 100]; NaN stays.
TEST(G07Mover, SetBaseAccuracy) {
    MAMover m;
    m.setBaseAccuracy(140.0f);
    EXPECT_EQ(m.baseAccuracy(), 100.0f);
    m.setBaseAccuracy(-2.0f);
    EXPECT_EQ(m.baseAccuracy(), 0.0f);
    m.setBaseAccuracy(55.0f);
    EXPECT_EQ(m.baseAccuracy(), 55.0f);
    m.setBaseAccuracy(std::numeric_limits<float>::quiet_NaN());
    EXPECT_TRUE(m.baseAccuracy() != m.baseAccuracy());
}

// MA 0x00107320 (named MAMover::DeactivateDefense): on: on until now + the
// duration; on again while on, or anything while recharging, changes
// nothing; off: recharging until now + the recharge time; no hit points, no
// change. (Type 0 has no visual, so no node is needed.)
TEST(G07Mover, SetDefenseStateMachine) {
    gameTimer().reset(10.0);
    TestMover m;
    m.configureDefense(0, 4.0f, 8.0f);
    m.setDefense(true, true);
    EXPECT_EQ(m.moverFlags() & (mover_flag::DefenseOn | mover_flag::Recharging), 0u)
        << "type 0 has no visual to switch the on bit";
    EXPECT_EQ(m.defenseEndTime(), 14.0f);
    m.setDefense(false, true);
    EXPECT_NE(m.moverFlags() & mover_flag::Recharging, 0u);
    EXPECT_EQ(m.defenseEndTime(), 18.0f);
    gameTimer().reset(11.0);
    m.setDefense(true, true);
    EXPECT_EQ(m.defenseEndTime(), 18.0f) << "too fast: still recharging";
    TestMover dead;
    dead.configureDefense(0, 4.0f, 8.0f);
    dead.setHits(0);
    dead.setDefense(true, true);
    EXPECT_EQ(dead.defenseEndTime(), 0.0f);
}

// MA 0x00107270 MAMover::UpdateDefense: with a duration, a recharge whose end
// passed clears its bit; an active defense past its end is switched off
// (slot 43), which starts the recharge.
TEST(G07Mover, UpdateDefenseTiming) {
    gameTimer().reset(100.0);
    TestMover m;
    m.configureDefense(0, 2.0f, 5.0f);
    m.setMoverFlags(m.moverFlags() | mover_flag::Recharging);
    m.setDefenseEndTime(100.5f);
    m.updateDefense();
    EXPECT_NE(m.moverFlags() & mover_flag::Recharging, 0u) << "not yet";
    gameTimer().reset(100.75);
    m.updateDefense();
    EXPECT_EQ(m.moverFlags() & mover_flag::Recharging, 0u);

    m.setMoverFlags(m.moverFlags() | mover_flag::DefenseOn);
    m.setDefenseEndTime(100.5f);
    m.updateDefense();
    EXPECT_NE(m.moverFlags() & mover_flag::Recharging, 0u) << "switched off: recharging";
    EXPECT_EQ(m.defenseEndTime(), 105.75f);

    TestMover idle; // no duration: nothing times out
    idle.setMoverFlags(idle.moverFlags() | mover_flag::Recharging);
    idle.setDefenseEndTime(1.0f);
    idle.updateDefense();
    EXPECT_NE(idle.moverFlags() & mover_flag::Recharging, 0u);
}

// MA 0x00106e60 MAMover::IsDefenseAboutToExpire: 1.5 s ahead for the cloak,
// 1.85 s for the jammer, never for the others.
TEST(G07Mover, AboutToExpire) {
    gameTimer().reset(50.0);
    TestMover m;
    m.setDefenseEndTime(51.6f);
    m.configureDefense(2, 1.0f, 1.0f);
    EXPECT_FALSE(m.isDefenseAboutToExpire());
    m.configureDefense(4, 1.0f, 1.0f);
    EXPECT_TRUE(m.isDefenseAboutToExpire());
    m.configureDefense(1, 1.0f, 1.0f);
    EXPECT_FALSE(m.isDefenseAboutToExpire());
    m.setDefenseEndTime(51.4f);
    m.configureDefense(2, 1.0f, 1.0f);
    EXPECT_TRUE(m.isDefenseAboutToExpire());
}

// MA 0x00106ec0: the fraction of the duration left while on, 1 less the
// fraction of the recharge left while recharging, 1 when idle; 0 on and 1
// otherwise once the time is up; 0 for type 0.
TEST(G07Mover, DefenseMeter) {
    gameTimer().reset(20.0);
    TestMover m;
    EXPECT_EQ(m.defenseMeter(), 0.0);
    m.configureDefense(2, 4.0f, 10.0f);
    m.setDefenseEndTime(21.0f);
    EXPECT_EQ(m.defenseMeter(), 1.0) << "idle";
    m.setMoverFlags(m.moverFlags() | mover_flag::DefenseOn);
    EXPECT_DOUBLE_EQ(m.defenseMeter(), 0.25);
    m.setMoverFlags((m.moverFlags() & ~mover_flag::DefenseOn) | mover_flag::Recharging);
    EXPECT_DOUBLE_EQ(m.defenseMeter(), 0.9);
    m.setDefenseEndTime(19.0f);
    EXPECT_EQ(m.defenseMeter(), 1.0);
    m.setMoverFlags(m.moverFlags() | mover_flag::DefenseOn);
    EXPECT_EQ(m.defenseMeter(), 0.0);
    m.configureDefense(2, 0.0f, 10.0f);
    m.setDefenseEndTime(21.0f);
    EXPECT_EQ(m.defenseMeter(), 1.0) << "a zero duration";
}
