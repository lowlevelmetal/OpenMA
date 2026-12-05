// mgCore's named heaps and allocator (engine/core/Memory.h, MA 0x0001d700-
// 0x0001efa0): the heap tree, the statistics as the original counts them,
// the block sizes it charges, the small-block pools, the frame turnover and
// the sampled free memory.
#include "engine/core/MemPool.h"
#include "engine/core/Memory.h"

#include <gtest/gtest.h>

#include <cstring>
#include <string>
#include <vector>

using namespace ma::engine;

namespace {

struct Fresh : ::testing::Test {
    void SetUp() override { mem::shutdown(); }
    void TearDown() override { mem::shutdown(); }
};

std::vector<std::string>& printed() {
    static std::vector<std::string> lines;
    return lines;
}

void capture(const char* line) {
    printed().emplace_back(line);
}

// What MA 0x0001eab0 charges for a request of `n` bytes in a heap aligned to
// `alignment`: the size rounded to 4, the alignment, the 0x1c-byte header,
// rounded up to 16 with 0x1f added.
std::uint32_t charged(std::uint32_t n, std::uint32_t alignment = 8) {
    const std::uint32_t size = ((n ? n : 1) + 3) / 4 * 4 + alignment + 0x1c;
    return (size + 0x1f) & ~0xfu;
}

} // namespace

using MemHeaps = Fresh;

// MA 0x0001e110 Mem::InitHeapTable: the root charges the table itself; its
// This Loop counts get the bytes twice (the totals walk and AddUsage).
TEST_F(MemHeaps, RootChargesTheTable) {
    EXPECT_EQ(mem::initHeapTable(), mem::kOk);
    EXPECT_EQ(mem::initHeapTable(), mem::kErrorTableExists);
    mem::Heap* root = mem::rootHeap();
    ASSERT_TRUE(root);
    EXPECT_EQ(mem::currentHeap(), root);
    EXPECT_STREQ(root->name, "$");
    EXPECT_EQ(root->flags, mem::kHeapInUse);
    EXPECT_EQ(root->maxSize, 0x40000000u);
    EXPECT_EQ(root->bytesInUse, 0xcc00u);
    EXPECT_EQ(root->instances, 1u);
    EXPECT_EQ(root->peak, 0xcc00u);
    EXPECT_EQ(root->totalBytes, 0xcc00u);
    EXPECT_EQ(root->totalInstances, 1u);
    EXPECT_EQ(root->totalPeak, 0xcc00u);
    EXPECT_EQ(root->loopBytes, 2u * 0xcc00u);
    EXPECT_EQ(root->loopInstances, 2u);
    EXPECT_TRUE(mem::isValidHeap(root));
    EXPECT_FALSE(mem::isValidHeap(nullptr));
    mem::Heap outside;
    EXPECT_FALSE(mem::isValidHeap(&outside));
}

// MA 0x0001e220 Mem::CreateHeap and MA 0x0001dd10: paths, the newest child
// first, the error codes, the null result for an existing path.
TEST_F(MemHeaps, CreateAndFind) {
    mem::Heap* c = nullptr;
    EXPECT_EQ(mem::createHeap(1234, "A\\B\\C", &c), mem::kOk);
    ASSERT_TRUE(c);
    EXPECT_STREQ(c->name, "C");
    EXPECT_EQ(c->maxSize, 1234u);
    EXPECT_EQ(c->flags, mem::kHeapInUse);
    std::string path;
    ASSERT_TRUE(mem::heapPath(c, &path));
    EXPECT_EQ(path, "$\\A\\B\\C\\");

    mem::Heap* found = nullptr;
    EXPECT_TRUE(mem::findHeap("A\\B\\C", &found));
    EXPECT_EQ(found, c);
    EXPECT_TRUE(mem::findHeap("\\\\A\\\\B\\C", &found)); // strtok skips empty elements
    EXPECT_EQ(found, c);
    EXPECT_TRUE(mem::findHeap("", &found));
    EXPECT_EQ(found, mem::rootHeap());
    EXPECT_FALSE(mem::findHeap("A\\X", &found));

    mem::Heap* again = c;
    EXPECT_EQ(mem::createHeap(1, "A\\B\\C", &again), mem::kErrorExists);
    EXPECT_EQ(again, nullptr);

    mem::Heap* d = nullptr;
    EXPECT_EQ(mem::createHeap(5, "A\\D", &d), mem::kOk);
    mem::Heap* a = nullptr;
    ASSERT_TRUE(mem::findHeap("A", &a));
    EXPECT_EQ(a->child, d); // the newest child first
    EXPECT_EQ(d->sibling, c->parent);
    EXPECT_EQ(a->maxSize, 1234u); // made by the first path, with its limit

    mem::Heap* bad = nullptr;
    EXPECT_EQ(mem::createHeap(1, "", &bad), mem::kErrorInvalid);
    EXPECT_EQ(mem::createHeap(1, "E\\", &bad), mem::kErrorInvalid);
}

