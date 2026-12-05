// The original's static-initialiser table as data (engine/bootstrap/StaticInitTable.h)
// and the registry built from it (engine/bootstrap/Registry.h): the class
// registrations in slot order, the classes' ids, parents and sizes (the
// object map's Appendix A, as the moe module's class table holds it), and the
// order the original's class lists give.
#include "engine/bootstrap/Registry.h"
#include "engine/bootstrap/StaticInitTable.h"
#include "moe/ClassRegistry.h"

#include <gtest/gtest.h>

#include <map>
#include <set>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

// MA 0x0001b6be _cinit walks 379 slots: 101 RuntimeClass and 145 MoeClassInfo
// registrations, 42 network message types, 74 constructors, 16 data or
// atexit-only slots, and the null slot 0 (numerics map 9.1).
TEST(StaticInitTable, HoldsEverySlot) {
    const auto table = staticInitTable();
    ASSERT_EQ(table.size(), static_cast<std::size_t>(kStaticInitSlots));
    std::map<SlotKind, int> kinds;
    for (std::size_t i = 0; i < table.size(); ++i) {
        EXPECT_EQ(table[i].slot, static_cast<int>(i));
        ++kinds[table[i].kind];
        EXPECT_EQ(table[i].stub == 0, table[i].kind == SlotKind::Null) << i;
    }
    EXPECT_EQ(kinds[SlotKind::Null], 1);
    EXPECT_EQ(table[0].kind, SlotKind::Null);
    EXPECT_EQ(kinds[SlotKind::RuntimeClass], 101);
    EXPECT_EQ(kinds[SlotKind::MoeClass], 145);
    EXPECT_EQ(kinds[SlotKind::NetMessageType], 42);
    EXPECT_EQ(kinds[SlotKind::Constructor], 74);
    EXPECT_EQ(kinds[SlotKind::Data] + kinds[SlotKind::AtExit], 16);
}

// The stubs of .text follow one another in link order, as the table does;
// six live in the library sections: XPP's (slot 7), D3D's (365) and four of
// DSOUND's (366-369). (The numerics map's 9.1 says five and lists six.)
TEST(StaticInitTable, StubsInLinkOrder) {
    std::uint32_t last = 0;
    int outside = 0;
    for (const StaticInitSlot& s : staticInitTable()) {
        if (s.kind == SlotKind::Null)
            continue;
        if (s.stub < 0x00234130 || s.stub > 0x00237de0) {
            ++outside;
            continue;
        }
        EXPECT_GT(s.stub, last) << "slot " << s.slot;
        last = s.stub;
    }
    EXPECT_EQ(outside, 6);
    // Landmarks of the numerics map: the App (slot 3), MT19937 A and B.
    EXPECT_EQ(staticInitTable()[3].stub, 0x00234170u);
    EXPECT_EQ(staticInitTable()[34].stub, 0x00234540u);
    EXPECT_EQ(staticInitTable()[377].stub, 0x00237dc0u);
}

// Every class of the class table (objects map Appendix A) is registered in
// exactly one slot, with the same parent, and nothing else is.
TEST(StaticInitTable, RegistersEveryClassOnce) {
    std::set<std::pair<moe::ClassFamily, std::string>> seen;
    for (const StaticInitSlot& s : staticInitTable()) {
        if (s.kind != SlotKind::RuntimeClass && s.kind != SlotKind::MoeClass)
            continue;
        const moe::ClassInfo* c = moe::findClassByName(familyOf(s.kind), s.name);
        ASSERT_NE(c, nullptr) << s.name;
        EXPECT_EQ(c->parentName, s.parentName) << s.name;
        EXPECT_TRUE(seen.emplace(c->family, std::string(c->name)).second) << s.name;
        EXPECT_NE(s.desc, 0u) << s.name;
        EXPECT_NE(s.idGlobal, 0u) << s.name;
    }
    EXPECT_EQ(seen.size(), moe::classTable().size());
}

