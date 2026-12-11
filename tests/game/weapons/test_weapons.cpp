// Unit G08 without game data: MABarrel and MAWeaponLoadout. The constructor's
// values, the properties, the trigger states, the refire time, the charge,
// the arc walk, the loadout's levels, and the helpers other units call. Each
// test names the original function whose rule it checks. (The weapon groups,
// MAWpnGrp, are unit G43's: with them pending a loadout sees no groups.)
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/render/VectorOps.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/entity/MACorporal.h"
#include "game/player/InputEvent.h"
#include "game/weapons/MABarrel.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/world/GameRandom.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <cmath>
#include <string_view>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::gameTimer;
using engine::MoeEntity;
using moe::Variant;

namespace {

void registerUnits() {
    static const bool registered = [] {
        registerAll(engine::registry());
        return true;
    }();
    (void)registered;
}

MoeEntity* make(engine::MoeEntityLibrary& library, std::string_view className) {
    MoeEntity* e = library.createEntity(classId(className));
    e->setUid(library.allocateUid());
    library.registerUid(*e);
    return e;
}

// A corporal whose weapon bits the tests read.
struct TestCorporal : MACorporal {
    std::uint32_t weaponBits() const { return m_weaponBits; }
    std::uint32_t weaponValue() const { return m_weaponValue; }
};

// An owner corporal with a barrel below it (through a plain entity standing
// in for the weapon group), both in the library and the barrel activated.
struct Rig {
    engine::MoeEntityLibrary library;
    TestCorporal owner;
    MoeEntity* group = nullptr;
    MABarrel* barrel = nullptr;

    Rig() {
        registerUnits();
        owner.setLibrary(&library);
        owner.setUid(library.allocateUid());
        library.registerUid(owner);
        group = make(library, "MoeEntity");
        group->attachTo(&owner, true);
        barrel = static_cast<MABarrel*>(make(library, "MABarrel"));
        barrel->attachTo(group, true);
        EXPECT_TRUE(barrel->activate());
    }

    // MABarrel::Fire without a node: the bookkeeping runs, the projectile is
    // not spawned (OpenMA's guard), so a shot shows as lastFire and ammunition.
    bool fire(std::uint32_t trigger, float rateScale = 1.0f) {
        return barrel->fire(1, nullptr, false, trigger, nullptr, nullptr, nullptr, rateScale, false, false,
                            0.0f, false);
    }
};

void setTimeMs(std::uint32_t ms) {
    // Half a millisecond on, so that ftol(seconds * 1000) gives exactly `ms`.
    gameTimer().reset((static_cast<double>(ms) + 0.5) / 1000.0);
}

} // namespace

// MA 0x0010bde0 MABarrel::MABarrel: the defaults LoadProperties keeps for
// missing keys.
TEST(G08Barrel, Constructor) {
    const MABarrel b;
    EXPECT_EQ(b.ownerUid(), 0u);
    EXPECT_FALSE(b.ownerIsMech());
    EXPECT_FALSE(b.chargeable());
    EXPECT_EQ(b.chargeRate(), 0u);
    EXPECT_EQ(b.minChargeDamage(), 1u);
    EXPECT_EQ(b.chargeHeatRate(), 10u);
    EXPECT_EQ(b.fuseRate(), 2.0f);
    EXPECT_EQ(b.fuseMinTime(), 0.5f);
    EXPECT_EQ(b.fuseMaxTime(), 4.0f);
    EXPECT_EQ(b.rumbleSlot(), -1);
    EXPECT_EQ(b.amsDuration(), 5.0f);
    EXPECT_EQ(b.inaccuracyRadius(), 30.0f);
    EXPECT_EQ(b.dropHeight(), 100.0f);
    EXPECT_EQ(b.range(), 100.0f);
    EXPECT_EQ(b.engageArc(), 4.0f);
    EXPECT_EQ(b.engageCylinder(), 12.0f);
    EXPECT_EQ(b.loseLockRate(), 1.0f);
    EXPECT_EQ(b.damage(), 1u);
    EXPECT_EQ(b.splashDamage(), 2u);
    EXPECT_EQ(b.splashRadius(), 2.0f);
    EXPECT_EQ(b.holeSize(), 5.0f);
    EXPECT_EQ(b.maxAmmo(), 10);
    EXPECT_EQ(b.curAmmo(), 10);
    EXPECT_EQ(b.heatUnits(), 2.0f);
    EXPECT_EQ(b.barrelClassName(), -1);
    EXPECT_EQ(b.fireRate(), 5u);
    EXPECT_EQ(b.burstShots(), 1u);
    EXPECT_EQ(b.burstFireRate(), 80u);
    EXPECT_EQ(b.burstRemaining(), 0u);
    EXPECT_TRUE(b.fireSound().empty());
    EXPECT_NE(b.flags() & engine::moe_flag::Group, 0u);
    EXPECT_EQ(b.classInfo()->name, "MABarrel");
    EXPECT_STREQ(b.typeName(), "Weapon Barrel");
}

