#include "engine/render/VertexBufferPool.h"

#include "core/Scalar.h"
#include "engine/core/Memory.h"
#include "engine/render/D3D.h"
#include "xgfx/Device.h"

#include <bit>
#include <cstring>
#include <new>
#include <string_view>
#include <utility>

namespace ma::engine {

namespace {

constexpr std::string_view kHeapPath = "GraphRend\\Geometry\\Vertices\\VertexData";
constexpr std::uint32_t kPoolObjectSize = 0x98;
constexpr std::align_val_t kPageAlignment{0x1000};

VertexBufferPool* g_pool = nullptr; // 0x367918

// The bytes of whole 4 KiB pages that hold `bytes` (MmQueryAllocationSize of
// such an allocation; 32-bit, as the original's arithmetic).
std::uint32_t roundToPages(std::uint32_t bytes) {
    return ((0u - bytes) & 0xfffu) + bytes;
}

// What the App's hook on the kernel's contiguous allocator (MA 0x000113e0,
// installed by App::HookContiguousMemory MA 0x00011490) charges for memory
// it was given: the bytes to "OS", the rest of the last page to "OS\Slack".
// OpenMA: the port has no kernel allocator to hook (see GameMain::boot); the
// pool charges what the hook would have, so that its own moves off "OS"
// leave the heaps as the original's.
void chargeOs(std::uint32_t bytes) {
    mem::addUsage(mem::osHeap(), bytes);
    mem::addUsage(mem::osSlackHeap(), (0u - bytes) & 0xfffu);
}

// The hook on MmFreeContiguousMemory (MA 0x00011440): the allocation's
// whole pages (MmQueryAllocationSize) taken off "OS" and the rest of its
// last page (none) off "OS\Slack".
void unchargeOs(std::uint32_t bytes) {
    const std::uint32_t size = roundToPages(bytes);
    mem::removeUsage(mem::osHeap(), size);
    mem::removeUsage(mem::osSlackHeap(), (0u - size) & 0xfffu);
}

// D3D_AllocContiguousMemory (MA 0x002631e0: MmAllocateContiguousMemoryEx,
// 16-byte alignment), charged as the hook does. The memory is page-aligned
// (as the kernel's) and zeroed (OpenMA); none for 0 bytes (inferred: no
// pages).
VertexBufferPool::ContiguousMemory allocContiguous(std::uint32_t bytes) {
    if (bytes == 0)
        return {};
    auto* memory = static_cast<std::byte*>(::operator new[](bytes, kPageAlignment, std::nothrow));
    if (memory == nullptr)
        return {};
    std::memset(memory, 0, bytes);
    chargeOs(bytes);
    return VertexBufferPool::ContiguousMemory(memory);
}

// MmFreeContiguousMemory, uncharged as the hook does (nothing for null).
void freeContiguous(VertexBufferPool::ContiguousMemory& memory, std::uint32_t bytes) {
    if (memory == nullptr)
        return;
    unchargeOs(bytes);
    memory.reset();
}

} // namespace

void VertexBufferPool::ContiguousFree::operator()(std::byte* memory) const {
    ::operator delete[](memory, kPageAlignment);
}

// MA 0x00046b90 (named VertexData::CreateBuffer). The vector of buckets is
// made by MA 0x00046a80 (n empty deques: MA 0x00045f60 allocates, MA
// 0x000467e0 copies the empty one in with MA 0x00046330, whose copy is MA
// 0x00045e20 / 0x00045da0 / 0x00045cc0), the free headers' deque by MA
// 0x00046040 (its map, MA 0x00046150 its nodes, MA 0x00046122 the catch
// block freeing them) and the statistics by MA 0x000462b0 (MA 0x00045fd0,
// MA 0x00045d70 the fill): std::vector and std::deque here.
VertexBufferPool::VertexBufferPool() {
    m_minLog2 = math::log2OfPowerOfTwo(0x80); // MA 0x001f5bc0
    m_maxLog2 = math::log2OfPowerOfTwo(static_cast<std::uint32_t>(m_maxBlock));
    m_bucketCount = (m_maxLog2 - m_minLog2) + 1;
    m_buckets.resize(static_cast<std::size_t>(m_bucketCount));
    m_bucketStats.resize(static_cast<std::size_t>(m_bucketCount));
    // Renderer::Instance and FVFFlagsToD3DFVF(3) (dropped), then
    // D3DDevice_CreateVertexBuffer2(0x60) into +0x90: OpenMA makes the dummy
    // with the device when Free first needs it (dummyFor).
    mem::createHeap(0x7fffffff, kHeapPath, &m_heap); // MA 0x0001e220
    if (m_heap == nullptr)                           // OpenMA: made again after a relaunch, the heap exists
        mem::findHeap(kHeapPath, &m_heap);
    mem::addUsage(m_heap, kPoolObjectSize); // MA 0x0001df10
}

// MA 0x00046a00. The containers' destructors are MA 0x00117ac0 (the
// statistics), MA 0x0006f040 (the free headers), MA 0x00046860 (the buckets,
// each destroyed by MA 0x000467b0) and the pages' vector's.
VertexBufferPool::~VertexBufferPool() {
    reset();         // MA 0x000461d0
    m_dummy.reset(); // D3DResource_Release
    m_dummyDevice = nullptr;
}

VertexBufferPool& VertexBufferPool::instance() {
    if (g_pool == nullptr) // OpenMA: the static initialiser has not run (unit tests)
        g_pool = new VertexBufferPool();
    return *g_pool;
}

// MA 0x00234520 StaticInit_Object_367918. The original also registers the
// destructor with atexit (MA 0x00237fc0 calls MA 0x00046a00); at the end of
// the process there is nothing to give back, so the port keeps the object.
void VertexBufferPool::constructGlobal() {
    if (g_pool != nullptr) {
        if (g_pool->headersInUse() != 0) // OpenMA: buffers still in use: kept
            return;
        delete g_pool;
        g_pool = nullptr;
    }
    g_pool = new VertexBufferPool();
}

void VertexBufferPool::releaseDeviceObjects() {
    if (g_pool == nullptr)
        return;
    g_pool->m_dummy.reset();
    g_pool->m_dummyDevice = nullptr;
    for (Page& page : g_pool->m_pages) {
        if (page.headers == nullptr)
            continue;
        const std::int32_t count = g_pool->m_headerPageSize / g_pool->m_headerSize;
        for (std::int32_t i = 0; i < count; ++i)
            page.headers[static_cast<std::size_t>(i)].m_d3d.reset();
    }
}

mem::Heap* VertexBufferPool::heap() {
    if (m_heap != nullptr && !mem::isValidHeap(m_heap)) { // OpenMA: the table was made anew
        m_heap = nullptr;
        if (!mem::findHeap(kHeapPath, &m_heap))
            mem::createHeap(0x7fffffff, kHeapPath, &m_heap);
    }
    return m_heap;
}

// MA 0x00045a00
std::int32_t VertexBufferPool::bucketOf(std::uint32_t bytes) const {
    // BSR: the highest set bit; for 0 the register keeps the size, 0.
    std::int32_t bit = bytes != 0 ? static_cast<std::int32_t>(std::bit_width(bytes)) - 1 : 0;
    if ((((1u << bit) - 1u) & bytes) != 0)
        ++bit;
    const std::int32_t bucket = bit - m_minLog2;
    return bucket < 0 ? 0 : bucket;
}

// MA 0x00046780
VertexBufferPool::Buffer* VertexBufferPool::alloc(std::uint32_t bytes) {
    Buffer* buffer = takeHeader(); // MA 0x000464c0
    if (buffer == nullptr)         // OpenMA: no header page could be made
        return nullptr;
    std::byte* block = takeBlock(buffer, bytes); // MA 0x000465a0
    registerBuffer(buffer, block);               // MA 0x00045a60
    countAlloc(buffer);                          // MA 0x00045bc0
    return buffer;
}

// MA 0x00045ac0. The original returns the block's address with bit 31 set
// (the cached view of the physical memory). Unless the lock only reads
// (flags 1) it first waits for the GPU to be done with the buffer
// (D3DResource_BlockUntilNotBusy); xgfx uploads a changed buffer before the
// next draw that reads it, so there is nothing to wait for.
void* VertexBufferPool::lock(Buffer* buffer, std::uint32_t flags) {
    if (buffer == nullptr) // OpenMA: the original locks the null header
        return nullptr;
    std::byte* memory = buffer->m_data;
    if (buffer->m_bucket >= m_bucketCount && (buffer->m_state & 7u) != flags) {
        // XPhysicalProtect(the block's pages, pages << 12, flags 2:
        // PAGE_READWRITE | PAGE_WRITECOMBINE (0x404), 1: PAGE_READONLY, 4:
        // PAGE_READWRITE, else 0): the host has no such protection.
        buffer->m_state = (buffer->m_state & ~7u) | flags;
    }
    buffer->m_state |= kLocked;
    return memory;
}

// MA 0x00045a40
bool VertexBufferPool::unlock(Buffer* buffer) {
    if (buffer == nullptr) // OpenMA
        return true;
    const bool wasLocked = (buffer->m_state & kLocked) != 0;
    buffer->m_state &= ~kLocked;
    if (wasLocked) // OpenMA: the GPU's copy
        upload(buffer);
    return true;
}

// MA 0x00046680. The original asks for the renderer (Renderer::Instance,
// its result unused) before reading the device's stream 0; the port's
// device is the global one.
void VertexBufferPool::free(Buffer* buffer, std::uint32_t bytes) {
    if (buffer == nullptr) // OpenMA
        return;
    if ((buffer->m_state & kLocked) != 0)
        buffer->m_state &= ~kLocked;
    const std::int32_t bucket = buffer->m_bucket;
    std::byte* memory = buffer->m_data;
    if (xgfx::Device* device = d3dDevice()) { // OpenMA: no device, no stream
        std::uint32_t stride = 0;
        if (buffer->m_d3d != nullptr && device->GetStreamSource(0, &stride) == buffer->m_d3d.get())
            device->SetStreamSource(0, dummyFor(device), kDummyStride);
    }
    buffer->m_d3d.reset(); // OpenMA
    if (bucket < m_bucketCount) {
        m_buckets[static_cast<std::size_t>(bucket)].push_back(memory);
    } else {
        // D3DResource_BlockUntilNotBusy(buffer): nothing to wait for (lock).
        const std::uint32_t size = roundToPages(bytes);
        mem::removeUsage(heap(), size);
        mem::addUsage(mem::osHeap(), size);
        freeContiguous(buffer->m_large, buffer->m_size); // MmFreeContiguousMemory (the allocation's pages)
    }
    m_freeHeaders.push_back(buffer);
    countFree(buffer); // MA 0x00045c40
}

xgfx::VertexBuffer* VertexBufferPool::d3dBuffer(Buffer* buffer) {
    if (buffer == nullptr)
        return nullptr;
    if (buffer->m_d3d == nullptr)
        upload(buffer);
    return buffer->m_d3d.get();
}

// MA 0x00046400. The original's page goes into the pages' vector (MA
// 0x002e8a0 when it grows) before its blocks go to the deque (MA 0x00182400
// when a node is added). OpenMA: a page that cannot be made gives null
// blocks (the original's addresses counted from 0).
std::byte* VertexBufferPool::refillBlocks(std::deque<std::byte*>& blocks, std::int32_t bytes,
                                          std::int32_t blockSize) {
    Page page;
    page.memory = allocContiguous(static_cast<std::uint32_t>(bytes));
    std::byte* base = page.memory.get();
    mem::removeUsage(mem::osHeap(), static_cast<std::uint32_t>(bytes));
    mem::addUsage(heap(), static_cast<std::uint32_t>(bytes));
    m_pages.push_back(std::move(page));
    std::byte* block = base;
    for (std::int32_t n = bytes / blockSize; n > 0; --n) {
        blocks.push_back(block);
        if (block != nullptr)
            block += blockSize;
    }
    return base;
}

// MA 0x00046400 with the header page's size and the header size (MA
// 0x000464c0). OpenMA: the headers are objects of a page of their own; the
// heaps are charged the page's bytes as the original's.
void VertexBufferPool::refillHeaders() {
    const std::int32_t count = m_headerPageSize / m_headerSize;
    Page page;
    page.headers.reset(new (std::nothrow) Buffer[static_cast<std::size_t>(count)]);
    Buffer* headers = page.headers.get();
    if (headers != nullptr)
        chargeOs(static_cast<std::uint32_t>(m_headerPageSize)); // as allocContiguous
    mem::removeUsage(mem::osHeap(), static_cast<std::uint32_t>(m_headerPageSize));
    mem::addUsage(heap(), static_cast<std::uint32_t>(m_headerPageSize));
    m_pages.push_back(std::move(page));
    for (std::int32_t i = 0; headers != nullptr && i < count; ++i)
        m_freeHeaders.push_back(&headers[i]);
}

// MA 0x000464c0. The deque's size is compared unsigned with the low-water
// mark; the new page is made read-write (XPhysicalProtect(page, 0x8000,
// PAGE_READWRITE)). The front is read through an iterator advanced by 0
// (MA 0x00045b50, the deque iterator's +=) and popped as MA 0x00045f10
// does.
VertexBufferPool::Buffer* VertexBufferPool::takeHeader() {
    if (m_freeHeaders.size() <= m_headerLowWater) {
        refillHeaders(); // MA 0x00046400
        ++m_headerPageRefills;
    }
    if (m_freeHeaders.empty()) // OpenMA: the header page could not be made
        return nullptr;
    Buffer* buffer = m_freeHeaders.front();
    m_freeHeaders.pop_front();
    return buffer;
}

// MA 0x000465a0. A large block: `bytes` rounded up to whole pages of
// contiguous memory (16-byte alignment), taken off "OS" and charged to the
// pool's heap. A bucket's block: the front of its deque (read through an
// iterator advanced by 0, MA 0x00045b50; popped by MA 0x00045f10), the
// bucket filled with a page of blocks of 1 << (7 + bucket) bytes first when
// it is empty (MA 0x00046400) and the fill counted.
std::byte* VertexBufferPool::takeBlock(Buffer* buffer, std::uint32_t bytes) {
    const std::int32_t bucket = bucketOf(bytes); // MA 0x00045a00
    std::byte* block = nullptr;
    if (bucket < m_bucketCount) {
        std::deque<std::byte*>& blocks = m_buckets[static_cast<std::size_t>(bucket)];
        if (blocks.empty()) {
            refillBlocks(blocks, m_pageSize, 1 << (m_minLog2 + bucket));
            ++m_bucketStats[static_cast<std::size_t>(bucket)].pages;
        }
        block = blocks.front();
        blocks.pop_front();
    } else {
        const std::uint32_t size = roundToPages(bytes);
        buffer->m_large = allocContiguous(size);
        block = buffer->m_large.get();
        mem::removeUsage(mem::osHeap(), size);
        mem::addUsage(heap(), size);
    }
    buffer->m_bucket = bucket;
    buffer->m_size = bytes;
    return block;
}

// MA 0x00045a60: XGSetVertexBufferHeader(0, 0, 0, 0, buffer, 0) (one
// reference, the vertex-buffer type, no data), D3DResource_IsBusy (its
// result dropped), D3DResource_Register(buffer, block) (Data), then the 4 KiB
// pages [block, block + size) spans, from the address's low 32 bits as the
// original's (OpenMA: the host's pages are 4 KiB-aligned as the Xbox's), and
// the state 2.
void VertexBufferPool::registerBuffer(Buffer* buffer, std::byte* block) {
    buffer->m_data = block;
    const auto address = static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(block));
    const std::uint32_t last = (buffer->m_size + address - 1u) & 0xfffff000u;
    buffer->m_pages = static_cast<std::int32_t>(((last - (address & 0xfffff000u)) >> 12) + 1u);
    buffer->m_state = 2;
}

