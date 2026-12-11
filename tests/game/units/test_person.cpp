// Unit G10: MAPerson without game data: the constructor's values, the
// properties, parents, the soldier flag, the 'Mech crush and the impacts.
// Each test names the original function whose rule it checks.
#include "core/Pending.h"
#include "core/Scalar.h"
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "engine/scene/SceneNode.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/mech/MAMessages.h"
#include "game/units/MAPerson.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

using namespace ma;
using namespace ma::game;
using engine::classId;
using moe::Variant;

namespace {

// A person whose protected state the tests set.
struct TestPerson : MAPerson {
    void giveBody() { createPhysicsBody(); }
    void setHits(std::int32_t hp, std::int32_t max) {
        m_maxHitPoints = max;
        m_hitPoints = hp;
    }
    void setThreshold(std::uint32_t t) { m_damageThreshold = t; }
    void setSoldier(bool on) { m_isSoldier = on; }
    // A model node for the animation update (MACorporal +0xac; not owned).
    void setModel(engine::SceneNode* node) { m_modelNode = node; }
};

// A corporal that answers as an MAMech (unit G05's class, not ported here),
// with a body.
struct FakeMech : MACorporal {
    FakeMech() { createPhysicsBody(); }
    const moe::ClassInfo* classInfo() const override { return engine::moeClassInfo("MAMech"); }
};

} // namespace

// MA 0x00110640 MAPerson::MAPerson: the thresholds 0.05, 0.3 (and 0.6), the
// eight speeds 1 and handles -1, not a soldier, engagement radius 100, arc
// and pitch limit 45; the corporal's flag 0x1000 and MoeEntity's 0x8 set
// (MAMover's constructor cleared it); collision type 2.
TEST(G10Person, Constructor) {
    MAPerson p;
    EXPECT_EQ(p.animState(), person_anim::Stand);
    EXPECT_EQ(p.walkThreshold(), 0.05f);
    EXPECT_EQ(p.runThreshold(), 0.3f);
    for (std::int32_t i = 0; i < person_anim::Count; ++i)
        EXPECT_EQ(p.animRate(i), 1.0f);
    EXPECT_FALSE(p.isSoldier());
    EXPECT_EQ(p.personEngageRadius(), 100.0f);
    EXPECT_EQ(p.engageArc(), 45.0f);
    EXPECT_EQ(p.pitchLimit(), 45.0f);
    EXPECT_NE(p.corporalFlags() & corporal_flag::StaticModel, 0u);
    EXPECT_NE(p.flags() & engine::moe_flag::Group, 0u);
    EXPECT_EQ(p.collisionType(), 2);
    EXPECT_EQ(p.moverFlags(), mover_flag::ConstructorDefault);
    EXPECT_EQ(p.classInfo()->name, "MAPerson");
    EXPECT_TRUE(p.isKindOf(classId("MAMover")));
    EXPECT_STREQ(p.typeName(), "Civilian"); // MA 0x00110510
    // MA 0x00110390 (slot 42): the brain (unit G11, null while pending).
    EXPECT_EQ(p.brain(), nullptr);
    EXPECT_TRUE(pending::wasReported(0x0018c4e0));
}

// MA 0x00110d20 MAPerson::Create through the registry's factory.
TEST(G10Person, Factory) {
    registerAll(engine::registry());
    engine::MoeEntityLibrary lib;
    engine::MoeEntity* e = lib.createEntity(classId("MAPerson"));
    ASSERT_NE(e, nullptr);
    EXPECT_TRUE(e->isExactly(classId("MAPerson")));
    EXPECT_NE(asPerson(e), nullptr);
}

// MA 0x00137f50: no parent, no; any MACorporal (a roof), yes; otherwise
// MAMover's (MACorporal's parent rules).
TEST(G10Person, IsValidParent) {
    MAPerson p;
    EXPECT_FALSE(p.isValidParent(nullptr));
    MACorporal roof;
    EXPECT_TRUE(p.isValidParent(&roof));
    MAEntity plain;
    EXPECT_FALSE(p.isValidParent(&plain));
}

// MA 0x00111080 / 0x00110dd0: PersonIsSoldier defaults to 0 (not the
// current value); EngageRadius, EngageArc and PitchLimit keep the current
// value. EngageRadius is MAMover's key too.
TEST(G10Person, Properties) {
    TestPerson p;
    p.setSoldier(true);
    moe::PropertyBag empty;
    ASSERT_TRUE(p.loadProperties(empty));
    EXPECT_FALSE(p.isSoldier()) << "the default is 0";
    EXPECT_EQ(p.personEngageRadius(), 100.0f);

    moe::PropertyBag bag;
    bag.set("PersonIsSoldier", Variant::makeInt32(1));
    bag.set("EngageRadius", Variant::makeFloat(80.0f));
    bag.set("PitchLimit", Variant::makeFloat(30.0f));
    ASSERT_TRUE(p.loadProperties(bag));
    EXPECT_TRUE(p.isSoldier());
    EXPECT_EQ(p.personEngageRadius(), 80.0f);
    EXPECT_EQ(p.engageRadius(), 80.0f) << "MAMover reads the same key";
    EXPECT_EQ(p.engageArc(), 45.0f);
    EXPECT_EQ(p.pitchLimit(), 30.0f);

    moe::PropertyBag out;
    ASSERT_TRUE(p.saveProperties(out));
    EXPECT_EQ(out.get("PersonIsSoldier", Variant()).asInt32(), 1);
    EXPECT_EQ(out.get("EngageArc", Variant()).asFloat(), 45.0f);
    EXPECT_EQ(out.get("PitchLimit", Variant()).asFloat(), 30.0f);
    EXPECT_EQ(out.get("BaseAccuracy", Variant()).asFloat(), 100.0f) << "MAMover's keys follow";
}

