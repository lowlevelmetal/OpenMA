// Unit G43: MAWpnGrp (MA 0x00113160-0x00113d90) and MAWpnGrpRef (MA
// 0x00127a60-0x001283a0), the weapon groups of a loadout and the references
// a loadout template names them with (local/re/maps/mech.md 7.1).

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/weapons/MAWpnGrp.h"
#include "game/weapons/MAWpnGrpRef.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

namespace ma::game {
namespace {

using engine::MoeEntity;
using moe::Variant;

class WeaponGroup : public ::testing::Test {
protected:
    void SetUp() override { game::registerAll(); }
};

// MA 0x001132f0 MAWpnGrp::MAWpnGrp, 0x00127c60 MAWpnGrpRef::MAWpnGrpRef
TEST_F(WeaponGroup, ConstructorsClearTheFieldsAndSetTheGroupFlag) {
    MAWpnGrp g;
    EXPECT_EQ(g.barrelTemplate(), 0u);
    EXPECT_EQ(g.projectileTemplate(), 0u);
    EXPECT_EQ(g.fireClass(), 0);
    EXPECT_EQ(g.weaponBay(), 0u);
    EXPECT_EQ(g.upgradeLevel(), 0);
    EXPECT_EQ(g.bayNode(), nullptr);
    EXPECT_FALSE(g.seeker());
    EXPECT_FALSE(g.ballistic());
    EXPECT_EQ(g.swarmSpeed(), 0.0f);
    EXPECT_TRUE(g.hasFlag(engine::moe_flag::Group));
    EXPECT_STREQ(g.typeName(), "Weapon Group");
    MAWpnGrpRef r;
    EXPECT_EQ(r.groupTemplate(), 0u);
    EXPECT_TRUE(r.hasFlag(engine::moe_flag::Group));
    EXPECT_STREQ(r.typeName(), "Weapon Group Reference");
}

// MA 0x001136c0 MAWpnGrp::Create, 0x00127e10 MAWpnGrpRef::Create through the
// registry (MA 0x002355b0, 0x002358f0 register the classes).
TEST_F(WeaponGroup, FactoriesAreRegistered) {
    const auto makeGroup = engine::registry().moeFactory(engine::classId("MAWpnGrp"));
    ASSERT_NE(makeGroup, nullptr);
    auto g = makeGroup();
    ASSERT_NE(g, nullptr);
    EXPECT_NE(asWpnGrp(g.get()), nullptr);
    const auto makeRef = engine::registry().moeFactory(engine::classId("MAWpnGrpRef"));
    ASSERT_NE(makeRef, nullptr);
    auto r = makeRef();
    ASSERT_NE(r, nullptr);
    EXPECT_NE(asWpnGrpRef(r.get()), nullptr);
    EXPECT_EQ(asWpnGrp(r.get()), nullptr);
}

// MA 0x00113920 / 0x00113d90 (BarrelTemplate, ProjectileTemplate,
// WeaponFireClass, WpnUpgradeLevel, then MAEntity's keys; the bay is not
// saved) and MA 0x00127f90 / 0x001283a0 (WeaponGroupRef, WeaponBay,
// WeaponFireClass, WeaponUpgradeLevel).
TEST_F(WeaponGroup, PropertiesRoundTrip) {
    MAWpnGrp g;
    g.setBarrelTemplate(0x1111);
    g.setProjectileTemplate(0x2222);
    g.setFireClass(2);
    g.setUpgradeLevel(1);
    g.setWeaponBay(0x40);
    moe::PropertyBag bag;
    ASSERT_TRUE(g.saveProperties(bag));
    EXPECT_EQ(bag.get("BarrelTemplate", Variant::makeUInt32(0)).asUInt32(), 0x1111u);
    EXPECT_EQ(bag.get("WpnUpgradeLevel", Variant::makeInt32(0)).asInt32(), 1);
    EXPECT_EQ(bag.get("WeaponBay", Variant::makeInt32(-1)).asInt32(), -1);
    MAWpnGrp h;
    ASSERT_TRUE(h.loadProperties(bag));
    EXPECT_EQ(h.barrelTemplate(), 0x1111u);
    EXPECT_EQ(h.projectileTemplate(), 0x2222u);
    EXPECT_EQ(h.fireClass(), 2);
    EXPECT_EQ(h.upgradeLevel(), 1);
    EXPECT_EQ(h.weaponBay(), 0u);

    MAWpnGrpRef r;
    r.setGroupTemplate(0x3333);
    r.setWeaponBay(0x10);
    r.setFireClass(4);
    r.setUpgradeLevel(2);
    moe::PropertyBag rb;
    ASSERT_TRUE(r.saveProperties(rb));
    MAWpnGrpRef s;
    ASSERT_TRUE(s.loadProperties(rb));
    EXPECT_EQ(s.groupTemplate(), 0x3333u);
    EXPECT_EQ(s.weaponBay(), 0x10u);
    EXPECT_EQ(s.fireClass(), 4);
    EXPECT_EQ(s.upgradeLevel(), 2);
    // Missing keys keep the current values.
    MAWpnGrpRef t;
    t.setFireClass(3);
    ASSERT_TRUE(t.loadProperties(moe::PropertyBag{}));
    EXPECT_EQ(t.fireClass(), 3);
}

// MA 0x00113280 MAWpnGrp::CopyFrom: the templates always, the bay, class and
// level only without keepIdentity. MA 0x00127c10: all four fields always.
TEST_F(WeaponGroup, CopyFrom) {
    MAWpnGrp src;
    src.setBarrelTemplate(5);
    src.setProjectileTemplate(6);
    src.setFireClass(1);
    src.setWeaponBay(8);
    src.setUpgradeLevel(2);
    MAWpnGrp keep;
    keep.copyFrom(src, true);
    EXPECT_EQ(keep.barrelTemplate(), 5u);
    EXPECT_EQ(keep.projectileTemplate(), 6u);
    EXPECT_EQ(keep.fireClass(), 0);
    EXPECT_EQ(keep.weaponBay(), 0u);
    EXPECT_EQ(keep.upgradeLevel(), 0);
    MAWpnGrp all;
    all.copyFrom(src, false);
    EXPECT_EQ(all.fireClass(), 1);
    EXPECT_EQ(all.weaponBay(), 8u);
    EXPECT_EQ(all.upgradeLevel(), 2);

    MAWpnGrpRef r;
    r.setGroupTemplate(9);
    r.setFireClass(3);
    MAWpnGrpRef c;
    c.copyFrom(r, true);
    EXPECT_EQ(c.groupTemplate(), 9u);
    EXPECT_EQ(c.fireClass(), 3);
}

// MA 0x00113bd0: the template checks in their order, with the original's
// texts.
TEST_F(WeaponGroup, ValidateNamesTheMissingTemplate) {
    engine::MoeEntityLibrary lib;
    MAWpnGrp g;
    g.setLibrary(&lib);
    std::string error;
    EXPECT_FALSE(g.validate(nullptr, error));
    EXPECT_EQ(error, "Weapon Group is not associated with a valid barrel template");
    g.setBarrelTemplate(0x77);
    error.clear();
    EXPECT_FALSE(g.validate(nullptr, error));
    EXPECT_EQ(error, "Weapon Group is not associated with a valid projectile template");
    g.setProjectileTemplate(0x78);
    error.clear();
    EXPECT_FALSE(g.validate(nullptr, error));
    EXPECT_EQ(error, "Barrel template does not exist in the global library");
}

// MA 0x00128230: a reference needs a template library holding an MAWpnGrp
// of its UID.
TEST_F(WeaponGroup, ReferenceValidateNeedsTheTemplateLibrary) {
    engine::MoeEntityLibrary lib;
    MAWpnGrpRef r;
    r.setLibrary(&lib);
    std::string error;
    EXPECT_FALSE(r.validate(nullptr, error));
    EXPECT_EQ(error, "No template database defined for object");
    engine::MoeEntityLibrary templates;
    lib.setTemplateLibrary(&templates);
    r.setGroupTemplate(0x55);
    error.clear();
    EXPECT_FALSE(r.validate(nullptr, error));
    EXPECT_EQ(error, "Weapon Group not found in template database");
}

// MA 0x001135b0, 0x00113790, 0x00113810: no corporal above the group, no bay
// node, nothing fires.
TEST_F(WeaponGroup, FireWithoutABayNodeFails) {
    MAWpnGrp g;
    EXPECT_EQ(MAWpnGrp::findBayNode(&g, 1), nullptr);
    EXPECT_EQ(MAWpnGrp::findBayNode(nullptr, 1), nullptr);
    EXPECT_FALSE(g.fire(nullptr, false, 0, nullptr, nullptr, 1.0f, false));
    EXPECT_FALSE(g.fireEffectOnly(false, 0, 1.0f));
    EXPECT_EQ(g.updateBayNode(), nullptr);
    EXPECT_EQ(g.barrel(), nullptr);
}

// MA 0x00113890 and 0x00127f00: the editor's parent tests by class name.
TEST_F(WeaponGroup, ValidParents) {
    MAWpnGrp g;
    MAWpnGrpRef r;
    EXPECT_FALSE(g.isValidParent(nullptr));
    EXPECT_FALSE(r.isValidParent(nullptr));
    EXPECT_FALSE(g.isValidParent(&r));
    EXPECT_FALSE(r.isValidParent(&g));
}

} // namespace
} // namespace ma::game
