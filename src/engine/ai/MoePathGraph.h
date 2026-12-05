#pragma once

// The AI's path graphs (MoePathGraph, vtable 0x00320648, 0x3c bytes): the
// mech map and the road map of a level (\Pathfinding\<Level>_Mech.map and
// _Traffic.map), loaded by MAPathDB (G11, through its MAPathGraph subclass).
// The graph holds its nodes in a spatial database (E18's loose quad-tree,
// 4096 units wide, 7 levels) that FindNearestNode queries, the quadrants
// in a list, and while it loads a hash of the nodes by id that the links are
// resolved through. Format: fmt/PathGraph.h, docs/formats/road-map.md.
// Parity record: docs/parity/E17-pathfinding-ai.md.
//
// Ownership: the original's nodes belong to the spatial database (after a
// load the node list is emptied and Clear deletes what the database holds);
// OpenMA's graph owns every node added to it (allNodes()), which changes no
// behaviour.

#include "core/Vector.h"
#include "core/X87.h"
#include "engine/ai/MoePathNode.h"
#include "engine/core/Memory.h"
#include "engine/spatial/LQTSDS.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace ma::fmt {
class IniFile;
}

namespace ma::engine {

class MoePathGraph {
public:
    // MA 0x0021af80 MoePathGraph::MoePathGraph: everything empty, the id hash
    // made with 100 buckets, the "Pathfinding" heap (64 MiB) found or made,
    // the count of graphs (0x005254b0) one up.
    MoePathGraph();
    // Slot 0: MA 0x0021ae30 (scalar deleting), MA 0x0021abf0 (the body:
    // clear(), the count of graphs one down; the last graph destroys the
    // heap).
    virtual ~MoePathGraph();

    MoePathGraph(const MoePathGraph&) = delete;
    MoePathGraph& operator=(const MoePathGraph&) = delete;

    // Slot 1, MA 0x0021ab00: clear(), then a new, empty spatial database.
    // True.
    virtual bool reset();
    // Slot 2, MA 0x0021ae50 MoePathGraph::Load: clear(), a new spatial
    // database, the file read (IniFile::Load), readQuadrants, readNodes;
    // then +0x38 = the largest id, the node list emptied (unless the tools'
    // flag 0x005254b4, never set in retail, keeps it) and the id hash
    // emptied. Any failure clears the graph again.
    virtual bool load(std::string_view path);
    // Slot 3, MA 0x00219e70 MoePathGraph::Save: [Params] "Nodes:" and
    // "Quadrants:", [Nodes] each node's write, [Quadrants] each quadrant's,
    // then IniFile::Save. False at the first refused write.
    virtual bool save(std::string_view path);

    // OpenMA: load() with the file's bytes in hand (the read IniFile::Load
    // does through the file layer is the caller's).
    bool loadBytes(std::span<const std::byte> file);

    // MA 0x0021a720: the nodes and quadrants deleted, the spatial database
    // deleted, the lists and the id hash emptied, +0x38 = 0.
    void clear();
    // MA 0x0021a890: an id given to a node without one (++maxId), the node
    // appended to the list and inserted in the spatial database (made first
    // if there is none) at its position with radius 10. The graph takes it.
    MoePathNode* addNode(std::unique_ptr<MoePathNode> node);
    // MA 0x0021a070: the node out of the spatial database and out of every
    // listed node's links and quadrant's entries; deleted when it is in the
    // list (after a load the list is empty: the node then stays, unlisted).
    void removeNode(MoePathNode* node);
    // MA 0x00219fb0: `visit` on each listed node until it returns false.
    using NodeVisitor = bool (*)(MoePathNode* node, void* context);
    void forEachNode(NodeVisitor visit, void* context) const;

    // MA 0x0021a130: the node the id hash holds for `id`, or null.
    MoePathNode* nodeById(std::int32_t id) const;
    // MA 0x0021a340: nodeById, else the quadrant with that id.
    MoePathNode* nodeOrQuadrantById(std::int32_t id) const;
    // MA 0x00219dd0: the first quadrant whose id is `id`, or null.
    MoePathQuadrant* quadrantById(std::int32_t id) const;
    // MA 0x00219e10: +0x38 = the largest id of the listed nodes, then of the
    // quadrants, starting from 0 (a signed compare); returns it.
    std::int32_t computeMaxId();
    // MA 0x0021a170 MoePathGraph::FindNearestNode: of the nodes the spatial
    // database returns for the sphere (position, radius), those of `type`
    // (any when 0), the nearest by pathDistance strictly below the best so
    // far (starting at 100000); with a radius other than 0 it must also lie
    // within it (<=). Null without a spatial database.
    MoePathNode* findNearestNode(const Vec3& position, std::int32_t type, float radius) const;
    // MA 0x0021a2e0 (MACorporal::UpdatePathBlockers 0x000e85c0 calls it): the
    // type of the nodes near the sphere whose owner is `ownerUid` set to
    // `type` (0 blocks them).
    void setTypeOfOwnedNodes(std::int32_t ownerUid, const Vec3& position, float radius, std::int32_t type);
    // MA 0x00219ff0: 0x3c, the spatial database's, each quadrant's and each
    // listed node's memory, and 4 per quadrant.
    std::int32_t memoryUsage() const;

    const std::vector<MoePathNode*>& nodes() const { return m_nodes; }
    const std::vector<std::unique_ptr<MoePathQuadrant>>& quadrants() const { return m_quadrants; }
    LQTSDS* spatialDatabase() const { return m_sds.get(); }
    std::int32_t maxId() const { return m_maxId; }
    void setMaxId(std::int32_t id) { m_maxId = id; }
    // OpenMA: every node added and not deleted, in the order added (the
    // original reaches them through its spatial database).
    const std::vector<std::unique_ptr<MoePathNode>>& allNodes() const { return m_storage; }

    // The static initialiser of slot 376 (MA 0x00237da0): the query scratch
    // vector 0x005254b8 that findNearestNode and setTypeOfOwnedNodes share,
    // constructed empty.
    static void constructQueryScratch();

protected:
    // MA 0x0021a990 MoePathGraph::ReadQuadrants: [Params] "Quadrants:", then
    // in [Quadrants] that many quadrants read (a failed one deleted, false),
    // then each quadrant's links and entries resolved. The nodes are not read
    // yet, so only links to quadrants can resolve.
    bool readQuadrants(fmt::IniFile& ini);
    // MA 0x0021aca0 MoePathGraph::ReadNodes: [Params] "Nodes:", then in
    // [Nodes] that many nodes read (a failed one deleted, false), each added
    // (addNode) and entered in the id hash, then each listed node's links
    // resolved.
    bool readNodes(fmt::IniFile& ini);

private:
    void makeSpatialDatabase();
    bool finishLoad(fmt::IniFile& ini, bool loaded);
    void destroyNode(MoePathNode* node);

    std::vector<MoePathNode*> m_nodes;                         // +0x04
    std::vector<std::unique_ptr<MoePathQuadrant>> m_quadrants; // +0x10
    std::unique_ptr<LQTSDS> m_sds;                             // +0x1c
    std::unordered_map<std::int32_t, MoePathNode*> m_byId;     // +0x20 hash_map, 100 buckets
    mem::Heap* m_heap = nullptr;                               // +0x34 the "Pathfinding" heap
    std::int32_t m_maxId = 0;                                  // +0x38
    std::vector<std::unique_ptr<MoePathNode>> m_storage;       // OpenMA: the nodes owned
};

} // namespace ma::engine
