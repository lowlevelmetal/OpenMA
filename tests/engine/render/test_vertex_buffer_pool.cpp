// Unit E04: the vertex buffer pool (the static object 0x367918, MA
// 0x00045a00-0x00046b88, its constructor MA 0x00046b90 and static
// initialiser MA 0x00234520), against the rules read from the listing
// (docs/parity/E04-textures-meshes.md): the buckets, the header pages, the
// large blocks, the statistics and the heaps. Without a device the blocks
// hold the data and no xgfx copy is made.
#include "engine/core/Memory.h"
#include "engine/render/D3D.h"
#include "engine/render/VertexBufferPool.h"
#include "engine/render/VertexData.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <cstring>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

mem::Heap* poolHeap() {
    mem::Heap* heap = nullptr;
    mem::findHeap("GraphRend\\Geometry\\Vertices\\VertexData", &heap);
    return heap;
}

} // namespace

// MA 0x00046b90: five buckets of 0x80-0x800 bytes; the heap made and charged
// the pool's 0x98 bytes; nothing else until the first allocation.
TEST(VertexBufferPool, Construction) {
    mem::init();
    VertexBufferPool pool;
    ASSERT_NE(pool.heap(), nullptr);
    EXPECT_EQ(pool.heap(), poolHeap());
    EXPECT_EQ(pool.bucketCount(), 5);
    EXPECT_EQ(pool.smallestBlock(), 0x80);
    EXPECT_EQ(pool.largestBlock(), 0x800);
    EXPECT_EQ(pool.blockSizeOf(0), 0x80);
    EXPECT_EQ(pool.blockSizeOf(4), 0x800);
    EXPECT_EQ(pool.pageCount(), 0u);
    EXPECT_EQ(pool.freeHeaders(), 0u);
    EXPECT_EQ(pool.headersInUse(), 0);
    EXPECT_EQ(pool.dummy(), nullptr); // made with the device when first needed (OpenMA)
    // A second pool finds the heap (OpenMA: the original's CreateHeap would
    // leave it null) and charges it too.
    const std::uint32_t before = mem::bytesInUse(pool.heap());
    {
        VertexBufferPool other;
        EXPECT_EQ(other.heap(), pool.heap());
        EXPECT_EQ(mem::bytesInUse(pool.heap()), before + 0x98);
    }
}

// MA 0x00045a00: log2 of the size rounded up to a power of two, less 7,
// at least 0; 0 bytes is bucket 0 (BSR keeps the size, 0, for no set bit).
TEST(VertexBufferPool, BucketOfASize) {
    VertexBufferPool pool;
    EXPECT_EQ(pool.bucketOf(0), 0);
    EXPECT_EQ(pool.bucketOf(1), 0);
    EXPECT_EQ(pool.bucketOf(0x80), 0);
    EXPECT_EQ(pool.bucketOf(0x81), 1);
    EXPECT_EQ(pool.bucketOf(0x100), 1);
    EXPECT_EQ(pool.bucketOf(0x101), 2);
    EXPECT_EQ(pool.bucketOf(0x400), 3);
    EXPECT_EQ(pool.bucketOf(0x800), 4);
    EXPECT_EQ(pool.bucketOf(0x801), 5); // large
    EXPECT_EQ(pool.bucketOf(0x1000), 5);
    EXPECT_EQ(pool.bucketOf(0x1001), 6);
    EXPECT_EQ(pool.bucketOf(0x80000000u), 24);
    EXPECT_EQ(pool.bucketOf(0xffffffffu), 25);
}