// MA 0x0010c0a0 MABarrel::Create and MA 0x000c61b0 MAWeaponLoadout::Create
// through the registry (G08.regunit); MA 0x00108b70 and 0x000c6c00: an
// MAGroup parent only.
TEST(G08Barrel, FactoriesAndParents) {
    registerUnits();
    engine::MoeEntityLibrary lib;
    MoeEntity* barrel = lib.createEntity(classId("MABarrel"));
    MoeEntity* loadout = lib.createEntity(classId("MAWeaponLoadout"));
    MoeEntity* group = lib.createEntity(classId("MAGroup"));
    MoeEntity* other = lib.createEntity(classId("MAEntity"));
    ASSERT_NE(asBarrel(barrel), nullptr);
    ASSERT_NE(asWeaponLoadout(loadout), nullptr);
    EXPECT_FALSE(barrel->isValidParent(nullptr));
    EXPECT_TRUE(barrel->isValidParent(group));
    EXPECT_FALSE(barrel->isValidParent(other));
    EXPECT_FALSE(loadout->isValidParent(nullptr));
    EXPECT_TRUE(loadout->isValidParent(group));
    EXPECT_FALSE(loadout->isValidParent(other));
}

// MA 0x0010e500 MABarrel::LoadProperties: the keys; MultiEngageArc and
// BarrelMultiEngageCylinderRadius only for a barrel that engages several
// targets; BarrelClass's default class name.
TEST(G08Barrel, LoadProperties) {
    MABarrel b;
    moe::PropertyBag bag;
    bag.set("BarrelCharge", Variant::makeInt32(1));
    bag.set("BarrelChargeRate", Variant::makeUInt32(40));
    bag.set("BarrelRange", Variant::makeFloat(450.0f));
    bag.set("BarrelEngageArc", Variant::makeFloat(2.86f));
    bag.set("MultiEngageArc", Variant::makeFloat(9.0f));
    bag.set("BarrelDamage", Variant::makeUInt32(250));
    bag.set("BarrelMaxAmmo", Variant::makeInt32(30));
    bag.set("BarrelCurAmmo", Variant::makeInt32(12));
    bag.set("BarrelClass", Variant::makeInt32(13));
    bag.set("BarrelFireSound", Variant::makeString("Wpn-PPC"));
    bag.set("AMS", Variant::makeInt32(1));
    bag.set("BarrelHeats2", Variant::makeFloat(7.5f));
    ASSERT_TRUE(b.loadProperties(bag));
    EXPECT_TRUE(b.chargeable());
    EXPECT_EQ(b.chargeRate(), 40u);
    EXPECT_EQ(b.range(), 450.0f);
    EXPECT_EQ(b.engageArc(), 2.86f); // MultiEngageArc ignored: not multi-target
    EXPECT_EQ(b.damage(), 250u);
    EXPECT_EQ(b.maxAmmo(), 30);
    EXPECT_EQ(b.curAmmo(), 12);
    EXPECT_EQ(b.barrelClass(), 13);
    EXPECT_EQ(b.barrelClassName(), 1); // class 13 names class 1
    EXPECT_EQ(b.fireSound(), "Wpn-PPC");
    EXPECT_TRUE(b.antiMissile());
    EXPECT_EQ(b.heatUnits(), 7.5f);
    EXPECT_EQ(b.fireRate(), 5u); // missing: the constructor's

    MABarrel multi;
    moe::PropertyBag m;
    m.set("BarrelEngagesMultipleTargets", Variant::makeInt32(1));
    m.set("BarrelEngageArc", Variant::makeFloat(2.0f));
    m.set("MultiEngageArc", Variant::makeFloat(9.0f));
    m.set("BarrelMultiEngageCylinderRadius", Variant::makeFloat(20.0f));
    m.set("BarrelClass", Variant::makeInt32(99));
    m.set("BarrelClassName", Variant::makeInt32(3));
    ASSERT_TRUE(multi.loadProperties(m));
    EXPECT_TRUE(multi.engagesMultipleTargets());
    EXPECT_EQ(multi.engageArc(), 9.0f);
    EXPECT_EQ(multi.engageCylinder(), 20.0f);
    EXPECT_EQ(multi.barrelClassName(), 3);
}

