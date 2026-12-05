#pragma once

// The path graphs' A* (MoeAStar, vtable 0x003204ac, 0x60 bytes): one solver
// for the process (0x00384984), made by the first MoePath and deleted by the
// game's shutdown (MA 0x000cadc0, G02). Parity record:
// docs/parity/E17-pathfinding-ai.md (ai.md 2.7).
//
// A search keeps a record per node it reaches ({g, h, f, open, closed,
// parent, node}, 0x18 bytes) found through a hash by node, and an open list
// that is a binary min-heap on f with STLport's push_heap / pop_heap (ties
// therefore pop in the original's order). The start's f is its heuristic; a
// neighbour's is g + 1.5 * heuristic. Neighbours of type 0 are skipped; a
// closed node is reopened when a cheaper way to it turns up.
//
// The original stops a search that has run longer than its budget in
// milliseconds (an mgTimer on the time-stamp counter) and returns the path
// to the node it was about to expand. Measured on the host's clock that rule
// would give other paths than the console's, and different ones from run to
// run, so OpenMA measures it in expansions by default: each expansion counts
// kSecondsPerExpansion, an estimate of the Xbox's speed (inferred, see the
// parity record). BudgetClock::WallClock restores the original's clock.

#include "core/Timer.h"
#include "core/X87.h"

#include <cstdint>
#include <deque>
#include <unordered_map>
#include <vector>

namespace ma::engine {

class MoePathNode;

class MoeAStar {
public:
    // The cost and heuristic callbacks (cdecl in the original; the third
    // argument is always 0).
    using CostFn = X87 (*)(const MoePathNode* from, const MoePathNode* to, void* context);

    // A search's record of one node (MOE\AStarNode pool block, 0x18 bytes).
    struct Record {
        float g = 0.0f;              // +0x00 the cost from the start
        float h = 0.0f;              // +0x04 the (weighted) heuristic
        float f = 0.0f;              // +0x08 g + h, the heap's key
        bool open = false;           // +0x0c in the open list
        bool closed = false;         // +0x0d expanded
        Record* parent = nullptr;    // +0x10
        MoePathNode* node = nullptr; // +0x14
    };

    enum class BudgetClock {
        Expansions, // OpenMA's default: kSecondsPerExpansion per expansion
        WallClock,  // the original's: the stopwatch
    };
    // Inferred: 400 expansions per millisecond on the Xbox's 733 MHz CPU.
    static constexpr double kSecondsPerExpansion = 2.5e-6;

    // MA 0x00216470: the solver becomes the process's (0x00384984), the
    // record hash is made for 2000 entries, the open list empty, the
    // stopwatch stopped.
    MoeAStar();
    // MA 0x00215f40 (and 0x002154c0, its unwind): the search state freed and
    // the process's solver cleared. Not a slot in the original (its vtable
    // has only Search), virtual here for C++.
    virtual ~MoeAStar();

    MoeAStar(const MoeAStar&) = delete;
    MoeAStar& operator=(const MoeAStar&) = delete;

    // Slot 0, MA 0x00216090 MoeAStar::Search: the path from start to goal
    // (both included) in `path`, which is emptied first. True when the goal
    // was reached; false with a partial path (to the node the budget stopped
    // at) when the budget ran out, false with an empty path when the open
    // list ran dry or start or goal is null. A budget of 0 is none. Null
    // callbacks mean distanceCost.
    virtual bool search(MoePathNode* start, MoePathNode* goal, std::vector<MoePathNode*>& path,
                        float budgetMs, CostFn cost = nullptr, CostFn heuristic = nullptr);

    // MA 0x002155a0 MoeAStar::DistanceCost: pathDistance between the nodes'
    // positions, 0 when either is null.
    static X87 distanceCost(const MoePathNode* from, const MoePathNode* to, void* context);

    // MA 0x0021b1d0 (MoePath::GetSolver): the process's solver, made on first
    // use.
    static MoeAStar* get();
    // OpenMA: what the game's shutdown (MA 0x000cadc0) does with it: deleted
    // when there is one.
    static void destroyInstance();
    static MoeAStar* instance() { return s_instance; }

    void setBudgetClock(BudgetClock clock) { m_budgetClock = clock; }
    BudgetClock budgetClock() const { return m_budgetClock; }
    // +0x28: the last search's memory, (open records + records) * 0x18.
    std::int32_t memoryUsed() const { return m_memoryUsed; }
    // OpenMA: how many nodes the last search expanded.
    std::uint32_t expansions() const { return m_expansions; }

    // MA 0x002154d0: STLport's __push_heap for the open list's min-heap:
    // `value` sifts up from `hole` while the parent's f is greater (ordered).
    static void pushHeap(Record** first, int hole, int top, Record* value);
    // MA 0x00215530: STLport's __adjust_heap: the hole goes down to a leaf,
    // taking the left child when the right one's f is greater (ordered), then
    // pushHeap from there.
    static void adjustHeap(Record** first, int hole, int len, Record* value);

private:
    Record* allocRecord();
    Record* recordFor(MoePathNode* node);
    void resetSearch();
    void openPush(Record* record);
    void openUpdate(Record* record);
    static void buildPath(const Record* last, std::vector<MoePathNode*>& path);
    X87 elapsedSeconds() const;

    static MoeAStar* s_instance; // 0x00384984

    std::unordered_map<const MoePathNode*, Record*> m_records; // +0x08 hash_map, element count +0x18
    std::vector<Record*> m_open;                               // +0x1c
    std::int32_t m_memoryUsed = 0;                             // +0x28
    Stopwatch m_timer;                                         // +0x30 mgTimer
    std::deque<Record> m_store; // OpenMA: the MOE\AStarNode pool (MA 0x0052548c)
    BudgetClock m_budgetClock = BudgetClock::Expansions;
    std::uint32_t m_expansions = 0;
};

} // namespace ma::engine