TEST_F(MemHeaps, TableFull) {
    int made = 0;
    for (;;) {
        mem::Heap* h = nullptr;
        const std::uint32_t r = mem::createHeap(0, "H" + std::to_string(made), &h);
        if (r != mem::kOk) {
            EXPECT_EQ(r, mem::kErrorNoDescriptor);
            break;
        }
        ++made;
    }
    EXPECT_EQ(made, mem::kHeapCount - 1);
}

// MA 0x0001df10 / MA 0x0001dfa0 with the totals walks MA 0x0001d700 and
// MA 0x0001d760.
TEST_F(MemHeaps, UsageAndTotals) {
    mem::Heap* b = nullptr;
    ASSERT_EQ(mem::createHeap(0, "A\\B", &b), mem::kOk);
    mem::Heap* a = b->parent;
    mem::Heap* root = mem::rootHeap();
    EXPECT_TRUE(mem::addUsage(b, 100));
    EXPECT_TRUE(mem::addUsage(b, 50));
    EXPECT_TRUE(mem::removeUsage(b, 100));
    EXPECT_EQ(b->bytesInUse, 50u);
    EXPECT_EQ(b->instances, 1u);
    EXPECT_EQ(b->peak, 150u);
    EXPECT_EQ(b->totalBytes, 50u);
    EXPECT_EQ(b->totalInstances, 1u);
    EXPECT_EQ(b->totalPeak, 150u);
    EXPECT_EQ(b->loopBytes, 300u); // twice each
    EXPECT_EQ(b->loopInstances, 4u);
    EXPECT_EQ(b->loopFreed, 200u);
    EXPECT_EQ(a->bytesInUse, 0u);
    EXPECT_EQ(a->totalBytes, 50u);
    EXPECT_EQ(a->totalPeak, 150u);
    EXPECT_EQ(a->loopBytes, 150u); // once on an ancestor
    EXPECT_EQ(a->loopFreed, 100u);
    EXPECT_EQ(root->totalBytes, 0xcc00u + 50u);
    EXPECT_EQ(mem::bytesInUse(b), 50u);
    EXPECT_EQ(mem::heapTotal(a), 50u);
    EXPECT_FALSE(mem::addUsage(nullptr, 1));

    // MA 0x0001e860 Mem::NewFrame: This Loop becomes Last Loop.
    mem::newFrame();
    EXPECT_EQ(b->lastLoopBytes, 300u);
    EXPECT_EQ(b->lastLoopInstances, 4u);
    EXPECT_EQ(b->lastLoopFreed, 200u);
    EXPECT_EQ(b->loopBytes, 0u);
    EXPECT_EQ(b->loopInstances, 0u);
    EXPECT_EQ(b->loopFreed, 0u);
}

// MA 0x0001e1c0: refused while anything below is charged; the release frees
// the first child chain.
TEST_F(MemHeaps, Destroy) {
    mem::Heap* b = nullptr;
    ASSERT_EQ(mem::createHeap(0, "A\\B", &b), mem::kOk);
    mem::Heap* a = b->parent;
    mem::addUsage(b, 8);
    EXPECT_EQ(mem::destroyHeap(a), mem::kErrorInUse);
    mem::removeUsage(b, 8);
    EXPECT_EQ(mem::destroyHeap(a), mem::kOk);
    EXPECT_FALSE(mem::findHeap("A", nullptr));
    EXPECT_EQ(b->flags, 0u);
    EXPECT_EQ(b->magic, mem::kHeapMagic);
    EXPECT_EQ(mem::destroyHeap(nullptr), mem::kErrorInvalid);
}