// MA 0x0010cb50 MABarrel::SaveProperties: what it writes reads back the same.
TEST(G08Barrel, SaveRoundTrip) {
    MABarrel a;
    moe::PropertyBag in;
    in.set("BarrelFusedAmmo", Variant::makeInt32(1));
    in.set("BarrelFusedMaxTime", Variant::makeFloat(3.25f));
    in.set("BarrelBurstShots", Variant::makeUInt32(4));
    in.set("BarrelFireEffectID", Variant::makeUInt32(0x1234));
    in.set("BarrelClass", Variant::makeInt32(7));
    in.set("BarrelFireSound", Variant::makeString("Wpn-LRM"));
    ASSERT_TRUE(a.loadProperties(in));
    moe::PropertyBag out;
    ASSERT_TRUE(a.saveProperties(out));
    EXPECT_EQ(out.get("BarrelClassName", Variant::makeInt32(-5)).asInt32(), 2); // class 7 names class 2
    EXPECT_EQ(out.get("AMS", Variant::makeInt32(-5)).asInt32(), 0);
    MABarrel b;
    ASSERT_TRUE(b.loadProperties(out));
    EXPECT_TRUE(b.fusedAmmo());
    EXPECT_EQ(b.fuseMaxTime(), 3.25f);
    EXPECT_EQ(b.burstShots(), 4u);
    EXPECT_EQ(b.fireEffect(), 0x1234u);
    EXPECT_EQ(b.barrelClassName(), 2);
    EXPECT_EQ(b.fireSound(), "Wpn-LRM");
}

// MA 0x00109450: pressed on a new press (or any press with forcePress, or a
// charge barrel's press while its trigger is up), released when the value
// fell to 0 (or is 0 with the trigger held), held otherwise.
TEST(G08Barrel, TriggerMode) {
    MABarrel b;
    InputEvent e;
    e.value = 1.0f;
    e.previousValue = 0.0f;
    EXPECT_EQ(b.triggerMode(e, false), barrel_trigger::Pressed);
    e.previousValue = 1.0f;
    EXPECT_EQ(b.triggerMode(e, false), barrel_trigger::Held);
    EXPECT_EQ(b.triggerMode(e, true), barrel_trigger::Pressed);
    e.value = 0.0f;
    EXPECT_EQ(b.triggerMode(e, false), barrel_trigger::Released);
    e.previousValue = 0.0f;
    EXPECT_EQ(b.triggerMode(e, false), barrel_trigger::Held);

    MABarrel charged;
    moe::PropertyBag bag;
    bag.set("BarrelCharge", Variant::makeInt32(1));
    charged.loadProperties(bag);
    e.value = 1.0f;
    e.previousValue = 1.0f;
    EXPECT_EQ(charged.triggerMode(e, false), barrel_trigger::Pressed); // trigger not held yet
}