// MA 0x00046780 and its parts: a header page (0x400 headers) and a page of
// the bucket's blocks on first use, both charged to the pool's heap and
// taken off "OS" (where the hook put them: OS ends where it started); the
// header set up (state 2, one page); the statistics.
TEST(VertexBufferPool, AllocFromABucket) {
    mem::init();
    VertexBufferPool pool;
    const std::uint32_t heapBefore = mem::bytesInUse(pool.heap());
    const std::uint32_t osBefore = mem::bytesInUse(mem::osHeap());
    VertexBufferPool::Buffer* a = pool.alloc(0xc0); // 32 vertices of 6 bytes: bucket 1 (0x100)
    ASSERT_NE(a, nullptr);
    EXPECT_EQ(a->bucket(), 1);
    EXPECT_EQ(a->size(), 0xc0u);
    EXPECT_EQ(a->pages(), 1);
    EXPECT_EQ(a->state(), 2u);
    ASSERT_NE(a->data(), nullptr);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(a->data()) % 0x1000, 0u); // the page's first block
    EXPECT_EQ(pool.headerPageRefills(), 1);
    EXPECT_EQ(pool.freeHeaders(), 0x3ffu);
    EXPECT_EQ(pool.pageCount(), 2u); // the header page, then the bucket's
    EXPECT_EQ(pool.freeBlocks(1), 0x8000u / 0x100u - 1u);
    EXPECT_EQ(pool.bucketStats(1).pages, 1);
    EXPECT_EQ(pool.bucketStats(1).count, 1);
    EXPECT_EQ(pool.bucketStats(1).bytes, 0xc0);
    EXPECT_EQ(pool.bucketStats(1).allocs, 1);
    EXPECT_EQ(pool.headerBytes(), 0x20);
    EXPECT_EQ(pool.headersInUse(), 1);
    EXPECT_EQ(pool.allocCount(), 1);
    EXPECT_EQ(mem::bytesInUse(pool.heap()), heapBefore + 0x10000u);
    EXPECT_EQ(mem::bytesInUse(mem::osHeap()), osBefore);

    // The next block of the bucket follows it in the page.
    VertexBufferPool::Buffer* b = pool.alloc(0x100);
    ASSERT_NE(b, nullptr);
    EXPECT_EQ(b->data(), a->data() + 0x100);
    EXPECT_EQ(pool.bucketStats(1).pages, 1);

    // A freed block goes to the back of its bucket: the next allocation
    // takes the page's third block, not the one given back.
    std::byte* first = a->data();
    pool.free(a, 0xc0);
    EXPECT_EQ(pool.freeBlocks(1), 0x8000u / 0x100u - 1u);
    EXPECT_EQ(pool.bucketStats(1).frees, 1);
    EXPECT_EQ(pool.bucketStats(1).count, 1);
    EXPECT_EQ(pool.bucketStats(1).bytes, 0x100);
    EXPECT_EQ(pool.freeHeaders(), 0x3ffu);
    VertexBufferPool::Buffer* c = pool.alloc(0x81);
    ASSERT_NE(c, nullptr);
    EXPECT_EQ(c->data(), first + 0x200);
    // The header given back is reused last too (the free headers are a
    // queue as well).
    EXPECT_NE(c, a);
    pool.free(b, 0x100);
    pool.free(c, 0x81);
    EXPECT_EQ(pool.headersInUse(), 0);
    EXPECT_EQ(pool.freeCount(), 3);
    // Pages are never given back before the pool goes.
    EXPECT_EQ(mem::bytesInUse(pool.heap()), heapBefore + 0x10000u);
}

// MA 0x000465a0's large path and MA 0x00046680's: whole pages of their own,
// charged to the pool's heap; the protection of the last lock kept in the
// state's low bits (only for large blocks); given back when freed.
TEST(VertexBufferPool, LargeBlocks) {
    mem::init();
    VertexBufferPool pool;
    const std::uint32_t osBefore = mem::bytesInUse(mem::osHeap());
    VertexBufferPool::Buffer* small = pool.alloc(0x40);
    const std::uint32_t heapBefore = mem::bytesInUse(pool.heap());
    VertexBufferPool::Buffer* large = pool.alloc(0x1001);
    ASSERT_NE(large, nullptr);
    EXPECT_EQ(large->bucket(), 6);
    EXPECT_EQ(large->size(), 0x1001u);
    EXPECT_EQ(large->pages(), 2);
    ASSERT_NE(large->data(), nullptr);
    EXPECT_EQ(reinterpret_cast<std::uintptr_t>(large->data()) % 0x1000, 0u);
    EXPECT_EQ(pool.largeBytes(), 0x1001);
    EXPECT_EQ(pool.largePages(), 2);
    EXPECT_EQ(pool.largeCount(), 1);
    EXPECT_EQ(mem::bytesInUse(pool.heap()), heapBefore + 0x2000u);

    // The lock: the memory, the lock bit; a large block's protection follows
    // the flags.
    EXPECT_EQ(pool.lock(large, 1), large->data());
    EXPECT_EQ(large->state(), 1u | VertexBufferPool::kLocked);
    EXPECT_TRUE(pool.unlock(large));
    EXPECT_EQ(large->state(), 1u);
    pool.lock(large, 4);
    EXPECT_EQ(large->state(), 4u | VertexBufferPool::kLocked);
    pool.unlock(large);
    // A bucket's block keeps the state 2 whatever the flags.
    pool.lock(small, 1);
    EXPECT_EQ(small->state(), 2u | VertexBufferPool::kLocked);
    pool.unlock(small);
    EXPECT_EQ(small->state(), 2u);

    pool.free(large, 0x1001);
    EXPECT_EQ(pool.largeBytes(), 0);
    EXPECT_EQ(pool.largePages(), 0);
    EXPECT_EQ(pool.largeCount(), 0);
    EXPECT_EQ(mem::bytesInUse(pool.heap()), heapBefore);
    pool.free(small, 0x40);
    EXPECT_EQ(mem::bytesInUse(mem::osHeap()), osBefore);
}

