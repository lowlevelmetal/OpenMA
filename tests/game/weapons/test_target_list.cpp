// Unit G43: TargetList (MA 0x00115f10-0x00116720), the player's target
// records and the lock memory (local/re/maps/camera.md 10.5 and 11).

#include "core/Timer.h"
#include "engine/core/GameTimer.h"
#include "game/weapons/TargetList.h"

#include <gtest/gtest.h>

namespace ma::game {
namespace {

TargetRec rec(std::uint32_t uid, float x, float lock = 0.0f, bool locked = false) {
    TargetRec r;
    r.point = {x, 0.0f, 0.0f};
    r.uid = uid;
    r.lockTime = lock;
    r.locked = locked;
    return r;
}

// MA 0x00116640 TargetList::TargetList, 0x00116320 HasTargets
TEST(TargetList, StartsEmptyAndALonePointIsNoTarget) {
    TargetList list;
    EXPECT_FALSE(list.hasTargets());
    list.add(rec(0, 1.0f));
    EXPECT_FALSE(list.hasTargets()); // one point record
    list.add(rec(0, 2.0f));
    EXPECT_TRUE(list.hasTargets()); // more than one record
    list.swapAndClear();
    list.add(rec(7, 1.0f));
    EXPECT_TRUE(list.hasTargets()); // one record with a UID
}

// MA 0x001163d0 SwapAndClear, 0x00115f90 GetCurrent, 0x001160e0 GetPrevious,
// 0x00116280 CurrentContains, 0x001162f0 PreviousContains
TEST(TargetList, SwapMakesTheCurrentListThePreviousOne) {
    TargetList list;
    list.add(rec(5, 1.0f));
    list.add(rec(6, 2.0f));
    list.swapAndClear();
    EXPECT_TRUE(list.current().empty());
    EXPECT_EQ(list.previous().size(), 2u);
    EXPECT_TRUE(list.previousContains(6));
    EXPECT_FALSE(list.currentContains(6));
    TargetRec out;
    EXPECT_FALSE(list.getCurrent(0, out));
    ASSERT_TRUE(list.getPrevious(1, out));
    EXPECT_EQ(out.uid, 6u);
    EXPECT_FALSE(list.getPrevious(2, out));
    EXPECT_FALSE(list.getPrevious(-1, out));
    list.add(rec(9, 3.0f));
    list.swapAndClear(); // the old previous list, emptied, is current again
    EXPECT_TRUE(list.current().empty());
    EXPECT_TRUE(list.previousContains(9));
    EXPECT_FALSE(list.previousContains(5));
}

// MA 0x00116040 CountLocked, 0x00116070 GetLocked, 0x001162b0 SetLockState
TEST(TargetList, LockedRecordsAreCountedAndIndexedInOrder) {
    TargetList list;
    list.add(rec(1, 1.0f));
    list.add(rec(2, 2.0f, 0.5f, true));
    list.add(rec(3, 3.0f));
    list.add(rec(4, 4.0f, 1.0f, true));
    EXPECT_EQ(list.countLocked(), 2);
    TargetRec out;
    ASSERT_TRUE(list.getLocked(1, out));
    EXPECT_EQ(out.uid, 4u);
    EXPECT_FALSE(list.getLocked(2, out));
    EXPECT_FALSE(list.getLocked(-1, out));
    EXPECT_TRUE(list.setLockState(3, 0.25f, true));
    EXPECT_FALSE(list.setLockState(99, 0.25f, true));
    ASSERT_TRUE(list.getLocked(1, out));
    EXPECT_EQ(out.uid, 3u);
    EXPECT_EQ(out.lockTime, 0.25f);
}

// MA 0x00116140 SetAimPoint, 0x001161b0 SetOffset, 0x00115ff0 GetCurrentPtr,
// 0x00116220 CopyOffsetFromPrevious
TEST(TargetList, PointsAndOffsets) {
    TargetList list;
    list.add(rec(8, 1.0f));
    list.getCurrentPtr(0)->offset = {1.0f, 2.0f, 3.0f};
    list.swapAndClear();
    list.add(rec(9, 0.0f));
    list.add(rec(8, 0.0f));
    EXPECT_TRUE(list.setAimPoint(1, {4.0f, 5.0f, 6.0f}));
    EXPECT_FALSE(list.setAimPoint(2, {}));
    EXPECT_FALSE(list.setOffset(-1, {}));
    EXPECT_EQ(list.getCurrentPtr(1)->point, (Vec3{4.0f, 5.0f, 6.0f}));
    EXPECT_EQ(list.getCurrentPtr(2), nullptr);
    EXPECT_FALSE(list.copyOffsetFromPrevious(0)); // UID 9 was not there
    EXPECT_TRUE(list.copyOffsetFromPrevious(1));
    EXPECT_EQ(list.getCurrentPtr(1)->offset, (Vec3{1.0f, 2.0f, 3.0f}));
}

// MA 0x00116360 RememberRecent, 0x00115f40 FindRecent, 0x00115f10
// ForgetRecent: the first free entry; when all are used, entry 0 (the search
// for the oldest starts from 0.0 and game times are not negative).
TEST(TargetList, LockMemory) {
    engine::gameTimer().reset(12.5);
    TargetList list;
    TargetMemory m;
    EXPECT_FALSE(list.findRecent(0, m));
    for (std::uint32_t uid = 1; uid <= 10; ++uid)
        list.rememberRecent(rec(uid, 0.0f, 0.1f * static_cast<float>(uid)));
    ASSERT_TRUE(list.findRecent(4, m));
    EXPECT_EQ(m.uid, 4u);
    EXPECT_EQ(m.lockTime, 0.1f * 4.0f);
    EXPECT_EQ(m.time, 12.5f);
    list.rememberRecent(rec(11, 0.0f, 0.75f)); // full: entry 0
    EXPECT_FALSE(list.findRecent(1, m));
    EXPECT_EQ(list.memory(0).uid, 11u);
    list.forgetRecent(5);
    EXPECT_FALSE(list.findRecent(5, m));
    EXPECT_EQ(list.memory(4).lockTime, 0.1f * 5.0f); // the values stay
    list.rememberRecent(rec(12, 0.0f, 0.5f));        // the freed entry
    EXPECT_EQ(list.memory(4).uid, 12u);
    engine::gameTimer().reset(0.0);
}

// MA 0x00116720 TargetList::Add: more than ten records only complain.
TEST(TargetList, AddKeepsAddingPastTheSoftLimit) {
    TargetList list;
    for (std::uint32_t i = 0; i < 14; ++i)
        list.add(rec(i + 1, 0.0f));
    EXPECT_EQ(list.current().size(), 14u);
}

} // namespace
} // namespace ma::game