// MA 0x001091f0, 0x00109430, 0x001092b0.
TEST(G08Barrel, SmallHelpers) {
    EXPECT_EQ(MABarrel::fireClassToHeatSlot(0), 3);
    EXPECT_EQ(MABarrel::fireClassToHeatSlot(3), 6);
    EXPECT_EQ(MABarrel::fireClassToHeatSlot(4), 0);
    EXPECT_EQ(MABarrel::fireClassToHeatSlot(-1), 0);

    MABarrel b;
    moe::PropertyBag bag;
    bag.set("BarrelClassName", Variant::makeInt32(3));
    b.loadProperties(bag);
    EXPECT_TRUE(b.isMissileClass());

    b.setPlaysSound(true);
    b.setSoundVolume(2);
    EXPECT_EQ(b.soundVolume(), 0.77f);
    b.setSoundVolume(9);
    EXPECT_EQ(b.soundVolume(), 1.0f);
    EXPECT_TRUE(b.playsSound());
    b.setSoundVolume(0);
    EXPECT_FALSE(b.playsSound());
    EXPECT_EQ(b.soundVolume(), 1.0f); // unchanged
}

// MA 0x00109500: the first MACorporal above is the owner.
TEST(G08Barrel, ActivateFindsOwner) {
    Rig rig;
    EXPECT_EQ(rig.barrel->ownerUid(), rig.owner.uid());
    EXPECT_FALSE(rig.barrel->ownerIsMech());
}

// MA 0x0010b510 MABarrel::Fire, a plain gun: a press fires when the time
// since the last shot is above the fire rate, a too early press does not;
// held fires at the rate times the trigger's scale; a release stops.
TEST(G08Barrel, FireRefire) {
    Rig rig;
    moe::PropertyBag bag;
    bag.set("BarrelFireRate", Variant::makeUInt32(100));
    bag.set("BarrelClass", Variant::makeInt32(5));
    rig.barrel->loadProperties(bag);

    setTimeMs(1000);
    rig.fire(barrel_trigger::Pressed);
    EXPECT_EQ(rig.barrel->lastFireMs(), 1000u);
    EXPECT_EQ(rig.barrel->curAmmo(), 9);
    EXPECT_TRUE(rig.barrel->triggerHeld());
    // MA 0x000e5920: the trigger bit, then the fired bit with the class.
    EXPECT_EQ(rig.owner.weaponBits(), 3u);
    EXPECT_EQ(rig.owner.weaponValue(), 5u);

    setTimeMs(1100); // 100 is not above the rate
    rig.fire(barrel_trigger::Held);
    EXPECT_EQ(rig.barrel->lastFireMs(), 1000u);
    setTimeMs(1101);
    rig.fire(barrel_trigger::Held);
    EXPECT_EQ(rig.barrel->lastFireMs(), 1101u);
    EXPECT_EQ(rig.barrel->curAmmo(), 8);
    // A scale of 2 doubles the wait.
    setTimeMs(1250);
    rig.fire(barrel_trigger::Held, 2.0f);
    EXPECT_EQ(rig.barrel->lastFireMs(), 1101u);
    setTimeMs(1302);
    rig.fire(barrel_trigger::Held, 2.0f);
    EXPECT_EQ(rig.barrel->lastFireMs(), 1302u);

    setTimeMs(1500);
    rig.fire(barrel_trigger::Released);
    EXPECT_FALSE(rig.barrel->triggerHeld());
    EXPECT_EQ(rig.barrel->lastFireMs(), 1302u);
    setTimeMs(1600);
    rig.fire(barrel_trigger::Held); // held while up: nothing
    EXPECT_EQ(rig.barrel->lastFireMs(), 1302u);
    setTimeMs(1650);
    rig.fire(barrel_trigger::Pressed);
    EXPECT_EQ(rig.barrel->lastFireMs(), 1650u);
    setTimeMs(1700);
    rig.fire(barrel_trigger::Pressed); // too early
    EXPECT_EQ(rig.barrel->lastFireMs(), 1650u);
}

