#include "engine/core/Memory.h"

#include "engine/core/Debug.h"
#include "engine/core/MemPool.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <unordered_map>

namespace ma::engine::mem {

namespace {

constexpr const char* kMemoryCpp = "c:\\mrmake\\buildCore\\src\\mgCore\\Memory.cpp";

// The block sizes and counts of the nine small-block pools (Mem::Init).
constexpr std::uint32_t kPoolShapes[kPoolCount][2] = {
    {0x40, 0x800},  {0x80, 0x400}, {0xc0, 0x300}, {0x100, 0x200}, {0x180, 0x180},
    {0x1c0, 0x100}, {0x300, 0xc0}, {0x400, 0x80}, {0x1000, 0x20},
};

struct State {
    std::array<Heap, kHeapCount> heaps{}; // 0x00356750
    bool tableMade = false;               // 0x00363350 (the table's address once made)
    Heap* current = nullptr;              // 0x00363354

    bool initialised = false;      // 0x003643c1
    std::uint32_t allocCount = 0;  // 0x00364380
    std::uint32_t allocCount2 = 0; // 0x00364384, cleared by Init; nothing else uses it
    AllocationCounters counters;   // 0x00364390-0x003643bc
    std::array<std::unique_ptr<MemPool>, kPoolCount> pools; // 0x0036435c
    Heap* stringHeap = nullptr;                             // 0x003643c4
    Heap* stlHeap = nullptr;                                // 0x003643c8
    Heap* osHeap = nullptr;                                 // 0x003643cc
    Heap* osSlackHeap = nullptr;                            // 0x003643d0

    std::uint32_t availablePhysical = 0x04000000; // 0x0033d8b4
    bool pollMemoryStatus = true;                 // 0x0033d8b8
    MemoryStatus status;                          // OpenMA: what GlobalMemoryStatus reports

