// Unit G04: MAEntity, MADummyObj and MACorporal without game data: the
// constructors' values, the properties (load, save, defaults), the damage
// rule, templates, validation, parents, the respond states and the nations.
// Each test names the original function whose rule it checks.
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/entity/MACorporal.h"
#include "game/entity/MADummyObj.h"
#include "game/entity/MAEntity.h"
#include "game/entity/Nation.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>

using namespace ma;
using namespace ma::game;
using engine::classId;
using moe::Variant;

// MA 0x00103400 MAEntity::MAEntity: hit points 1 of 1 (100%), diffuse factor
// 1.0, flag 0x400 cleared over MoeEntity's 0x1a0.
TEST(G04Entity, MAEntityConstructor) {
    MAEntity e;
    EXPECT_EQ(e.maxHitPoints(), 1);
    EXPECT_EQ(e.hitPoints(), 1);
    EXPECT_EQ(e.hitPercent(), 100);
    EXPECT_EQ(e.nation(), 0);
    EXPECT_FALSE(e.indestructible());
    EXPECT_EQ(e.shadowCasterType(), 0);
    EXPECT_EQ(e.shadowReceiverType(), 0);
    EXPECT_EQ(e.shadowDiffuseFactor(), 1.0f);
    EXPECT_EQ(e.byte80(), 0);
    EXPECT_EQ(e.flags(), engine::moe_flag::ConstructorDefault & ~ma_flag::Flag400);
    EXPECT_EQ(e.classInfo()->name, "MAEntity");
}

// MA 0x00103960 MAEntity::TakeDamage: nothing with flag 0x100 (an MAEntity
// keeps MoeEntity's), nor when indestructible; the hit points are kept in
// [0, maximum] and the percentage follows; true at 0.
TEST(G04Entity, TakeDamage) {
    MAEntity plain;
    plain.setMaxHitPoints(100);
    plain.setHitPoints(100);
    EXPECT_FALSE(plain.takeDamage(30, nullptr));
    EXPECT_EQ(plain.hitPoints(), 100) << "flag 0x100 blocks damage";

    MADummyObj d; // MADummyObj clears flag 0x100
    d.setMaxHitPoints(200);
    d.setHitPoints(200);
    EXPECT_FALSE(d.takeDamage(50, nullptr));
    EXPECT_EQ(d.hitPoints(), 150);
    EXPECT_EQ(d.hitPercent(), 75);
    EXPECT_FALSE(d.takeDamage(-100, nullptr));
    EXPECT_EQ(d.hitPoints(), 200) << "kept at the maximum";
    EXPECT_TRUE(d.takeDamage(500, nullptr));
    EXPECT_EQ(d.hitPoints(), 0);
    EXPECT_EQ(d.hitPercent(), 0);

    d.setHitPoints(10);
    d.setIndestructible(true);
    EXPECT_FALSE(d.takeDamage(500, nullptr));
    EXPECT_EQ(d.hitPoints(), 10);
}

// MA 0x00103ff0 / 0x00103ae0: MAEntity's keys; Indestructible defaults to 0
// (not the current value), the others keep the current value.
TEST(G04Entity, MAEntityProperties) {
    MAEntity e;
    e.setIndestructible(true);
    e.setNation(4);
    moe::PropertyBag bag;
    bag.set("MAMaxHitPoints", Variant::makeInt32(250));
    bag.set("ShadowDiffuseFactor", Variant::makeFloat(0.5f));
    ASSERT_TRUE(e.loadProperties(bag));
    EXPECT_EQ(e.maxHitPoints(), 250);
    EXPECT_EQ(e.hitPoints(), 1);
    EXPECT_EQ(e.nation(), 4);
    EXPECT_FALSE(e.indestructible()) << "a missing Indestructible clears it";
    EXPECT_EQ(e.shadowDiffuseFactor(), 0.5f);

    moe::PropertyBag out;
    ASSERT_TRUE(e.saveProperties(out));
    EXPECT_EQ(out.get("MAMaxHitPoints", Variant()).asInt32(), 250);
    EXPECT_EQ(out.get("Nation", Variant()).asInt32(), 4);
    EXPECT_EQ(out.get("Indestructible", Variant()).asInt32(), 0);
    EXPECT_EQ(out.get("ShadowDiffuseFactor", Variant()).asFloat(), 0.5f);
}

