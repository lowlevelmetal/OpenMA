// MemPool (engine/core/MemPool.h, MA 0x00027ad0-0x00027d4f): the block and
// page sizes, the order blocks are handed out and reused in, and what the
// pool charges to the slack heaps.
#include "engine/core/MemPool.h"
#include "engine/core/Memory.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <vector>

using namespace ma::engine;

namespace {

struct MemPoolTest : ::testing::Test {
    void SetUp() override { mem::shutdown(); }
    void TearDown() override { mem::shutdown(); }
};

} // namespace

// MA 0x00027c60 MemPool::MemPool
TEST_F(MemPoolTest, Shape) {
    MemPool pool(0x29, 10); // rounded up to 0x30
    EXPECT_EQ(pool.blockSize(), 0x30u);
    EXPECT_EQ(pool.pageBytes(), 0x1000u); // 0x1e0 rounded up to a page
    EXPECT_EQ(pool.blocksPerPage(), (0x1000u - 4) / 0x30);
    EXPECT_EQ(pool.liveBlocks(), 0u);
    EXPECT_EQ(pool.pageCount(), 0u);
    MemPool exact(0x40, 0x800);
    EXPECT_EQ(exact.pageBytes(), 0x20000u);
    EXPECT_EQ(exact.blocksPerPage(), 0x7ffu); // the page link takes the last block's room
    // MA 0x00027ad0: the slack heaps, and an instance of the first per pool.
    std::string path;
    ASSERT_TRUE(mem::heapPath(MemPool::unusedHeap(), &path));
    EXPECT_EQ(path, "$\\mgCore\\PoolSlack\\Unused\\");
    ASSERT_TRUE(mem::heapPath(MemPool::wastedHeap(), &path));
    EXPECT_EQ(path, "$\\mgCore\\PoolSlack\\Wasted\\");
    EXPECT_EQ(MemPool::slackHeap()->instances, 2u);
}

// MA 0x00027cc0 / MA 0x00027b30: a page's blocks in address order, the block
// freed last handed out first, a new page when none is free.
TEST_F(MemPoolTest, OrderAndReuse) {
    MemPool pool(0x40, 4); // a page of 63 blocks
    const std::uint32_t perPage = pool.blocksPerPage();
    std::vector<std::byte*> blocks;
    for (std::uint32_t i = 0; i < perPage; ++i)
        blocks.push_back(static_cast<std::byte*>(pool.alloc(0x40)));
    for (std::uint32_t i = 1; i < perPage; ++i)
        EXPECT_EQ(blocks[i], blocks[i - 1] + 0x40);
    EXPECT_EQ(pool.pageCount(), 1u);
    auto* extra = static_cast<std::byte*>(pool.alloc(0x40));
    EXPECT_EQ(pool.pageCount(), 2u);
    EXPECT_EQ(pool.liveBlocks(), perPage + 1);

    pool.free(blocks[3], 0x40);
    pool.free(blocks[7], 0x40);
    EXPECT_EQ(pool.alloc(0x40), blocks[7]);
    EXPECT_EQ(pool.alloc(0x40), blocks[3]);
    // The second page continues where it started.
    EXPECT_EQ(pool.alloc(0x40), extra + 0x40);
    pool.free(nullptr, 0x40);
    EXPECT_EQ(pool.liveBlocks(), perPage + 2);
}

// What a pool charges: its pages to Unused while their blocks are free, the
// unused part of each block in use to Wasted, the pages to its own heap.
TEST_F(MemPoolTest, Statistics) {
    MemPool pool(0x40, 0x40); // one page of 0x1000 bytes
    mem::Heap* own = nullptr;
    ASSERT_EQ(mem::createHeap(0, "Own", &own), mem::kOk);
    pool.setHeap(own);
    mem::Heap* unused = MemPool::unusedHeap();
    mem::Heap* wasted = MemPool::wastedHeap();
    void* a = pool.alloc(0x30);
    EXPECT_EQ(own->bytesInUse, 0x1000u);
    EXPECT_EQ(own->instances, 1u);
    EXPECT_EQ(unused->bytesInUse, 0x1000u - 0x40u);
    EXPECT_EQ(wasted->bytesInUse, 0x10u);
    EXPECT_EQ(pool.wastedBytes(), 0x10u);
    void* b = pool.alloc(0x40);
    EXPECT_EQ(unused->bytesInUse, 0x1000u - 0x80u);
    EXPECT_EQ(wasted->bytesInUse, 0x10u);
    pool.free(a, 0x30);
    pool.free(b, 0x40);
    EXPECT_EQ(unused->bytesInUse, 0x1000u);
    EXPECT_EQ(wasted->bytesInUse, 0u);
    EXPECT_EQ(pool.wastedBytes(), 0u);
    // Every charge to Unused is paired with a release (Grow, Alloc and Free
    // each add one instance and remove one), so it counts none.
    EXPECT_EQ(unused->instances, 0u);
    EXPECT_EQ(unused->loopInstances, 10u); // five charges, each counted twice on the heap itself
}
