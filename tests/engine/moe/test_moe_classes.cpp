// The Moe runtime's entity classes: constructor defaults, Save/LoadProperties
// round trips, the modifiers' schedule (MA 0x00213cb0 IsActiveNow), the
// sub-modifiers' respond helpers (MA 0x00214510, 0x00214540, 0x00214560) and
// the references (MA 0x00215210, 0x00215270).
#include "MoeTestSupport.h"
#include "core/Crc32.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityModifier.h"
#include "engine/moe/MoeEntityReference.h"
#include "engine/moe/MoeEntitySet.h"
#include "moe/PropertyBag.h"

#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

class MoeClasses : public ::testing::Test {
protected:
    void SetUp() override { test::registerMoeRuntime(); }
    void TearDown() override { gameTimer().reset(0.0); }

    template <class T>
    T* make(const char* className) {
        MoeEntity* e = lib.createEntity(classId(className));
        EXPECT_TRUE(e->isExactly(classId(className)));
        return static_cast<T*>(e);
    }

    MoeEntityLibrary lib;
};

// LoadProperties keeps the constructor's value for a missing key; Save then
// Load gives the same fields.
TEST_F(MoeClasses, ConstructorDefaultsAndPropertyRoundTrips) {
    auto* m = make<MoeEntitySubModifier>("MoeEntitySubModifier");
    EXPECT_EQ(m->flags(), moe_flag::ConstructorDefault & ~moe_flag::Templated);
    EXPECT_TRUE(m->enabled());
    EXPECT_EQ(m->minDamagePercent(), 0);
    EXPECT_EQ(m->maxDamagePercent(), 100);
    EXPECT_TRUE(m->reschedulePending());
    EXPECT_STREQ(m->typeName(), "Sub-object Modifier");
    EXPECT_STREQ(m->helpText(), "No description is available");
    EXPECT_STREQ(m->targetLabel(), "");

    moe::PropertyBag empty;
    m->loadProperties(empty);
    EXPECT_EQ(m->maxDamagePercent(), 100) << "a missing key keeps the constructor's value";
    EXPECT_EQ(m->nameHash(), crc32::hashStringNoCase("")) << "the hash of the empty name";

    moe::PropertyBag bag;
    bag.set("SubObjectName", moe::Variant::makeString("Turret_A"));
    bag.set("MinDamagePercent", moe::Variant::makeInt32(25));
    bag.set("RespondState", moe::Variant::makeInt32(2));
    bag.set("StartTime", moe::Variant::makeUInt32(500));
    bag.set("Duration", moe::Variant::makeUInt32(1000));
    bag.set("TimingFlags", moe::Variant::makeUInt32(3));
    m->loadProperties(bag);
    EXPECT_EQ(m->subObjectName(), "Turret_A");
    EXPECT_EQ(m->nameHash(), crc32::hashStringNoCase("turret_a"));
    EXPECT_EQ(m->minDamagePercent(), 25);
    EXPECT_EQ(m->maxDamagePercent(), 100);
    EXPECT_EQ(m->respondState(), 2);
    EXPECT_EQ(m->startTime(), 500u);
    EXPECT_EQ(m->duration(), 1000u);
    EXPECT_EQ(m->timingFlags(), 3u);

    moe::PropertyBag saved;
    m->saveProperties(saved);
    auto* copy = make<MoeEntitySubModifier>("MoeEntitySubModifier");
    copy->loadProperties(saved);
    EXPECT_EQ(copy->subObjectName(), "Turret_A");
    EXPECT_EQ(copy->maxDamagePercent(), 100);
    EXPECT_EQ(copy->startTime(), 500u);
    EXPECT_EQ(copy->timingFlags(), 3u);

    auto* set = make<MoeEntitySet>("MoeEntitySet");
    set->members() = {0x101, 0x102};
    moe::PropertyBag setBag;
    set->saveProperties(setBag);
    EXPECT_EQ(setBag.get("MoeEntitySetCount", moe::Variant()).asInt32(), 2);
    EXPECT_EQ(setBag.get("MoeEntitySetMember1", moe::Variant()).asUInt32(), 0x102u);
    auto* set2 = make<MoeEntitySet>("MoeEntitySet");
    set2->members() = {9};
    set2->loadProperties(setBag);
    EXPECT_EQ(set2->members(), (std::vector<std::uint32_t>{0x101, 0x102})) << "emptied first";

    auto* ref = make<MoeEntityReference>("MoeEntityReference");
    ref->setReferenceUid(0x777);
    moe::PropertyBag refBag;
    ref->saveProperties(refBag);
    auto* ref2 = make<MoeEntityReference>("MoeEntityReference");
    ref2->loadProperties(refBag);
    EXPECT_EQ(ref2->referenceUid(), 0x777u);
    EXPECT_STREQ(ref2->typeName(), "Entity Reference");
}

