#include "game/weapons/TargetList.h"

#include "core/Timer.h"
#include "engine/core/Debug.h"
#include "engine/core/GameTimer.h"

#include <utility>

namespace ma::game {

namespace {

// The record at index i of a list, null when i is out of range (the
// original's signed bound check: i >= 0 and i < size).
template <class List>
auto* recordAt(List& list, std::int32_t index) {
    using Ptr = decltype(&list[0]);
    if (index < 0 || static_cast<std::size_t>(index) >= list.size())
        return static_cast<Ptr>(nullptr);
    return &list[static_cast<std::size_t>(index)];
}

} // namespace

// MA 0x00116640 TargetList::TargetList
TargetList::TargetList() = default;

// MA 0x001166d0 TargetList::~TargetList (both vectors, MA 0x00116410)
TargetList::~TargetList() = default;

// MA 0x00115f10 TargetList::ForgetRecent
void TargetList::forgetRecent(std::uint32_t uid) {
    for (TargetMemory& m : m_memory) {
        if (m.uid == uid)
            m.uid = 0;
    }
}

// MA 0x00115f40 TargetList::FindRecent
bool TargetList::findRecent(std::uint32_t uid, TargetMemory& out) const {
    if (uid == 0)
        return false;
    for (const TargetMemory& m : m_memory) {
        if (m.uid == uid) {
            out = m;
            return true;
        }
    }
    return false;
}

// MA 0x00115f90 TargetList::GetCurrent
bool TargetList::getCurrent(std::int32_t index, TargetRec& out) const {
    const TargetRec* rec = recordAt(*m_current, index);
    if (rec == nullptr)
        return false;
    out = *rec;
    return true;
}

// MA 0x00115ff0 TargetList::GetCurrentPtr
TargetRec* TargetList::getCurrentPtr(std::int32_t index) {
    return recordAt(*m_current, index);
}

// MA 0x00116040 TargetList::CountLocked
std::int32_t TargetList::countLocked() const {
    std::int32_t n = 0;
    for (const TargetRec& r : *m_current) {
        if (r.locked)
            ++n;
    }
    return n;
}

// MA 0x00116070 TargetList::GetLocked: the locked records are counted first;
// only an n below that count walks the list again.
bool TargetList::getLocked(std::int32_t n, TargetRec& out) const {
    if (n < 0 || n >= countLocked())
        return false;
    std::int32_t i = 0;
    for (const TargetRec& r : *m_current) {
        if (!r.locked)
            continue;
        if (i == n) {
            out = r;
            return true;
        }
        ++i;
    }
    return false;
}

// MA 0x001160e0 TargetList::GetPrevious
bool TargetList::getPrevious(std::int32_t index, TargetRec& out) const {
    const TargetRec* rec = recordAt(*m_previous, index);
    if (rec == nullptr)
        return false;
    out = *rec;
    return true;
}

// MA 0x00116140 TargetList::SetAimPoint
bool TargetList::setAimPoint(std::int32_t index, const Vec3& point) {
    TargetRec* rec = recordAt(*m_current, index);
    if (rec == nullptr)
        return false;
    rec->point = point;
    return true;
}

// MA 0x001161b0 TargetList::SetOffset
bool TargetList::setOffset(std::int32_t index, const Vec3& offset) {
    TargetRec* rec = recordAt(*m_current, index);
    if (rec == nullptr)
        return false;
    rec->offset = offset;
    return true;
}

// MA 0x00116220 TargetList::CopyOffsetFromPrevious. The original reads the
// i-th current record without a bound check; OpenMA answers false for an i
// out of range (the callers pass valid indices).
bool TargetList::copyOffsetFromPrevious(std::int32_t index) {
    if (m_previous->empty())
        return false;
    TargetRec* rec = recordAt(*m_current, index);
    if (rec == nullptr)
        return false;
    for (const TargetRec& p : *m_previous) {
        if (p.uid == rec->uid) {
            rec->offset = p.offset;
            return true;
        }
    }
    return false;
}

// MA 0x00116280 TargetList::CurrentContains
bool TargetList::currentContains(std::uint32_t uid) const {
    for (const TargetRec& r : *m_current) {
        if (r.uid == uid)
            return true;
    }
    return false;
}

// MA 0x001162b0 TargetList::SetLockState
bool TargetList::setLockState(std::uint32_t uid, float lockTime, bool locked) {
    for (TargetRec& r : *m_current) {
        if (r.uid == uid) {
            r.lockTime = lockTime;
            r.locked = locked;
            return true;
        }
    }
    return false;
}

// MA 0x001162f0 TargetList::PreviousContains
bool TargetList::previousContains(std::uint32_t uid) const {
    for (const TargetRec& r : *m_previous) {
        if (r.uid == uid)
            return true;
    }
    return false;
}

// MA 0x00116320 TargetList::HasTargets
bool TargetList::hasTargets() const {
    const std::size_t n = m_current->size();
    return n > 1 || (n == 1 && (*m_current)[0].uid != 0);
}

// MA 0x00116360 TargetList::RememberRecent. The search keeps the smallest
// time seen below its start value 0.0f (a strict comparison; NaN never
// wins); a free entry ends it.
void TargetList::rememberRecent(const TargetRec& rec) {
    float oldest = 0.0f; // MA 0x002e83ac
    int slot = 0;
    for (int i = 0; i < kMemorySize; ++i) {
        const TargetMemory& m = m_memory[static_cast<std::size_t>(i)];
        if (m.uid == 0) {
            slot = i;
            break;
        }
        if (m.time < oldest) {
            oldest = m.time;
            slot = i;
        }
    }
    TargetMemory& m = m_memory[static_cast<std::size_t>(slot)];
    m.uid = rec.uid;
    m.time = static_cast<float>(engine::gameTimer().gameTime()); // the double at MA 0x00364610
    m.lockTime = rec.lockTime;
}

// MA 0x001163d0 TargetList::SwapAndClear (the erase is MA 0x001a3270)
void TargetList::swapAndClear() {
    std::swap(m_current, m_previous);
    m_current->clear();
}

// MA 0x00116720 TargetList::Add (the reallocation is MA 0x00116480
// TargetRecVector::InsertOverflow)
void TargetList::add(const TargetRec& rec) {
    if (m_current->size() > kSoftLimit)
        engine::debugPrintfDirect("Error bad stuff!\n"); // MA 0x00027a40
    m_current->push_back(rec);
}

} // namespace ma::game
