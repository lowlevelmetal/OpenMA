#pragma once

// Path graphs (.map, MoePathGraph): the AI's mech and road graphs
// (\Pathfinding\<Level>_Mech.map and _Traffic.map). An engine INI file whose
// node lines have an empty key, so the reader walks them with NextKey(null):
//
//   [Params]     Nodes: = N
//                Quadrants: = Q
//   [Nodes]      = id type flags x y z nConnections group    (one per node)
//                = neighbourId                               (nConnections lines)
//   [Quadrants]  Q quadrants: a node line and its neighbours, then
//                = minx miny minz maxx maxy maxz nEntries and nEntries id lines
//
// Format notes: docs/formats/road-map.md.

#include "fmt/IniFile.h"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ma::fmt {

// MA 0x21b820 MoePathNode::Read (fields at MoePathNode +8, +4, +0x30, +0xc,
// +0x2c, as the writer MA 0x21b3d0 orders them).
struct PathNode {
    std::int32_t id = 0;
    std::int32_t type = 0;  // 1-4 in the data (4: the mech grid)
    std::int32_t flags = 0; // 0-3 in the data
    std::array<float, 3> position{};
    std::int32_t group = 0; // optional eighth field; the graph's search skips group 0
    std::vector<std::int32_t> neighbours;
    int fields = 0; // how many of the eight the node line gave (7 or 8)
};

// MA 0x21c5b0, a MoePathQuadrant's read: its node part, then the bounds and
// the entry nodes.
struct PathQuadrant {
    PathNode node;
    std::array<float, 3> boundsMin{};
    std::array<float, 3> boundsMax{};
    std::vector<std::int32_t> entries;
};

struct PathGraph {
    std::int32_t nodeCount = 0;     // [Params] Nodes:
    std::int32_t quadrantCount = 0; // [Params] Quadrants:
    std::vector<PathNode> nodes;
    std::vector<PathQuadrant> quadrants;
};

// MA 0x21ae50 MoePathGraph::Load: MA 0x21a990 ReadQuadrants (which needs
// [Params] Quadrants: and a [Quadrants] section, even for none), then MA
// 0x21aca0 ReadNodes. Node and neighbour ids are not resolved (the original
// links them afterwards).
std::optional<PathGraph> readPathGraph(IniFile& ini, std::string* error = nullptr);
std::optional<PathGraph> readPathGraph(std::span<const std::byte> file, std::string* error = nullptr);

} // namespace ma::fmt