    // OpenMA: the blocks' headers, by user pointer.
    std::unordered_map<const void*, std::unique_ptr<Block>> blocks;
};

State& state() {
    static State s;
    return s;
}

Heap* table() {
    State& s = state();
    return s.tableMade ? s.heaps.data() : nullptr;
}

// MA 0x0001d830: the first descriptor not in use (the root excepted), marked
// in use.
Heap* takeDescriptor() {
    State& s = state();
    for (int i = 1; i < kHeapCount; ++i) {
        Heap& h = s.heaps[static_cast<std::size_t>(i)];
        if ((h.flags & kHeapInUse) == 0) {
            h.flags = kHeapInUse;
            return &h;
        }
    }
    return nullptr;
}

// MA 0x0001d860: the index of the first descriptor whose magic was
// overwritten, 0 when none was.
int corruptDescriptor() {
    State& s = state();
    for (int i = 0; i < kHeapCount; ++i) {
        if (s.heaps[static_cast<std::size_t>(i)].magic != kHeapMagic)
            return i;
    }
    return 0;
}

// MA 0x0001d8a0: the heap in use named `name` among `first` and its later
// siblings.
Heap* findSibling(Heap* first, std::string_view name) {
    for (Heap* h = first; h; h = h->sibling) {
        if ((h->flags & kHeapInUse) != 0 && std::string_view(h->name) == name)
            return h;
    }
    return nullptr;
}

// MA 0x0001d910: frees the descriptor (after its first child, recursively):
// unlinked from its parent's children, cleared, the magic written back.
void releaseDescriptor(Heap* heap) {
    if (heap->child)
        releaseDescriptor(heap->child);
    Heap* parent = heap->parent;
    if (parent && parent->child == heap) {
        parent->child = heap->sibling;
    } else if (parent) {
        Heap* before = parent->child;
        while (before && before->sibling != heap)
            before = before->sibling;
        if (before)
            before->sibling = heap->sibling;
    }
    *heap = Heap{};
}

// MA 0x0001d9b0: whether anything is charged in the subtree of `heap` or
// among its later siblings' subtrees.
bool anyUsage(const Heap* heap) {
    if (!heap)
        return false;
    if (heap->child && anyUsage(heap->child))
        return true;
    if (heap->sibling && anyUsage(heap->sibling))
        return true;
    return heap->bytesInUse != 0 || heap->instances != 0;
}

// The path elements, as strtok(path, "\\") gives them from the original's
// 128-byte copy of the path.
std::vector<std::string_view> pathElements(std::string_view path) {
    path = path.substr(0, std::min<std::size_t>(path.size(), kHeapNameSize - 1));
    if (const auto nul = path.find('\0'); nul != std::string_view::npos)
        path = path.substr(0, nul);
    std::vector<std::string_view> out;
    std::size_t i = 0;
    while (i < path.size()) {
        while (i < path.size() && path[i] == '\\')
            ++i;
        std::size_t end = i;
        while (end < path.size() && path[end] != '\\')
            ++end;
        if (end > i)
            out.push_back(path.substr(i, end - i));
        i = end;
    }
    return out;
}

void copyName(Heap& heap, std::string_view name) {
    // strncpy(name, element, 0x80): the element is shorter than 128.
    std::memset(heap.name, 0, sizeof(heap.name));
    std::memcpy(heap.name, name.data(), std::min(name.size(), sizeof(heap.name) - 1));
}

// MA 0x0001e6c0 Mem::CountAllocBucket / MA 0x0001e740 Mem::UncountAllocBucket
int bucketOf(std::uint32_t size) {
    if (size < 0x40)
        return 0;
    if (size < 0x80)
        return 1;
    if (size < 0x100)
        return 2;
    if (size < 0x200)
        return 3;
    if (size < 0x400)
        return 4;
    if (size < 0x800)
        return 5;
    if (size < 0x1000)
        return 6;
    return 7;
}

void countBucket(std::uint32_t size) {
    AllocationCounters& c = state().counters;
    ++c.buckets[bucketOf(size)];
    ++c.frameA;
    ++c.frameB;
}

void uncountBucket(std::uint32_t size) {
    --state().counters.buckets[bucketOf(size)];
}

// MA 0x0001e890 Mem::AllocFromOS: `size` bytes from the process heap
// (RtlAllocateHeap), counted by size.
void* allocFromSystem(std::uint32_t size) {
    void* p = std::malloc(size);
    if (!p) {
        char text[256];
        std::snprintf(text, sizeof(text), "HeapAlloc Failed! Requested %d bytes Error=0x%08x",
                      static_cast<int>(size), 8u /* ERROR_NOT_ENOUGH_MEMORY */);
        dumpStats(nullptr, nullptr, 1);
        verify(text, kMemoryCpp, 0x158);
    }
    countBucket(size);
    return p;
}

// MA 0x0001e7f0 Mem::LinkBlock: the header filled and put at the front of
// the heap's live blocks. The original writes the header in front of the
// user pointer, which it aligns within the block, and a guard word
// 0xff81ff81 at the block's end.
Block* linkBlock(Heap* heap, void* base, MemPool* fromPool, std::uint32_t size, std::uint32_t serial,
                 std::size_t userSize) {
    State& s = state();
    std::uint32_t alignment = 8;
    heapAlignment(heap, &alignment);
    const auto address = reinterpret_cast<std::uintptr_t>(base);
    void* user = reinterpret_cast<void*>((address + alignment - 1) & ~std::uintptr_t{alignment - 1});
    auto block = std::make_unique<Block>();
    block->heap = heap;
    block->size = size;
    block->serial = serial;
    block->user = user;
    block->base = base;
    block->pool = fromPool;
    block->userSize = userSize;
    if (heap->blocks)
        heap->blocks->prev = block.get();
    block->prev = nullptr;
    block->next = heap->blocks;
    heap->blocks = block.get();
    Block* raw = block.get();
    s.blocks.emplace(user, std::move(block));
    return raw;
}

// MA 0x0001e7b0 Mem::UnlinkBlock. The original leaves the block's neighbours
// linked to each other but, when the block is first, does not clear the
// next block's back link to it.
void unlinkBlock(Block* block) {
    Heap* heap = block->heap;
    if (heap->blocks == block) {
        if (block->next)
            block->next->prev = nullptr;
        heap->blocks = block->next;
        return;
    }
    if (block->prev)
        block->prev->next = block->next;
    if (block->next)
        block->next->prev = block->prev;
}

// MA 0x0001eab0 Mem::AllocRaw: the block's size is the request rounded to 4
// (at least 4), plus the alignment and the 0x1c-byte header; a heap with
// kHeapUsePools takes it from the first pool whose blocks are large enough
// (when the largest is), else from the system. Charged to the heap rounded
// as mgFree uncharges it.
void* allocRaw(std::size_t request, Heap* heap) {
    State& s = state();
    std::uint32_t alignment = 8;
    heapAlignment(heap, &alignment);
    const auto asked = static_cast<std::uint32_t>(request);
    const std::uint32_t rounded = ((asked != 0 ? asked : 1) + 3u) & ~3u;
    const std::uint32_t size = rounded + (alignment - 8) + 0x24;
    void* base = nullptr;
    MemPool* fromPool = nullptr;
    MemPool* largest = s.pools[kPoolCount - 1].get();
    if ((heap->flags & kHeapUsePools) != 0 && largest && size <= largest->blockSize()) {
        for (const auto& p : s.pools) {
            if (p && size <= p->blockSize()) {
                base = p->alloc(size);
                fromPool = p.get();
                break;
            }
        }
    } else {
        base = allocFromSystem(size);
    }
    // OpenMA: the original links a null block and faults.
    if (!base)
        return nullptr;
    Block* block = linkBlock(heap, base, fromPool, size, s.allocCount, request);
    addUsage(heap, (size + 0x1f) & ~0xfu);
    return block->user;
}

// MA 0x0001eb50 Mem::FreeToPoolOrOS: to the pool the size selects, or to the
// system when it is larger than the largest pool's blocks.
void freeToPoolOrSystem(Block* block) {
    State& s = state();
    MemPool* largest = s.pools[kPoolCount - 1].get();
    if (!largest || block->size > largest->blockSize()) {
        uncountBucket(block->size);
        // OpenMA: a block the pools gave goes back to its pool even here.
        if (block->pool)
            block->pool->free(block->base, block->size);
        else
            std::free(block->base);
        return;
    }
    for (const auto& p : s.pools) {
        if (p && block->size <= p->blockSize()) {
            if (block->pool == p.get())
                p->free(block->base, block->size);
            else if (block->pool) // OpenMA: the heap's flags changed since; keep the memory sound
                block->pool->free(block->base, block->size);
            else
                std::free(block->base);
            return;
        }
    }
}

// MA 0x0001e900: the live blocks of `heap` with a serial in [first, last],
// then those of its children and its later siblings.
int countBlocksIn(std::uint32_t first, std::uint32_t last, Heap* heap) {
    if (!heap || !isValidHeap(heap))
        return 0;
    int count = 0;
    for (const Block* b = heap->blocks; b; b = b->next) {
        if (first <= b->serial && b->serial <= last)
            ++count;
    }
    return count + countBlocksIn(first, last, heap->child) + countBlocksIn(first, last, heap->sibling);
}

// MA 0x0001e990: what the original prepares to print for a block. It also
// sleeps 50 ms when 250 ms have passed since the last such sleep (to let a
// debugger keep up); the port does not.
BlockDump dumpBlock(const Block& block) {
    BlockDump dump;
    dump.hex.assign(48, ' ');
    dump.text.assign(16, ' ');
    const std::size_t n = std::min<std::size_t>(block.userSize, 16);
    const auto* bytes = static_cast<const unsigned char*>(block.user);
    for (std::size_t i = 0; i < n; ++i) {
        char two[3];
        std::snprintf(two, sizeof(two), "%02x", bytes[i]);
        dump.hex[3 * i] = two[0];
        dump.hex[3 * i + 1] = two[1];
        if (bytes[i] > 0x20)
            dump.text[i] = static_cast<char>(bytes[i]);
    }
    heapPath(block.heap, &dump.heapPath);
    return dump;
}

// MA 0x0001ebc0: dumpBlock for the matching blocks of `heap`, its children
// and its later siblings.
void dumpBlocksIn(std::uint32_t first, std::uint32_t last, Heap* heap, std::vector<BlockDump>& out) {
    for (; heap && isValidHeap(heap); heap = heap->sibling) {
        for (const Block* b = heap->blocks; b; b = b->next) {
            if (first <= b->serial && b->serial <= last)
                out.push_back(dumpBlock(*b));
        }
        dumpBlocksIn(first, last, heap->child, out);
    }
}

// MA 0x0001dab0: one line per heap, children indented by three columns per
// level (at most 25), depth first. The layouts 2 and 3 have one conversion
// fewer than values: the last value (Last Loop freed) is not printed and the
// columns after Peak KB show the next value's figure, as in the original.
void dumpHeap(const Heap* heap, int depth, Printer printer, int mode) {
    if (!heap)
        return;
    int indent = depth * 3;
    int width;
    if (indent < 0x1a) {
        width = 0x19 - depth * 3;
    } else {
        indent = 0x19;
        width = 10;
    }
    const auto kb = [](std::uint32_t bytes) { return static_cast<int>(bytes >> 10); };
    const auto count = [](std::uint32_t n) { return static_cast<int>(n); };
    char line[512];
    if (mode == 0) {
        std::snprintf(line, sizeof(line), "%*s%-*s %9d %10d %9d\n", indent, "", width, heap->name,
                      kb(heap->bytesInUse), kb(heap->peak), count(heap->instances));
    } else if (mode == 1) {
        std::snprintf(line, sizeof(line), "%*s%-*s %9d %10d %9d %8d %8d %5d\n", indent, "", width, heap->name,
                      kb(heap->bytesInUse), kb(heap->peak), count(heap->instances), kb(heap->totalBytes),
                      kb(heap->totalPeak), count(heap->totalInstances));
    } else if (mode == 2) {
        std::snprintf(line, sizeof(line), "%*s%-*s %9d %10d %9d %8d %5d %8d %5d %8d %8d %5d %8d\n", indent,
                      "", width, heap->name, kb(heap->bytesInUse), kb(heap->peak), count(heap->instances),
                      kb(heap->totalBytes), kb(heap->totalPeak), count(heap->totalInstances),
                      kb(heap->loopBytes), count(heap->loopInstances), kb(heap->loopFreed),
                      kb(heap->lastLoopBytes), count(heap->lastLoopInstances));
    } else {
        std::snprintf(line, sizeof(line), "%*s%-*s %9d %10d %11d %9d %8d %5d %8d %5d %8d %8d %5d %8d\n",
                      indent, "", width, heap->name, kb(heap->bytesInUse), kb(heap->peak), kb(heap->maxSize),
                      count(heap->instances), kb(heap->totalBytes), kb(heap->totalPeak),
                      count(heap->totalInstances), kb(heap->loopBytes), count(heap->loopInstances),
                      kb(heap->loopFreed), kb(heap->lastLoopBytes), count(heap->lastLoopInstances));
    }
    printer(line);
    dumpHeap(heap->child, depth + 1, printer, mode);
    dumpHeap(heap->sibling, depth, printer, mode);
}

void printDirect(const char* line) {
    debugPrintfDirect("%s", line);
}

// MA 0x0001d790 Mem::UpdateFrameStats
void updateFrameStats() {
    State& s = state();
    for (Heap& h : s.heaps) {
        if ((h.flags & kHeapInUse) != 0) {
            h.lastLoopBytes = h.loopBytes;
            h.lastLoopFreed = h.loopFreed;
            h.lastLoopInstances = h.loopInstances;
            h.loopBytes = 0;
            h.loopFreed = 0;
            h.loopInstances = 0;
        }
    }
    if (s.pollMemoryStatus) {
        // GlobalMemoryStatus; a value that is not positive as an int reads 0.
        const std::uint32_t avail = s.status.availablePhysical;
        s.availablePhysical = static_cast<std::int32_t>(avail) < 1 ? 0u : avail;
    }
}

} // namespace

// MA 0x0001e110 Mem::InitHeapTable
std::uint32_t initHeapTable() {
    State& s = state();
    if (s.tableMade)
        return kErrorTableExists;
    s.heaps.fill(Heap{});
    s.current = &s.heaps[0];
    s.tableMade = true;
    Heap& root = s.heaps[0];
    root.flags = kHeapInUse;
    root.maxSize = 0x40000000;
    copyName(root, "$");
    addUsage(&root, 0xcc00);
    // The original also clears 64 words at 0x00356650 and one at 0x00356648
    // that nothing in the executable reads (a heap stack, compiled out).
    return kOk;
}

Heap* rootHeap() {
    return table();
}

// MA 0x0001e3d0 Mem::GetCurrentHeap
Heap* currentHeap() {
    State& s = state();
    if (!s.tableMade)
        initHeapTable();
    return s.current;
}

// MA 0x0001d800 Mem::IsValidHeap
bool isValidHeap(const Heap* heap) {
    const Heap* base = table();
    if (!base || !heap)
        return false;
    if (heap < base || heap >= base + kHeapCount)
        return false;
    return heap->magic == kHeapMagic;
}

// MA 0x0001dd10
bool findHeap(std::string_view path, Heap** out) {
    Heap* heap = table();
    if (!heap)
        return false;
    for (const std::string_view element : pathElements(path)) {
        heap = findSibling(heap->child, element);
        if (!heap)
            return false;
    }
    if (out)
        *out = heap;
    return true;
}

// MA 0x0001e220 Mem::CreateHeap
std::uint32_t createHeap(std::uint32_t maxSize, std::string_view path, Heap** out) {
    State& s = state();
    if (!s.tableMade)
        initHeapTable();
    if (!isValidHeap(table()))
        return kErrorInvalid;
    if (const auto nul = path.find('\0'); nul != std::string_view::npos)
        path = path.substr(0, nul);
    if (path.empty() || path.back() == '\\')
        return kErrorInvalid;
    if (out)
        *out = nullptr;
    if (corruptDescriptor() != 0)
        return kErrorCorrupt;
    if (findHeap(path, nullptr))
        return kErrorExists;
    Heap* parent = table();
    Heap* made = nullptr;
    for (const std::string_view element : pathElements(path)) {
        Heap* heap = findSibling(parent->child, element);
        if (!heap) {
            made = takeDescriptor();
            if (!made)
                return kErrorNoDescriptor;
            made->maxSize = maxSize;
            copyName(*made, element);
            made->parent = parent;
            made->sibling = parent->child;
            parent->child = made;
            heap = made;
        }
        parent = heap;
    }
    if (!made || made->magic != kHeapMagic)
        return kErrorNoDescriptor;
    if (out)
        *out = made;
    return kOk;
}

void createHeapOnce(Heap*& heap, std::uint32_t maxSize, std::string_view path, std::uint32_t flags) {
    if (heap != nullptr)
        return;
    createHeap(maxSize, path, &heap);
    if (heap != nullptr)
        heap->flags |= flags;
}

// MA 0x0001e1c0
std::uint32_t destroyHeap(Heap* heap) {
    if (!isValidHeap(heap))
        return kErrorInvalid;
    if (anyUsage(heap->child))
        return kErrorInUse;
    removeUsage(heap, 0);
    releaseDescriptor(heap);
    return kOk;
}

// MA 0x0001ddb0
std::uint32_t bytesInUse(const Heap* heap) {
    return isValidHeap(heap) ? heap->bytesInUse : 0;
}

// MA 0x0001ddf0 Mem::GetHeapTotal
std::uint32_t heapTotal(const Heap* heap) {
    return isValidHeap(heap) ? heap->totalBytes : 0;
}

// MA 0x0001de30
bool setHeapFlags(Heap* heap, std::uint32_t flags) {
    if (!isValidHeap(heap) || (flags & kHeapZeroFill) == 0)
        return false;
    heap->flags |= flags;
    return true;
}

// MA 0x0001de70 Mem::GetHeapAlignment
bool heapAlignment(const Heap* heap, std::uint32_t* out) {
    if (!isValidHeap(heap) || !out)
        return false;
    *out = 8u << ((heap->flags >> kHeapAlignmentShift) & 0xfu);
    return true;
}

// MA 0x0001dec0, MA 0x0001da10
bool heapPath(const Heap* heap, std::string* out) {
    if (!isValidHeap(heap) || !out)
        return false;
    out->clear();
    std::vector<const Heap*> chain;
    for (const Heap* h = heap; h && isValidHeap(h); h = h->parent)
        chain.push_back(h);
    for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
        out->append((*it)->name);
        out->push_back('\\');
    }
    return true;
}

