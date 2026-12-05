// Unit E17: path graphs, their nodes and quadrants on synthetic .map files
// (MA 0x00219e70-0x0021b02d, 0x0021b3d0-0x0021b8f6, 0x0021c290-0x0021c690;
// docs/parity/E17-pathfinding-ai.md).
#include "core/Pending.h"
#include "engine/ai/MoePathGraph.h"
#include "engine/ai/MoePathNode.h"
#include "engine/bootstrap/Registry.h"
#include "engine/spatial/LQTSDS.h"
#include "fmt/IniFile.h"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

std::vector<std::byte> bytes(std::string_view text) {
    std::vector<std::byte> out(text.size());
    std::memcpy(out.data(), text.data(), text.size());
    return out;
}

// A .map file as the tools wrote them: CR LF lines, the node lines with an
// empty key.
std::vector<std::byte> mapFile(std::string_view params, std::string_view nodes, std::string_view quadrants) {
    std::string text = "\r\n[Params]\r\n";
    text += params;
    text += "\r\n[Nodes]\r\n";
    text += nodes;
    text += "\r\n[Quadrants]\r\n";
    text += quadrants;
    text += "\r\n";
    return bytes(text);
}

const MoePathNode* byId(const MoePathGraph& graph, std::int32_t id) {
    for (const auto& n : graph.allNodes())
        if (n->m_id == id)
            return n.get();
    return nullptr;
}

std::vector<std::int32_t> linkIds(const MoePathNode* node) {
    std::vector<std::int32_t> ids;
    for (const MoePathNode* n : node->m_neighbours)
        ids.push_back(n->m_id);
    return ids;
}

float bitsToFloat(std::uint32_t bits) {
    return std::bit_cast<float>(bits);
}

} // namespace

// MA 0x0021ae50 MoePathGraph::Load, 0x0021aca0 ReadNodes, 0x0021b820
// MoePathNode::Read, 0x0021b6d0 (the links): nodes read with seven or eight
// fields, links resolved by id with duplicates and unknown ids dropped; the
// node list and the id hash emptied afterwards (retail).
TEST(ParityPathGraph, LoadsNodesAndLinksThem) {
    const auto file = mapFile("Nodes: = 4\t; Number of nodes\r\nQuadrants: = 0\t; Number of quadrants",
                              " = 10 4 0 1.5 2.0 3.25 3\r\n = 20\r\n = 20\r\n = 99\r\n"
                              " = 20 4 1 4.0 0.0 0.0 1 0\r\n = 10\r\n"
                              " = 30 2 3 -1.0 -2.0 -3.0 2 123456\r\n = 10\r\n = 20\r\n"
                              " = 40 1 0 0 0 0 1\r\n = \r\n",
                              "");
    MoePathGraph graph;
    ASSERT_TRUE(graph.loadBytes(file));
    EXPECT_TRUE(graph.nodes().empty());
    EXPECT_EQ(graph.nodeById(10), nullptr);
    ASSERT_EQ(graph.allNodes().size(), 4u);
    const MoePathNode* a = byId(graph, 10);
    const MoePathNode* b = byId(graph, 20);
    const MoePathNode* c = byId(graph, 30);
    const MoePathNode* d = byId(graph, 40);
    ASSERT_TRUE(a && b && c && d);
    EXPECT_EQ(a->m_type, 4);
    EXPECT_EQ(a->m_flags, 0);
    EXPECT_EQ(a->m_position.x, 1.5f);
    EXPECT_EQ(a->m_position.y, 2.0f);
    EXPECT_EQ(a->m_position.z, 3.25f);
    EXPECT_EQ(a->m_ownerUid, 0);
    EXPECT_EQ(c->m_type, 2);
    EXPECT_EQ(c->m_flags, 3);
    EXPECT_EQ(c->m_ownerUid, 123456);
    EXPECT_EQ(linkIds(a), (std::vector<std::int32_t>{20}));
    EXPECT_EQ(linkIds(b), (std::vector<std::int32_t>{10}));
    EXPECT_EQ(linkIds(c), (std::vector<std::int32_t>{10, 20}));
    // An empty link line repeats the previous id; the first has none (the
    // original's is uninitialised, OpenMA's 0) and finds nothing.
    EXPECT_TRUE(d->m_neighbours.empty());
    for (const auto& n : graph.allNodes())
        EXPECT_TRUE(n->pendingNeighbourIds().empty());
}