// MA 0x00103f50: a negative maximum fails, appended after "... ".
TEST(G04Entity, ValidateMaximum) {
    MAEntity e;
    std::string error;
    EXPECT_TRUE(e.validate(nullptr, error));
    e.setMaxHitPoints(0);
    EXPECT_TRUE(e.validate(nullptr, error)) << "0 passes despite the message";
    e.setMaxHitPoints(-1);
    error = "x";
    EXPECT_FALSE(e.validate(nullptr, error));
    EXPECT_EQ(error, "x... Max Hit points is zero or contains a negative value");
}

// MA 0x00103380: the nation is copied only without keepIdentity.
TEST(G04Entity, MAEntityCopyFrom) {
    MAEntity src;
    src.setMaxHitPoints(40);
    src.setHitPoints(20);
    src.setNation(7);
    MAEntity a;
    a.copyFrom(src, true);
    EXPECT_EQ(a.maxHitPoints(), 40);
    EXPECT_EQ(a.hitPoints(), 20);
    EXPECT_EQ(a.nation(), 0);
    MAEntity b;
    b.copyFrom(src, false);
    EXPECT_EQ(b.nation(), 7);
}

// MA 0x0017c240, 0x0017c580, 0x0017c4a0, 0x0017c1e0: MADummyObj.
TEST(G04Entity, MADummyObj) {
    MADummyObj d;
    // MoeEntity's 0x1a0, then (flags & ~0x100) | 0x400.
    EXPECT_EQ(d.flags(), 0x4a0u);
    EXPECT_EQ(d.byte80(), 1);
    EXPECT_STREQ(d.typeName(), "Dummy Object");
    moe::PropertyBag bag;
    bag.set("ObjPosition", Variant::makeVec3(Vec3{1.0f, 2.0f, 3.0f}));
    bag.set("MACurHitPoints", Variant::makeInt32(9));
    ASSERT_TRUE(d.loadProperties(bag));
    EXPECT_EQ(d.position(), (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(d.hitPoints(), 9);
    moe::PropertyBag out;
    ASSERT_TRUE(d.saveProperties(out));
    EXPECT_EQ(out.get("ObjPosition", Variant()).asVec3(), (Vec3{1.0f, 2.0f, 3.0f}));
}

// MA 0x000eb280 MACorporal::MACorporal
TEST(G04Corporal, Constructor) {
    MACorporal c;
    EXPECT_EQ(c.corporalFlags(), 0x8008c424u);
    // MoeEntity's 0x1a0, then (flags & ~0x100) | 0x408.
    EXPECT_EQ(c.flags(), 0x4a8u);
    EXPECT_EQ(c.byte80(), 1);
    ASSERT_NE(c.physicsInfo(), nullptr);
    EXPECT_EQ(c.physicsInfo()->mass, 0.0f);
    EXPECT_EQ(c.physicsInfo()->heading, 0.0f);
    EXPECT_EQ(c.decalMaterial(), "/tmpDev/crack/Env_cementcrack.mat");
    EXPECT_EQ(c.lastAttacker(), -1);
    EXPECT_EQ(c.respondState(), 2);
    EXPECT_EQ(c.damageThreshold(), 0u);
    EXPECT_EQ(c.physicsBody(), nullptr);
    EXPECT_STREQ(c.typeName(), "Generic 3D Object");
    EXPECT_EQ(c.classInfo()->name, "MACorporal");
}

// MA 0x000ecee0 MACorporal::LoadProperties: the physics values into the
// physics info, CorporalGravity -10 by default, the flag keys, the strings;
// CorporalShadowType 0 clears CorporalCastShadows.
TEST(G04Corporal, LoadProperties) {
    MACorporal c;
    moe::PropertyBag bag;
    bag.set("Corporal3DObj", Variant::makeString("\\Models\\Tower.node"));
    bag.set("CorporalMTB", Variant::makeString("\\Models\\Tower.mtb"));
    bag.set("CorporalPos", Variant::makeVec3(Vec3{10.0f, 5.0f, -3.0f}));
    bag.set("CorporalHeading", Variant::makeFloat(90.0f));
    bag.set("CorporalMass", Variant::makeFloat(2.5f));
    bag.set("MechTopples", Variant::makeInt32(1));
    bag.set("TreeGroup", Variant::makeInt32(1));
    bag.set("LightsOn", Variant::makeInt32(0));
    bag.set("CorporalDestroyed", Variant::makeUInt32(0x1234));
    bag.set("ModelSwapDelay", Variant::makeFloat(1.5f));
    bag.set("SoundEvent", Variant::makeString("Hum"));
    bag.set("MAMaxHitPoints", Variant::makeInt32(300));
    ASSERT_TRUE(c.loadProperties(bag));
    const CorporalPhysicsInfo& p = *c.physicsInfo();
    EXPECT_EQ(p.position, (Vec3{10.0f, 5.0f, -3.0f}));
    EXPECT_EQ(p.heading, 90.0f);
    EXPECT_EQ(p.mass, 2.5f);
    EXPECT_EQ(p.gravity, -10.0f);
    EXPECT_EQ(p.maxSpeed, 0.0f);
    EXPECT_EQ(c.position(), (Vec3{10.0f, 5.0f, -3.0f}));
    EXPECT_EQ(c.heading(), 90.0);
    EXPECT_EQ(c.initialHeight(), 5.0f);
    EXPECT_EQ(c.modelPath(), "\\Models\\Tower.node");
    EXPECT_EQ(c.mtbPath(), "\\Models\\Tower.mtb");
    EXPECT_EQ(c.soundEvent(), "Hum");
    EXPECT_EQ(c.destroyedTemplate(), 0x1234u);
    EXPECT_EQ(c.modelSwapDelay(), 1.5f);
    EXPECT_EQ(c.maxHitPoints(), 300);
    const std::uint32_t f = c.corporalFlags();
    EXPECT_TRUE(f & corporal_flag::MechTopples);
    EXPECT_TRUE(f & corporal_flag::TreeGroup);
    EXPECT_FALSE(f & corporal_flag::LightsOn);
    EXPECT_FALSE(f & corporal_flag::ForceLandHeight) << "defaults to 0, not the constructor's bit";
    EXPECT_FALSE(f & corporal_flag::CastShadows) << "shadow type 0 clears it";
    EXPECT_FALSE(c.forceLandHeight());
    EXPECT_EQ(c.decalMaterial(), "/tmpDev/crack/Env_cementcrack.mat") << "kept when missing";

    moe::PropertyBag out;
    ASSERT_TRUE(c.saveProperties(out));
    EXPECT_EQ(out.get("CorporalPos", Variant()).asVec3(), (Vec3{10.0f, 5.0f, -3.0f}));
    EXPECT_EQ(out.get("CorporalGravity", Variant()).asFloat(), -10.0f);
    EXPECT_EQ(out.get("MechTopples", Variant()).asInt32(), 1);
    EXPECT_EQ(out.get("Corporal3DObj", Variant()).asString(), "\\Models\\Tower.node");
    EXPECT_EQ(out.get("MAMaxHitPoints", Variant()).asInt32(), 300);

    MACorporal again;
    ASSERT_TRUE(again.loadProperties(out));
    EXPECT_EQ(again.corporalFlags(), c.corporalFlags());
    EXPECT_EQ(again.physicsInfo()->heading, 90.0f);
}

// MA 0x000eab80 MACorporal::CopyFromTemplate: the position and heading only
// without keepIdentity; the model, the templates and the physics values
// always.
TEST(G04Corporal, CopyFromTemplate) {
    MACorporal tpl;
    moe::PropertyBag bag;
    bag.set("Corporal3DObj", Variant::makeString("a.node"));
    bag.set("CorporalPos", Variant::makeVec3(Vec3{1.0f, 1.0f, 1.0f}));
    bag.set("CorporalMaxSpeed", Variant::makeFloat(12.0f));
    bag.set("HitEffect", Variant::makeUInt32(77));
    bag.set("CorporalForceLandHeight", Variant::makeInt32(0));
    ASSERT_TRUE(tpl.loadProperties(bag));

    MACorporal keep;
    keep.copyFrom(tpl, true);
    EXPECT_EQ(keep.modelPath(), "a.node");
    EXPECT_EQ(keep.hitEffect(), 77u);
    EXPECT_EQ(keep.physicsInfo()->maxSpeed, 12.0f);
    EXPECT_EQ(keep.position(), Vec3{}) << "keepIdentity keeps the position";
    EXPECT_FALSE(keep.corporalFlags() & corporal_flag::ForceLandHeight) << "copied outside the editor";

    MACorporal fresh;
    fresh.copyFrom(tpl, false);
    EXPECT_EQ(fresh.position(), (Vec3{1.0f, 1.0f, 1.0f}));
}

// MA 0x000e6750 MACorporal::IsValidParent: only MATerrain, MAGroup,
// MAPlayer or MASpawner parents.
TEST(G04Corporal, IsValidParent) {
    MACorporal c;
    EXPECT_FALSE(c.isValidParent(nullptr));
    MAEntity e;
    EXPECT_FALSE(c.isValidParent(&e));
    MACorporal other;
    EXPECT_FALSE(c.isValidParent(&other));
}

// MA 0x000ea350 MACorporal::Validate: a parent is required.
TEST(G04Corporal, ValidateNeedsAParent) {
    MACorporal c;
    std::string error;
    EXPECT_FALSE(c.validate(nullptr, error));
    EXPECT_EQ(error, "MACorporal must have a parent");
    MAEntity parent;
    c.setParent(&parent);
    EXPECT_FALSE(c.validate(nullptr, error));
    EXPECT_EQ(error,
              "MACorporal parent must be MATerrain, MAGroup, MAPlayer, MASpawner, or MABuilding class");
}

// MA 0x000e7d30 MACorporal::RequestRespondState and MA 0x000e6220: state 1
// only from 2 and back; nothing without a modifier tree.
TEST(G04Corporal, RespondStates) {
    MACorporal c;
    c.requestRespondState(1);
    c.updateRespondState();
    EXPECT_EQ(c.respondState(), 2) << "no tree, no change";

    engine::MoeEntity tree; // an empty tree: no respond modifiers
    c.setModifierTree(&tree);
    c.requestRespondState(2);
    c.updateRespondState();
    EXPECT_EQ(c.respondState(), 2) << "2 is not reachable from 2";
    c.requestRespondState(1);
    c.updateRespondState(); // starts state 1: no modifier to wait for
    c.updateRespondState(); // all 0 of them done
    EXPECT_EQ(c.respondState(), 1);
}

// MA 0x000e5920: +0x108 takes the bits under the mask.
TEST(G04Corporal, WeaponBitsAndGroups) {
    MACorporal c;
    c.setWeaponBits(0xff, 0x0f, 3);
    EXPECT_FALSE(c.selectWeaponGroup(1)) << "no loadout";
    c.cycleWeaponGroup();
    EXPECT_EQ(c.selectedWeaponGroup(), 0);
    EXPECT_FALSE(c.groupInRange(0));
    EXPECT_EQ(c.selectedGroupValue(), 0.0);
}

// MA 0x000e83e0: only OBB volumes have a highest corner.
TEST(G04Corporal, HighestCornerNeedsAnObb) {
    float top = 7.0f;
    EXPECT_FALSE(MACorporal::highestCorner(nullptr, top));
    EXPECT_EQ(top, 7.0f);
}

// MA 0x001032e0, 0x001032f0: the team table.
TEST(G04Nation, TeamTable) {
    EXPECT_EQ(nation::fromTeamIndex(0), 1);
    EXPECT_EQ(nation::fromTeamIndex(4), 7);
    EXPECT_EQ(nation::fromTeamIndex(7), 10);
    EXPECT_EQ(nation::toTeamIndex(7), 4);
    EXPECT_EQ(nation::toTeamIndex(5), -1);
    EXPECT_EQ(nation::toTeamIndex(0), -1);
    EXPECT_TRUE(nation::teamName(-1).empty());
}

// Registration (G04.regunit): game::registerAll attaches the factories.
TEST(G04Registration, Factories) {
    engine::Registry r;
    game::registerAll(r);
    for (const char* name : {"MAEntity", "MACorporal", "MADummyObj"}) {
        const auto factory = r.moeFactory(classId(name));
        ASSERT_NE(factory, nullptr) << name;
        const auto e = factory();
        EXPECT_EQ(e->classInfo()->name, name);
    }
    const auto c = r.moeFactory(classId("MACorporal"))();
    EXPECT_TRUE(c->isKindOf(classId("MAEntity")));
    EXPECT_TRUE(c->isKindOf(classId("MoeEntity")));
}