// MA 0x0001df10 Mem::AddUsage (and MA 0x0001d700, the totals)
bool addUsage(Heap* heap, std::uint32_t bytes) {
    if (!isValidHeap(heap))
        return false;
    ++heap->instances;
    heap->bytesInUse += bytes;
    for (Heap* h = heap; h; h = h->parent) {
        ++h->totalInstances;
        h->totalBytes += bytes;
        ++h->loopInstances;
        h->loopBytes += bytes;
        if (h->totalPeak < h->totalBytes)
            h->totalPeak = h->totalBytes;
    }
    if (heap->peak < heap->bytesInUse)
        heap->peak = heap->bytesInUse;
    heap->loopBytes += bytes;
    ++heap->loopInstances;
    return true;
}

// MA 0x0001dfa0 Mem::RemoveUsage (and MA 0x0001d760, the totals)
bool removeUsage(Heap* heap, std::uint32_t bytes) {
    if (!isValidHeap(heap))
        return false;
    --heap->instances;
    heap->bytesInUse -= bytes;
    for (Heap* h = heap; h; h = h->parent) {
        h->totalBytes -= bytes;
        --h->totalInstances;
        h->loopFreed += bytes;
    }
    heap->loopFreed += bytes;
    return true;
}

// MA 0x0001e3f0 Mem::Init
bool init() {
    State& s = state();
    if (!s.initialised) {
        s.allocCount = 0;
        s.allocCount2 = 0;
        initHeapTable();
        createHeap(0x7fffffff, "mgCore\\String", &s.stringHeap);
        createHeap(0x7fffffff, "STL", &s.stlHeap);
        createHeap(0x7fffffff, "OS", &s.osHeap);
        createHeap(0x7fffffff, "OS\\Slack", &s.osSlackHeap);
        std::fill(std::begin(s.counters.buckets), std::end(s.counters.buckets), 0u);
        // The pools are made with the C runtime's allocator (0x0036438c set).
        for (int i = 0; i < kPoolCount; ++i)
            s.pools[static_cast<std::size_t>(i)] =
                std::make_unique<MemPool>(kPoolShapes[i][0], kPoolShapes[i][1]);
        s.initialised = true;
    }
    return true;
}

