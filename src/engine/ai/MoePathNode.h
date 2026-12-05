#pragma once

// The nodes of the AI's path graphs (MoePathNode, vtable 0x00320694, 0x34
// bytes) and the quadrants the graph can group them in (MoePathQuadrant,
// vtable 0x0032070c, 0x8c bytes). A node is a point with links to the nodes
// it leads to; the graph's A* (MoeAStar) walks the links and skips nodes of
// type 0. MAWaypoint (G13) embeds one at +0xa4.
//
// The text form, one node line and a line per link in a .map file's [Nodes]
// (fmt/PathGraph.h, docs/formats/road-map.md), is read and written here; the
// graph (MoePathGraph) resolves the links' ids. Parity record:
// docs/parity/E17-pathfinding-ai.md.

#include "core/Geometry.h"
#include "core/Vector.h"
#include "core/X87.h"

#include <cstdint>
#include <vector>

namespace ma::fmt {
class IniFile;
}

namespace ma::engine {

struct LQTHandle; // the spatial database's entry (engine/spatial/SDS.h)
class MoePathGraph;

// The distance between two nodes' positions as MoeAStar::DistanceCost (MA
// 0x002155a0) and MoePathGraph::FindNearestNode (MA 0x0021a170) compute it:
// the differences a - b on the x87, (dz*dz + dy*dy) + dx*dx rounded to a
// float argument, then Math::SqrtClamped, unrounded.
X87 pathDistance(const Vec3& a, const Vec3& b);

class MoePathNode {
public:
    // MA 0x0021b560 MoePathNode::MoePathNode: everything zero.
    MoePathNode() = default;
    // Slot 0: MA 0x0021b5d0 (scalar deleting), MA 0x0021b590 (the body:
    // the links' vector emptied and freed).
    virtual ~MoePathNode();

    MoePathNode(const MoePathNode&) = delete;
    MoePathNode& operator=(const MoePathNode&) = delete;

    // Slot 1, MA 0x0021b820 MoePathNode::Read: the next line of the current
    // section, "%d %d %d %f %f %f %d %d" into id, type, flags, position, the
    // link count and the owner (at least seven fields), straight into the
    // members, then one "%d" line per link (refused when nothing matches; an
    // empty line repeats the previous id). The ids wait in
    // m_neighbourIds until linkNeighbours.
    virtual bool read(fmt::IniFile& ini);
    // Slot 2, MA 0x0021b3d0 MoePathNode::Write: the node line and one line
    // per link (its id, 0 for none). Only the node line's result counts.
    virtual bool write(fmt::IniFile& ini) const;

    // MA 0x0021b5f0 (MAWaypoint::CopyFrom's): type, id, position, flags and
    // +0x24 copied; `other`'s links appended to these (not replacing them).
    void copyFrom(const MoePathNode& other);
    // MA 0x0021b670: the link added unless already there.
    void addNeighbour(MoePathNode* node);
    // MA 0x0021b490: the first link to `node` removed, the rest moved up.
    void removeNeighbour(const MoePathNode* node);
    // MA 0x0021b6d0: the ids read become links: each looked up by
    // MoePathGraph::nodeOrQuadrantById, kept when found and not already
    // there (so duplicate and unknown ids drop out).
    void linkNeighbours(const MoePathGraph& graph);
    // MA 0x0021b470: 0x34 + 4 per link.
    std::int32_t memoryUsage() const;

    // OpenMA: the ids read that linkNeighbours has not resolved yet. The
    // original keeps them in the link vector itself (+0x18) until then.
    const std::vector<std::int32_t>& pendingNeighbourIds() const { return m_neighbourIds; }

    std::int32_t m_type = 0;                // +0x04 1-4 in the data; 0 blocks the node (A* skips it)
    std::int32_t m_id = 0;                  // +0x08 0 until MoePathGraph::addNode numbers it
    Vec3 m_position;                        // +0x0c
    std::vector<MoePathNode*> m_neighbours; // +0x18 the links
    std::int32_t m_userData = 0;            // +0x24 copied by copyFrom; no reader in E17
    LQTHandle* m_sdsHandle = nullptr;       // +0x28 the graph's spatial database entry
    std::int32_t m_ownerUid = 0;            // +0x2c the entity whose nodes these are (0 or a UID)
    std::int32_t m_flags = 0;               // +0x30 0-3 in the data

protected:
    std::vector<std::int32_t> m_neighbourIds;
};

class MoePathQuadrant : public MoePathNode {
public:
    // MA 0x0021c430: MoePathNode's, the entry vectors empty, the box
    // (an OBB object, vtable 0x002eba14) the core's default.
    MoePathQuadrant() = default;
    // Slot 0: MA 0x0021c4f0 (scalar deleting), MA 0x0021c460 (the body).
    ~MoePathQuadrant() override;

    // Slot 1, MA 0x0021c5b0: MoePathNode::Read, then the next line
    // "%f %f %f %f %f %f %d" (exactly seven fields): the box's centre and half
    // extents (OBB::SetAxisAligned, MA 0x001f8600) and the entry count, then
    // one "%d" line per entry, refused when missing or when nothing matches.
    bool read(fmt::IniFile& ini) override;
    // Slot 2, MA 0x0021c300: MoePathNode::Write, then the box line with the
    // comment "Number of entry nodes" (refused if it is), then one line per
    // entry.
    bool write(fmt::IniFile& ini) const override;
    // Slot 3, MA 0x0021c290: whether `p` lies in the box's x-z rectangle:
    // -ex <= dx < ex and -ez <= dz < ez, dx unrounded and dz rounded to float
    // (NaN is outside).
    virtual bool contains(const Vec3& p) const;

    // MA 0x0021c510: the entry ids become entries, each looked up by
    // MoePathGraph::nodeById and kept when found and not already there; the
    // ids are then dropped.
    void linkEntries(const MoePathGraph& graph);
    // MA 0x0021c3e0: the first entry `node` removed.
    void removeEntry(const MoePathNode* node);
    // MA 0x0021c3c0: 0x8c + 4 per entry and per entry id.
    std::int32_t memoryUsage() const;

    std::vector<MoePathNode*> m_entries;  // +0x34
    std::vector<std::int32_t> m_entryIds; // +0x40 read, not linked yet
    Obb m_box;                            // +0x4c (centre +0x50, axes +0x5c, extents +0x80)
};

} // namespace ma::engine
