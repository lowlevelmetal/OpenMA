# Parity record: E17 (Moe pathfinding and the AI state machine)

## Scope

Unit E17 of the port plan: the AI's path graphs (`MoePathGraph`, the `.map`
mech and road maps), their nodes and quadrants (`MoePathNode`,
`MoePathQuadrant`), the A* solver (`MoeAStar`) and the path a unit follows
(`MoePath`), and the hierarchical state machine every AI brain and state is
built on (`MoeAIStateMachine`, `MoeAIState`, `MoeAIBrainRoot`). The game's
brains (G11) and its 26 states (G12, G42) derive from these.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/ai/MoePathNode.h/.cpp` | 125 / 206 | P | `MoePathNode` (vtable 0x320694, 0x34 bytes), `MoePathQuadrant` (vtable 0x32070c, 0x8c bytes), `pathDistance` |
| `src/engine/ai/MoePathGraph.h/.cpp` | 147 / 319 | P | `MoePathGraph` (vtable 0x320648, 0x3c bytes): load, save, links, nearest node, the query scratch vector of slot 376 |
| `src/engine/ai/MoeAStar.h/.cpp` | 127 / 231 | P | `MoeAStar` (vtable 0x3204ac, 0x60 bytes): Search, the open list's heap, the records |
| `src/engine/ai/MoePath.h/.cpp` | 45 / 37 | P | `MoePath` (0x20 bytes) |
| `src/engine/ai/MoeAIStateMachine.h/.cpp` | 144 / 208 | P | `MoeAIStateMachine` (vtable 0x3206a0), `MoeAIState` (0x3206b4), `MoeAIBrainRoot` (0x32065c) |
| `src/engine/ai/E17Pending.h/.cpp` | 37 / 28 | O | the pending stubs into fmt (the INI file's path load and writer) |
| `src/engine/ai/RegisterE17.cpp`, `E17.regunit` | 15 / 1 | O | the registration: slot 376's static initialiser |
| `src/core/Random.h/.cpp` (`crtRand()`) | | P | the shared `rand()` stream, added to core with this unit (see core.md) |
| `tests/engine/ai/*` | 1062 | O | unit tests; `test_retail_pathfinding.cpp` is gated on `OPENMA_GAME_DATA` |

Original address ranges: 0x1891c0-0x189212, 0x215420-0x2164ea,
0x219dd0-0x21b02d, 0x21b1d0-0x21c690 (80 functions: the plan's 78 and
MoePathGraph's 0x219dd0 and 0x219e10, which it first gave E16 and the
review moved here), and the body without a
function at 0x216465 (`FUN_00216465`: the NOP padding 0x216463-0x21646f
after Search's last jump, nothing to port). Maps: ai.md 2.1, 2.2, 2.7;
vtables.md 7.7; numerics.md 8; census.md 4.11.

Every function was read with REA: the assembly of every function that does
floating point or whose pseudocode lost detail (Search, DistanceCost,
FindNearestNode, the quadrant's Contains, the heap helpers, BuildPath,
AddNode, ReadNodes, ReadQuadrants, Load, the node writer, the state
machine's Think, SetSubState, SelectBestSubState, ForceSubStateByKey and the
slot bodies), the pseudocode for the rest. The vtables were read from the
executable: MoePathGraph {0x21ae30, 0x21ab00, 0x21ae50, 0x219e70};
MoeAIBrainRoot {0x21b3b0, 0x21b9d0, 0x21b930, 0x21c1b0, 0x21be20, 0x21b390,
0x21b3a0, 0x117e0}; MoePathNode {0x21b5d0, 0x21b820, 0x21b3d0};
MoeAIStateMachine {0x21be00, 0x21b9d0, 0x21b930, 0x21c1b0, 0x21be20};
MoeAIState {0x21c190, 0x21b9d0, 0x21b930, 0x21c1b0, 0x21be20, 0x21b9f0,
0x21c280, 0x11b40, 0x21b910, 0x21b900}; MoePathQuadrant {0x21c4f0,
0x21c5b0, 0x21c300, 0x21c290}; MoeAStar {0x216090}.

x87: E17 has no function on the x87 review list. Where floats are stored:

* Search (0x216090): the budget is `float(ms * 0.001f)` (FMUL m32, FSTP
  m32); the start's f and h are the heuristic's ST0 stored twice (FST, FSTP);
  a neighbour's g is `float(cost + parent.g)`; its h is
  `float(heuristic * 1.5f)` stored with FST and its f is
  `float(heuristic * 1.5f + g)` from the unrounded product and the stored g.
  The comparisons keep their polarity: a known record is kept when its g is
  lower or equal (NaN updates); the budget check runs unless the budget is
  exactly 0 and stops when `budget < elapsed`.
* DistanceCost (0x2155a0) and FindNearestNode (0x21a170): the differences
  on the x87, `(dz*dz + dy*dy) + dx*dx` stored as the float argument of
  Math::SqrtClamped, its result unrounded; FindNearestNode stores the best
  distance as a float and compares the next one, unrounded, strictly below
  it; the radius check is `d <= radius` (NaN fails) and skipped for a
  radius of exactly 0.
* MoePathQuadrant slot 3 (0x21c290): dz is stored as a float (FSTP m32), dx
  stays on the stack.
* The heap (0x2154d0, 0x215530): `FCOMP`/`TEST AH,41h`: a parent or child
  moves only when its f is greater (ordered).
* The writers widen the floats to doubles for printf (FLD m32, FSTP m64).

Random numbers (numerics.md 8): SelectBestSubState draws `rand() % count`
from the C runtime's one stream, core's `crtRand()`, which the original's
other callers (G02, G30, E12) share in call order; it draws only when a
sub-state can run.

Not kept, because nothing reads them: the debug global 0x525488 (the last
neighbour Search looked at), MoeAIState's current-pool global 0x525e9c and
its heap's flag 0x1000, mgTimer::GetTotalSeconds's result at the end of
Search, and MemoryUsage's result at the end of Load.

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `pathDistance` | the sequence inlined in `0x002155a0` and `0x0021a170` | verified | |
| `MoePathNode::MoePathNode` | `0x0021b560 MoePathNode::MoePathNode` | verified | all zero |
| `MoePathNode::~MoePathNode` | `0x0021b5d0` (scalar deleting), `0x0021b590` | verified | |
| `MoePathNode::read` (slot 1) | `0x0021b820 MoePathNode::Read` | verified | "%d %d %d %f %f %f %d %d" into id +8, type +4, flags +0x30, position, count, owner +0x2c, at least 7 fields; link lines refused only when nothing matches. The original keeps the ids in the link vector until linking and its first id is uninitialised (OpenMA: beside it, and 0) |
| `MoePathNode::write` (slot 2) | `0x0021b3d0 MoePathNode::Write` | inferred | the order and the results checked as the listing gives them; printf's `%f` by `std::format("{:f}")` (the same digits for the values involved; the 2002 C runtime's own rounding is not checked). `IniFile::AddLine` is pending (fmt) |
| `MoePathNode::copyFrom` | `0x0021b5f0` | verified | not the owner +0x2c nor the handle +0x28; the links appended |
| `MoePathNode::addNeighbour` | `0x0021b670` | verified | |
| `MoePathNode::removeNeighbour` | `0x0021b490` | verified | the first match |
| `MoePathNode::linkNeighbours` | `0x0021b6d0` | verified | through `nodeOrQuadrantById`; unknown and repeated ids drop out |
| `MoePathNode::memoryUsage` | `0x0021b470` | verified | |
| `MoePathQuadrant::MoePathQuadrant` | `0x0021c430` | verified | |
| `MoePathQuadrant::~MoePathQuadrant` | `0x0021c4f0` (scalar deleting), `0x0021c460` | verified | `0x00065eb0` (E13's in the plan) is the `vector<int>` destructor STLport instantiated once, replaced by `std::vector` |
| `MoePathQuadrant::read` (slot 1) | `0x0021c5b0` | verified | MoePathNode::Read, then exactly 7 fields: centre and half extents (OBB::SetAxisAligned, core `Obb::setAxisAligned`, MA 0x001f8600) and the entry count; `0x000664f0` (E13's in the plan) is `vector<int>::push_back`, replaced by `std::vector` |
| `MoePathQuadrant::write` (slot 2) | `0x0021c300` | inferred | as the node's; comment "Number of entry nodes" |
| `MoePathQuadrant::contains` (slot 3) | `0x0021c290` | verified | `-ex <= dx < ex`, `-ez <= dz < ez`, dz rounded to float; a test checks a value where the rounding decides |
| `MoePathQuadrant::linkEntries` | `0x0021c510` | verified | through `nodeById` |
| `MoePathQuadrant::removeEntry` | `0x0021c3e0` | verified | |
| `MoePathQuadrant::memoryUsage` | `0x0021c3c0` | verified | 0x8c + 4 per entry and entry id (not the links) |
| `MoePathGraph::MoePathGraph` | `0x0021af80 MoePathGraph::MoePathGraph` | verified | the id hash's 100 buckets are an `unordered_map` (only looked up); the "Pathfinding" heap (64 MiB) through E01's `mem::findHeap`/`createHeap`; the graph count 0x5254b0 |
| `MoePathGraph::~MoePathGraph` | `0x0021ae30` (scalar deleting), `0x0021abf0` | verified | the last graph destroys the heap (E01's `mem::destroyHeap`) |
| `MoePathGraph::reset` (slot 1) | `0x0021ab00` | verified | |
| `MoePathGraph::load` (slot 2), `finishLoad` | `0x0021ae50 MoePathGraph::Load` | verified | clear, a new spatial database (E18's LQTSDS, `0x00203620`/`0x00203820`: 4096, depth 7, at the origin), IniFile::Load (pending: fmt has no path load), ReadQuadrants then ReadNodes; then the largest id (`computeMaxId`, 0x00219e10), the memory sum computed and dropped, the node list emptied (the tools' flag 0x5254b4 is never set in retail) and the id hash emptied; any failure clears again |
| `MoePathGraph::loadBytes` | | openma | Load with the file's bytes in hand |
| `MoePathGraph::save` (slot 3) | `0x00219e70 MoePathGraph::Save` | verified | the writer (`IniFile::AddSection`, `AddLine`, `Save`) is pending (fmt); after a load the node list is empty, so the original saves no nodes |
| `MoePathGraph::clear` | `0x0021a720` | deviation | the original deletes what its spatial database holds (QueryAll, slot 8) with a bare operator delete, then the quadrants and the database; OpenMA's graph owns its nodes and frees them. No behaviour depends on it |
| `MoePathGraph::addNode` | `0x0021a890` | verified | id `++maxId` for a node without one; inserted with radius 10 (`0x41200000`); the database made first when missing |
| `MoePathGraph::removeNode` | `0x0021a070` | verified | out of the database (slot 2), the listed nodes' links and the quadrants' entries; deleted only when listed. OpenMA skips the database for a node it refused (no handle), which the original would hand Remove as null |
| `MoePathGraph::forEachNode` | `0x00219fb0` | verified | |
| `MoePathGraph::nodeById` | `0x0021a130` | verified | |
| `MoePathGraph::nodeOrQuadrantById` | `0x0021a340` | verified | else `quadrantById` (0x00219dd0) |
| `MoePathGraph::quadrantById` | `0x00219dd0` | verified | the first quadrant of the list (+0x10) with the id; a test links quadrants to quadrants and a node to a quadrant |
| `MoePathGraph::computeMaxId` | `0x00219e10` | verified | +0x38 from 0, the listed nodes (+4) then the quadrants (+0x10), signed `<`; Load calls it before it empties the node list, so a node added after a load is numbered after the largest id (a test checks it) |
| `MoePathGraph::findNearestNode` | `0x0021a170 MoePathGraph::FindNearestNode` | verified | arguments: position (by value), type (0 any), radius; start at 100000 (`0x47c35000`); x87 above. The candidates from E18's QuerySphere (slot 5); null without a database |
| `MoePathGraph::setTypeOfOwnedNodes` | `0x0021a2e0` | verified | MACorporal::UpdatePathBlockers (0x000e85c0) passes its UID, its position, 100 and type 0 |
| `MoePathGraph::memoryUsage` | `0x00219ff0` | verified | the database's (slot 9); 4 per quadrant, not per node, as the original |
| `MoePathGraph::readQuadrants` | `0x0021a990 MoePathGraph::ReadQuadrants` | verified | read before the nodes, so a quadrant's entries never resolve in a load (the original's order). An empty count value (scanned as -1) reads no quadrant; the original's count is then an uninitialised local (never in the data) |
| `MoePathGraph::readNodes` (with the hash insert `0x0021ab80`) | `0x0021aca0 MoePathGraph::ReadNodes`, `0x0021ab80` | verified | each node added, then entered by id (a repeated id: the last wins), then every listed node linked. An empty count value reads no node; the original scans the count into its argument's slot, which then still holds the IniFile's address (never in the data) |
| `MoePathGraph::constructQueryScratch` | `0x00237da0 StaticInit_Object_5254b8` (slot 376) | verified | the vector 0x5254b8 FindNearestNode and 0x21a2e0 fill |
| `MoePathGraph::allNodes` | | openma | the nodes owned |
| `MoeAStar::MoeAStar` | `0x00216470` | verified | the process's solver (0x384984); the record hash sized for 2000; the stopwatch on B01's tick source |
| `MoeAStar::~MoeAStar` | `0x00215f40`, `0x002154c0` | verified | 0x2154c0 is the unwind funclet's "solver = 0". Virtual in C++, not a slot in the original |
| `MoeAStar::search` (slot 0) | `0x00216090 MoeAStar::Search` | deviation | the budget is counted in expansions, 2.5 us each (an estimate of the Xbox's speed: 400 expansions a millisecond; inferred, to calibrate against the console), so that paths do not depend on the host's speed or load; `BudgetClock::WallClock` restores the original's stopwatch. Everything else verified: f, g, h, the open list, the reopening of closed records, the partial path to the node the budget stopped at. A null link (which nothing creates) is skipped where the original would go on to crash; the links are walked in place instead of through a copy (0x00215740, the vector's assignment) |
| `MoeAStar::distanceCost` | `0x002155a0 MoeAStar::DistanceCost` | verified | 0 for a null node |
| `MoeAStar::allocRecord` | `0x00215420 MoeAStar::AllocNode` | deviation | the "MOE\AStarNode" MemPool (0x18-byte blocks, 0x100 a chunk, its own heap: E01's MemPool 0x27c60, 0x27cc0, 0x27b30, 0x27ba0 and Mem::CreateHeap) is the solver's own store; records are found by node, never by address, so their addresses change nothing |
| `MoeAStar::recordFor` | `0x00215fd0`, `0x00215e60` (the hash's operator[]) | verified | |
| `MoeAStar::resetSearch` | `0x00215d70` | verified | |
| `MoeAStar::pushHeap` | `0x002154d0` | verified | STLport `__push_heap`, `(hole - 1) / 2` rounding toward zero |
| `MoeAStar::adjustHeap` | `0x00215530` | verified | STLport `__adjust_heap`; a test checks the pop order of equal keys |
| `MoeAStar::openPush` | `0x00215e00` | verified | |
| `MoeAStar::openUpdate` | `0x00215630` | verified | the record found by node, sifted up |
| `MoeAStar::buildPath` | `0x00215c10` | verified | start first, appended |
| `MoeAStar::get` | `0x0021b1d0 MoeAStar::Get` (named MoePath::GetSolver before) | verified | |
| `MoeAStar::destroyInstance` | | openma | what the game's shutdown (0x000cadc0, G02) does inline |
| `MoeAStar::setBudgetClock`, `expansions`, `memoryUsed` | | openma | `memoryUsed` is +0x28 |
| `MoePath::MoePath` | `0x0021b2d0 MoePath::MoePath` | verified | the cursor +0xc is left uninitialised by the original (0 here) |
| `MoePath::compute` | `0x0021b240 MoePath::Compute` | verified | |
| `MoePath::advance` | `0x0021b2a0` | verified | |
| `MoePath::current` | | openma | |
| `MoeAIStateMachine::MoeAIStateMachine` | `0x0021bc10` | verified | |
| `MoeAIStateMachine::~MoeAIStateMachine` | `0x0021be00` (scalar deleting), `0x0021bc30` (named MoeAIState::DestroySubStates before) | verified | the sub-states deleted first to last, by an explicit loop (the order `std::vector` destroys its elements in is the library's); a test checks the order |
| `MoeAIStateMachine::setSubStateByIndex` (slot 1) | `0x0021b9d0` | verified | |
| `MoeAIStateMachine::setSubState` (slot 2) | `0x0021b930 MoeAIStateMachine::SetSubState` (named MoeAIState::SetSubState before) | verified | onExit(machine, brain), then onEnter |
| `MoeAIStateMachine::think` (slot 3) | `0x0021c1b0 MoeAIStateMachine::Think` (named MoeAIState::Think before) | verified | the selection and the switch through the direct calls, the sequence's step through slot 2, as the original |
| `MoeAIStateMachine::selectBestSubState` (slot 4) | `0x0021be20 MoeAIStateMachine::SelectBestSubState` (named MoeAIState::SelectBestSubState before) | verified | rand: the shared `crtRand()`; no draw when nothing can run |
| `MoeAIStateMachine::forceSubStateByKey` | `0x0021b970 MoeAIStateMachine::ForceSubStateByKey` (named MoeAIState::ForceSubStateByKey before) | verified | no key found: the last sub-state; no "already current" test |
| `MoeAIStateMachine::clearSubStates` | `0x0021ba30 MoeAIStateMachine::ClearSubStates` (named MoeAIState::ClearSubStates before) | deviation | deleted first to last, as the destructor; the original leaves the current state pointing at the deleted one. Its callers are the brains' Attach (slot 5): MAPersonAIBrain::Attach 0x18c9f0 through 0x18c770, MAFlyerAIBrain's 0x18cd00, MATurretAIBrain's 0x1907e0 (G11), which build the state list before the first think (inferred: a second Attach after thinking would leave the original on freed memory), so OpenMA forgets it |
| `MoeAIStateMachine::addSubState` | `0x0021c140 MoeAIStateMachine::AddSubState` (named MoeAIState::AddSubState before) | verified | |
| `MoeAIState::MoeAIState` | `0x0021bd20 MoeAIState::MoeAIState` | verified | priority 1, done, key 0 |
| `MoeAIState::~MoeAIState` | `0x0021c190` (scalar deleting), `0x0021bda0` | verified | |
| `MoeAIState::operator new` | `0x001891c0 MoeAIState::operator new` (named MoeAIState::SetPool before) | deviation | allocated by C++; the "Moe\AIState" heap is made with flag 0x1000 through E01's `mem::createHeap` (`mem::createHeapOnce`) |
| `MoeAIState::onEnter` (slot 5) | `0x0021b9f0` | verified | sequence restart through slot 2 |
| `MoeAIState::onUpdate` (slot 6) | `0x0021c280 MoeAIState::OnUpdate` | verified | think, directly |
| `MoeAIState::onExit` (slot 7) | `0x00011b40` (the shared `ret 8`) | verified | |
| `MoeAIState::setMachineSubState` (slot 8) | `0x0021b910` | verified | the machine's slot 1 |
| `MoeAIState::canRun` (slot 9) | `0x0021b900 MoeAIState::CanRun` | verified | priority != 3 |
| `MoeAIBrainRoot::MoeAIBrainRoot` | `0x0021b360` | verified | enabled +0x1c, owner +0x20 |
| `MoeAIBrainRoot::~MoeAIBrainRoot` | `0x0021b3b0` (scalar deleting), `0x0021b380` | verified | |
| `MoeAIBrainRoot::attach` (slot 5) | `0x0021b390` | verified | |
| `MoeAIBrainRoot::update` (slot 6) | `0x0021b3a0` | verified | think with itself as the brain, directly |
| `MoeAIBrainRoot::refresh` (slot 7) | `0x000117e0` (the shared `ret`) | verified | |
| `registerE17` | | openma | |
| `pendingE17::*` | | openma | the stubs |

Names the port corrects (for `local/re/names/_merged.tsv`): `0x0021c300`
is MoePathQuadrant::Write (slot 2), not Read; `0x0021c5b0` is
MoePathQuadrant::Read; `0x0021b930`, `0x0021c1b0`, `0x0021be20`,
`0x0021b970`, `0x0021ba30`, `0x0021c140`, `0x0021b9d0` belong to
MoeAIStateMachine (its vtable 0x3206a0), not MoeAIState; `0x0021bc30` is
`~MoeAIStateMachine`; `0x001891c0` is `MoeAIState::operator new`;
`0x0021b1d0` is the solver's accessor (MoeAStar::Get); `0x0021b2a0`
MoePath::Advance; `0x0021a2e0` MoePathGraph::SetTypeOfOwnedNodes;
`0x00215740` is a `vector<int>` assignment, not MoePathNode::GetNeighbours.

## Tests

`tests/engine/ai/test_path_graph.cpp` (synthetic .map files: loading,
links, quadrants, Contains at a rounding edge, add/remove, the nodes found
through E18's loose quadtree, the writer's pending neutral result), `test_astar.cpp` (the heap's pop order on ties,
DistanceCost's rounding, paths, blocked nodes, callbacks, 20 random graphs (200 pairs)
against a reference Dijkstra, the expansion budget and MoePath),
`test_ai_state.cpp` (selection with the shared rand stream, the switch
rules, sequence mode, forcing by key). `test_retail_pathfinding.cpp` loads
each of the 39 distinct retail `.map` files (65,701 nodes, 244,348 links,
the links equal to fmt's reader's), and for 8 fixed node pairs of each
checks that A* reaches the goal exactly when a reference Dijkstra on the
same weights does, along links, within 1.5 times the shortest cost, and at
the shortest cost with the weight cancelled by the heuristic callback; with
the AI's 2 ms budget 19 of the 133 reachable searches stop partway.

## Missing

| MA | What | Needs |
| --- | --- | --- |
| `0x001ff510 IniFile::Load`, `0x001ff340 AddSection`, `0x001ff420 AddLine`, `0x001febe0 Save` | the INI file's path load and writer | fmt (and the file layer for the load); `loadBytes` serves until then |

## Summary

verified 68, fixed 0, deviation 5, inferred 2, open 0, openma 7 (82 rows; several
rows cover more than one function); missing 1. The spatial database (E18) and
the named heaps (E01) are called directly since wave 1's integration.
