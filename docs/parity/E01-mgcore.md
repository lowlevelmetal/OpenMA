# Parity record: E01 (mgCore remainder: heaps, MemPool, DBNode databases, debug output, string table)

## Scope

Unit E01 of the port plan: the rest of the engine's core library that the
foundation modules did not take. The named heaps and their allocator
(`mgCore\Memory.cpp`), the small-block pool (`mgCore\MemPool.cpp`), the
debug output and Verify, the RuntimeClass root and the database objects
(`SerializeObj`, `DBNode`) with the databases that load DBNode streams into
node trees, the reference-counted resource root, the per-frame table, the
string table and the TIFF reader's helpers. The rumble mixer of the unit's
range is the input module's (`input::Rumble`, [input](input.md)).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/core/Memory.h/.cpp` | 262 / 874 | P | 0x0001d700-0x0001ef9f: heaps, statistics, mgAlloc / mgFree, block counts and dumps, the frame turnover, the free-memory sample |
| `src/engine/core/MemPool.h/.cpp` | 83 / 139 | P | 0x00027ad0-0x00027d4f |
| `src/engine/core/Debug.h/.cpp` | 49 / 85 | P | 0x00027a40-0x00027acf, 0x0001efa0-0x0001efe4 |
| `src/engine/core/RuntimeObj.h/.cpp` | 47 / 21 | P | the RT family's first four slots |
| `src/engine/core/SerializeObj.h/.cpp` | 49 / 23 | P | 0x0002d6e0-0x0002d75f, vtable 0x2e9a7c |
| `src/engine/core/RefCountedResource.h/.cpp` | 39 / 18 | P | 0x0002d760-0x0002d7cf, vtable 0x2e9a94 |
| `src/engine/core/DBNode.h/.cpp` | 139 / 215 | P | 0x0002c690-0x0002cfe7 (editor slots excluded), the tree functions 0x000128d0, 0x00022840, 0x00022960-0x00022c6f, vtable 0x2e9a0c |
| `src/engine/core/ObjectDB.h/.cpp` | 203 / 389 | P | 0x00022680-0x0002367e (the database part), and the base reader's functions of the moe range it uses (see "Foundation functions") |
| `src/engine/core/FrameHashTable.h/.cpp` | 43 / 35 | P | 0x00021e20-0x00021f53 |
| `src/engine/core/StringTable.h/.cpp` | 66 / 95 | P | 0x00027d50-0x00028372 |
| `src/engine/core/TiffStream.h/.cpp` | 77 / 98 | P | 0x001ff720-0x001ff9bf |
| `src/engine/core/RegisterE01.cpp`, `E01.regunit` | 18 / 1 | P | 0x00234440, 0x00234460 |
| `tests/engine/core/test_{memory,mempool,debug,dbnode,objectdb,core_misc}.cpp` | 1231 | O | unit tests |
| `tests/engine/core/test_retail_objectdb.cpp` | 135 | O | every retail `.ggf` and `.cbx` into node trees, gated on `OPENMA_GAME_DATA` |

Original address ranges (units.json): 0x128d0-0x12930, 0x1c680-0x1ca89,
0x1d790-0x1efe4, 0x21eb0-0x21f54, 0x22750-0x2285c, 0x22870-0x2367e,
0x27a40-0x28373, 0x2c690-0x2c6a6, 0x2c730-0x2c9b3, 0x2caef, 0x2cbc0-0x2cfe7,
0x2d6e0-0x2d7cf, 0x1ff720-0x1ff9c0, 0x234440-0x234473; 152 functions.

