// Unit G10: MAElemental without game data: the constructor's values, the
// update without a brain, the debug drive's throttle scale. Each test names
// the original function whose rule it checks.
#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/physics/MoePhysicsBody.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/units/MAElemental.h"

#include <gtest/gtest.h>

using namespace ma;
using namespace ma::game;
using engine::classId;

// MA 0x001379d0 MAElemental::MAElemental: thresholds 0.05 and 0.3, state 0,
// speeds 1; MoeEntity's flag 0x8; collision type 2. MA 0x00137900: its name.
TEST(G10Elemental, Constructor) {
    MAElemental e;
    EXPECT_EQ(e.walkThreshold(), 0.05f);
    EXPECT_EQ(e.runThreshold(), 0.3f);
    EXPECT_EQ(e.animState(), 0);
    for (std::int32_t i = 0; i < 4; ++i)
        EXPECT_EQ(e.animRate(i), 1.0f);
    EXPECT_NE(e.flags() & engine::moe_flag::Group, 0u);
    EXPECT_EQ(e.collisionType(), 2);
    EXPECT_STREQ(e.typeName(), "Elemental");
    EXPECT_EQ(e.classInfo()->name, "MAElemental");
    EXPECT_EQ(e.brain(), nullptr) << "MAMover's slot 42: no brain";
    EXPECT_FALSE(e.isValidParent(nullptr));
}

// MA 0x00137c50 MAElemental::Create through the registry's factory.
TEST(G10Elemental, Factory) {
    registerAll(engine::registry());
    engine::MoeEntityLibrary lib;
    engine::MoeEntity* e = lib.createEntity(classId("MAElemental"));
    ASSERT_NE(e, nullptr);
    EXPECT_NE(asElemental(e), nullptr);
}

// MA 0x00137970 and MA 0x00137d00: the update steps the body (MACorporal's)
// and picks the state from the speed's fraction of the maximum: at or below
// 0.05 Stand, at or below 0.3 Walk, above Run.
TEST(G10Elemental, UpdatePicksTheState) {
    struct Driven : MAElemental {
        Driven() { createPhysicsBody(); }
    } e;
    engine::MoePhysicsBody* body = e.physicsBody();
    ASSERT_NE(body, nullptr);
    body->setMaxSpeed(10.0f);
    body->state().speed = 2.0f;
    e.updateAfterStep(33);
    EXPECT_EQ(e.animState(), 1);
    body->state().speed = 5.0f;
    e.updateAfterStep(33);
    EXPECT_EQ(e.animState(), 3);
    body->state().speed = -0.5f;
    e.updateAfterStep(33);
    EXPECT_EQ(e.animState(), 0);
    body->setMaxSpeed(0.0f);
    body->state().speed = 5.0f;
    e.updateAfterStep(33);
    EXPECT_EQ(e.animState(), 0) << "no maximum: a fraction of 0";
}
