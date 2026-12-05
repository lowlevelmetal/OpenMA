// Unit E17: the A* solver and MoePath on synthetic graphs (MA 0x00215420-
// 0x002164ea, 0x0021b1d0-0x0021b35f; docs/parity/E17-pathfinding-ai.md).
#include "core/Random.h"
#include "engine/ai/MoeAStar.h"
#include "engine/ai/MoePath.h"
#include "engine/ai/MoePathNode.h"

#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <queue>
#include <unordered_map>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

// Nodes owned by the test, linked by hand.
struct Graph {
    std::vector<std::unique_ptr<MoePathNode>> nodes;

    MoePathNode* add(float x, float y, float z, std::int32_t type = 1) {
        auto node = std::make_unique<MoePathNode>();
        node->m_id = static_cast<std::int32_t>(nodes.size()) + 1;
        node->m_type = type;
        node->m_position = Vec3(x, y, z);
        nodes.push_back(std::move(node));
        return nodes.back().get();
    }
    static void link(MoePathNode* a, MoePathNode* b) {
        a->addNeighbour(b);
        b->addNeighbour(a);
    }
};

struct SolverScope {
    SolverScope() { MoeAStar::destroyInstance(); }
    ~SolverScope() { MoeAStar::destroyInstance(); }
};

// The path's cost as the search adds it up: each edge's DistanceCost added
// to a float running total.
double pathCost(const std::vector<MoePathNode*>& path) {
    float g = 0.0f;
    for (std::size_t i = 1; i < path.size(); ++i)
        g = static_cast<float>(MoeAStar::distanceCost(path[i - 1], path[i], nullptr) + static_cast<X87>(g));
    return g;
}

// A reference: Dijkstra over the same links and weights, in double.
double dijkstra(const MoePathNode* start, const MoePathNode* goal) {
    std::unordered_map<const MoePathNode*, double> dist;
    using Item = std::pair<double, const MoePathNode*>;
    std::priority_queue<Item, std::vector<Item>, std::greater<>> queue;
    dist[start] = 0.0;
    queue.emplace(0.0, start);
    while (!queue.empty()) {
        const auto [d, node] = queue.top();
        queue.pop();
        if (d > dist[node])
            continue;
        if (node == goal)
            return d;
        for (const MoePathNode* next : node->m_neighbours) {
            if (next == nullptr || next->m_type == 0)
                continue;
            const double nd = d + MoeAStar::distanceCost(node, next, nullptr);
            const auto it = dist.find(next);
            if (it == dist.end() || nd < it->second) {
                dist[next] = nd;
                queue.emplace(nd, next);
            }
        }
    }
    return std::numeric_limits<double>::infinity();
}

bool linked(const MoePathNode* a, const MoePathNode* b) {
    for (const MoePathNode* n : a->m_neighbours)
        if (n == b)
            return true;
    return false;
}

} // namespace

// MA 0x002154d0 and 0x00215530: STLport's push_heap / pop_heap on f. Equal
// keys pop in the order the original's heap gives, not the order pushed.
TEST(ParityAStar, OpenListTiesPopInTheHeapsOrder) {
    MoeAStar::Record r[5];
    const float f[5] = {5.0f, 3.0f, 3.0f, 1.0f, 4.0f};
    std::vector<MoeAStar::Record*> heap;
    for (int i = 0; i < 5; ++i) {
        r[i].f = f[i];
        heap.push_back(&r[i]);
        MoeAStar::pushHeap(heap.data(), static_cast<int>(heap.size()) - 1, 0, heap.back());
    }
    // [1, 3a, 3b, 5, 4] after the pushes.
    EXPECT_EQ(heap[0], &r[3]);
    EXPECT_EQ(heap[1], &r[1]);
    EXPECT_EQ(heap[2], &r[2]);
    std::vector<MoeAStar::Record*> order;
    while (!heap.empty()) {
        MoeAStar::Record* best = heap.front();
        MoeAStar::Record* last = heap.back();
        heap.back() = best;
        MoeAStar::adjustHeap(heap.data(), 0, static_cast<int>(heap.size()) - 1, last);
        heap.pop_back();
        order.push_back(best);
    }
    const std::vector<MoeAStar::Record*> expected{&r[3], &r[2], &r[1], &r[4], &r[0]};
    EXPECT_EQ(order, expected);
}

// MA 0x002155a0 MoeAStar::DistanceCost: (dz*dz + dy*dy) + dx*dx rounded to a
// float, its square root unrounded; 0 for a null node.
TEST(ParityAStar, DistanceCostRoundsTheSquaredSumToFloat) {
    Graph g;
    MoePathNode* a = g.add(1.0f, 2.0f, 3.0f);
    MoePathNode* b = g.add(4.0f, 6.0f, 15.0f);
    EXPECT_EQ(MoeAStar::distanceCost(a, b, nullptr), 13.0);
    EXPECT_EQ(MoeAStar::distanceCost(nullptr, b, nullptr), 0.0);
    EXPECT_EQ(MoeAStar::distanceCost(a, nullptr, nullptr), 0.0);
    MoePathNode* c = g.add(0.1f, 0.2f, 0.3f);
    const double dx = static_cast<double>(0.1f) - 1.0, dy = static_cast<double>(0.2f) - 2.0,
                 dz = static_cast<double>(0.3f) - 3.0;
    const float sum = static_cast<float>((dz * dz + dy * dy) + dx * dx);
    EXPECT_EQ(MoeAStar::distanceCost(c, a, nullptr), std::sqrt(static_cast<double>(sum)));
}