Heap* stringHeap() {
    return state().stringHeap;
}

Heap* stlHeap() {
    return state().stlHeap;
}

Heap* osHeap() {
    return state().osHeap;
}

Heap* osSlackHeap() {
    return state().osSlackHeap;
}

MemPool* pool(int index) {
    if (index < 0 || index >= kPoolCount)
        return nullptr;
    return state().pools[static_cast<std::size_t>(index)].get();
}

// MA 0x0001ec50 mgAlloc
void* alloc(std::size_t size, Heap* heap) {
    State& s = state();
    if (!s.initialised)
        init();
    if (!heap)
        heap = currentHeap();
    if (!isValidHeap(heap))
        heap = nullptr;
    ++s.allocCount;
    // The original breaks into the debugger at a chosen allocation number
    // (0x00364388, armed by 0x003643d4); nothing arms it.
    if (size > kMaxAllocation) {
        verify("Requesting too much memory!", kMemoryCpp, 0x117);
        return nullptr; // OpenMA: the original goes on and asks for it
    }
    if (!heap) {
        verify("Invalid Heap pointer!", kMemoryCpp, 0x120);
        return nullptr; // OpenMA: the original faults
    }
    void* p = allocRaw(size, heap);
    if (p && (heap->flags & kHeapZeroFill) != 0)
        std::memset(p, 0, size);
    return p;
}