TEST_F(MemHeaps, FlagsAndAlignment) {
    mem::Heap* h = nullptr;
    ASSERT_EQ(mem::createHeap(0, "F", &h), mem::kOk);
    std::uint32_t alignment = 0;
    EXPECT_TRUE(mem::heapAlignment(h, &alignment));
    EXPECT_EQ(alignment, 8u);
    EXPECT_FALSE(mem::setHeapFlags(h, 0x20)); // only with the zero-fill bit
    EXPECT_TRUE(mem::setHeapFlags(h, 0x22));
    EXPECT_TRUE(mem::heapAlignment(h, &alignment));
    EXPECT_EQ(alignment, 32u);
}

using MemAlloc = Fresh;

// MA 0x0001e3f0 Mem::Init: the standard heaps and the nine pools.
TEST_F(MemAlloc, InitMakesHeapsAndPools) {
    EXPECT_TRUE(mem::init());
    std::string path;
    ASSERT_TRUE(mem::heapPath(mem::stringHeap(), &path));
    EXPECT_EQ(path, "$\\mgCore\\String\\");
    ASSERT_TRUE(mem::heapPath(mem::stlHeap(), &path));
    EXPECT_EQ(path, "$\\STL\\");
    ASSERT_TRUE(mem::heapPath(mem::osSlackHeap(), &path));
    EXPECT_EQ(path, "$\\OS\\Slack\\");
    const std::uint32_t shapes[mem::kPoolCount] = {0x40,  0x80,  0xc0,  0x100, 0x180,
                                                   0x1c0, 0x300, 0x400, 0x1000};
    for (int i = 0; i < mem::kPoolCount; ++i) {
        ASSERT_TRUE(mem::pool(i));
        EXPECT_EQ(mem::pool(i)->blockSize(), shapes[i]);
    }
    EXPECT_EQ(mem::pool(0)->pageBytes(), 0x20000u);
    ASSERT_TRUE(MemPool::slackHeap());
    EXPECT_EQ(MemPool::slackHeap()->instances, 9u);
}

// MA 0x0001ec50 mgAlloc / MA 0x0001ee20 mgFree: the charged size, the
// serial, the size buckets, the zero fill.
TEST_F(MemAlloc, ChargesTheOriginalSizes) {
    mem::Heap* h = nullptr;
    mem::init();
    ASSERT_EQ(mem::createHeap(0x7fffffff, "Test", &h), mem::kOk);
    const std::uint32_t before = mem::allocCount();
    void* p = mem::alloc(10, h);
    ASSERT_TRUE(p);
    EXPECT_EQ(mem::allocCount(), before + 1);
    EXPECT_EQ(h->bytesInUse, charged(10));
    EXPECT_EQ(h->bytesInUse, 0x40u);
    EXPECT_EQ(mem::allocationCounters().buckets[0], 1u); // a 0x30-byte block
    std::memset(p, 0xab, 10);
    void* q = mem::alloc(1000, h);
    EXPECT_EQ(h->bytesInUse, charged(10) + charged(1000));
    EXPECT_EQ(mem::allocationCounters().buckets[5], 1u); // 1000 + 0x24: < 0x800
    EXPECT_EQ(mem::countBlocks(before + 1), 2);
    EXPECT_EQ(mem::countBlocks(before + 2), 1);
    const auto dumps = mem::dumpBlocks(before + 1, h);
    ASSERT_EQ(dumps.size(), 2u);
    EXPECT_EQ(dumps[1].hex.substr(0, 9), "ab ab ab ");
    EXPECT_EQ(dumps[1].heapPath, "$\\Test\\");
    EXPECT_TRUE(mem::free(p));
    EXPECT_TRUE(mem::free(q));
    EXPECT_FALSE(mem::free(nullptr));
    EXPECT_EQ(h->bytesInUse, 0u);
    EXPECT_EQ(mem::allocationCounters().buckets[0], 0u);
    EXPECT_EQ(mem::allocationCounters().frameA, 2u);
    mem::newFrame();
    EXPECT_EQ(mem::allocationCounters().lastFrameA, 2u);
    EXPECT_EQ(mem::allocationCounters().frameA, 0u);

    mem::Heap* zero = nullptr;
    ASSERT_EQ(mem::createHeap(0, "Zero", &zero), mem::kOk);
    mem::setHeapFlags(zero, mem::kHeapZeroFill);
    void* z = mem::alloc(64, zero);
    std::uint8_t expect[64] = {};
    EXPECT_EQ(std::memcmp(z, expect, 64), 0);
    mem::free(z);
}

