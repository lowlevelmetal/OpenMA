#pragma once

// The vertex buffer pool (the static object at 0x367918, 0x98 bytes; render
// map 8.1): where every vertex data's D3D vertex buffer comes from. Its one
// user is VertexData (Create, Lock, Unlock and the destructor, MA 0x00040790,
// 0x000402a0, 0x000402d0, 0x000403e0).
//
// A buffer is a D3DVertexBuffer header (0x20 bytes) over a block of
// contiguous memory:
//
//   * the headers come 0x400 at a time from header pages of 0x8000 bytes,
//     a new page whenever no more than 0x100 are free;
//   * a block of up to 0x800 bytes comes from one of five buckets of
//     power-of-two blocks (0x80, 0x100, 0x200, 0x400, 0x800), each filled a
//     0x8000-byte page at a time; a freed block goes back to its bucket
//     (first in, first out) and pages are never given back;
//   * a larger block is its own contiguous allocation, rounded up to whole
//     4 KiB pages and given back when freed; a lock changes its pages'
//     protection (read-only, write-combined, read-write).
//
// Pages and large blocks are charged to the heap
// "GraphRend\Geometry\Vertices\VertexData" (taken off "OS", where the App's
// hook on the kernel's allocator put them), as is the pool itself (0x98
// bytes). The statistics it
// keeps (per bucket and in total) are read by nothing in the executable.
//
// OpenMA: the Xbox's GPU reads the block itself; the port keeps the block as
// the memory the game writes and gives xgfx a copy of it (the buffer's
// xgfx::VertexBuffer, made on first need with the device and filled at every
// unlock). Without a device (unit tests) the blocks still hold the data.

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <vector>

namespace ma::xgfx {
class Device;
class VertexBuffer;
} // namespace ma::xgfx

namespace ma::engine {

namespace mem {
struct Heap;
}

class VertexBufferPool {
public:
    // OpenMA: contiguous memory (MmAllocateContiguousMemoryEx through
    // D3D_AllocContiguousMemory, MA 0x002631e0): page-aligned, zeroed.
    struct ContiguousFree {
        void operator()(std::byte* memory) const;
    };
    using ContiguousMemory = std::unique_ptr<std::byte[], ContiguousFree>;

    // A D3DVertexBuffer header as the pool sets it up (0x20 bytes in a
    // header page; +0x00 Common and +0x08 Lock are D3D's, which
    // XGSetVertexBufferHeader sets and nothing here reads).
    class Buffer {
    public:
        std::byte* data() const { return m_data; }
        std::int32_t bucket() const { return m_bucket; }
        std::uint32_t size() const { return m_size; }
        std::int32_t pages() const { return m_pages; }
        std::uint32_t state() const { return m_state; }
        bool locked() const { return (m_state & kLocked) != 0; }
        // OpenMA: xgfx's copy of the block (null until it is needed).
        xgfx::VertexBuffer* d3d() const { return m_d3d.get(); }

    private:
        friend class VertexBufferPool;

        std::byte* m_data = nullptr; // +0x04 Data: the block (the original keeps its physical address)
        std::int32_t m_bucket = 0;   // +0x0c: the bucket (the bucket count or more: a large block)
        std::uint32_t m_size = 0;    // +0x10: the bytes asked for
        std::int32_t m_pages = 0;    // +0x14: the 4 KiB pages the block spans
        std::uint32_t m_state = 0;   // +0x18: bits 0-2 the last lock's flags (large blocks), bit 3 locked
        ContiguousMemory m_large;    // OpenMA: a large block's memory
        std::unique_ptr<xgfx::VertexBuffer> m_d3d; // OpenMA: xgfx's copy
    };

    // One bucket's statistics (0x14 bytes).
    struct BucketStats {
        std::int32_t bytes = 0;  // +0x00: the bytes asked for of its blocks in use
        std::int32_t count = 0;  // +0x04: its blocks in use
        std::int32_t pages = 0;  // +0x08: the pages it was filled with
        std::int32_t allocs = 0; // +0x0c
        std::int32_t frees = 0;  // +0x10
    };

    static constexpr std::uint32_t kLocked = 8;
    // The stride the dummy buffer is bound with (FVF position and normal).
    static constexpr std::uint32_t kDummyStride = 0x18;
    static constexpr std::uint32_t kDummySize = 0x60;

