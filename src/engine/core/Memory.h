#pragma once

// mgCore\Memory.cpp (MA 0x0001d700-0x0001efa0; boot map section 7): the
// engine's named heaps and its allocator.
//
// Heaps are accounting categories, not arenas: 256 descriptors in a fixed
// table, the root "$" first, the others created by path ("SoundMgr\\Voices")
// as a tree. Each counts the bytes and allocations charged to it, this frame
// and the last ("This Loop", "Last Loop"), and the totals of its subtree. The
// game charges its allocations to them through mem::alloc and moves usage
// between them with addUsage/removeUsage (the sound and texture code charge
// what the system allocator gave to their own heaps). Nothing in the game's
// logic reads the statistics back: they feed the debug dump (dumpStats) and
// the App's module-memory figures. What the game logic does read is the free
// physical memory sampled every frame (availablePhysicalMemory), which
// throttles particle emission, sub-object effects and building holes.
//
// The port keeps the API, the table, the heap names and every statistic as
// the original computes them, including its sizes (a block is charged its
// 32-bit header, alignment slack and size rounded to 4). The memory itself
// comes from the system allocator, or from the small-block pools for heaps
// with kHeapUsePools as in the original; the block headers are kept beside
// the blocks rather than in front of them, and the guard word is not written.
// Ported classes are ordinary C++ objects and do not allocate through here.

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace ma::engine {

class MemPool;

namespace mem {

inline constexpr std::uint32_t kHeapMagic = 0x656b696d; // 'mike'
inline constexpr int kHeapCount = 256;
inline constexpr std::size_t kHeapNameSize = 0x80;

// The HRESULT-like codes of the heap functions.
inline constexpr std::uint32_t kOk = 0;
inline constexpr std::uint32_t kErrorTableExists = 0x80010001;
inline constexpr std::uint32_t kErrorInvalid = 0x80010002;
inline constexpr std::uint32_t kErrorNoDescriptor = 0x80010003;
inline constexpr std::uint32_t kErrorExists = 0x80010005;
inline constexpr std::uint32_t kErrorInUse = 0x80010006;
inline constexpr std::uint32_t kErrorCorrupt = 0x80010009;

// Heap flags (descriptor +0x84).
inline constexpr std::uint32_t kHeapInUse = 0x1;
inline constexpr std::uint32_t kHeapZeroFill = 0x2;
inline constexpr std::uint32_t kHeapAlignmentShift = 4; // bits 4-7: alignment 8 << n
inline constexpr std::uint32_t kHeapUsePools = 0x1000;  // small allocations from the pools

// The largest allocation mem::alloc accepts without a Verify failure (64 MiB).
inline constexpr std::size_t kMaxAllocation = 0x4000000;

struct Block;

// A heap descriptor (0xcc bytes; the table is at 0x356750). Counts are the
// original's 32-bit words; instance counts can go below zero.
struct Heap {
    std::uint32_t magic = kHeapMagic;    // +0x00
    char name[kHeapNameSize] = {};       // +0x04, one path element
    std::uint32_t flags = 0;             // +0x84
    Heap* parent = nullptr;              // +0x88
    Heap* sibling = nullptr;             // +0x8c
    Heap* child = nullptr;               // +0x90, the newest child first
    std::uint32_t bytesInUse = 0;        // +0x94
    std::uint32_t instances = 0;         // +0x98
    std::uint32_t maxSize = 0;           // +0x9c, CreateHeap's limit (only shown)
    Block* blocks = nullptr;             // +0xa0, the live blocks, newest first
    std::uint32_t lastLoopBytes = 0;     // +0xa4
    std::uint32_t lastLoopFreed = 0;     // +0xa8
    std::uint32_t lastLoopInstances = 0; // +0xac
    std::uint32_t loopBytes = 0;         // +0xb0
    std::uint32_t loopFreed = 0;         // +0xb4
    std::uint32_t loopInstances = 0;     // +0xb8
    std::uint32_t totalBytes = 0;        // +0xbc, this heap and its subtree
    std::uint32_t totalInstances = 0;    // +0xc0
    std::uint32_t totalPeak = 0;         // +0xc4
    std::uint32_t peak = 0;              // +0xc8
};

// A live block (the original's 0x1c-byte header, 'mike' at +0).
struct Block {
    Heap* heap = nullptr;     // +0x04
    Block* next = nullptr;    // +0x08, older
    Block* prev = nullptr;    // +0x0c, newer
    std::uint32_t size = 0;   // +0x10, what the original's block occupies
    std::uint32_t serial = 0; // +0x14, the allocation number
    void* user = nullptr;     // +0x18
    // OpenMA: where the memory came from and the size asked for.
    void* base = nullptr;
    MemPool* pool = nullptr;
    std::size_t userSize = 0;
};

// MA 0x0001e110 Mem::InitHeapTable: clears the table, makes the root "$"
// (in use, limit 0x40000000) and the current heap, and charges the table's
// 0xcc00 bytes to it. kErrorTableExists when the table is already made.
std::uint32_t initHeapTable();
// The root "$" (the table's first descriptor), null before initHeapTable.
Heap* rootHeap();
// MA 0x0001e3d0 Mem::GetCurrentHeap: the heap allocations go to when none is
// given, making the table first. It is always the root: nothing in the
// executable changes it.
Heap* currentHeap();
// MA 0x0001d800 Mem::IsValidHeap: one of the table's descriptors, with its
// magic, once the table exists.
bool isValidHeap(const Heap* heap);

// MA 0x0001dd10: finds the heap at a path below the root ("" is the root),
// elements separated by backslashes (strtok: empty elements are skipped;
// only the path's first 128 characters count). False when the table is not
// made or an element is missing; `out` may be null.
bool findHeap(std::string_view path, Heap** out);
// MA 0x0001e220 Mem::CreateHeap: makes the heaps of the path that do not
// exist, each with `maxSize`, as the newest child of its parent, and returns
// the last made in `out`. Errors: kErrorInvalid (empty path, a path ending
// in a backslash), kErrorCorrupt (a descriptor lost its magic), kErrorExists
// (the whole path exists: `out` is then null, not the heap) and
// kErrorNoDescriptor (the table is full).
std::uint32_t createHeap(std::uint32_t maxSize, std::string_view path, Heap** out);
// OpenMA: what the class allocators inline (SceneNode::operator new MA
// 0x0004b5c0, Volume::operator new MA 0x0004c750, MoeAIState::operator new
// MA 0x001891c0, the spatial database's): while `heap` is null, CreateHeap
// of the path into it, then `flags` ORed into its flags. The original ORs
// without a check; here a heap CreateHeap did not give (the path existed)
// stays null and is asked for again next time.
void createHeapOnce(Heap*& heap, std::uint32_t maxSize, std::string_view path, std::uint32_t flags = 0);
// MA 0x0001e1c0: releases a heap whose subtree has nothing charged
// (kErrorInUse otherwise; kErrorInvalid for a bad heap). The release
// (MA 0x0001d910) frees the heap's first child chain and the heap itself;
// the other children keep pointing at the freed descriptor, as in the
// original.
std::uint32_t destroyHeap(Heap* heap);

// MA 0x0001ddb0: the bytes charged to the heap itself (0 for a bad heap).
std::uint32_t bytesInUse(const Heap* heap);
// MA 0x0001ddf0 Mem::GetHeapTotal: the bytes charged to its subtree.
std::uint32_t heapTotal(const Heap* heap);
// MA 0x0001de30: ORs `flags` into the heap's flags, but only when they
// include kHeapZeroFill; true when it did.
bool setHeapFlags(Heap* heap, std::uint32_t flags);
// MA 0x0001de70 Mem::GetHeapAlignment: 8 << flags bits 4-7.
bool heapAlignment(const Heap* heap, std::uint32_t* out);
// MA 0x0001dec0 (and MA 0x0001da10): the path from the root, each name
// followed by a backslash ("$\mgCore\String\").
bool heapPath(const Heap* heap, std::string* out);

// MA 0x0001df10 Mem::AddUsage: one more instance and `bytes` more on the
// heap, the totals (MA 0x0001d700) of it and every ancestor, its peak, and
// its This Loop counts (which the heap itself gets twice: once in the totals
// walk, once here). False for a bad heap.
bool addUsage(Heap* heap, std::uint32_t bytes);
// MA 0x0001dfa0 Mem::RemoveUsage: the reverse (MA 0x0001d760); the freed
// bytes of This Loop, counted twice on the heap itself as well.
bool removeUsage(Heap* heap, std::uint32_t bytes);

// MA 0x0001e3f0 Mem::Init: once, the table, the standard heaps
// ("mgCore\String", "STL", "OS", "OS\Slack") and the nine small-block pools
// (64 x 2048, 128 x 1024, 192 x 768, 256 x 512, 384 x 384, 448 x 256,
// 768 x 192, 1024 x 128, 4096 x 32). mem::alloc calls it.
bool init();
Heap* stringHeap();  // 0x003643c4 "mgCore\String" (mem::duplicate's default)
Heap* stlHeap();     // 0x003643c8 "STL"
Heap* osHeap();      // 0x003643cc "OS"
Heap* osSlackHeap(); // 0x003643d0 "OS\Slack"
inline constexpr int kPoolCount = 9;
MemPool* pool(int index); // 0x0036435c + 4 * index

// MA 0x0001ec50 mgAlloc: `size` bytes charged to `heap` (null: the current
// heap). An allocation above kMaxAllocation, or with a bad heap, is a Verify
// failure; the port then returns null. Zeroed when the heap has
// kHeapZeroFill.
void* alloc(std::size_t size, Heap* heap = nullptr);
// MA 0x0001ed50: alloc, then zeroed.
void* allocZeroed(std::size_t size, Heap* heap = nullptr);
// MA 0x0001eda0: a copy of the string (with its NUL) charged to `heap`,
// stringHeap() by default.
char* duplicate(const char* text, Heap* heap = nullptr);
// MA 0x0001ee20 mgFree. False for null (and in the port for a pointer
// mem::alloc did not return).
bool free(void* p);
// MA 0x0001eef0: a new block of `size` bytes in the old one's heap, the old
// contents copied up to the smaller size, the old block freed.
void* reallocate(std::size_t size, void* p);

// MA 0x0001e6b0: the number of allocations so far (each block's serial).
std::uint32_t allocCount();
// MA 0x0001eb90: the live blocks with a serial in [first, last] (last 0: up
// to allocCount()) in `heap` (null: the current heap), its children and its
// later siblings (MA 0x0001e900).
int countBlocks(std::uint32_t first, Heap* heap = nullptr, std::uint32_t last = 0);

// What MA 0x0001e990 prepares for one block: the first 16 bytes in hex
// ("%02x" per byte, three columns each), the bytes above 0x20 as text (else a
// space), and the heap's path. Retail prints none of it (the print is
// compiled out).
struct BlockDump {
    std::string hex;
    std::string text;
    std::string heapPath;
};
// MA 0x0001eeb0 (and MA 0x0001ebc0): the dumps of the live blocks with a
// serial in [first, last] (last 0: up to allocCount()) in `heap` (null: the
// current heap), its children and its later siblings.
std::vector<BlockDump> dumpBlocks(std::uint32_t first, Heap* heap = nullptr, std::uint32_t last = 0);

// A line of the statistics dump.
using Printer = void (*)(const char* line);
// MA 0x0001e010 Mem::DumpStats: the memory status and one line per heap,
// depth first (MA 0x0001dab0), in one of four layouts (0: in use, peak,
// instances; 1: and the totals; 2: and This Loop / Last Loop; 3: and the
// limit). `printer` null prints with Debug::Printf.
void dumpStats(const char* title, Printer printer, int mode);

// MA 0x0001e860 Mem::NewFrame: This Loop becomes Last Loop on every heap in
// use, the frame's allocation counts likewise, and (MA 0x0001d790) the free
// physical memory is sampled again.
void newFrame();

// The free physical memory as last sampled (0x0033d8b4; 64 MiB before the
// first sample). mgFX emission (0x0020f920), MAModSubObjectEffect
// (0x00120e70) and MABuilding::CutHole (0x00117380) scale down or skip work
// below 0x190000, 0x96000, 0x64000 and 0x1f4000 bytes.
std::uint32_t availablePhysicalMemory();

// OpenMA: the memory status the port reports in place of GlobalMemoryStatus
// (a development kit's 128 MiB total, of which `available` is free; 64 MiB by
// default, above every throttle). Set a lower value to emulate the
// console's memory pressure.
struct MemoryStatus {
    std::uint32_t totalPhysical = 0x08000000;
    std::uint32_t availablePhysical = 0x04000000;
};
MemoryStatus memoryStatus();
void setMemoryStatus(const MemoryStatus& status);

// The allocation-size counters (0x003643a0: < 64, < 128, < 256, < 512,
// < 1024, < 2048, < 4096, larger) of the blocks taken from the system, and
// the frame's allocation counts (this frame 0x00364394 / 0x00364390, last
// frame 0x0036439c / 0x00364398).
struct AllocationCounters {
    std::uint32_t buckets[8] = {};
    std::uint32_t frameA = 0;
    std::uint32_t frameB = 0;
    std::uint32_t lastFrameA = 0;
    std::uint32_t lastFrameB = 0;
};
const AllocationCounters& allocationCounters();

// OpenMA: forgets the table, the pools and every block (a block still live
// is freed), back to the state before the first call. For tests and the
// soft relaunch; the original never tears its heaps down.
void shutdown();

} // namespace mem
} // namespace ma::engine