// Heaps with kHeapUsePools take small blocks from the pools.
TEST_F(MemAlloc, PoolHeaps) {
    mem::init();
    mem::Heap* h = nullptr;
    ASSERT_EQ(mem::createHeap(0x7fffffff, "Moe\\MoeEntity", &h), mem::kOk);
    h->flags |= mem::kHeapUsePools;
    void* p = mem::alloc(10, h); // 0x30 bytes: the 64-byte pool
    EXPECT_EQ(mem::pool(0)->liveBlocks(), 1u);
    EXPECT_EQ(mem::pool(0)->wastedBytes(), 0x10u);
    void* big = mem::alloc(5000, h); // larger than 4096: the system
    EXPECT_EQ(mem::allocationCounters().buckets[7], 1u);
    mem::free(p);
    EXPECT_EQ(mem::pool(0)->liveBlocks(), 0u);
    void* again = mem::alloc(12, h);
    EXPECT_EQ(again, p); // the block freed last comes back first
    mem::free(again);
    mem::free(big);
    EXPECT_EQ(h->bytesInUse, 0u);
}

TEST_F(MemAlloc, DuplicateAndReallocate) {
    mem::init(); // before it, the string heap is null and duplicate charges the current heap
    char* s = mem::duplicate("hello");
    ASSERT_TRUE(s);
    EXPECT_STREQ(s, "hello");
    EXPECT_EQ(mem::stringHeap()->bytesInUse, charged(6));
    auto* bigger = static_cast<char*>(mem::reallocate(100, s));
    ASSERT_TRUE(bigger);
    EXPECT_STREQ(bigger, "hello");
    EXPECT_EQ(mem::stringHeap()->bytesInUse, charged(100));
    mem::free(bigger);
    void* z = mem::allocZeroed(32);
    std::uint8_t expect[32] = {};
    EXPECT_EQ(std::memcmp(z, expect, 32), 0);
    mem::free(z);
}

TEST_F(MemAlloc, TooLargeIsRefused) {
    EXPECT_EQ(mem::alloc(mem::kMaxAllocation + 1), nullptr);
}

// MA 0x0001d790: the free memory sampled at each new frame; not positive as
// an int reads 0.
TEST_F(MemAlloc, FreeMemorySample) {
    EXPECT_EQ(mem::availablePhysicalMemory(), 0x04000000u);
    mem::setMemoryStatus({0x08000000, 0x80000});
    EXPECT_EQ(mem::availablePhysicalMemory(), 0x04000000u);
    mem::newFrame();
    EXPECT_EQ(mem::availablePhysicalMemory(), 0x80000u);
    mem::setMemoryStatus({0x08000000, 0x80000000});
    mem::newFrame();
    EXPECT_EQ(mem::availablePhysicalMemory(), 0u);
}

// MA 0x0001e010 Mem::DumpStats and MA 0x0001dab0.
TEST_F(MemAlloc, DumpStats) {
    mem::Heap* b = nullptr;
    ASSERT_EQ(mem::createHeap(0, "A\\B", &b), mem::kOk);
    mem::addUsage(b, 3 * 1024);
    printed().clear();
    mem::dumpStats("Title", &capture, 0);
    ASSERT_GE(printed().size(), 11u);
    EXPECT_EQ(printed()[0], "\n***\n*** Title\n***\n");
    EXPECT_EQ(printed()[1], "Global Memory Status\n");
    EXPECT_EQ(printed()[3], "  Phy Mem Total: 65536 KB\n");
    EXPECT_EQ(printed()[4], "   Phy Mem Free: 65536 KB\n");
    EXPECT_EQ(printed()[5], "   Phy Mem Used: 0 KB\n");
    EXPECT_EQ(printed()[6], "Heap Name ($=Default Heap)  In Use   Peak size Instances\n");
    EXPECT_EQ(printed()[8], "$                                51         51         1\n");
    EXPECT_EQ(printed()[9], "   A                              0          0         0\n");
    EXPECT_EQ(printed()[10], "      B                           3          3         1\n");

    printed().clear();
    mem::dumpStats(nullptr, &capture, 2);
    // Layout 2 has a conversion fewer than values: Peak KB shows the total
    // instances and the columns after it move one value along.
    EXPECT_EQ(printed().back(),
              "      B                           3          3         1        3     3        1   "
              "  6        2        0     0        0\n");
}
