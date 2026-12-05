#pragma once

// How the sound code charges system memory to its own heaps (engine/core/
// Memory.h). Around anything that takes memory from the system (DirectSound
// objects, physical memory, contiguous memory), the original reads the bytes
// in use of the "OS" and "OS\Slack" heaps (MA 0x0001ddb0 on 0x003643cc and
// 0x003643d0) and then moves the difference from them to a sound heap
// ("SoundMgr", "SoundMgr\Stream", "SoundMgr\WaveBank"), or back when the
// memory is returned. The port's memory comes from the C++ allocator, so the
// differences it sees are those of the mem::alloc calls in between (none in
// this unit); the moves are kept so the statistics follow the same rules.

#include "engine/core/Memory.h"

#include <cstdint>

namespace ma::engine::sound {

struct OsUsageMark {
    std::uint32_t os = 0;    // bytes in use of "OS"
    std::uint32_t slack = 0; // and of "OS\Slack"
};

inline OsUsageMark osUsageMark() {
    return {mem::bytesInUse(mem::osHeap()), mem::bytesInUse(mem::osSlackHeap())};
}

// What the OS heaps grew by since `before` is taken off them and charged to
// `heap` (RemoveUsage on both, AddUsage of the sum).
inline void chargeOsGrowth(const OsUsageMark& before, mem::Heap* heap) {
    const OsUsageMark after = osUsageMark();
    const std::uint32_t os = after.os - before.os;
    const std::uint32_t slack = after.slack - before.slack;
    mem::removeUsage(mem::osHeap(), os);
    mem::removeUsage(mem::osSlackHeap(), slack);
    mem::addUsage(heap, slack + os);
}

// What the OS heaps shrank by since `before` is given back to them and taken
// off `heap` (AddUsage on both, RemoveUsage of the sum).
inline void returnOsShrink(const OsUsageMark& before, mem::Heap* heap) {
    const OsUsageMark after = osUsageMark();
    const std::uint32_t os = before.os - after.os;
    const std::uint32_t slack = before.slack - after.slack;
    mem::addUsage(mem::osHeap(), os);
    mem::addUsage(mem::osSlackHeap(), slack);
    mem::removeUsage(heap, slack + os);
}

} // namespace ma::engine::sound
