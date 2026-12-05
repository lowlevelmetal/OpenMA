// The registry's factories and static initialisers (engine/bootstrap/Registry.h).
#include "engine/bootstrap/Registry.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

// Stand-ins for factories: the registry only stores and returns them, so the
// tests compare pointers and never call one. (A real factory returns its class
// as the root type, std::unique_ptr<MoeEntity> or <RuntimeObj>, where that
// type is complete.)
void standInA() {}
void standInB() {}
template <class Factory>
Factory standIn(void (*f)()) {
    return reinterpret_cast<Factory>(f);
}

std::vector<int> g_ran;

} // namespace

TEST(Registry, Factories) {
    Registry r;
    const std::uint32_t mech = classId("MAMech");
    const std::uint32_t chatter = classId("ChatterObjWav");
    const auto moeA = standIn<MoeFactory>(&standInA);
    const auto moeB = standIn<MoeFactory>(&standInB);
    const auto rtA = standIn<RuntimeFactory>(&standInA);

    EXPECT_EQ(r.moeFactory(mech), nullptr); // registered, not ported
    EXPECT_TRUE(r.setFactory(mech, moeA));
    EXPECT_EQ(r.moeFactory(mech), moeA);
    EXPECT_TRUE(r.setFactory(mech, moeA));  // the same again
    EXPECT_FALSE(r.setFactory(mech, moeB)); // a second unit claiming the class
    EXPECT_EQ(r.moeFactory(mech), moeA);

    EXPECT_FALSE(r.setFactory(mech, rtA));        // MAMech is no RuntimeClass
    EXPECT_FALSE(r.setFactory(chatter, moeA));    // ChatterObjWav is no MoeClassInfo class
    EXPECT_FALSE(r.setFactory(0x12345678, moeA)); // not registered
    EXPECT_TRUE(r.setFactory(chatter, rtA));
    EXPECT_EQ(r.runtimeFactory(chatter), rtA);
    EXPECT_EQ(r.runtimeFactory(mech), nullptr);
    EXPECT_EQ(r.moeFactory(0x12345678), nullptr);

    r.reset();
    EXPECT_EQ(r.moeFactory(mech), nullptr);
    EXPECT_EQ(r.runtimeFactory(chatter), nullptr);
}

// Static initialisers run in slot order, whatever order the units add them in,
// as MA 0x0001b6be _cinit runs the table.
TEST(Registry, StaticInitialisersRunInSlotOrder) {
    Registry r;
    EXPECT_TRUE(r.addStaticInitialiser(377, 0x00237dc0, "B", [] { g_ran.push_back(377); }));
    EXPECT_TRUE(r.addStaticInitialiser(3, 0x00234170, "App", [] { g_ran.push_back(3); }));
    EXPECT_TRUE(r.addStaticInitialiser(34, 0x00234540, "A", [] { g_ran.push_back(34); }));
    ASSERT_EQ(r.staticInitialisers().size(), 3u);
    EXPECT_EQ(r.staticInitialisers()[0].slot, 3);
    EXPECT_EQ(r.staticInitialisers()[1].what, "A");
    g_ran.clear();
    r.runStaticInitialisers();
    EXPECT_EQ(g_ran, (std::vector<int>{3, 34, 377}));
    g_ran.clear();
    r.runStaticInitialisers(); // a relaunch runs them again
    EXPECT_EQ(g_ran, (std::vector<int>{3, 34, 377}));
    r.reset();
    EXPECT_TRUE(r.staticInitialisers().empty());
}

// The slot and stub must be the table's, and a slot has one initialiser.
TEST(Registry, StaticInitialiserSlotsAreChecked) {
    Registry r;
    const auto none = [] {};
    EXPECT_FALSE(r.addStaticInitialiser(34, 0x00234560, "wrong stub", none));
    EXPECT_FALSE(r.addStaticInitialiser(1, 0x00234130, "a class slot", none));     // DebugOptMenu
    EXPECT_FALSE(r.addStaticInitialiser(301, 0x00236900, "a message slot", none)); // type 0
    EXPECT_FALSE(r.addStaticInitialiser(0, 0, "the null slot", none));
    EXPECT_FALSE(r.addStaticInitialiser(379, 0, "past the table", none));
    EXPECT_FALSE(r.addStaticInitialiser(-1, 0, "before the table", none));
    EXPECT_FALSE(r.addStaticInitialiser(34, 0x00234540, "no function", nullptr));
    EXPECT_TRUE(r.addStaticInitialiser(34, 0x00234540, "MT19937 A", none));
    EXPECT_FALSE(r.addStaticInitialiser(34, 0x00234540, "again", none));
    EXPECT_TRUE(r.addStaticInitialiser(7, 0x002e0aca, "XPP data", none)); // a data slot
    EXPECT_TRUE(r.addStaticInitialiser(319, 0x00236da0, "atexit", none)); // an atexit-only slot
    EXPECT_EQ(r.staticInitialisers().size(), 3u);
}