// MA 0x0001ed50
void* allocZeroed(std::size_t size, Heap* heap) {
    void* p = alloc(size, heap);
    if (p)
        std::memset(p, 0, size);
    return p;
}

// MA 0x0001eda0
char* duplicate(const char* text, Heap* heap) {
    if (!text)
        return nullptr;
    const std::size_t size = std::strlen(text) + 1;
    if (!heap)
        heap = stringHeap();
    auto* copy = static_cast<char*>(alloc(size, heap));
    if (copy)
        std::memcpy(copy, text, size);
    return copy;
}

// MA 0x0001ee20 mgFree
bool free(void* p) {
    if (!p)
        return false;
    State& s = state();
    const auto found = s.blocks.find(p);
    if (found == s.blocks.end())
        return false; // OpenMA: not a block of mem::alloc
    std::unique_ptr<Block> block = std::move(found->second);
    s.blocks.erase(found);
    Heap* heap = block->heap;
    const std::uint32_t charged = (block->size + 0x1f) & ~0xfu;
    unlinkBlock(block.get());
    if ((heap->flags & kHeapUsePools) == 0) {
        uncountBucket(block->size);
        if (block->pool) // OpenMA: the heap's flags changed since; keep the memory sound
            block->pool->free(block->base, block->size);
        else
            std::free(block->base);
    } else {
        freeToPoolOrSystem(block.get());
    }
    removeUsage(heap, charged);
    return true;
}