Classes: `SerializeObj` (0x2e9a7c, 6 slots, 0xc bytes), `DBNode` (0x2e9a0c,
12 slots, 0x48 bytes, secondary interfaces at +0xc editor attributes and
+0x10 tree links), `Class_2e9a94` = `RefCountedResource` (4 slots),
`Class_2e960c` = `DBNodeDB` (9 slots, 0x40 bytes; the base of GoGuiForm and
ChatterBoxDB), its base `Class_2e98d0` = `ObjectDB` (7 slots, 0x2c bytes),
`Class_2e99f4` (DBNode's +0x10 destructor-only interface, omitted per the
plan's rule 4.6).

How it was read: every function with REA's pseudocode; assembly for every
function with register arguments (Mem::AllocRaw, LinkBlock, mgFree,
CreateHeap, FindHeap, AddUsage, RemoveUsage, the TIFF helpers, the
DBNodeDB slots and tree functions, DBNode::LoadProperties) and for the
jump stubs (0x00022740, 0x00022750, 0x00022780, 0x00022790, read as bytes:
each is a five-byte `jmp` to the base reader's function). The four
bodies without a Ghidra function (0x00022e15, 0x00027fa5, 0x000280b7,
0x0002d71b) and the one-byte "functions" 0x0001c71c, 0x0001eaaf,
0x0001edfd, 0x00022a2f, 0x00027e2e, 0x0002caef are `nop` padding between
functions (read as bytes).

x87: the unit has no function on the x87 review list and no float
arithmetic of its own (the rumble mixer's floats are input's).

Review: a second reading against the assembly of Rumble::Start, Modify
and Update (the strength clamps and the running maximum compare ordered,
so a NaN strength is stored by Modify and never by Start, and never
raises the maximum: as `input::Rumble` does), Mem::AllocRaw, LinkBlock,
mgFree, RemoveUsage with its totals walk, FindHeap,
DBNode::LoadProperties (the links resolved through the node's owner at
+0x44), GiveChildrenToParent and DestroyNode found no difference beyond
the rows below. Every address of the unit's list is cited in the source
or in this record (`local/work/E01/coverage.py`: 126 in the source, the
other 26 here as ported elsewhere or padding).

## Functions

### Heaps and allocator (`engine::mem`, Memory.h)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `mem::Heap` | the 0xcc-byte descriptors at 0x356750 | verified | 256 descriptors, magic `'mike'`; fields in offset order (name, flags, parent / sibling / first child, in use, instances, limit, live blocks, Last Loop, This Loop, subtree totals, peak) |
| `mem::initHeapTable`, `rootHeap` | `0x0001e110 Mem::InitHeapTable` | verified | 0x80010001 when made; every descriptor cleared with its magic; the root "$" in use, limit 0x40000000, current; the table's 0xcc00 bytes charged to it. The 64 words at 0x356650 and the word at 0x356648 it also clears are read by nothing in the executable (not kept) |
| `mem::currentHeap` | `0x0001e3d0 Mem::GetCurrentHeap` | verified | the table made first; always the root (nothing writes 0x363354 but the table's initialisation) |
| `mem::isValidHeap` | `0x0001d800 Mem::IsValidHeap` | verified | |
| `mem::findHeap` | `0x0001dd10`, `0x0001d8a0` | verified | strtok on `\` over a 128-byte copy; each element among the in-use children of the previous heap (strcmp, case-sensitive); `""` is the root |
| `mem::createHeap` | `0x0001e220 Mem::CreateHeap`, `0x0001d830`, `0x0001d860` | verified | order of the checks: table, path non-empty and not ending in `\`, `*out = 0`, corrupt descriptor (0x80010009), the whole path exists (0x80010005, with `*out` left null), then each missing element made as its parent's newest child with the given limit (0x80010003 when the table is full) |
| `mem::createHeapOnce` | | openma | what the class allocators inline (SceneNode `0x0004b5c0`, Volume `0x0004c750`, MoeAIState `0x001891c0`, the spatial database's): CreateHeap while the heap pointer is null, then the flags ORed in; the original ORs without a null check |
| `mem::destroyHeap` | `0x0001e1c0`, `0x0001d9b0`, `0x0001d910` | verified | refused (0x80010006) while the child subtree (and the children's later siblings) has bytes or instances; one instance less; then the first child chain and the heap released. Other children keep pointing at the freed descriptor, as in the original (descriptors are a fixed table, so nothing dangles) |
| `mem::bytesInUse`, `heapTotal`, `setHeapFlags`, `heapAlignment`, `heapPath` | `0x0001ddb0`, `0x0001ddf0 Mem::GetHeapTotal`, `0x0001de30`, `0x0001de70 Mem::GetHeapAlignment`, `0x0001dec0` + `0x0001da10` | verified | setHeapFlags ORs only a value that includes the zero-fill bit 2; alignment `8 << bits 4-7`; the path is every name from the root, each followed by `\` |
| `mem::addUsage`, `removeUsage` | `0x0001df10 Mem::AddUsage`, `0x0001dfa0 Mem::RemoveUsage`, `0x0001d700`, `0x0001d760` (moe range) | verified | the heap's bytes and instances, then the totals walk over the heap and its ancestors (subtree bytes, instances, peak; This Loop bytes and count, or freed), then the heap's peak; the heap's own This Loop counts are added a second time after the walk (checked in the assembly: the heap itself counts every charge twice). False for a bad heap |
| `mem::init`, `stringHeap`, `stlHeap`, `osHeap`, `osSlackHeap`, `pool` | `0x0001e3f0 Mem::Init` | verified | once: counters cleared, the table, "mgCore\String", "STL", "OS", "OS\Slack", the size counters cleared, the nine pools (64 x 2048 ... 4096 x 32) made with the C runtime allocator. The debug break at an allocation number (0x364388, armed by 0x3643d4) is never armed; not kept |
| `mem::alloc` | `0x0001ec50 mgAlloc`, `0x0001eab0 Mem::AllocRaw`, `0x0001e890 Mem::AllocFromOS`, `0x0001e7f0 Mem::LinkBlock`, `0x0001e6c0 Mem::CountAllocBucket` | verified | Init when needed; the current heap for none, null for a bad one; the serial incremented; Verify "Requesting too much memory!" (line 0x117) above 64 MiB and "Invalid Heap pointer!" (0x120); the block size `round4(max(size, 1)) + alignment + 0x1c`; from the first pool large enough when the heap has 0x1000 and the size fits the 4096-byte pool, else from the system with the size counted in its bucket; linked first in the heap's live blocks with the serial; `(size + 0x1f) & ~0xf` charged; zero-filled with flag 2 |
| (same) | | deviation | the block's header is kept in a table beside the block rather than in front of it, and the guard word 0xff81ff81 is not written (no observable difference: nothing reads either but the leak walks, which the port's headers serve). The original goes on after the two Verify failures and faults; the port returns null. The system allocator's failure message uses error 8 |
| `mem::allocZeroed`, `duplicate`, `reallocate` | `0x0001ed50`, `0x0001eda0`, `0x0001eef0` | verified | duplicate charges `stringHeap()` by default, which is null before Init (the current heap then, as the original). reallocate copies up to the smaller of the sizes asked (the original copies its block's usable size, a few never-written bytes more) |
| `mem::free` | `0x0001ee20 mgFree`, `0x0001e7b0 Mem::UnlinkBlock`, `0x0001eb50 Mem::FreeToPoolOrOS`, `0x0001e740 Mem::UncountAllocBucket` | verified | false for null; unlinked (when first, the next block's back link is not cleared); a heap without 0x1000 frees to the system and uncounts the size; with it, a size above the largest pool goes to the system, else to the first pool large enough; `(size + 0x1f) & ~0xf` uncharged. OpenMA: a pointer mem::alloc did not return is refused (the original reads a header in front of it) |
| `mem::allocCount`, `countBlocks`, `dumpBlocks`, `BlockDump` | `0x0001e6b0`, `0x0001eb90`, `0x0001e900`, `0x0001eeb0`, `0x0001ebc0`, `0x0001e990` | verified | the serial range [first, last or the count], the heap (the current one by default) with its subtree and later siblings. Game::InitLevel (0x000cccd0) keeps the count and 0x000ccec0 dumps the blocks made since when there are more than one. The dump builds the hex and text of a block's first 16 bytes and its heap's path and prints nothing in retail (compiled out); the port returns them |
| (same) | `0x0001e990` | deviation | the original sleeps 50 ms whenever 250 ms passed since its last sleep while dumping, to let a debugger keep up; the port does not sleep. The original dumps up to 16 bytes of the block's usable size (with the default 8-byte alignment the asked size rounded up to 4, at least 4), the port up to 16 of the asked size: the bytes between were never written |
| `mem::dumpStats`, `Printer` | `0x0001e010 Mem::DumpStats`, `0x0001dab0` | verified | the title box, the memory status (total less 64 MiB, free, used), the four layouts' headers, one line per heap depth first, indented three columns a level (at most 25). Layouts 2 and 3 have one conversion fewer than values, so their last value is never printed and the columns after "Peak KB" of layout 2 show the next value along; kept. The printer takes finished lines (the original's is printf-like; Debug::Printf by default) |
| `mem::newFrame` | `0x0001e860 Mem::NewFrame`, `0x0001d790 Mem::UpdateFrameStats` | verified | the frame's two allocation counts to last frame; This Loop to Last Loop on every heap in use; the free memory sampled (a value not positive as an int reads 0) |
| `mem::availablePhysicalMemory`, `memoryStatus`, `setMemoryStatus` | 0x33d8b4, GlobalMemoryStatus (XAPI) | deviation | 64 MiB before the first sample, as the data initialises it. The port reports a development kit's 128 MiB with 64 MiB free instead of the console's real free memory, so mgFX emission (0x0020f920: nothing below 0x96000 bytes, scaled below 0x190000), MAModSubObjectEffect (0x00120e70: below 0x64000) and MABuilding::CutHole (0x00117380: below 0x1f4000) never throttle; `setMemoryStatus` emulates the console's pressure |
| `mem::allocationCounters` | 0x3643a0-0x3643bc, 0x364390-0x36439c | verified | eight buckets of system allocations, two per-frame counts (both counted by CountAllocBucket) and their last-frame copies |
| `mem::shutdown` | | openma | tests and the relaunch: everything back to the start |

### MemPool (MemPool.h)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MemPool::MemPool` | `0x00027c60 MemPool::MemPool`, `0x00027ad0` | verified | the block size rounded up to 16, the page `size * count` rounded up to 4 KiB, `(page - 4) / size` blocks a page (the last 4 bytes are the page link); the slack heaps "mgCore\PoolSlack", "...\Unused", "...\Wasted" made by the first pool, one instance of the first per pool |
| `MemPool::alloc` | `0x00027cc0 MemPool::Alloc`, `0x00027bb0 MemPool::Grow` | verified | a page when no block is free: its blocks chained in address order, charged to the pool's heap if set and to Unused, the page count; the first free block; the live count; `size_block - size` to the waste count and to Wasted, the block size off Unused (each as an add and a remove of zero, so the instances balance) |
| `MemPool::free` | `0x00027b30 MemPool::Free` | verified | null ignored; the block to the front of the free list (handed out first again); the reverse charges |
| `MemPool::setHeap` | `0x00027ba0` | verified | |
| (pages) | VirtualAlloc | deviation | pages come from `new` and are linked in a vector rather than through their last 4 bytes; a pool frees its pages when destroyed (the original's live as long as the process). A failed page allocation dumps the statistics and fails the Verify "mgAlloc Failed!" (line 0xd4) as the original, then returns null |

### Debug output and Verify (Debug.h)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `debugPrintf` | `0x00027a80 DebugPrintf` | verified | at most 0x3fc characters (_vsnprintf's count), to the sink at 0x33d910 |
| `debugPrintfDirect` | `0x00027a40 Debug::Printf` | verified | the same, straight to the debugger |
| `debugOutput`, `setDebugOutput` | `0x00027ac0 Debug::Output` (OutputDebugStringA) | inferred | the debugger's output becomes the log at debug level |
| `setVerifyHook`, `verify` | `0x0001efa0 SetVerifyHook`, `0x0001efb0 Verify` | verified | `%s(%d) : *** Verify failure ***  "%s" \n` through DebugPrintf, then the hook (App::Init installs 0x000116c0, which relaunches the game: G01). OpenMA also logs a warning |

### Object model (RuntimeObj.h, SerializeObj.h, RefCountedResource.h, DBNode.h)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `RuntimeObj` (`runtimeClass`, `className`, `classId`, destructor) | RT slots 0-3; slot 1 `0x001167a0`, slot 2 `0x0001d0a0` | verified | the descriptor is the moe class table's entry; the shared slot bodies are inline defaults |
| `RuntimeObj::isKindOf`, `runtimeClassNamed` | `0x0001d060 RuntimeObj::IsKindOf` | verified | through `moe::isKindOf` (foundation) |
| `SerializeObj::SerializeObj`, destructor, `create`, `runtimeClass`, `loadProperties`, `saveProperties` | `0x0002d700`, `0x0002d6f0`, `0x0002d720`, `0x0002d740 SerializeObj::Create`, `0x0002d6e0`, slots 4-5 `0x00071750` | verified | both ids 0; Load/Save return true |
| `RefCountedResource` (constructor, `refCount`, `addRef`, `release`, destructor) | `0x0002d760`, `0x0006b910`, `0x0002d770 RefCountedResource::AddRef` and `0x0002d780 RefCountedResource::Release` (named SerializeObj::AddRef / Release before), `0x0002d7a0`, `0x0002d7b0` | verified | the count from 0; Release deletes the object when the count drops below one and returns the new count. vtables map 8.1: no RT vtable holds AddRef/Release; the names should change |
| `DBNode::DBNode`, destructor, `create`, `runtimeClass`, `typeDescription`, `setOwner`, `initialize`, `release`, `isValidChild` | `0x0002c760 DBNode::DBNode`, `0x0002c820`, `0x0002c8f0`, `0x0002c800`, `0x0002c810`, `0x0002c730`, `0x0002c740`, `0x0002c890 DBNode::Create`, `0x0002c690`, `0x0002c6a0`, `0x0002c7f0`, slots 6, 7, 10 | verified | links, the unknown word +0x20, name, hash, flags, list links and owner 0; +0x38 (component) 1; "Base Node Object". Slot 11 (`return true`, never overridden) not declared; the editor interface (+0xc: DeclareAttributes 0x0002c6b0, SetAttribute 0x0002ca90, GetAttribute 0x0002caf0) not ported |
| `DBNode::setDescription` | `0x0002c910` | verified | the name to its first NUL and `HashName(name, no case)` |
| `DBNode::loadProperties` | `0x0002cbc0 DBNode::LoadProperties` | verified | "Description" with the current name as default, the hash; a component reads "CompParent", "CompChild", "CompSibling" (uint32, default 0) in that order and resolves each through its owner's `findLoadingNode` (a missing link therefore looks up stream id 0); true. OpenMA: a node without an owner gets null links (the original faults) |
| `DBNode::saveProperties` | `0x0002cdf0 DBNode::SaveProperties` | verified | the mirror image with the linked nodes' run-time ids |
| `DBNode::detach`, `attachTo`, `giveChildrenToParent` | `0x00022960`, `0x00022a30`, `0x00022ae0` (called on the +0x10 interface) | verified | detach: first child or the sibling before it re-linked (a node not among its parent's children leaves the chain alone); attachTo: detached first, then first child, or appended (keeping the node's own sibling link when it had no parent); giveChildrenToParent: each child detached (twice when still attached) and appended to the parent's children |
| `DBNode::traversePreOrder`, `traversePostOrder`, `initializeTree`, `releaseTree` | `0x000229c0`, `0x000128d0 DBNode::TraversePostOrder`, `0x00022c10`, `0x00022c40`, `0x00022840` | verified | pre-order: the node, then (unless the filter refuses it) the children; post-order: the children (unless the filter refuses), then the node; both read the next sibling before walking a child and stop at the first false. Initialize / Release over a subtree pre-order, Initialize's answer ignored |

### The databases (ObjectDB.h)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `ObjectDB::ObjectDB`, destructor | `0x0002a7e0`, `0x0002a550`, `0x0002a730`, `0x0002a280` (moe range) | verified | records, stream type 0, id map; the destructor clears the map and the records |
| `ObjectDB::createObject`, `instantiate` | `0x0002a050` (moe range), `0x0001d230 ClassRegistry::CreateInstanceById`, `0x0001d000` | verified | the registry's factory by class id; null for an unregistered class. The original asks whether the object is a SerializeObj and ignores the answer; the port refuses such an object (deviation without effect: every RT class of the data derives from DBNode). `instantiate` is OpenMA's hook for tools and tests |
| `ObjectDB::bindObject`, `saveObjectId` | `0x0002bcb0` via `0x00022780`, `0x0002a5c0` via `0x00022790` (moe range) | verified | "SerializeObj::ID" (uint32, default 0) to the stream id, then the run-time id; the run-time id written back |
| `ObjectDB::insertIntoIdMap`, `removeFromIdMap`, `findById`, `setStreamType` | `0x0002a750`, `0x0002a6c0`, `0x0002a660`, `0x0002a350`, `0x0002a0a0` (moe and vfs ranges) | verified | operator[] (replaces); erase by run-time id; `HashName(name)` (0 for ""). The map is not iterated, so `std::unordered_map` stands for the 100-bucket hash map |
| `ObjectDB::read`, `records` | `0x0002c1f0 DBNodeStream::Read` (the loading half; moe ported the framing), `0x00023fb0`, `0x00022cd0` | verified | records cleared; then, in record order: create (slot 4) for each record; bind (slot 5) for all; register (slot 1) for all; the object's LoadProperties for all, the first failure calling abort (slot 3) and giving null; finish (slot 2) for all; the first object returned |
| (same) | | deviation | the stream is parsed whole first (`moe::readDBNodeStream`, which checks the type): a malformed stream, or an object no class makes (where DBNodeDB's create faults in the original, as it would on TacticalMap.ggf's unregistered id 0x94204817), calls abort before any object exists, where the original has already made the objects of the records before the error and leaves them listed, unbound. After an abort the records forget the destroyed objects |
| `ObjectDB::loadFile` | `0x0002c5b0 ObjectDB::LoadFile` via `0x00022750`, `0x0002a080` (vfs range) | verified | StreamIO opened with flag 1; null when it does not open. The original reads through the stream as it parses; the port reads the file first |
| `DBNodeDB::DBNodeDB` | `0x00022680` (core range) | verified | no root, no nodes, next id 1, +0x3c 0, stream type `HashName("DB")` (GoGuiForm sets 0, ChatterBoxDB "ChatterBox") |
| `DBNodeDB::~DBNodeDB` | `0x00023660`, `0x00023600` | verified | destroyTree(false), then the base |
| (same) | | deviation | the nodes still listed afterwards (not under the root; all of them for a database without a root) are deleted; the original leaks them |
| `DBNodeDB::registerObject` | `0x00022c70` (slot 1) | verified | loading flag 2; the stream id as run-time id unless a listed node has it as its run-time id, else `nextFreeId()`; into the id map. As every node of a load is listed with its stream id as run-time id by then, every loaded node gets a fresh id (1, 2, 3 ... for a first load) |
| `DBNodeDB::finishObject`, `abortLoad`, `createObject`, `onNodeDestroyed`, `createNode` | `0x00022760` (slot 2), `0x00023590` (slot 3), `0x00022900` (slot 4), `0x00022740` (slot 8, jump to `0x0002a660`), `0x000226e0` | verified | finish clears the loading flag; abort destroys every listed loading node in list order; create appends the node to the list after setting its owner (slot 9). The IsKindOf(DBNode) checks of the original are ignored there; the port refuses a non-DBNode (deviation without effect) |
| `DBNodeDB::findLoadingNode`, `findNode`, `nextFreeId`, `unlinkNode` | `0x00022710` (core range), `0x00022b50` + `0x00022820`, `0x00022be0`, `0x000227a0` | verified | by stream id among loading nodes; by run-time id in the list, or post-order through the root's children then the root (the found node kept in the global 0x36537c, as the port's file-static); the smallest unused id from the counter (0 skipped), the counter left at it; the list unlink |
| `DBNodeDB::destroyNode`, `destroyTree`, `destroySubtree` | `0x00022d50`, `0x000234a0`, `0x00023530` | verified | destroyNode (unless the node is `keep`): owner's slot 8, Release, flag 4 cleared, children to the parent and detach when it has a parent, off the owner's list, deleted; destroyTree: the root's children's subtrees post-order, then the root unless kept, root cleared unless kept, counter 1; destroySubtree: the children's subtrees, a call that keeps the node, then the node |
| (same) | | deviation | a node destroyed without a parent leaves its children pointing at it in the original; the port clears their parent links (nothing live reads them: the trees destroyed this way are destroyed whole). A node without an owner is deleted plainly (the original faults) |
| `DBNodeDB::root`, `setRoot`, `firstNode`, `lastNode` | +0x2c, +0x30, +0x34 | openma | accessors for the subclasses |

### Other

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `FrameHashTable::get`, `create`, `destroy`, `clear` | `0x00021f40`, `0x00021eb0`, `0x00021e20` and `0x00021e50` (vfs range) | inferred | lazily created; Create destroys any table first. Every caller but the App's per-frame clear only fetches it (its uses compiled out); what its 0x30-byte nodes held is unknown, so the port's map stores nothing |
| `StringTable::StringTable` (both), `init` | `0x000282b0`, `0x00028310`, `0x00027d50` | verified | 256 KiB by default; "mgCore\StringResource" found or made when no heap is given; its 0x408-byte CRC table and the pool charged to the heap; "MGI\0" at offset 0; 4 used |
| `StringTable::add`, `addFrom`, `at`, `find` | `0x00028160`, `0x00028210 StringTable::AddFrom` (named StringTable::GetAt before), `0x00027e10`, `0x00027e30`, `0x00028050`, `0x00027fb0` | verified | the CRC-32 of the string (case-sensitive) finds a stored copy; else stored at the used mark, the pool grown by 0x10000 when `used + length + 1` exceeds it (signed compare), the mark advanced to the next multiple of 4 |
| (same) | | deviation | the pool grows until the string fits (the original grows once and would overrun with a string over 64 KiB); a string taken from the pool itself is copied before the pool moves |
| `StringTable::~StringTable` | | openma | frees the pool |
| `tiff::isTiffStream` | `0x001ff720 IsTIFFStream` | verified | "II", 42, first directory inside the stream; position restored |
| `tiff::tiffHeap` | `0x001ff790` | verified | the bitmaps' heap "mgCore\Graphics\Bitmap" (as `mgBitmap::mgBitmap`, 0x001fb900, fmt range, makes it), once. OpenMA: looked up again after `mem::shutdown` |
| `tiff::readFirstDirectory` | `0x001ff880` | verified | header checked only when 8 bytes were read; the count (a short) and its 12-byte entries |
| (same) | | deviation | entries returned rather than in a block of the bitmap heap; a short header seeks to 0 (the original to an unread value); a negative count fails |
| `tiff::readStrips` | `0x001ff950` | verified | each strip from its offset, back to back |
| `tiff::swapRedBlue` | `0x001ff800` | verified | bytes 0 and 2 of every pixel, rows from the top, through GetPixel / SetPixel |
| `registerE01` | `0x00234440 StaticInit_Register_DBNode`, `0x00234460 StaticInit_Register_SerializeObj` | verified | the two factories (the registration itself is B01's table) |

### Ported elsewhere

| MA | Ported by | Notes |
| --- | --- | --- |
| `0x0001c680 Rumble::ClearEffects`, `0x0001c6c0 StopAll`, `0x0001c720 Modify`, `0x0001c7e0 Start`, `0x0001c8d0 StopPort`, `0x0001c920 Update` | `input::Rumble` ([input](input.md)) | the input foundation's port, re-read against the pseudocode for this unit: the pending-request drop, the global running maximum and the pause latch agree; its tests (`tests/input/test_parity_input.cpp`, `RumbleRunningMaximumCrossesPorts` and the others) are the unit test the plan asks for |
| `0x00022db0`, `0x00022e20`, `0x00022e90`, `0x00022f00`, `0x00022f70`, `0x00022fe0`, `0x00023050`, `0x000230c0`, `0x00023120`, `0x00023190`, `0x00023200`, `0x00023270`, `0x00023320`, `0x000233c0`, `0x00023430` | `moe::Variant::make*` | the Variant setters of types 1-8, 16, 10, 11, 14, 12, 15, 13: the slot written in place when the type matches, else the blob freed, the string emptied, the type set, then the slot; the port's values are made whole (the slots of other types are never read after a type change) |
| `0x00022d00`, `0x000228d0`, `0x000228b0`, `0x00022a90` | `moe::Variant::reset`, the blob's `std::vector` | Variant::Reset, the blob free, the blob holder's free and assign |
| `0x0002c950` | `moe::Variant::makeString` | a string Variant of a `std::string` (39 callers' LoadProperties defaults) |
| `0x00022cd0` | `std::vector` | destroys a range of ObjectDB records |
| `0x00022870` | `ma::Transform`'s copy assignment (core) | copies 0x20 bytes of a dirty source and 0x60 of a clean one; the port copies the cached matrix too, which a dirty destination rebuilds before use |

### Foundation functions ported here

The DBNode databases' base reader and a few neighbours lie in the address
ranges units.json gives the foundation modules, which did not port them
(moe ported only the stream's framing; its record lists the loading half
as missing). They are methods of E01's classes, so E01 ports them:

| MA | Range | Ported as |
| --- | --- | --- |
| `0x00022680`, `0x000226e0`, `0x00022710`, `0x00022740` | core | `DBNodeDB::DBNodeDB`, `createNode`, `findLoadingNode`, `onNodeDestroyed` |
| `0x0002a7e0`, `0x0002a550`, `0x0002a730`, `0x0002a280`, `0x0002bcb0`, `0x0002a5c0`, `0x0002a660`, `0x0002a750`, `0x0002a6c0`, `0x0002a350`, `0x00023fb0`, `0x0002c5b0 ObjectDB::LoadFile`, the loading half of `0x0002c1f0` | moe | `ObjectDB` |
| `0x0002a050`, `0x0002a080`, `0x0002a0a0`, `0x00021e20`, `0x00021e50` | vfs | `ObjectDB::createObject`, `loadFile`, `setStreamType`; `FrameHashTable::destroy`, `create` |
| `0x0001d700`, `0x0001d760` | moe | the totals walks of `mem::addUsage` / `removeUsage` |

`0x0001d0b0` operator new, `0x0001d0d0` operator new (heap), `0x0001d0e0`
operator delete and `0x0001d0f0` (moe range) are mgAlloc and mgFree again;
ported classes use C++'s new and delete, and code that wants the original's
accounting calls `mem::alloc` / `mem::free`.

## Missing

| MA | What | Needs |
| --- | --- | --- |
| `0x001ff9c0 TiffReader::Load` (fmt range) and mgBitmap | the TIFF reader that uses the helpers | not needed by retail data (no TIFF on the disc) |
| `0x0002c6b0`, `0x0002ca90`, `0x0002caf0` | DBNode's editor attributes | optional (debug inspector) |

## Tests

- `test_memory`: the table and root, paths and error codes, the descriptor
  limit, the totals and the double This Loop counts, destroying, the
  standard heaps and pools, the charged sizes and buckets, pool heaps and
  LIFO reuse, duplicate / reallocate, the 64 MiB refusal, the free-memory
  sample, the dump's lines in layouts 0 and 2.
- `test_mempool`: block and page sizes, address order, reuse of the last
  freed block, a second page, the slack heaps' charges.
- `test_debug`: Verify's text and hook, the 0x3fc limit.
- `test_dbnode`: class and defaults, the name hash, Load/Save, attach,
  detach, hand-over, the two walk orders with filter and stop,
  Initialize/Release over a tree, the reference count.
- `test_objectdb`: a hand-built stream loaded into a tree (links by stream
  id, fresh run-time ids, the id map, the in-tree search), the stream type,
  zero ids, destroyTree with and without the root, destroySubtree, the
  hand-over on destroy, a failed LoadProperties rolled back, the registry's
  factories, nextFreeId.
- `test_core_misc`: the string table, the per-frame table, the TIFF helpers
  on a synthetic TIFF, ObjectDB::LoadFile from a host drive.
- `RetailObjectDB.EveryDBNodeStreamLoadsIntoTrees` (game data): every
  distinct `.ggf` (107 files, 2,003 nodes) and `.cbx` (4, 1,277) loads into
  a DBNodeDB of plain DBNodes; ids unique and non-zero, every stream id
  present, each file one consistent tree rooted at its first object.

## Summary

69 rows: verified 54, fixed 0, deviation 9, inferred 2, open 0, openma 4.
Ported elsewhere: 6 rows (28 functions). Missing: 2 rows.