// MA 0x00109e40 / 0x0010b510: an empty barrel does not fire; the
// ammunition does not go below 0.
TEST(G08Barrel, FireOutOfAmmo) {
    Rig rig;
    rig.barrel->setCurAmmo(1);
    setTimeMs(5000);
    rig.fire(barrel_trigger::Pressed);
    EXPECT_EQ(rig.barrel->curAmmo(), 0);
    setTimeMs(6000);
    rig.fire(barrel_trigger::Pressed);
    EXPECT_EQ(rig.barrel->lastFireMs(), 5000u);
    EXPECT_EQ(rig.barrel->curAmmo(), 0);
    EXPECT_FALSE(rig.barrel->hasAmmo(false));
    rig.barrel->setMaxAmmo(0); // no maximum: unlimited
    EXPECT_TRUE(rig.barrel->hasAmmo(false));
}

// MA 0x0010a760 MABarrel::UpdateChargeOrFuse through Fire: the charge runs
// from the press at its rate (percent per second, truncated) to 100; the
// release fires at 50 percent or more, fizzles below.
TEST(G08Barrel, Charge) {
    Rig rig;
    moe::PropertyBag bag;
    bag.set("BarrelCharge", Variant::makeInt32(1));
    bag.set("BarrelChargeRate", Variant::makeUInt32(60));
    bag.set("BarrelDamage", Variant::makeUInt32(100));
    rig.barrel->loadProperties(bag);

    setTimeMs(10000);
    rig.fire(barrel_trigger::Pressed);
    EXPECT_EQ(rig.barrel->chargePercent(), 0u);
    setTimeMs(10500);
    rig.fire(barrel_trigger::Held);
    EXPECT_EQ(rig.barrel->chargePercent(), 30u);
    setTimeMs(10750);
    rig.fire(barrel_trigger::Held);
    EXPECT_EQ(rig.barrel->chargePercent(), 45u);
    setTimeMs(10760);
    rig.fire(barrel_trigger::Released); // 45 percent: a fizzle, no shot
    EXPECT_EQ(rig.barrel->lastFireMs(), 0u);
    EXPECT_FALSE(rig.barrel->triggerHeld());

    setTimeMs(20000);
    rig.fire(barrel_trigger::Pressed);
    setTimeMs(22000);
    rig.fire(barrel_trigger::Held);
    EXPECT_EQ(rig.barrel->chargePercent(), 100u); // capped
    setTimeMs(22010);
    rig.fire(barrel_trigger::Released);
    EXPECT_EQ(rig.barrel->lastFireMs(), 22010u);
    EXPECT_EQ(rig.barrel->curAmmo(), 9);
}

// MA 0x00109d40 and 0x00109270: the refire and fuse progress.
TEST(G08Barrel, Progress) {
    Rig rig;
    moe::PropertyBag bag;
    bag.set("BarrelFireRate", Variant::makeUInt32(200));
    rig.barrel->loadProperties(bag);
    setTimeMs(3000);
    rig.fire(barrel_trigger::Pressed);
    setTimeMs(3050);
    EXPECT_EQ(rig.barrel->refireProgress(), 50.0 / 200.0);
    setTimeMs(3300);
    EXPECT_EQ(rig.barrel->refireProgress(), 1.0);
    EXPECT_EQ(rig.barrel->fuseProgress(), 0.0);
}

// MA 0x00109da0 MABarrel::RandomizeInaccuracyArc: a draw within the arc for
// the heat (radians), kept within one maximum arc of the previous angle.
TEST(G08Barrel, InaccuracyArc) {
    MABarrel b;
    moe::PropertyBag bag;
    bag.set("BarrelMinInaccuracyRadiusArc", Variant::makeFloat(1.0f));
    bag.set("BarrelMaxInaccuracyRadiusArc", Variant::makeFloat(5.0f));
    b.loadProperties(bag);
    for (const float previous : {0.0f, 4.9f, -30.0f}) {
        MTRandom copy = GameRandom::get();
        const float arc = static_cast<float>(((static_cast<X87>(5.0f) - 1.0f) * 0.5f + 1.0f) * 0.017453292f);
        const X87 r = copy.randFloatRange(-arc, arc);
        const float low = static_cast<float>(static_cast<X87>(previous) - 5.0);
        const float high = static_cast<float>(static_cast<X87>(previous) + 5.0);
        const X87 expected = r > high ? high : (r > low ? r : low);
        EXPECT_EQ(b.randomizeInaccuracyArc(previous, 0.5f), expected) << previous;
    }
}

