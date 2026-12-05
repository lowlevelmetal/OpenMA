#include "engine/scene/VolumeHeap.h"

#include "engine/core/Memory.h"

#include <new>

namespace ma::engine {

namespace {

// The "Math\Volume" heap (MA 0x004f7fc8). The original also keeps the heap
// of the last allocation (MA 0x004f7fc4) for operator_new_heap.
mem::Heap* g_volumeHeap = nullptr;

} // namespace

// MA 0x0004c750
void* volumeOperatorNew(std::size_t size) {
    mem::createHeapOnce(g_volumeHeap, 0x7fffffff, "Math\\Volume", mem::kHeapUsePools);
    // OpenMA: the memory is the C++ allocator's; the heap is an accounting
    // category (engine/core/Memory.h).
    return ::operator new(size);
}

void volumeOperatorDelete(void* p) noexcept {
    ::operator delete(p);
}

} // namespace ma::engine