// MA 0x001105d0 MAPerson::CopyFrom: the four settings, then MAMover's.
TEST(G10Person, CopyFrom) {
    TestPerson src;
    moe::PropertyBag bag;
    bag.set("PersonIsSoldier", Variant::makeInt32(1));
    bag.set("EngageArc", Variant::makeFloat(20.0f));
    bag.set("BaseAccuracy", Variant::makeFloat(60.0f));
    ASSERT_TRUE(src.loadProperties(bag));
    MAPerson dst;
    dst.copyFrom(src, false);
    EXPECT_TRUE(dst.isSoldier());
    EXPECT_EQ(dst.engageArc(), 20.0f);
    EXPECT_EQ(dst.baseAccuracy(), 60.0f);
}

// MA 0x001104d0 MAPerson::Update: the corporal's flag 0x4000 follows
// IsSoldier each frame (before the brain and MAMover's update).
TEST(G10Person, UpdateMirrorsSoldier) {
    TestPerson p;
    p.update(33);
    EXPECT_EQ(p.corporalFlags() & 0x4000u, 0u);
    p.setSoldier(true);
    p.update(33);
    EXPECT_NE(p.corporalFlags() & 0x4000u, 0u);
    p.setSoldier(false);
    p.update(33);
    EXPECT_EQ(p.corporalFlags() & 0x4000u, 0u);
}

// MA 0x001109e0: a 'Mech moving faster than the damage threshold takes its
// truncated speed off a person with hit points; at or below the threshold
// nothing happens.
TEST(G10Person, MechCrush) {
    TestPerson p;
    p.setHits(100, 100);
    p.setThreshold(5);
    FakeMech mech;
    ASSERT_NE(mech.physicsBody(), nullptr);
    mech.physicsBody()->state().velocity = Vec3{3.0f, 0.0f, 4.0f}; // length 5
    MADamageMsg msg(&p, &mech);
    p.preDamage(msg);
    EXPECT_EQ(p.hitPoints(), 100) << "5 is not above the threshold";

    mech.physicsBody()->state().velocity = Vec3{6.0f, 0.0f, 8.0f}; // length 10
    p.preDamage(msg);
    EXPECT_EQ(p.hitPoints(), 90);

    p.setThreshold(0);
    mech.physicsBody()->state().velocity = Vec3{0.5f, 0.6f, 0.7f};
    const auto expected = ftol32(math::sqrtClamped(static_cast<float>(0.5 * 0.5 + 0.6 * 0.6 + 0.7 * 0.7)));
    EXPECT_EQ(expected, 1);
    p.preDamage(msg);
    EXPECT_EQ(p.hitPoints(), 89);
}

// MA 0x00110460: an impact from no one or from a plain corporal moves the
// body (MoePhysicsBody::ApplyImpact); rubble and power-ups do not.
TEST(G10Person, PostDamageImpacts) {
    TestPerson p;
    p.giveBody();
    engine::MoePhysicsBody* body = p.physicsBody();
    ASSERT_NE(body, nullptr);
    MACorporal other;
    MADamageMsg msg(&p, &other);
    msg.impact.normal = Vec3{0.0f, 1.0f, 0.0f};
    p.postDamage(msg);
    EXPECT_EQ(body->contactCount(), 1) << "a contact-only impact joins the contacts";
}

// MA 0x00110a80: the state from the speed's and the target speed's fractions
// of the maximum. With the brain (unit G11) and the heading difference (MA
// 0x00114070, unit G43) pending there is no shot, no target and no angle, so:
// above the walk threshold Run when the target fraction is above the run
// threshold, else Walk; at or below it Walk while turning right (a yaw rate
// above 0), else Stand. No maximum makes both fractions 0. A model that is no
// animation node only takes the state.
TEST(G10Person, UpdateAfterStepPicksTheState) {
    engine::SceneNode model;
    TestPerson p;
    p.giveBody();
    p.setModel(&model);
    engine::MoePhysicsBody* body = p.physicsBody();
    ASSERT_NE(body, nullptr);
    body->setMaxSpeed(10.0f);
    body->state().speed = 2.0f;       // 0.2: above 0.05
    body->targetState().speed = 5.0f; // 0.5: above 0.3
    p.updateAfterStep(33);
    EXPECT_EQ(p.animState(), person_anim::Run);
    body->targetState().speed = 2.0f; // 0.2
    p.updateAfterStep(33);
    EXPECT_EQ(p.animState(), person_anim::Walk);
    body->state().speed = -2.0f; // the absolute value counts
    body->targetState().speed = -5.0f;
    p.updateAfterStep(33);
    EXPECT_EQ(p.animState(), person_anim::Run);

    body->state().speed = 0.3f; // 0.03: not above 0.05
    body->state().yawRate = 10.0f;
    p.updateAfterStep(33);
    EXPECT_EQ(p.animState(), person_anim::Walk) << "turning right";
    body->state().yawRate = -10.0f;
    p.updateAfterStep(33);
    EXPECT_EQ(p.animState(), person_anim::Stand) << "turning left";
    body->state().yawRate = 0.0f;
    p.updateAfterStep(33);
    EXPECT_EQ(p.animState(), person_anim::Stand);

    body->setMaxSpeed(0.0f);
    body->state().speed = 5.0f;
    body->targetState().speed = 5.0f;
    p.updateAfterStep(33);
    EXPECT_EQ(p.animState(), person_anim::Stand) << "no maximum: both fractions 0";
}