// MA 0x0001eef0
void* reallocate(std::size_t size, void* p) {
    State& s = state();
    const auto found = s.blocks.find(p);
    if (found == s.blocks.end())
        return nullptr; // OpenMA: the original reads a header in front of p
    const Block& old = *found->second;
    void* copy = alloc(size, old.heap);
    if (copy) {
        // The original copies up to the old block's usable size, which is the
        // asked size rounded up; the bytes past the asked size were never set.
        std::memcpy(copy, p, std::min(size, old.userSize));
        free(p);
    }
    return copy;
}

// MA 0x0001e6b0
std::uint32_t allocCount() {
    return state().allocCount;
}

// MA 0x0001eb90
int countBlocks(std::uint32_t first, Heap* heap, std::uint32_t last) {
    if (!heap)
        heap = currentHeap();
    if (last == 0)
        last = state().allocCount;
    return countBlocksIn(first, last, heap);
}

// MA 0x0001eeb0
std::vector<BlockDump> dumpBlocks(std::uint32_t first, Heap* heap, std::uint32_t last) {
    if (!heap)
        heap = currentHeap();
    if (last == 0)
        last = state().allocCount;
    std::vector<BlockDump> out;
    dumpBlocksIn(first, last, heap, out);
    return out;
}

// MA 0x0001e010 Mem::DumpStats
void dumpStats(const char* title, Printer printer, int mode) {
    if (!printer)
        printer = &printDirect;
    char line[256];
    if (title) {
        std::snprintf(line, sizeof(line), "\n***\n*** %s\n***\n", title);
        printer(line);
    }
    const MemoryStatus status = memoryStatus();
    // The total shown is the reported one less 64 MiB.
    const std::uint32_t total = status.totalPhysical + 0xfc000000u;
    printer("Global Memory Status\n");
    printer("--------------------\n");
    std::snprintf(line, sizeof(line), "  Phy Mem Total: %d KB\n", static_cast<int>(total >> 10));
    printer(line);
    std::snprintf(line, sizeof(line), "   Phy Mem Free: %d KB\n",
                  static_cast<int>(status.availablePhysical >> 10));
    printer(line);
    std::snprintf(line, sizeof(line), "   Phy Mem Used: %d KB\n",
                  static_cast<int>((total - status.availablePhysical) >> 10));
    printer(line);
    if (mode == 0) {
        printer("Heap Name ($=Default Heap)  In Use   Peak size Instances\n");
        printer("------------------------- --------- ---------- ---------\n");
    } else if (mode == 1) {
        printer("                                                         ========= Total =======\n");
        printer("Heap Name ($=Default Heap)  In Use   Peak size Instances     KB   Peak KB   Inst\n");
        printer("------------------------- --------- ---------- --------- -------- -------- -----\n");
    } else if (mode == 2) {
        printer(
            "                                          Peak           ========= Total ======= ====== This "
            "Loop ======  ===== Last Loop ======\n");
        printer(
            "Heap Name ($=Default Heap) In Use        size Instances      KB   Peak KB   Inst  In Use  Inst  "
            "  Freed   In Use  Inst    Freed\n");
        printer(
            "------------------------- --------- ---------- --------- -------- -------- ----- -------- ----- "
            "--------  ------- ----- --------\n");
    } else {
        printer(
            "                                          Peak         Max           ========= Total ======= "
            "====== This Loop ======  ===== Last Loop ======\n");
        printer(
            "Heap Name ($=Default Heap)  In Use        size        Size Instances      KB   Peak KB   Inst  "
            "In Use  Inst    Freed   In Use  Inst    Freed\n");
        printer(
            "------------------------- --------- ---------- ----------- --------- -------- -------- ----- "
            "-------- ----- --------  ------- ----- --------\n");
    }
    dumpHeap(table(), 0, printer, mode);
}