// A node line with six fields, a missing link line or a missing section
// fails the load, which clears the graph again.
TEST(ParityPathGraph, AFailedLoadClearsTheGraph) {
    MoePathGraph graph;
    ASSERT_TRUE(graph.loadBytes(mapFile("Nodes: = 1\r\nQuadrants: = 0", " = 1 1 0 0 0 0 0", "")));
    EXPECT_EQ(graph.allNodes().size(), 1u);
    EXPECT_FALSE(
        graph.loadBytes(mapFile("Nodes: = 2\r\nQuadrants: = 0", " = 1 1 0 0 0 0 0\r\n = 2 1 0 0 0 0", "")));
    EXPECT_TRUE(graph.allNodes().empty());
    EXPECT_FALSE(graph.loadBytes(mapFile("Nodes: = 1\r\nQuadrants: = 0", " = 1 1 0 0 0 0 2\r\n = 1", "")));
    EXPECT_FALSE(graph.loadBytes(mapFile("Nodes: = 1", " = 1 1 0 0 0 0 0", "")));
    EXPECT_FALSE(graph.loadBytes(bytes("\r\n[Params]\r\nNodes: = 1\r\nQuadrants: = 0\r\n[Quadrants]\r\n")));
    EXPECT_TRUE(graph.allNodes().empty());
    EXPECT_TRUE(graph.quadrants().empty());
}

// MA 0x0021a990 ReadQuadrants and 0x0021c5b0 (MoePathQuadrant::Read): read
// before the nodes, so their entries find no node; the box is axis aligned.
TEST(ParityPathGraph, ReadsQuadrantsBeforeTheNodes) {
    const auto file = mapFile("Nodes: = 1\r\nQuadrants: = 1", " = 5 1 0 0 0 0 0",
                              " = 100 0 0 50 0 60 0\r\n = 50 1 60 10 20 30 2\r\n = 5\r\n = 6");
    MoePathGraph graph;
    ASSERT_TRUE(graph.loadBytes(file));
    ASSERT_EQ(graph.quadrants().size(), 1u);
    const MoePathQuadrant& q = *graph.quadrants()[0];
    EXPECT_EQ(q.m_id, 100);
    EXPECT_EQ(q.m_box.center.x, 50.0f);
    EXPECT_EQ(q.m_box.center.z, 60.0f);
    EXPECT_EQ(q.m_box.extent.x, 10.0f);
    EXPECT_EQ(q.m_box.extent.y, 20.0f);
    EXPECT_EQ(q.m_box.extent.z, 30.0f);
    EXPECT_EQ(q.m_box.axis[0].x, 1.0f);
    EXPECT_TRUE(q.m_entries.empty());
    EXPECT_TRUE(q.m_entryIds.empty());
    EXPECT_EQ(q.memoryUsage(), 0x8c);

    // Six numbers on the box line are refused.
    EXPECT_FALSE(
        graph.loadBytes(mapFile("Nodes: = 0\r\nQuadrants: = 1", "", " = 100 0 0 0 0 0 0\r\n = 1 2 3 4 5 6")));
}

// MA 0x00219dd0 (a quadrant by id) and 0x00219e10 (the largest id): links
// to quadrants resolve, and a node added after a load is numbered after the
// largest id of the nodes and quadrants.
TEST(ParityPathGraph, LinksQuadrantsAndNumbersAfterTheLargestId) {
    const auto file =
        mapFile("Nodes: = 2\r\nQuadrants: = 2", " = 5 1 0 0 0 0 1\r\n = 101\r\n = 7 1 0 0 0 0 0",
                " = 100 0 0 50 0 60 1\r\n = 101\r\n = 50 1 60 10 20 30 0\r\n"
                " = 101 0 0 0 0 0 1\r\n = 100\r\n = 0 0 0 1 1 1 0");
    MoePathGraph graph;
    ASSERT_TRUE(graph.loadBytes(file));
    ASSERT_EQ(graph.quadrants().size(), 2u);
    MoePathQuadrant* q100 = graph.quadrants()[0].get();
    MoePathQuadrant* q101 = graph.quadrants()[1].get();
    EXPECT_EQ(graph.quadrantById(100), q100);
    EXPECT_EQ(graph.quadrantById(101), q101);
    EXPECT_EQ(graph.quadrantById(5), nullptr);
    EXPECT_EQ(q100->m_neighbours, (std::vector<MoePathNode*>{q101}));
    EXPECT_EQ(q101->m_neighbours, (std::vector<MoePathNode*>{q100}));
    EXPECT_EQ(byId(graph, 5)->m_neighbours, (std::vector<MoePathNode*>{q101}));
    EXPECT_TRUE(byId(graph, 7)->m_neighbours.empty());
    EXPECT_EQ(graph.maxId(), 101);
    EXPECT_EQ(graph.addNode(std::make_unique<MoePathNode>())->m_id, 102);
    // Recomputed from the listed nodes (one now) and the quadrants.
    EXPECT_EQ(graph.computeMaxId(), 102);
    graph.clear();
    EXPECT_EQ(graph.computeMaxId(), 0);
}

