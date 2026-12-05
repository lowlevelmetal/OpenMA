#include "engine/scene/VolumeHeap.h"

#include "engine/scene/E07Pending.h"

#include <new>

namespace ma::engine {

namespace {

// The "Math\Volume" heap (MA 0x004f7fc8). The original also keeps the heap
// of the last allocation (MA 0x004f7fc4) for operator_new_heap.
MemHeap* g_volumeHeap = nullptr;

} // namespace

// MA 0x0004c750
void* volumeOperatorNew(std::size_t size) {
    if (g_volumeHeap == nullptr)
        g_volumeHeap = pending::memCreateHeap(0x7fffffff, "Math\\Volume", 0x1000);
    // OpenMA: the heap's memory is the C++ allocator's (unit E01 keeps the
    // heap's statistics).
    return ::operator new(size);
}

void volumeOperatorDelete(void* p) noexcept {
    ::operator delete(p);
}

} // namespace ma::engine
