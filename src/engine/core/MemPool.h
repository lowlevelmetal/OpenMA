#pragma once

// mgCore\MemPool.cpp (MA 0x00027ad0-0x00027d4f): a pool of fixed-size blocks
// carved from pages. Freed blocks go on the front of the free list and are
// handed out again first (last in, first out), so the pool's users get the
// block they freed last back: the Moe message pool, the network message
// holders, the spatial database's quad heap, the path-finding nodes and the
// small-block pools of mem::alloc.
//
// Every pool charges its pages to "mgCore\PoolSlack\Unused" while their
// blocks are free and the difference between a block and what was asked of
// it to "mgCore\PoolSlack\Wasted"; a pool can also charge its pages to a heap
// of its own (setHeap). The pages are never returned in the original; the
// port frees them when the pool is destroyed.

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

namespace ma::engine {

namespace mem {
struct Heap;
}

class MemPool {
public:
    // MA 0x00027c60 MemPool::MemPool: blocks of `blockSize` rounded up to 16
    // bytes, pages of `count` blocks rounded up to 4 KiB (each page keeps its
    // last 4 bytes for the page link), so a page holds
    // (pageBytes - 4) / blockSize blocks. Makes the slack heaps first
    // (MA 0x00027ad0) and counts the pool as one instance of
    // "mgCore\PoolSlack".
    MemPool(std::uint32_t blockSize, std::uint32_t count);
    ~MemPool();
    MemPool(const MemPool&) = delete;
    MemPool& operator=(const MemPool&) = delete;

    // MA 0x00027cc0 MemPool::Alloc: the first free block, adding a page when
    // none is free. `size` is what the caller needs of it (for the waste
    // statistics); it is not checked against the block size.
    void* alloc(std::uint32_t size);
    // MA 0x00027b30 MemPool::Free: `block` back on the front of the free
    // list. Null is ignored.
    void free(void* block, std::uint32_t size);
    // MA 0x00027ba0: the heap the pool's pages are also charged to.
    void setHeap(mem::Heap* heap) { m_heap = heap; }

    std::uint32_t blockSize() const { return m_blockSize; }         // +0x00
    std::uint32_t blocksPerPage() const { return m_blocksPerPage; } // +0x04
    std::uint32_t pageBytes() const { return m_pageBytes; }         // +0x08
    std::uint32_t liveBlocks() const { return m_live; }             // +0x14
    std::uint32_t pageCount() const { return m_pageCount; }         // +0x18
    std::uint32_t wastedBytes() const { return m_wasted; }          // +0x1c
    mem::Heap* heap() const { return m_heap; }                      // +0x20

    // The slack heaps (0x00366ee0, 0x00366ee4, 0x00366ee8), null until a
    // pool is made.
    static mem::Heap* slackHeap();
    static mem::Heap* unusedHeap();
    static mem::Heap* wastedHeap();
    // OpenMA: forgets the slack heaps (mem::shutdown).
    static void resetSlackHeaps();

private:
    // MA 0x00027bb0: a new page with its blocks chained in address order.
    std::byte* grow(std::uint32_t blockSize, std::uint32_t count);

    std::uint32_t m_blockSize = 0;     // +0x00
    std::uint32_t m_blocksPerPage = 0; // +0x04
    std::uint32_t m_pageBytes = 0;     // +0x08
    void* m_free = nullptr;            // +0x0c, each free block holds the next
    // +0x10: the pages, newest last (the original links them newest first
    // through each page's last 4 bytes).
    std::vector<std::unique_ptr<std::byte[]>> m_pages;
    std::uint32_t m_live = 0;      // +0x14
    std::uint32_t m_pageCount = 0; // +0x18
    std::uint32_t m_wasted = 0;    // +0x1c
    mem::Heap* m_heap = nullptr;   // +0x20
};

} // namespace ma::engine