// MA 0x00045bc0
void VertexBufferPool::countAlloc(const Buffer* buffer) {
    m_headerBytes += 0x20;
    ++m_headersInUse;
    ++m_allocs;
    if (buffer->m_bucket < m_bucketCount) {
        BucketStats& stats = m_bucketStats[static_cast<std::size_t>(buffer->m_bucket)];
        ++stats.count;
        stats.bytes += static_cast<std::int32_t>(buffer->m_size);
        ++stats.allocs;
        return;
    }
    m_largeBytes += static_cast<std::int32_t>(buffer->m_size);
    m_largePages += buffer->m_pages;
    ++m_largeCount;
}

// MA 0x00045c40
void VertexBufferPool::countFree(const Buffer* buffer) {
    m_headerBytes -= 0x20;
    --m_headersInUse;
    ++m_frees;
    if (buffer->m_bucket < m_bucketCount) {
        BucketStats& stats = m_bucketStats[static_cast<std::size_t>(buffer->m_bucket)];
        --stats.count;
        stats.bytes -= static_cast<std::int32_t>(buffer->m_size);
        ++stats.frees;
        return;
    }
    m_largeBytes -= static_cast<std::int32_t>(buffer->m_size);
    m_largePages -= buffer->m_pages;
    --m_largeCount;
}

