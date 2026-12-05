// The two Moe classes of unit E16 through the registry and the entity
// library: MoeSubObject (MA 0x002164f0-0x002169a9) and MoeDamageRange
// (MA 0x002169b0-0x00216e5f): constructor defaults, type names, the property
// round trips and CopyFrom.
#include "engine/moe/MoeTestSupport.h"
#include "engine/physics/MoeDamageRange.h"
#include "engine/physics/MoeSubObject.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

using namespace ma;
using namespace ma::engine;

namespace ma::engine {
void registerE16(Registry& registry);
} // namespace ma::engine

namespace {

class MoePhysicsClasses : public ::testing::Test {
protected:
    void SetUp() override {
        test::registerMoeRuntime();
        static const bool registered = [] {
            registerE16(registry());
            return true;
        }();
        (void)registered;
    }

    template <class T>
    T* make(const char* className) {
        MoeEntity* e = lib.createEntity(classId(className));
        EXPECT_TRUE(e && e->isExactly(classId(className))) << className;
        EXPECT_EQ(e->standInFor(), 0u) << "the class is ported";
        return static_cast<T*>(e);
    }

    MoeEntityLibrary lib;
};

// MA 0x002165d0, 0x00216500, 0x00216820, 0x002168d0, 0x002167d0.
TEST_F(MoePhysicsClasses, SubObject) {
    auto* s = make<MoeSubObject>("MoeSubObject");
    EXPECT_EQ(s->name(), "");
    EXPECT_TRUE(s->hasFlag(moe_flag::Flag100));
    EXPECT_STREQ(s->typeName(), "Sub Object");
    EXPECT_TRUE(s->isKindOf(classId("MoeEntity")));

    moe::PropertyBag empty;
    EXPECT_TRUE(s->loadProperties(empty));
    EXPECT_EQ(s->name(), "") << "a missing key keeps the name";

    moe::PropertyBag bag;
    bag.set("SubObjectName", moe::Variant::makeString("Turret_A"));
    EXPECT_TRUE(s->loadProperties(bag));
    EXPECT_EQ(s->name(), "Turret_A");
    moe::PropertyBag saved;
    EXPECT_TRUE(s->saveProperties(saved));
    EXPECT_EQ(saved.get("SubObjectName", moe::Variant::makeString("")).asString(), "Turret_A");

    auto* copy = make<MoeSubObject>("MoeSubObject");
    copy->copyFrom(*s, false);
    EXPECT_EQ(copy->name(), "Turret_A");

}

// MA 0x002169c0, 0x00216a10, 0x00216b60, 0x00216ce0, 0x00216a20.
TEST_F(MoePhysicsClasses, DamageRange) {
    auto* d = make<MoeDamageRange>("MoeDamageRange");
    EXPECT_EQ(d->minRange(), 0);
    EXPECT_EQ(d->maxRange(), 0);
    EXPECT_STREQ(d->typeName(), "Damage Range");
    EXPECT_EQ(d->flags(), moe_flag::ConstructorDefault) << "MoeEntity's flags";

    moe::PropertyBag bag;
    bag.set("DamageMinRange", moe::Variant::makeInt32(25));
    bag.set("DamageMaxRange", moe::Variant::makeInt32(75));
    EXPECT_TRUE(d->loadProperties(bag));
    EXPECT_EQ(d->minRange(), 25);
    EXPECT_EQ(d->maxRange(), 75);
    moe::PropertyBag partial;
    partial.set("DamageMaxRange", moe::Variant::makeInt32(50));
    EXPECT_TRUE(d->loadProperties(partial));
    EXPECT_EQ(d->minRange(), 25) << "a missing key keeps the value";
    EXPECT_EQ(d->maxRange(), 50);

    moe::PropertyBag saved;
    EXPECT_TRUE(d->saveProperties(saved));
    EXPECT_EQ(saved.get("DamageMinRange", moe::Variant::makeInt32(0)).asInt32(), 25);
    EXPECT_EQ(saved.get("DamageMaxRange", moe::Variant::makeInt32(0)).asInt32(), 50);

    auto* copy = make<MoeDamageRange>("MoeDamageRange");
    copy->copyFrom(*d, true);
    EXPECT_EQ(copy->minRange(), 25);
    EXPECT_EQ(copy->maxRange(), 50);
}

} // namespace