TEST(Registry, ClassesInSlotOrder) {
    const Registry r;
    for (const auto family : {moe::ClassFamily::Runtime, moe::ClassFamily::Moe}) {
        int last = 0;
        for (const RegisteredClass& c : r.classes(family)) {
            EXPECT_GT(c.slot->slot, last) << c.info->name;
            last = c.slot->slot;
            EXPECT_EQ(c.info->family, family);
            EXPECT_EQ(c.info->name, c.slot->name);
            EXPECT_EQ(r.find(family, c.info->id), &c);
        }
    }
    EXPECT_EQ(r.classes(moe::ClassFamily::Runtime).size(), 101u);
    EXPECT_EQ(r.classes(moe::ClassFamily::Moe).size(), 145u);
    EXPECT_EQ(r.classes(moe::ClassFamily::Runtime).front().info->name, "DebugOptMenu"); // slot 1
    EXPECT_EQ(r.classes(moe::ClassFamily::Moe).front().info->name, "MoeEntity");        // slot 43
}

// The ids are the names' hashes (MA 0x0001d110 HashName, MA 0x0006f450
// MoeHash::HashName) and the sizes those of the object map (section 2.3).
TEST(Registry, IdsParentsAndSizes) {
    const Registry r;
    for (const auto family : {moe::ClassFamily::Runtime, moe::ClassFamily::Moe}) {
        for (const RegisteredClass& c : r.classes(family)) {
            EXPECT_EQ(c.info->id, classId(c.info->name)) << c.info->name;
            if (family == moe::ClassFamily::Moe && c.info->parentName.empty())
                EXPECT_EQ(c.info->parentId, 0xffffffffu) << c.info->name; // MoeHash of ""
            else
                EXPECT_EQ(c.info->parentId, classId(c.info->parentName)) << c.info->name;
        }
    }
    const auto size = [&r](std::string_view name) {
        const RegisteredClass* c = r.find(moe::ClassFamily::Moe, classId(name));
        return c ? c->info->size : 0u;
    };
    EXPECT_EQ(size("MoeEntity"), 0x74u);
    EXPECT_EQ(size("MAEntity"), 0x98u);
    EXPECT_EQ(size("MACorporal"), 0x188u);
    EXPECT_EQ(size("MAMover"), 0x1e4u);
    EXPECT_EQ(size("MAMech"), 0xa18u);
    EXPECT_EQ(r.find(moe::ClassFamily::Moe, classId("DBNode")), nullptr); // a RuntimeClass
    EXPECT_NE(r.find(moe::ClassFamily::Runtime, classId("DBNode")), nullptr);
    EXPECT_EQ(classId(""), 0u);
}

// The original pushes each class at the front of its family's list, so its
// walks (MA 0x00069440 GoGuiDispatch::EnumDispatchClasses) see the classes
// newest first: the Chatter classes of slots 290-295 before ChatterObj
// (slot 167) (numerics map 10.5).
TEST(Registry, NewestFirst) {
    const Registry r;
    std::vector<std::string_view> rt;
    for (const RegisteredClass& c : r.newestFirst(moe::ClassFamily::Runtime))
        rt.push_back(c.info->name);
    ASSERT_EQ(rt.size(), 101u);
    const std::vector<std::string_view> chatter{"ChatterObjEvent",         "ChatterObjectMusicEvent",
                                                "ChatterObject2DEvent",    "ChatterObject3DEvent",
                                                "ChatterObject3DMixEvent", "ChatterObjWav"};
    EXPECT_EQ(std::vector<std::string_view>(rt.begin(), rt.begin() + 6), chatter);
    EXPECT_EQ(rt[6], "ChatterObj");
    EXPECT_EQ(rt.back(), "DebugOptMenu");

    std::vector<std::string_view> moeNames;
    for (const RegisteredClass& c : r.newestFirst(moe::ClassFamily::Moe))
        moeNames.push_back(c.info->name);
    ASSERT_EQ(moeNames.size(), 145u);
    EXPECT_EQ(moeNames.front(), "MoeDamageRange"); // slot 375
    EXPECT_EQ(moeNames.back(), "MoeEntity");       // slot 43
}