// MA 0x000464c0: a header page is added whenever no more than 0x100 headers
// are free when one is taken.
TEST(VertexBufferPool, HeaderPagesAtTheLowWaterMark) {
    VertexBufferPool pool;
    std::vector<VertexBufferPool::Buffer*> buffers;
    for (int i = 0; i < 0x300; ++i)
        buffers.push_back(pool.alloc(0x80));
    EXPECT_EQ(pool.headerPageRefills(), 1);
    EXPECT_EQ(pool.freeHeaders(), 0x100u);
    buffers.push_back(pool.alloc(0x80));
    EXPECT_EQ(pool.headerPageRefills(), 2);
    EXPECT_EQ(pool.freeHeaders(), 0x100u + 0x400u - 1u);
    EXPECT_EQ(pool.headersInUse(), 0x301);
    // 0x301 blocks of 0x80 bytes: four pages of 0x100 blocks of the first
    // bucket.
    EXPECT_EQ(pool.bucketStats(0).pages, 4);
    for (VertexBufferPool::Buffer* buffer : buffers)
        pool.free(buffer, 0x80);
    EXPECT_EQ(pool.headersInUse(), 0);
}

// MA 0x000461d0 through MA 0x00046a00: the pool's pages given back to "OS"
// and the heap left with what it had before.
TEST(VertexBufferPool, DestructionGivesThePagesBack) {
    mem::init();
    VertexBufferPool* pool = new VertexBufferPool();
    mem::Heap* heap = pool->heap();
    const std::uint32_t heapBefore = mem::bytesInUse(heap);
    const std::uint32_t osBefore = mem::bytesInUse(mem::osHeap());
    pool->alloc(0x10);
    pool->alloc(0x3000);
    pool->alloc(0x400);
    EXPECT_GT(mem::bytesInUse(heap), heapBefore);
    delete pool;
    // The large block still in use is not in the pages: only the header
    // page and the two bucket pages come back, and the large block stays
    // charged (the original never frees it); the pool's own 0x98 bytes stay
    // charged too, as the original's destructor leaves them.
    EXPECT_EQ(mem::bytesInUse(heap), heapBefore + 0x3000u);
    EXPECT_EQ(mem::bytesInUse(mem::osHeap()), osBefore);
}

// VertexData through the global pool (MA 0x00040790, 0x000402a0, 0x000402d0,
// 0x000403e0): its vertices kept in the block, given back when deleted.
TEST(VertexBufferPool, VertexDataKeepsItsVertices) {
    VertexBufferPool& pool = VertexBufferPool::instance();
    const std::int32_t inUse = pool.headersInUse();
    {
        const float vertices[6] = {1.0f, 2.0f, 3.0f, -4.0f, 5.0f, -6.0f};
        VertexData data(nullptr);
        ASSERT_TRUE(data.create(0x1, 2, vertices, nullptr)); // positions, stride 12
        ASSERT_NE(data.buffer(), nullptr);
        EXPECT_EQ(data.buffer()->size(), 24u);
        EXPECT_EQ(pool.headersInUse(), inUse + 1);
        const auto* locked = static_cast<const float*>(data.lock(1));
        ASSERT_NE(locked, nullptr);
        EXPECT_EQ(std::memcmp(locked, vertices, sizeof(vertices)), 0);
        EXPECT_TRUE(data.unlock());
        EXPECT_TRUE(data.buildBuffer());
        Vec3 min, max;
        data.bounds(&min, &max);
        EXPECT_EQ(min, (Vec3{-4.0f, 2.0f, -6.0f}));
        EXPECT_EQ(max, (Vec3{1.0f, 5.0f, 3.0f}));
        if (d3dDevice() == nullptr) {
            EXPECT_EQ(pool.d3dBuffer(data.buffer()), nullptr); // no device: no copy
        }
        data.lock(2); // deleted while locked: unlocked first
    }
    EXPECT_EQ(pool.headersInUse(), inUse);
}