// MA 0x0021c290 (MoePathQuadrant slot 3): -ex <= dx < ex, -ez <= dz < ez;
// dz is rounded to float, dx is not.
TEST(ParityPathGraph, QuadrantContainsTheXzRectangle) {
    MoePathQuadrant q;
    q.m_box.setAxisAligned(Vec3(0, 0, 0), 10.0f, 5.0f, 20.0f);
    EXPECT_TRUE(q.contains(Vec3(0, 1000, 0)));
    EXPECT_TRUE(q.contains(Vec3(-10, 0, -20)));
    EXPECT_FALSE(q.contains(Vec3(10, 0, 0)));
    EXPECT_FALSE(q.contains(Vec3(0, 0, 20)));
    EXPECT_FALSE(q.contains(Vec3(-10.001f, 0, 0)));
    const float nan = std::numeric_limits<float>::quiet_NaN();
    EXPECT_FALSE(q.contains(Vec3(nan, 0, 0)));
    EXPECT_FALSE(q.contains(Vec3(0, 0, nan)));

    // 1 + 2^-22 minus 2^-25 lies below 1 + 2^-22 in double but rounds up
    // to it as a float: inside along x, outside along z.
    const float edge = bitsToFloat(0x3f800002u); // 1 + 2^-22
    const float tiny = bitsToFloat(0x33000000u); // 2^-25
    MoePathQuadrant r;
    r.m_box.setAxisAligned(Vec3(tiny, 0, tiny), edge, 1.0f, edge);
    EXPECT_TRUE(r.contains(Vec3(edge, 0, 0.5f)));
    EXPECT_FALSE(r.contains(Vec3(0.5f, 0, edge)));
}

// MA 0x0021a890 AddNode, 0x0021a070 RemoveNode, 0x00219fb0, 0x00219ff0,
// 0x0021b470.
TEST(ParityPathGraph, AddsAndRemovesNodes) {
    MoePathGraph graph;
    graph.reset();
    MoePathNode* a = graph.addNode(std::make_unique<MoePathNode>());
    MoePathNode* b = graph.addNode(std::make_unique<MoePathNode>());
    auto owned = std::make_unique<MoePathNode>();
    owned->m_id = 77;
    MoePathNode* c = graph.addNode(std::move(owned));
    EXPECT_EQ(a->m_id, 1);
    EXPECT_EQ(b->m_id, 2);
    EXPECT_EQ(c->m_id, 77);
    EXPECT_EQ(graph.maxId(), 2);
    a->addNeighbour(b);
    a->addNeighbour(b);
    a->addNeighbour(c);
    c->addNeighbour(b);
    EXPECT_EQ(a->m_neighbours.size(), 2u);
    // 0x3c, the loose quadtree's (unit E18), and the nodes'.
    ASSERT_NE(graph.spatialDatabase(), nullptr);
    EXPECT_EQ(graph.memoryUsage(),
              0x3c + graph.spatialDatabase()->memoryUsage() + (0x34 + 8) + 0x34 + (0x34 + 4));

    int visited = 0;
    graph.forEachNode(
        [](MoePathNode*, void* context) {
            ++*static_cast<int*>(context);
            return *static_cast<int*>(context) < 2;
        },
        &visited);
    EXPECT_EQ(visited, 2);

    graph.removeNode(b);
    EXPECT_EQ(graph.nodes(), (std::vector<MoePathNode*>{a, c}));
    EXPECT_EQ(a->m_neighbours, (std::vector<MoePathNode*>{c}));
    EXPECT_TRUE(c->m_neighbours.empty());
    EXPECT_EQ(graph.allNodes().size(), 2u);

    graph.clear();
    EXPECT_TRUE(graph.nodes().empty());
    EXPECT_TRUE(graph.allNodes().empty());
    EXPECT_EQ(graph.maxId(), 0);
}

