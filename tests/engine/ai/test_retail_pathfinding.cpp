// Unit E17 on the retail path graphs: every .map loads into a MoePathGraph
// as fmt's reader sees it, and A* between fixed node pairs agrees with a
// reference Dijkstra on the same weights (docs/parity/E17-pathfinding-ai.md).
#include "TestData.h"
#include "engine/ai/MoeAStar.h"
#include "engine/ai/MoePathGraph.h"
#include "fmt/PathGraph.h"
#include "fmt/RetailFiles.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdio>
#include <functional>
#include <limits>
#include <queue>
#include <set>
#include <unordered_map>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

std::string where(const test::RetailFile& f) {
    return f.archive + ":" + f.path;
}

// The shortest distances from `start` over the links (type-0 nodes not
// entered), with MoeAStar::DistanceCost's weights, in double.
std::unordered_map<const MoePathNode*, double> dijkstra(const MoePathNode* start) {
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
        for (const MoePathNode* next : node->m_neighbours) {
            if (next->m_type == 0)
                continue;
            const double nd = d + MoeAStar::distanceCost(node, next, nullptr);
            const auto it = dist.find(next);
            if (it == dist.end() || nd < it->second) {
                dist[next] = nd;
                queue.emplace(nd, next);
            }
        }
    }
    return dist;
}

// The path's cost as the search adds it up (float running total).
double pathCost(const std::vector<MoePathNode*>& path) {
    float g = 0.0f;
    for (std::size_t i = 1; i < path.size(); ++i)
        g = static_cast<float>(MoeAStar::distanceCost(path[i - 1], path[i], nullptr) + static_cast<X87>(g));
    return g;
}

bool linked(const MoePathNode* a, const MoePathNode* b) {
    for (const MoePathNode* n : a->m_neighbours)
        if (n == b)
            return true;
    return false;
}

X87 unweighted(const MoePathNode* a, const MoePathNode* b, void*) {
    return MoeAStar::distanceCost(a, b, nullptr) / 1.5;
}

} // namespace

TEST(RetailPathfinding, EveryGraphLoadsAndAStarAgreesWithDijkstra) {
    MA_REQUIRE_GAME_DATA();
    const auto files = test::distinctRetailFiles({".map"});
    EXPECT_EQ(files.size(), 39u);
    MoeAStar::destroyInstance();
    MoeAStar* solver = MoeAStar::get();
    std::size_t nodes = 0, links = 0, searches = 0, reached = 0, partial = 0;
    for (const auto& f : files) {
        SCOPED_TRACE(where(f));
        const auto data = test::readRetailFile(f);
        const auto reference = fmt::readPathGraph(data);
        ASSERT_TRUE(reference);
        MoePathGraph graph;
        ASSERT_TRUE(graph.loadBytes(data));
        ASSERT_EQ(graph.allNodes().size(), reference->nodes.size());
        EXPECT_TRUE(graph.nodes().empty());

        // The links: fmt's ids, the unknown and repeated ones dropped.
        std::unordered_map<std::int32_t, const MoePathNode*> byId;
        for (const auto& n : graph.allNodes())
            byId[n->m_id] = n.get();
        for (std::size_t i = 0; i < reference->nodes.size(); ++i) {
            const auto& want = reference->nodes[i];
            const MoePathNode* node = graph.allNodes()[i].get();
            ASSERT_EQ(node->m_id, want.id);
            EXPECT_EQ(node->m_type, want.type);
            EXPECT_EQ(node->m_position.x, want.position[0]);
            std::vector<const MoePathNode*> expected;
            std::set<std::int32_t> seen;
            for (const std::int32_t id : want.neighbours) {
                const auto it = byId.find(id);
                if (it != byId.end() && seen.insert(id).second)
                    expected.push_back(it->second);
            }
            ASSERT_EQ(node->m_neighbours.size(), expected.size());
            for (std::size_t k = 0; k < expected.size(); ++k)
                EXPECT_EQ(node->m_neighbours[k], expected[k]);
            links += node->m_neighbours.size();
        }
        nodes += graph.allNodes().size();

        // Fixed pairs of nodes.
        const std::size_t n = graph.allNodes().size();
        for (std::size_t k = 0; k < 8 && n > 1; ++k) {
            MoePathNode* start = graph.allNodes()[(k * 7919) % n].get();
            MoePathNode* goal = graph.allNodes()[(k * 104729 + n / 2) % n].get();
            const auto dist = dijkstra(start);
            const auto it = dist.find(goal);
            const double best = it != dist.end() ? it->second : std::numeric_limits<double>::infinity();
            std::vector<MoePathNode*> path;
            const bool found = solver->search(start, goal, path, 0.0f);
            ++searches;
            ASSERT_EQ(found, std::isfinite(best)) << "pair " << k;
            if (!found) {
                EXPECT_TRUE(path.empty());
                continue;
            }
            ++reached;
            ASSERT_FALSE(path.empty());
            EXPECT_EQ(path.front(), start);
            EXPECT_EQ(path.back(), goal);
            for (std::size_t i = 1; i < path.size(); ++i)
                ASSERT_TRUE(linked(path[i - 1], path[i]));
            // Weighted by 1.5: no shorter than the shortest, at most 1.5 times it.
            EXPECT_GE(pathCost(path), best * (1 - 1e-4) - 1e-2);
            EXPECT_LE(pathCost(path), 1.5 * best * (1 + 1e-4) + 1e-2);
            // With the weight cancelled: the shortest.
            ASSERT_TRUE(solver->search(start, goal, path, 0.0f, nullptr, &unweighted));
            EXPECT_NEAR(pathCost(path), best, best * 1e-4 + 1e-2);
            // The AI's budget (2 ms): the same path, or a partial one after 801
            // expansions.
            std::vector<MoePathNode*> budgeted;
            if (!solver->search(start, goal, budgeted, 2.0f)) {
                ++partial;
                EXPECT_EQ(solver->expansions(), 801u);
                ASSERT_FALSE(budgeted.empty());
                EXPECT_EQ(budgeted.front(), start);
            }
        }
    }
    EXPECT_EQ(nodes, 65701u);
    // As many links as fmt counts link lines: the data repeats no link and
    // names no unknown node.
    EXPECT_EQ(links, 244348u);
    // Many pairs lie in separate pieces (the road maps' especially); some
    // searches run past the AI's 2 ms.
    EXPECT_GE(reached, 100u);
    EXPECT_GT(partial, 0u);
    std::printf(
        "[retail] %zu graphs, %zu nodes, %zu links; %zu searches, %zu reached, %zu stopped by the budget\n",
        files.size(), nodes, links, searches, reached, partial);
    MoeAStar::destroyInstance();
}
