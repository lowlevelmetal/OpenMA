#include "engine/core/MemPool.h"

#include "engine/core/Debug.h"
#include "engine/core/Memory.h"

#include <cstring>
#include <new>

namespace ma::engine {

namespace {

mem::Heap* s_slack = nullptr;  // 0x00366ee0 "mgCore\PoolSlack"
mem::Heap* s_unused = nullptr; // 0x00366ee4 "mgCore\PoolSlack\Unused"
mem::Heap* s_wasted = nullptr; // 0x00366ee8 "mgCore\PoolSlack\Wasted"

// MA 0x00027ad0: the slack heaps, made by the first pool; every pool counts
// as an instance of the first.
void ensureSlackHeaps() {
    if (!s_unused) {
        mem::createHeap(0x7fffffff, "mgCore\\PoolSlack", &s_slack);
        mem::createHeap(0x7fffffff, "mgCore\\PoolSlack\\Unused", &s_unused);
        mem::createHeap(0x7fffffff, "mgCore\\PoolSlack\\Wasted", &s_wasted);
    }
    mem::addUsage(s_slack, 0);
}

void* nextOf(const void* block) {
    void* next = nullptr;
    std::memcpy(&next, block, sizeof(next));
    return next;
}

void setNext(void* block, void* next) {
    std::memcpy(block, &next, sizeof(next));
}

} // namespace

// MA 0x00027c60 MemPool::MemPool
MemPool::MemPool(std::uint32_t blockSize, std::uint32_t count) {
    ensureSlackHeaps();
    const std::uint32_t size = blockSize + ((0u - blockSize) & 0xfu);
    std::uint32_t pageBytes = size * count;
    pageBytes += (0u - pageBytes) & 0xfffu;
    m_pageBytes = pageBytes;
    m_blockSize = size;
    // OpenMA: a zero block size (never asked for) would divide by zero.
    m_blocksPerPage = size != 0 ? (pageBytes - 4) / size : 0;
    m_heap = nullptr;
    m_free = nullptr;
    m_live = 0;
    m_pageCount = 0;
    m_wasted = 0;
}

MemPool::~MemPool() = default;

// MA 0x00027bb0 (named MemPool::Grow)
std::byte* MemPool::grow(std::uint32_t blockSize, std::uint32_t count) {
    // VirtualAlloc(MEM_COMMIT, PAGE_READWRITE): zeroed pages.
    std::byte* page = new (std::nothrow) std::byte[m_pageBytes]();
    if (!page) {
        mem::dumpStats(nullptr, nullptr, 1);
        verify("mgAlloc Failed!", "c:\\mrmake\\buildCore\\src\\mgCore\\MemPool.cpp", 0xd4);
        return nullptr;
    }
    m_pages.emplace_back(page);
    if (m_heap)
        mem::addUsage(m_heap, m_pageBytes);
    // Each block points at the one after it; the last ends the list.
    std::byte* last = page;
    for (std::uint32_t i = 1; i < count; ++i) {
        std::byte* nextBlock = last + blockSize;
        setNext(last, nextBlock);
        last = nextBlock;
    }
    setNext(last, nullptr);
    ++m_pageCount;
    mem::addUsage(s_unused, m_pageBytes);
    mem::removeUsage(s_unused, 0);
    return page;
}

// MA 0x00027cc0 MemPool::Alloc
void* MemPool::alloc(std::uint32_t size) {
    if (!m_free) {
        // OpenMA: a pool whose blocks cannot hold the free-list link.
        if (m_blockSize < sizeof(void*) || m_blocksPerPage == 0)
            return nullptr;
        m_free = grow(m_blockSize, m_blocksPerPage);
        if (!m_free)
            return nullptr;
    }
    void* block = m_free;
    m_free = nextOf(block);
    ++m_live;
    m_wasted += m_blockSize - size;
    mem::addUsage(s_unused, 0);
    mem::removeUsage(s_unused, m_blockSize);
    mem::addUsage(s_wasted, m_blockSize - size);
    mem::removeUsage(s_wasted, 0);
    return block;
}

// MA 0x00027b30 MemPool::Free
void MemPool::free(void* block, std::uint32_t size) {
    if (!block)
        return;
    setNext(block, m_free);
    m_free = block;
    --m_live;
    const std::uint32_t waste = m_blockSize - size;
    m_wasted -= waste;
    mem::addUsage(s_unused, m_blockSize);
    mem::removeUsage(s_unused, 0);
    mem::addUsage(s_wasted, 0);
    mem::removeUsage(s_wasted, waste);
}

mem::Heap* MemPool::slackHeap() {
    return s_slack;
}

mem::Heap* MemPool::unusedHeap() {
    return s_unused;
}

mem::Heap* MemPool::wastedHeap() {
    return s_wasted;
}

void MemPool::resetSlackHeaps() {
    s_slack = nullptr;
    s_unused = nullptr;
    s_wasted = nullptr;
}

} // namespace ma::engine
