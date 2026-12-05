// The generated class registry and key dictionary.
#include "core/Crc32.h"
#include "moe/ClassRegistry.h"

#include <gtest/gtest.h>

#include <set>

using namespace ma;
using namespace ma::moe;

TEST(ClassTables, HoldEveryRegisteredClass) {
    std::size_t rt = 0, moeCount = 0;
    std::set<std::uint32_t> factories;
    for (const auto& c : classTable()) {
        (c.family == ClassFamily::Runtime ? rt : moeCount) += 1;
        EXPECT_EQ(c.id, crc32::hashString(c.name)) << c.name;
        EXPECT_TRUE(factories.insert(c.factory).second) << c.name;
        if (c.family == ClassFamily::Runtime)
            EXPECT_EQ(c.parentId, crc32::hashName(c.parentName, false)) << c.name;
        else
            EXPECT_EQ(c.parentId, crc32::hashString(c.parentName)) << c.name;
    }
    EXPECT_EQ(rt, 101u);
    EXPECT_EQ(moeCount, 145u);
}

// Every parent is registered, except the roots: MoeEntity (parent "") and
// the RuntimeClass families under RuntimeObj, which has no descriptor.
TEST(ClassTables, ParentChainsEndAtTheRoots) {
    for (const auto& c : classTable()) {
        const ClassInfo* p = findClass(c.family, c.parentId);
        if (!p) {
            if (c.family == ClassFamily::Moe)
                EXPECT_EQ(c.name, "MoeEntity");
            else
                EXPECT_EQ(c.parentName, "RuntimeObj") << c.name;
        }
    }
}

TEST(ClassRegistry, IsKindOfWalksTheParents) {
    const auto id = [](std::string_view n) { return crc32::hashString(n); };
    EXPECT_TRUE(isKindOf(ClassFamily::Moe, id("MAMech"), id("MAMech")));
    EXPECT_TRUE(isKindOf(ClassFamily::Moe, id("MAMech"), id("MAMover")));
    EXPECT_TRUE(isKindOf(ClassFamily::Moe, id("MAMech"), id("MACorporal")));
    EXPECT_TRUE(isKindOf(ClassFamily::Moe, id("MAMech"), id("MoeEntity")));
    EXPECT_FALSE(isKindOf(ClassFamily::Moe, id("MAMech"), id("MATrigger")));
    EXPECT_TRUE(isKindOf(ClassFamily::Moe, id("MATriggerRadius"), id("MATrigger")));
    EXPECT_FALSE(isKindOf(ClassFamily::Moe, id("CSubObjectNode"), id("MoeEntity"))); // unregistered
    EXPECT_TRUE(isKindOf(ClassFamily::Runtime, id("MAComponentSlider"), id("DBNode")));
    EXPECT_TRUE(isKindOf(ClassFamily::Runtime, id("MAComponentSlider"), id("SerializeObj")));
    EXPECT_FALSE(isKindOf(ClassFamily::Runtime, id("MAComponentSlider"), id("RuntimeObj")));
    EXPECT_FALSE(isKindOf(ClassFamily::Runtime, id("DBNode"), 0));
    // The families are separate registries.
    EXPECT_FALSE(isKindOf(ClassFamily::Runtime, id("MAMech"), id("MAMech")));
}

TEST(ClassRegistry, LooksUpByIdAndName) {
    const ClassInfo* mech = findClassByName(ClassFamily::Moe, "MAMech");
    ASSERT_NE(mech, nullptr);
    EXPECT_EQ(mech->id, 0xb2b36e32u);
    EXPECT_EQ(mech->size, 0xa18u);
    EXPECT_EQ(mech->factory, 0xf43b0u);
    EXPECT_EQ(mech->parentName, "MAMover");
    EXPECT_EQ(findClass(ClassFamily::Moe, kMoeEntityClassId)->name, "MoeEntity");
    EXPECT_EQ(findClass(ClassFamily::Moe, kMoeSubObjectClassId)->name, "MoeSubObject");
    EXPECT_EQ(findClass(ClassFamily::Runtime, 0xfcce8568u)->name, "DBNode");
    EXPECT_EQ(className(ClassFamily::Moe, kSubObjectNodeId), "CSubObjectNode");
    EXPECT_EQ(className(ClassFamily::Moe, 0x5ecd12e7u), "MAVariantTable");
    EXPECT_EQ(knownName(0x914dc5d0u), "MAVariantDB");
    EXPECT_EQ(knownName(0x45d754beu), "ChatterBox");
    EXPECT_FALSE(className(ClassFamily::Runtime, 0x94204817u));
}

TEST(ClassRegistry, KeyNames) {
    EXPECT_EQ(keyName(crc32::hashString("UID")), "UID");
    EXPECT_EQ(keyName(crc32::hashString("MechOrdinalType")), "MechOrdinalType");
    EXPECT_EQ(keyName(crc32::hashString("TerrainHeight Field")), "TerrainHeight Field");
    EXPECT_EQ(keyName(crc32::hashString("SerializeObj::ID")), "SerializeObj::ID");
    EXPECT_EQ(keyName(crc32::hashString("SceneNode")), "SceneNode");
    EXPECT_EQ(keyName(crc32::hashString("SetMember3")), "SetMember3");
    EXPECT_EQ(keyName(crc32::hashString("MoeEntitySetMember250")), "MoeEntitySetMember250");
    // Keys from outside Appendix B (gen_moe_tables.py EXTRA_KEYS / EXTRA_PATTERNS).
    EXPECT_EQ(keyName(0x1f1646eau), "ImpassableBitmap"); // _critic2.md: the MATerrainInfo zone layer
    EXPECT_EQ(keyName(crc32::hashString("AnimWalk")), "AnimWalk");
    EXPECT_EQ(keyName(crc32::hashString("am12")), "am12");
    EXPECT_EQ(keyName(crc32::hashString("ob3var17")), "ob3var17"); // two indices
    EXPECT_EQ(keyName(crc32::hashString("ImpassableBF5Color1")), "ImpassableBF5Color1");
    EXPECT_FALSE(keyName(crc32::hashString("NoSuchKeyAnywhere")));
    const auto keys = keyTable();
    for (std::size_t i = 1; i < keys.size(); ++i)
        EXPECT_LT(keys[i - 1].hash, keys[i].hash);
}