// MA 0x000461d0. Each page is given back with the header page's size (+0x18;
// block pages are as large). The buckets and the free headers are emptied
// by MA 0x00045ea0 (the deque's clear). OpenMA: the pages' vector is emptied
// too (the original keeps the freed addresses; only its destructor resets).
void VertexBufferPool::reset() {
    for (Page& page : m_pages) {
        mem::removeUsage(heap(), static_cast<std::uint32_t>(m_headerPageSize));
        mem::addUsage(mem::osHeap(), static_cast<std::uint32_t>(m_headerPageSize));
        if (page.memory != nullptr) {
            freeContiguous(page.memory, static_cast<std::uint32_t>(m_pageSize)); // MmFreeContiguousMemory
        } else if (page.headers != nullptr) {
            unchargeOs(static_cast<std::uint32_t>(m_headerPageSize)); // as freeContiguous
            page.headers.reset();
        }
    }
    m_pages.clear();
    for (std::deque<std::byte*>& blocks : m_buckets)
        blocks.clear();
    m_freeHeaders.clear();
    m_largeCount = 0;
    m_largePages = 0;
    m_largeBytes = 0;
    for (BucketStats& stats : m_bucketStats)
        stats = BucketStats{};
    m_allocs = 0;
    m_headerPageRefills = 0;
    m_frees = 0;
    m_headerBytes = 0;
    m_headersInUse = 0;
}

void VertexBufferPool::upload(Buffer* buffer) {
    if (buffer->m_data == nullptr || buffer->m_size == 0)
        return;
    if (buffer->m_d3d == nullptr) {
        xgfx::Device* device = d3dDevice();
        if (device == nullptr)
            return;
        buffer->m_d3d = device->CreateVertexBuffer(buffer->m_size);
        if (buffer->m_d3d == nullptr)
            return;
    }
    std::byte* gpu = buffer->m_d3d->Lock(0, buffer->m_size);
    if (gpu != nullptr)
        std::memcpy(gpu, buffer->m_data, buffer->m_size);
    buffer->m_d3d->Unlock();
}

xgfx::VertexBuffer* VertexBufferPool::dummyFor(xgfx::Device* device) {
    if (m_dummy == nullptr || m_dummyDevice != device) {
        m_dummy = device->CreateVertexBuffer(kDummySize); // D3DDevice_CreateVertexBuffer2(0x60)
        m_dummyDevice = device;
    }
    return m_dummy.get();
}

} // namespace ma::engine