// MA 0x00037d00 Vec3::RotateY: a quarter turn takes +Z to +X; in place.
TEST(G08Barrel, RotateY) {
    Vec3 v{0.0f, 2.0f, 1.0f};
    engine::vec3RotateY(v, 1.5707964f, v);
    EXPECT_NEAR(v.x, 1.0f, 1e-6f);
    EXPECT_EQ(v.y, 2.0f);
    EXPECT_NEAR(v.z, 0.0f, 1e-6f);
}

// MA 0x00109b00 / 0x00109b30: the charge table answers 0 for an index
// outside the player list.
TEST(G08Barrel, PlayerChargeTable) {
    MABarrel::resetPlayerCharges();
    EXPECT_EQ(MABarrel::playerCharge(-1), 0u);
    EXPECT_EQ(MABarrel::playerCharge(40), 0u);
    MABarrel::clearPlayerCharge(40); // nothing
}

// MA 0x000c50b0: the levels 0, no cursor, flag 0x8; MA 0x000c4fc0.
TEST(G08Loadout, Constructor) {
    const MAWeaponLoadout l;
    for (std::int32_t c = 0; c < MAWeaponLoadout::kClassCount; ++c)
        EXPECT_EQ(l.level(c), 0);
    EXPECT_EQ(l.cursor(), nullptr);
    EXPECT_FALSE(l.refreshed());
    EXPECT_NE(l.flags() & engine::moe_flag::Group, 0u);
    EXPECT_STREQ(l.typeName(), "Weapon Loadout");
    EXPECT_EQ(l.classInfo()->name, "MAWeaponLoadout");
}

// MA 0x000c5030, 0x000c5050, 0x000c67b0: an upgrade with no group that fires
// goes back down; MA 0x000c62a0: the first update refreshes.
TEST(G08Loadout, LevelsWithoutGroups) {
    MAWeaponLoadout l;
    l.setLevel(1, 2);
    EXPECT_TRUE(l.isMaxLevel(1));
    EXPECT_EQ(l.level(1), 2);
    l.upgradeGroup(0);
    EXPECT_EQ(l.level(0), 0);
    EXPECT_FALSE(l.downgradeSpentGroups()); // no barrel: refire progress 0
    EXPECT_EQ(l.groupCount(), 0);
    EXPECT_EQ(l.firstGroup(), nullptr);
    EXPECT_TRUE(l.isGroupDisabled(0));
    EXPECT_TRUE(l.areAllGroupsFull());
    EXPECT_EQ(l.groupMaxRange(0, false, false), 0.0f);
    EXPECT_EQ(l.countActiveBarrels(0, false, true), 0);
    EXPECT_FALSE(l.fireSalvo(nullptr, 0, barrel_trigger::Pressed, 1.0f, true)); // the class effects
    InputEvent e;
    EXPECT_EQ(l.triggerMode(e, 0, false), 1u);
    l.update(33);
    EXPECT_TRUE(l.refreshed());
    MAWeaponLoadout::setRefreshAll(true);
    EXPECT_TRUE(MAWeaponLoadout::refreshAll());
    MAWeaponLoadout::setRefreshAll(false);
}

// MA 0x000c6c90 MACorporal::SetFlag19
TEST(G08Corporal, SetFlag19) {
    MACorporal c;
    c.setFlag19(true);
    EXPECT_NE(c.corporalFlags() & 0x80000u, 0u);
    c.setFlag19(false);
    EXPECT_EQ(c.corporalFlags() & 0x80000u, 0u);
}