    // MA 0x00046b90 (named VertexData::CreateBuffer): pages of 0x8000
    // bytes, blocks of 0x80-0x800 (log2 7-11, five buckets), header pages of
    // 0x8000 bytes of 0x20-byte headers refilled at 0x100 free, everything
    // empty; the dummy buffer (0x60 bytes, D3DDevice_CreateVertexBuffer2,
    // after FVFFlagsToD3DFVF(3) whose result is dropped); the heap
    // "GraphRend\Geometry\Vertices\VertexData", charged the pool's 0x98 bytes.
    VertexBufferPool();
    // MA 0x00046a00 (registered with atexit by the static initialiser, MA
    // 0x00237fc0): Reset, the dummy released, the containers freed.
    ~VertexBufferPool();
    VertexBufferPool(const VertexBufferPool&) = delete;
    VertexBufferPool& operator=(const VertexBufferPool&) = delete;

    // The object at 0x367918, made on first use when the static initialiser
    // has not run (unit tests).
    static VertexBufferPool& instance();
    // MA 0x00234520 StaticInit_Object_367918 (static initialiser slot 33):
    // the pool constructed. Run again (a relaunch), a pool with no buffer in
    // use is destroyed and made anew, as a new process would; one with
    // buffers in use (OpenMA: vertex data outliving a test's registration)
    // is kept.
    static void constructGlobal();
    // OpenMA: the xgfx objects of the device being destroyed (the dummy,
    // every buffer's copy) let go of while the device's RHI still exists;
    // mgD3DDevice::release calls it. The copies are made again on next need.
    static void releaseDeviceObjects();

    // MA 0x00046780: a header (MA 0x000464c0), a block of at least `bytes`
    // (MA 0x000465a0), the header set up over it (MA 0x00045a60), counted
    // (MA 0x00045bc0).
    Buffer* alloc(std::uint32_t bytes);
    // MA 0x00045ac0: the block's memory, locked. Flags 1 (read), 2 (write)
    // and 4 (read-write) set a large block's protection when it differs from
    // the last lock's. OpenMA: null for a null buffer.
    void* lock(Buffer* buffer, std::uint32_t flags);
    // MA 0x00045a40: unlocked (the pool is not read). True. OpenMA: what a
    // lock let be written is copied to xgfx's buffer.
    bool unlock(Buffer* buffer);
    // MA 0x00046680: the buffer given back: unlocked; stream 0 bound to the
    // dummy buffer when it is the buffer; a bucket's block back to its
    // bucket, a large one's pages (`bytes` rounded up to 4 KiB) freed and
    // given back to "OS"; the header back to the free headers; counted (MA
    // 0x00045c40). OpenMA: nothing for a null buffer.
    void free(Buffer* buffer, std::uint32_t bytes);
    // OpenMA: xgfx's buffer of a pool buffer, made and filled from the block
    // when it is not yet (null without a device or memory).
    xgfx::VertexBuffer* d3dBuffer(Buffer* buffer);

    // MA 0x00045a00: the bucket of a size: log2 of the size rounded up to a
    // power of two, less the smallest block's, 0 at least (BSR leaves its
    // destination alone for 0, and the destination holds the size: 0 bytes
    // is bucket 0).
    std::int32_t bucketOf(std::uint32_t bytes) const;
    // MA 0x00045a50 (the deque's buffer size): 0x20 pointers to a node.
    static constexpr std::int32_t kDequeNodeEntries = 0x20;

    // The statistics and the state, for tests.
    std::int32_t bucketCount() const { return m_bucketCount; }
    // +0x04 and +0x08 (the constructor takes log2 of the constant 0x80 and
    // of +0x08; nothing else reads them).
    std::int32_t smallestBlock() const { return m_minBlock; }
    std::int32_t largestBlock() const { return m_maxBlock; }
    std::int32_t blockSizeOf(std::int32_t bucket) const { return 1 << (m_minLog2 + bucket); }
    const BucketStats& bucketStats(std::int32_t bucket) const {
        return m_bucketStats[static_cast<std::size_t>(bucket)];
    }
    std::size_t freeBlocks(std::int32_t bucket) const {
        return m_buckets[static_cast<std::size_t>(bucket)].size();
    }
    std::size_t freeHeaders() const { return m_freeHeaders.size(); }
    std::size_t pageCount() const { return m_pages.size(); }
    std::int32_t largeBytes() const { return m_largeBytes; }
    std::int32_t largePages() const { return m_largePages; }
    std::int32_t largeCount() const { return m_largeCount; }
    std::int32_t headerBytes() const { return m_headerBytes; }
    std::int32_t headersInUse() const { return m_headersInUse; }
    std::int32_t headerPageRefills() const { return m_headerPageRefills; }
    std::int32_t allocCount() const { return m_allocs; }
    std::int32_t freeCount() const { return m_frees; }
    xgfx::VertexBuffer* dummy() const { return m_dummy.get(); }
    // The pool's heap (OpenMA: found again when the heap table was made
    // anew, mem::shutdown in tests).
    mem::Heap* heap();

private:
    // A page of the pool: blocks or headers (0x8000 bytes either way).
    struct Page {
        ContiguousMemory memory;           // a block page's memory
        std::unique_ptr<Buffer[]> headers; // OpenMA: a header page's headers as objects
    };