// MA 0x00216090 MoeAStar::Search: the path start to goal, both included.
TEST(ParityAStar, FindsThePathAndRebuildsItFromTheStart) {
    SolverScope scope;
    Graph g;
    MoePathNode* s = g.add(0, 0, 0);
    MoePathNode* a = g.add(10, 0, 0);
    MoePathNode* b = g.add(20, 0, 0);
    MoePathNode* goal = g.add(30, 0, 0);
    MoePathNode* detour = g.add(10, 50, 0);
    Graph::link(s, a);
    Graph::link(a, b);
    Graph::link(b, goal);
    Graph::link(s, detour);
    Graph::link(detour, goal);
    std::vector<MoePathNode*> path{detour}; // emptied first
    ASSERT_TRUE(MoeAStar::get()->search(s, goal, path, 0.0f));
    EXPECT_EQ(path, (std::vector<MoePathNode*>{s, a, b, goal}));
    EXPECT_GT(MoeAStar::get()->memoryUsed(), 0);

    // The start is the goal: popped first, a path of one node.
    ASSERT_TRUE(MoeAStar::get()->search(s, s, path, 0.0f));
    EXPECT_EQ(path, (std::vector<MoePathNode*>{s}));
    // No start or no goal: false, the path emptied.
    path = {s};
    EXPECT_FALSE(MoeAStar::get()->search(nullptr, goal, path, 0.0f));
    EXPECT_TRUE(path.empty());
    EXPECT_FALSE(MoeAStar::get()->search(s, nullptr, path, 0.0f));
}

// Neighbours of type 0 are skipped (MACorporal::UpdatePathBlockers blocks
// nodes so); an unreachable goal gives false and an empty path.
TEST(ParityAStar, SkipsBlockedNodesAndFailsWithoutAPath) {
    SolverScope scope;
    Graph g;
    MoePathNode* s = g.add(0, 0, 0);
    MoePathNode* a = g.add(10, 0, 0);
    MoePathNode* goal = g.add(20, 0, 0);
    MoePathNode* around = g.add(10, 30, 0);
    Graph::link(s, a);
    Graph::link(a, goal);
    Graph::link(s, around);
    Graph::link(around, goal);
    a->m_type = 0;
    std::vector<MoePathNode*> path;
    ASSERT_TRUE(MoeAStar::get()->search(s, goal, path, 0.0f));
    EXPECT_EQ(path, (std::vector<MoePathNode*>{s, around, goal}));
    around->m_type = 0;
    EXPECT_FALSE(MoeAStar::get()->search(s, goal, path, 0.0f));
    EXPECT_TRUE(path.empty());
}

// The custom callbacks replace the cost and the heuristic; the heuristic is
// weighted by 1.5 except for the start.
TEST(ParityAStar, UsesTheCallbacks) {
    SolverScope scope;
    Graph g;
    MoePathNode* s = g.add(0, 0, 0);
    MoePathNode* a = g.add(10, 0, 0);
    MoePathNode* b = g.add(0, 10, 0);
    MoePathNode* goal = g.add(10, 10, 0);
    Graph::link(s, a);
    Graph::link(s, b);
    Graph::link(a, goal);
    Graph::link(b, goal);
    // Going through `a` costs 100 an edge: the search goes through `b`.
    const MoeAStar::CostFn cost = [](const MoePathNode* from, const MoePathNode* to, void*) -> X87 {
        return (from->m_id == 2 || to->m_id == 2) ? 100.0 : 1.0;
    };
    const MoeAStar::CostFn zero = [](const MoePathNode*, const MoePathNode*, void*) -> X87 { return 0.0; };
    std::vector<MoePathNode*> path;
    ASSERT_TRUE(MoeAStar::get()->search(s, goal, path, 0.0f, cost, zero));
    EXPECT_EQ(path, (std::vector<MoePathNode*>{s, b, goal}));
}

