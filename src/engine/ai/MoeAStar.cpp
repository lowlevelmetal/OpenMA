#include "engine/ai/MoeAStar.h"

#include "engine/ai/MoePathNode.h"
#include "engine/bootstrap/StaticObjects.h"

#include <algorithm>

namespace ma::engine {
namespace {

constexpr float kMsToSeconds = 0.001f;   // 0x2e9b94
constexpr float kHeuristicWeight = 1.5f; // 0x2ebfac
constexpr std::int32_t kRecordSize = 0x18;

} // namespace

MoeAStar* MoeAStar::s_instance = nullptr;

// MA 0x00216470
MoeAStar::MoeAStar() : m_timer(false, statics::stopwatchTicks()) {
    s_instance = this;
    m_records.reserve(2000);
}

// MA 0x00215f40
// MA 0x002154c0 (the constructor's and destructor's unwind: the solver
// pointer cleared)
MoeAStar::~MoeAStar() {
    resetSearch();
    s_instance = nullptr;
}

// MA 0x0021b1d0 MoePath::GetSolver
MoeAStar* MoeAStar::get() {
    if (s_instance == nullptr)
        new MoeAStar(); // the constructor makes it the process's
    return s_instance;
}

void MoeAStar::destroyInstance() {
    delete s_instance;
}

// MA 0x002155a0 MoeAStar::DistanceCost
X87 MoeAStar::distanceCost(const MoePathNode* from, const MoePathNode* to, void*) {
    if (from == nullptr || to == nullptr)
        return 0.0f;
    return pathDistance(from->m_position, to->m_position);
}

// MA 0x00215420 MoeAStar::AllocNode: a block of the MOE\AStarNode pool
// (0x18 bytes, 0x100 a chunk, its own heap); here the solver's store.
MoeAStar::Record* MoeAStar::allocRecord() {
    return &m_store.emplace_back();
}

// MA 0x00215fd0: a new record for `node`, zeroed, entered in the hash.
// MA 0x00215e60: the hash's operator[] (insert or find).
MoeAStar::Record* MoeAStar::recordFor(MoePathNode* node) {
    Record* record = allocRecord();
    *record = Record{};
    record->node = node;
    m_records[node] = record;
    return record;
}

// MA 0x00215d70: every record back to the pool, the hash emptied.
void MoeAStar::resetSearch() {
    m_store.clear();
    m_records.clear();
}

// MA 0x002154d0
void MoeAStar::pushHeap(Record** first, int hole, int top, Record* value) {
    int parent = (hole - 1) / 2;
    while (hole > top && first[parent]->f > value->f) {
        first[hole] = first[parent];
        hole = parent;
        parent = (hole - 1) / 2;
    }
    first[hole] = value;
}

// MA 0x00215530
void MoeAStar::adjustHeap(Record** first, int hole, int len, Record* value) {
    const int top = hole;
    int child = 2 * hole + 2;
    while (child < len) {
        if (first[child]->f > first[child - 1]->f)
            --child;
        first[hole] = first[child];
        hole = child;
        child = 2 * child + 2;
    }
    if (child == len) {
        first[hole] = first[child - 1];
        hole = child - 1;
    }
    pushHeap(first, hole, top, value);
}

// MA 0x00215e00: push_back and push_heap.
void MoeAStar::openPush(Record* record) {
    m_open.push_back(record);
    pushHeap(m_open.data(), static_cast<int>(m_open.size()) - 1, 0, m_open.back());
}

// MA 0x00215630: the open record of the same node sifted up from where it is.
void MoeAStar::openUpdate(Record* record) {
    const auto it =
        std::ranges::find_if(m_open, [record](const Record* r) { return r->node == record->node; });
    if (it != m_open.end())
        pushHeap(m_open.data(), static_cast<int>(it - m_open.begin()), 0, *it);
}

// MA 0x00215c10: the nodes from `last` back to the start, appended start
// first.
void MoeAStar::buildPath(const Record* last, std::vector<MoePathNode*>& path) {
    if (last == nullptr)
        return;
    std::vector<MoePathNode*> reversed;
    for (const Record* r = last; r != nullptr; r = r->parent)
        reversed.push_back(r->node);
    for (auto it = reversed.rbegin(); it != reversed.rend(); ++it)
        path.push_back(*it);
}

X87 MoeAStar::elapsedSeconds() const {
    if (m_budgetClock == BudgetClock::WallClock)
        return m_timer.elapsedSeconds(); // MA 0x000240b0 mgTimer::GetElapsedSeconds
    return static_cast<X87>(m_expansions) * kSecondsPerExpansion;
}

// MA 0x00216090 MoeAStar::Search
bool MoeAStar::search(MoePathNode* start, MoePathNode* goal, std::vector<MoePathNode*>& path, float budgetMs,
                      CostFn cost, CostFn heuristic) {
    path.clear();
    if (start == nullptr || goal == nullptr)
        return false;
    if (cost == nullptr)
        cost = &distanceCost;
    if (heuristic == nullptr)
        heuristic = &distanceCost;
    const auto budget = static_cast<float>(static_cast<X87>(budgetMs) * static_cast<X87>(kMsToSeconds));
    m_memoryUsed = 0;
    m_open.clear();
    m_expansions = 0;

    Record* first = recordFor(start);
    first->node = start;
    const X87 h0 = heuristic(start, goal, nullptr);
    first->f = static_cast<float>(h0);
    first->h = static_cast<float>(h0);
    first->open = true;
    openPush(first);
    m_timer.start(true);

    const auto finish = [&](Record* last) {
        m_timer.stop();
        buildPath(last, path);
        m_memoryUsed = static_cast<std::int32_t>(m_open.size() + m_records.size()) * kRecordSize;
        (void)m_timer.totalSeconds(); // read and discarded
        resetSearch();
    };

    while (!m_open.empty()) {
        // pop_heap: the last record goes into the root's hole.
        Record* best = m_open.front();
        Record* last = m_open.back();
        m_open.back() = best;
        adjustHeap(m_open.data(), 0, static_cast<int>(m_open.size()) - 1, last);
        m_open.pop_back();

        if (best->node == goal) {
            finish(best);
            return true;
        }
        // A budget of exactly 0 is none (NaN goes on to the comparison).
        if (!(budget == 0.0f) && static_cast<X87>(budget) < elapsedSeconds()) {
            finish(best);
            return false;
        }

        // The original iterates a copy of the links (MA 0x00215740, the
        // vector's assignment); nothing changes them during the loop.
        for (MoePathNode* next : best->node->m_neighbours) {
            const auto g = static_cast<float>(cost(best->node, next, nullptr) + static_cast<X87>(best->g));
            // OpenMA: a null link (which nothing makes) would crash the
            // original further on.
            if (next == nullptr || next->m_type == 0)
                continue;

            Record* record = nullptr;
            const auto found = m_records.find(next);
            if (found != m_records.end() && found->second != nullptr) {
                record = found->second;
                // Kept when the known cost is lower or equal (NaN updates).
                if ((record->open || record->closed) && (record->g < g || record->g == g))
                    continue;
            } else {
                record = recordFor(next);
            }

            record->parent = best;
            record->node = next;
            record->g = g;
            const X87 h = heuristic(next, goal, nullptr) * static_cast<X87>(kHeuristicWeight);
            record->h = static_cast<float>(h);
            record->f = static_cast<float>(h + static_cast<X87>(record->g));
            if (record->closed)
                record->closed = false;
            if (!record->open) {
                record->open = true;
                openPush(record);
            } else {
                openUpdate(record);
            }
        }
        best->open = false;
        best->closed = true;
        ++m_expansions;
    }

    m_timer.stop();
    m_memoryUsed = static_cast<std::int32_t>(m_open.size() + m_records.size()) * kRecordSize;
    (void)m_timer.totalSeconds();
    resetSearch();
    return false;
}

} // namespace ma::engine