// IsActiveNow: the window is computed on the first call after a reset, from
// the game time then; StartTime counts only with flag 1, the end only with
// flag 2.
TEST_F(MoeClasses, ModifierSchedule) {
    auto* m = make<MoeEntityModifier>("MoeEntityModifier");
    m->setStartTime(500);
    m->setDuration(1000);
    m->setTimingFlags(MoeEntityModifier::kUseStartTime | MoeEntityModifier::kUseDuration);
    gameTimer().reset(10.0); // 10000 ms
    EXPECT_FALSE(m->isActiveNow());
    EXPECT_EQ(m->windowStart(), 10500u);
    EXPECT_EQ(m->windowEnd(), 11500u);
    EXPECT_FALSE(m->reschedulePending());
    gameTimer().reset(10.5);
    EXPECT_TRUE(m->isActiveNow()) << "the start itself is in the window";
    gameTimer().reset(11.5);
    EXPECT_TRUE(m->isActiveNow()) << "so is the end";
    gameTimer().reset(11.75);
    EXPECT_FALSE(m->isActiveNow());

    // Activate (Reset) schedules again from the next query.
    EXPECT_TRUE(m->activate());
    EXPECT_TRUE(m->reschedulePending());
    m->setTimingFlags(0);
    gameTimer().reset(20.0);
    EXPECT_TRUE(m->isActiveNow()) << "no flags: from now on, for ever";
    EXPECT_EQ(m->windowStart(), 20000u);
    gameTimer().reset(99.0);
    EXPECT_TRUE(m->isActiveNow());

    // The target is a UID resolved through the library.
    MoeEntity* t = lib.createEntity(classId("MoeEntity"));
    t->setUid(0x123);
    lib.registerUid(*t);
    m->setTarget(t);
    EXPECT_EQ(m->targetUid(), 0x123u);
    EXPECT_EQ(m->target(), t);
    m->replaceSetMember(0x123, 0x124);
    EXPECT_EQ(m->targetUid(), 0x124u);
    m->setTarget(nullptr);
    EXPECT_EQ(m->targetUid(), 0u);
}

// The respond helpers walk the root, MoeSubObject and MoeEntityReference
// nodes only.
TEST_F(MoeClasses, RespondHelpers) {
    MoeEntity* root = lib.createEntity(classId("MoeEntity"));
    auto add = [&](MoeEntity* parent, std::int32_t state, bool capable) {
        auto* m = make<MoeEntitySubModifier>("MoeEntitySubModifier");
        m->setRespondState(state);
        m->setRespondCapable(capable);
        m->attachTo(parent, true);
        return m;
    };
    auto* a = add(root, 1, true);
    auto* b = add(root, 1, false);
    auto* c = add(root, 2, true);
    MoeEntity* ref = lib.createEntity(classId("MoeEntityReference"));
    ref->attachTo(root, true);
    auto* d = add(ref, 1, true);
    MoeEntity* plain = lib.createEntity(classId("MoeEntity"));
    plain->attachTo(root, true);
    auto* hidden = add(plain, 1, true);
    // Below a sub-modifier (not descended into).
    auto* nested = add(a, 1, true);

    EXPECT_EQ(MoeEntitySubModifier::countRespond(*root, 1), 2) << "a and d";
    EXPECT_EQ(MoeEntitySubModifier::countRespond(*root, 2), 1);
    EXPECT_EQ(MoeEntitySubModifier::countRespondDone(*root, 1), 2);
    MoeEntitySubModifier::activateRespondTree(*root, 1);
    EXPECT_TRUE(a->isActivated());
    EXPECT_TRUE(d->isActivated());
    EXPECT_FALSE(b->isActivated());
    EXPECT_FALSE(c->isActivated());
    EXPECT_FALSE(hidden->isActivated());
    EXPECT_FALSE(nested->isActivated());
    a->deactivateRespond();
    EXPECT_FALSE(a->isActivated());
}

TEST_F(MoeClasses, References) {
    auto* ref = make<MoeEntityReference>("MoeEntityReference");
    MoeEntity* target = lib.createEntity(classId("MoeEntity"));
    target->setUid(0x321);
    target->setDescription("Building B09");
    lib.registerUid(*target);
    std::string error;
    EXPECT_TRUE(ref->validate(nullptr, error)) << "no reference: valid";
    ref->setReferenceUid(0x999);
    EXPECT_FALSE(ref->validate(nullptr, error));
    EXPECT_EQ(error, "Reference entity could not be found");
    ref->setReferenced(target);
    EXPECT_EQ(ref->referenceUid(), 0x321u);
    EXPECT_EQ(ref->referenced(), target);
    EXPECT_EQ(ref->description(), "Building B09(ref)");
    EXPECT_TRUE(ref->validate(nullptr, error));
}

// The parents the sets accept.
TEST_F(MoeClasses, ValidParents) {
    auto* group = make<MoeGroupSet>("MoeGroupSet");
    auto* set = make<MoeEntitySet>("MoeEntitySet");
    MoeEntity* root = lib.createEntity(classId("MoeEntity"));
    EXPECT_EQ(group->flags(), (moe_flag::ConstructorDefault & ~(moe_flag::SetLike | moe_flag::Templated)) |
                                  moe_flag::Group);
    EXPECT_TRUE(set->isValidParent(group));
    EXPECT_FALSE(set->isValidParent(root));
    EXPECT_FALSE(set->isValidParent(nullptr));
    EXPECT_TRUE(group->isValidParent(root));
    group->attachTo(root, true);
    EXPECT_FALSE(group->isValidParent(group)) << "a group below the root is no root";
    EXPECT_TRUE(root->isValidParent(nullptr));
}

} // namespace