    // MA 0x00046400: a page of `bytes` (contiguous memory taken off "OS"
    // and charged to the pool's heap) into the pages, its blocks of
    // `blockSize` to the back of `blocks`. The page's memory.
    std::byte* refillBlocks(std::deque<std::byte*>& blocks, std::int32_t bytes, std::int32_t blockSize);
    // MA 0x00046400 for the free headers (MA 0x000464c0 hands it the header
    // page size and the header size): a header page.
    void refillHeaders();
    // MA 0x000464c0: the first free header, a header page added first when
    // no more than 0x100 are free (its pages made read-write, counted).
    Buffer* takeHeader();
    // MA 0x000465a0: a block of the bucket of `bytes` (its bucket filled
    // first when empty, counted), or a large one; the header's bucket and
    // size set.
    std::byte* takeBlock(Buffer* buffer, std::uint32_t bytes);
    // MA 0x00045a60: the header made a vertex buffer over the block
    // (XGSetVertexBufferHeader, D3DResource_Register): the pages it spans,
    // the state 2.
    void registerBuffer(Buffer* buffer, std::byte* block);
    // MA 0x00045bc0, MA 0x00045c40: the statistics of an allocation and a
    // free.
    void countAlloc(const Buffer* buffer);
    void countFree(const Buffer* buffer);
    // MA 0x000461d0: every page freed (given back to "OS"), the buckets and
    // the free headers emptied, the statistics cleared.
    void reset();
    // OpenMA: xgfx's copy of the block refreshed (made first when there is
    // a device).
    void upload(Buffer* buffer);
    // OpenMA: the dummy buffer of the device (made on first need).
    xgfx::VertexBuffer* dummyFor(xgfx::Device* device);

    std::int32_t m_pageSize = 0x8000;              // +0x00
    std::int32_t m_minBlock = 0x80;                // +0x04
    std::int32_t m_maxBlock = 0x800;               // +0x08
    std::int32_t m_minLog2 = 0;                    // +0x0c
    std::int32_t m_maxLog2 = 0;                    // +0x10
    std::int32_t m_bucketCount = 0;                // +0x14
    std::int32_t m_headerPageSize = 0x8000;        // +0x18
    std::int32_t m_headerSize = 0x20;              // +0x1c
    std::uint32_t m_headerLowWater = 0x100;        // +0x20
    std::vector<Page> m_pages;                     // +0x24 (STLport vector of the page addresses)
    std::vector<std::deque<std::byte*>> m_buckets; // +0x30 (deques of 0x28 bytes)
    std::deque<Buffer*> m_freeHeaders;             // +0x3c
    std::int32_t m_largeBytes = 0;                 // +0x64
    std::int32_t m_largePages = 0;                 // +0x68
    std::int32_t m_largeCount = 0;                 // +0x6c
    std::vector<BucketStats> m_bucketStats;        // +0x70
    std::int32_t m_headerBytes = 0;                // +0x7c
    std::int32_t m_headersInUse = 0;               // +0x80
    std::int32_t m_headerPageRefills = 0;          // +0x84
    std::int32_t m_allocs = 0;                     // +0x88
    std::int32_t m_frees = 0;                      // +0x8c
    std::unique_ptr<xgfx::VertexBuffer> m_dummy;   // +0x90
    mem::Heap* m_heap = nullptr;                   // +0x94
    xgfx::Device* m_dummyDevice = nullptr;         // OpenMA: the device the dummy was made with
};

} // namespace ma::engine