// MA 0x0001e860 Mem::NewFrame
void newFrame() {
    AllocationCounters& c = state().counters;
    c.lastFrameA = c.frameA;
    c.lastFrameB = c.frameB;
    c.frameA = 0;
    c.frameB = 0;
    updateFrameStats();
}

std::uint32_t availablePhysicalMemory() {
    return state().availablePhysical;
}

MemoryStatus memoryStatus() {
    return state().status;
}

void setMemoryStatus(const MemoryStatus& status) {
    state().status = status;
}

const AllocationCounters& allocationCounters() {
    return state().counters;
}

void shutdown() {
    State& s = state();
    for (auto& [user, block] : s.blocks) {
        if (block->pool)
            continue; // the pools free their pages below
        std::free(block->base);
    }
    s.blocks.clear();
    for (auto& p : s.pools)
        p.reset();
    MemPool::resetSlackHeaps();
    s.heaps.fill(Heap{});
    s.tableMade = false;
    s.current = nullptr;
    s.initialised = false;
    s.allocCount = 0;
    s.allocCount2 = 0;
    s.counters = AllocationCounters{};
    s.stringHeap = nullptr;
    s.stlHeap = nullptr;
    s.osHeap = nullptr;
    s.osSlackHeap = nullptr;
    s.availablePhysical = 0x04000000;
    s.pollMemoryStatus = true;
    s.status = MemoryStatus{};
}

} // namespace ma::engine::mem