// MA 0x0021b5f0: copies the node's fields but not its owner, and appends the
// links.
TEST(ParityPathGraph, CopyFromAppendsTheLinks) {
    MoePathNode a, b, c, d;
    a.m_type = 3;
    a.m_id = 9;
    a.m_position = Vec3(1, 2, 3);
    a.m_flags = 2;
    a.m_userData = 5;
    a.m_ownerUid = 44;
    a.addNeighbour(&c);
    b.addNeighbour(&d);
    b.copyFrom(a);
    EXPECT_EQ(b.m_type, 3);
    EXPECT_EQ(b.m_id, 9);
    EXPECT_EQ(b.m_position.z, 3.0f);
    EXPECT_EQ(b.m_flags, 2);
    EXPECT_EQ(b.m_userData, 5);
    EXPECT_EQ(b.m_ownerUid, 0);
    EXPECT_EQ(b.m_neighbours, (std::vector<MoePathNode*>{&d, &c}));
}

// MA 0x0021a170 FindNearestNode and 0x0021a2e0 through unit E18's loose
// quadtree (MA 0x00203620/0x00203820, slots 1, 2, 5, 9): the nodes a load
// files are found near a point even though the node list is emptied, and
// leave the database when removed. Without fmt's INI writer saving fails.
TEST(ParityPathGraph, LoadedNodesAreFoundThroughTheSpatialDatabase) {
    MoePathGraph graph;
    ASSERT_TRUE(graph.loadBytes(
        mapFile("Nodes: = 2\r\nQuadrants: = 0", " = 1 1 0 0 0 0 0\r\n = 2 2 0 50 0 0 0 7", "")));
    ASSERT_NE(graph.spatialDatabase(), nullptr);
    EXPECT_TRUE(graph.nodes().empty());
    const MoePathNode* first = byId(graph, 1);
    const MoePathNode* second = byId(graph, 2);
    ASSERT_NE(first, nullptr);
    ASSERT_NE(second, nullptr);
    EXPECT_NE(first->m_sdsHandle, nullptr);
    EXPECT_EQ(graph.findNearestNode(Vec3(0, 0, 0), 0, 100.0f), first);
    EXPECT_EQ(graph.findNearestNode(Vec3(40, 0, 0), 0, 100.0f), second);
    EXPECT_EQ(graph.findNearestNode(Vec3(0, 0, 0), 2, 100.0f), second);
    EXPECT_EQ(graph.findNearestNode(Vec3(0, 0, 0), 2, 20.0f), nullptr) << "nearest of the type, out of reach";
    EXPECT_EQ(graph.findNearestNode(Vec3(0, 0, 0), 3, 100.0f), nullptr);
    EXPECT_GT(graph.memoryUsage(), 0x3c);
    // Only the owner's nodes change type.
    graph.setTypeOfOwnedNodes(7, Vec3(0, 0, 0), 100.0f, 0);
    EXPECT_EQ(first->m_type, 1);
    EXPECT_EQ(second->m_type, 0);
    EXPECT_FALSE(graph.save("D:\\x.map"));
    EXPECT_FALSE(graph.load("D:\\Pathfinding\\x.map"));
    EXPECT_TRUE(pending::wasReported(0x001ff510));
}

namespace ma::engine {
void registerE17(Registry& registry); // RegisterE17.cpp, named in E17.regunit
}

// Unit E17's registration: slot 376's static initialiser (MA 0x00237da0),
// the query scratch vector.
TEST(ParityPathGraph, RegistersTheScratchVectorsInitialiser) {
    Registry registry;
    registerE17(registry);
    ASSERT_EQ(registry.staticInitialisers().size(), 1u);
    EXPECT_EQ(registry.staticInitialisers()[0].slot, 376);
    EXPECT_EQ(registry.staticInitialisers()[0].stub, 0x00237da0u);
    registry.runStaticInitialisers();
}
