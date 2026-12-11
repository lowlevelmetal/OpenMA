#pragma once

// TargetList and TargetRec (unit G43, local/re/maps/camera.md 10.3-10.5 and
// 11): the targets a weapon group aims at. The player's targeting (the HUD's
// PlayerTargeting base, +0x3c) and MAPlayer (+0xf8) each embed one: two
// record lists, the current one (this frame's acquisition) and the previous
// one, swapped every acquisition, and a ten-entry memory of the lock values
// of targets that dropped out of the list, which the lock timers read back
// when a target returns.
//
// The original is 0x9c bytes: two STLport vectors of 0x30-byte records
// (+0x00, +0x0c), the memory (+0x18, ten entries of 12 bytes), a word +0x90
// (0; no reader found) and the pointers to the current (+0x94) and previous
// (+0x98) vector. The vectors' STLport helpers (MA 0x00116480
// TargetRecVector::InsertOverflow, its unwind path MA 0x0011661c, the
// destructor body MA 0x00116410 and the range erase MA 0x001a3270) are
// std::vector's.

#include "core/Vector.h"

#include <array>
#include <cstdint>
#include <vector>

namespace ma::game {

// One target (0x30 bytes). The HUD builds the records on its stack and only
// sets the point and the UID (camera.md 10.3); the lock fields are set later,
// and the lead is what MAWeaponLoadout::FireSalvo (MA 0x000c6810) stores from
// the aim helpers and fires with again when told to reuse it.
struct TargetRec {
    Vec3 point;            // +0x00 the aim point
    std::uint32_t uid = 0; // +0x0c the target entity (0: a point target)
    Vec3 offset;           // +0x10 the offset the HUD keeps per target
    bool locked = false;   // +0x1c the lock is complete
    float lockTime = 0.0f; // +0x20 seconds of lock accumulated
    Vec3 lead;             // +0x24 the aim correction FireSalvo keeps
};

// An entry of the lock memory (12 bytes).
struct TargetMemory {
    std::uint32_t uid = 0;  // +0x00 (0: free)
    float lockTime = 0.0f;  // +0x04 the lock value when the target was lost
    float time = 0.0f;      // +0x08 the game time (seconds) it was lost at
};

class TargetList {
public:
    static constexpr int kMemorySize = 10;
    // TargetList::Add complains above this many records (and still adds).
    static constexpr std::size_t kSoftLimit = 10;

    // MA 0x00116640 TargetList::TargetList: both lists empty, the current
    // list the first, the previous one the second, the memory cleared.
    TargetList();
    // MA 0x001166d0 TargetList::~TargetList: the two vectors' destructors.
    ~TargetList();
    TargetList(const TargetList&) = delete;
    TargetList& operator=(const TargetList&) = delete;

    // MA 0x00115f10 TargetList::ForgetRecent(uid): every memory entry of the
    // UID is freed (its values are left).
    void forgetRecent(std::uint32_t uid);
    // MA 0x00115f40 TargetList::FindRecent(uid, out): the first memory entry
    // of the UID copied out; false for UID 0 or when there is none.
    bool findRecent(std::uint32_t uid, TargetMemory& out) const;
    // MA 0x00115f90 TargetList::GetCurrent(i, out): the current list's i-th
    // record copied out; false when i is out of range.
    bool getCurrent(std::int32_t index, TargetRec& out) const;
    // MA 0x00115ff0 TargetList::GetCurrentPtr(i): the current list's i-th
    // record, null when i is out of range.
    TargetRec* getCurrentPtr(std::int32_t index);
    // MA 0x00116040 TargetList::CountLocked: the current records whose lock
    // is complete.
    std::int32_t countLocked() const;
    // MA 0x00116070 TargetList::GetLocked(n, out): the n-th locked record of
    // the current list copied out; false when there are not that many.
    bool getLocked(std::int32_t n, TargetRec& out) const;
    // MA 0x001160e0 TargetList::GetPrevious(i, out): as GetCurrent, from the
    // previous list.
    bool getPrevious(std::int32_t index, TargetRec& out) const;
    // MA 0x00116140 TargetList::SetAimPoint(i, point): the current list's
    // i-th record's aim point; false when i is out of range.
    bool setAimPoint(std::int32_t index, const Vec3& point);
    // MA 0x001161b0 TargetList::SetOffset(i, offset): the same for the
    // offset (+0x10).
    bool setOffset(std::int32_t index, const Vec3& offset);
    // MA 0x00116220 TargetList::CopyOffsetFromPrevious(i): the current
    // list's i-th record takes the offset of the first previous record with
    // its UID; false when there is none. The original does not check i.
    bool copyOffsetFromPrevious(std::int32_t index);
    // MA 0x00116280 TargetList::CurrentContains(uid)
    bool currentContains(std::uint32_t uid) const;
    // MA 0x001162b0 TargetList::SetLockState(uid, lockTime, locked): the
    // first current record of the UID; false when there is none.
    bool setLockState(std::uint32_t uid, float lockTime, bool locked);
    // MA 0x001162f0 TargetList::PreviousContains(uid)
    bool previousContains(std::uint32_t uid) const;
    // MA 0x00116320 TargetList::HasTargets: more than one current record, or
    // one with a UID (a lone point record is no target).
    bool hasTargets() const;
    // MA 0x00116360 TargetList::RememberRecent(rec): the record's UID and
    // lock value, with the game time, go into the first free memory entry.
    // When none is free the entry chosen is the one whose time is below the
    // search's start value 0.0, so in practice always entry 0.
    void rememberRecent(const TargetRec& rec);
    // MA 0x001163d0 TargetList::SwapAndClear: the current list becomes the
    // previous one and the other list, emptied, the current one.
    void swapAndClear();
    // MA 0x00116720 TargetList::Add(rec): "Error bad stuff!" on the debugger
    // when the current list already holds more than ten records; the record
    // is appended in any case.
    void add(const TargetRec& rec);

    // OpenMA accessors.
    const std::vector<TargetRec>& current() const { return *m_current; }
    const std::vector<TargetRec>& previous() const { return *m_previous; }
    const TargetMemory& memory(int i) const { return m_memory[static_cast<std::size_t>(i)]; }
    // +0x90: zero; no reader found.
    std::uint32_t field90() const { return m_unknown90; }

private:
    std::vector<TargetRec> m_listA;                     // +0x00
    std::vector<TargetRec> m_listB;                     // +0x0c
    std::array<TargetMemory, kMemorySize> m_memory{};   // +0x18
    std::uint32_t m_unknown90 = 0;                      // +0x90 (0; no reader found)
    std::vector<TargetRec>* m_current = &m_listA;       // +0x94
    std::vector<TargetRec>* m_previous = &m_listB;      // +0x98
};

} // namespace ma::game