// Weighted A* stays within 1.5 times the shortest path, and with the weight
// cancelled by the heuristic callback finds the shortest (a reference
// Dijkstra on the same weights).
TEST(ParityAStar, MatchesDijkstraOnRandomGraphs) {
    SolverScope scope;
    MTRandom random(1234);
    for (int round = 0; round < 20; ++round) {
        Graph g;
        const int n = 150;
        for (int i = 0; i < n; ++i)
            g.add(static_cast<float>(random.randRange(0, 1000)), static_cast<float>(random.randRange(0, 50)),
                  static_cast<float>(random.randRange(0, 1000)));
        for (int i = 0; i < n; ++i) {
            for (int k = 0; k < 3; ++k) {
                const auto j = static_cast<std::size_t>(random.randRange(0, n));
                g.nodes[static_cast<std::size_t>(i)]->addNeighbour(g.nodes[j].get());
            }
        }
        const MoeAStar::CostFn unweighted = [](const MoePathNode* a, const MoePathNode* b, void*) -> X87 {
            return MoeAStar::distanceCost(a, b, nullptr) / 1.5;
        };
        for (int pair = 0; pair < 10; ++pair) {
            MoePathNode* s = g.nodes[static_cast<std::size_t>(random.randRange(0, n))].get();
            MoePathNode* t = g.nodes[static_cast<std::size_t>(random.randRange(0, n))].get();
            const double best = dijkstra(s, t);
            std::vector<MoePathNode*> path;
            const bool found = MoeAStar::get()->search(s, t, path, 0.0f);
            ASSERT_EQ(found, std::isfinite(best));
            if (!found) {
                EXPECT_TRUE(path.empty());
                continue;
            }
            ASSERT_FALSE(path.empty());
            EXPECT_EQ(path.front(), s);
            EXPECT_EQ(path.back(), t);
            for (std::size_t i = 1; i < path.size(); ++i)
                EXPECT_TRUE(linked(path[i - 1], path[i]));
            EXPECT_GE(pathCost(path), best * (1 - 1e-5));
            EXPECT_LE(pathCost(path), 1.5 * best * (1 + 1e-5) + 1e-3);
            ASSERT_TRUE(MoeAStar::get()->search(s, t, path, 0.0f, nullptr, unweighted));
            EXPECT_NEAR(pathCost(path), best, best * 1e-5 + 1e-3);
        }
    }
}

// The budget (OpenMA counts expansions): a long search stops after
// 2 ms worth of them with the path to the node it was about to expand.
TEST(ParityAStar, TheBudgetStopsWithAPartialPath) {
    SolverScope scope;
    Graph g;
    MoePathNode* prev = g.add(0, 0, 0);
    for (int i = 1; i < 3000; ++i) {
        MoePathNode* next = g.add(static_cast<float>(i), 0, 0);
        Graph::link(prev, next);
        prev = next;
    }
    MoePathNode* start = g.nodes.front().get();
    MoePathNode* goal = g.nodes.back().get();
    MoeAStar* solver = MoeAStar::get();
    ASSERT_EQ(solver->budgetClock(), MoeAStar::BudgetClock::Expansions);
    std::vector<MoePathNode*> path;
    EXPECT_FALSE(solver->search(start, goal, path, 2.0f));
    // 2 ms is float(2 * 0.001f); 2.5 us an expansion: 801 expansions exceed it.
    EXPECT_EQ(solver->expansions(), 801u);
    ASSERT_EQ(path.size(), 802u);
    EXPECT_EQ(path.front(), start);
    EXPECT_EQ(path.back(), g.nodes[801].get());
    // No budget: the whole way.
    EXPECT_TRUE(solver->search(start, goal, path, 0.0f));
    EXPECT_EQ(path.size(), 3000u);

    // MA 0x0021b240 MoePath::Compute keeps the result and the partial flag;
    // MA 0x0021b2a0 walks the cursor.
    MoePath walk;
    EXPECT_EQ(walk.m_solver, solver);
    EXPECT_FALSE(walk.compute(start, goal, 1.0f));
    EXPECT_FALSE(walk.m_complete);
    EXPECT_TRUE(walk.m_partial);
    EXPECT_EQ(walk.m_goal, goal);
    EXPECT_EQ(walk.current(), start);
    EXPECT_TRUE(walk.compute(start, g.nodes[3].get(), 1.0f));
    EXPECT_TRUE(walk.m_complete);
    EXPECT_FALSE(walk.m_partial);
    EXPECT_TRUE(walk.advance());
    EXPECT_TRUE(walk.advance());
    EXPECT_TRUE(walk.advance());
    EXPECT_EQ(walk.current(), g.nodes[3].get());
    EXPECT_FALSE(walk.advance()); // stays on the last node
    EXPECT_EQ(walk.current(), g.nodes[3].get());
    EXPECT_FALSE(walk.compute(nullptr, goal, 1.0f));
}

// MA 0x0021b1d0: one solver for the process, made on first use; its
// destructor (MA 0x00215f40) clears it.
TEST(ParityAStar, OneSolverForTheProcess) {
    SolverScope scope;
    EXPECT_EQ(MoeAStar::instance(), nullptr);
    MoeAStar* a = MoeAStar::get();
    EXPECT_EQ(MoeAStar::get(), a);
    EXPECT_EQ(MoeAStar::instance(), a);
    MoeAStar::destroyInstance();
    EXPECT_EQ(MoeAStar::instance(), nullptr);
    MoePath path;
    EXPECT_NE(path.m_solver, nullptr);
    EXPECT_EQ(path.m_solver, MoeAStar::instance());
}
