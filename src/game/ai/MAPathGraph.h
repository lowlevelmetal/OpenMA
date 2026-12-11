#pragma once

// MAPathGraph, the game's path graph (vtable 0x0031198c, 7 slots, 0x3c bytes;
// unit G11, local/re/maps/ai.md 2.7): E17's MoePathGraph with the tools'
// graph build added. MAPathDB (MA 0x00132a80) makes one for the mech map and
// one for the road map and loads them from the level's .map files (slot 2,
// MoePathGraph's Load); the game only reads them afterwards.
//
// The tools' graph build fills its other slots: slot 1 (MA 0x00190550,
// over MoePathGraph::Reset) makes a graph from the level instead (a grid of
// nodes every 20 over the given area at the terrain height, slot 4 MA
// 0x0018f7a0; the road nodes of the roads and corporals, MA 0x00190180 and
// 0x00190130; links between nodes within 30, slot 5 MA 0x0018f050; a debug
// box per node in the scene; the roads tied to the grid and the grid pruned
// where nothing passes, slot 6 MA 0x001903d0). Nothing in the executable
// calls a path graph's slot 1 (MoePathGraph::Reset's only caller is the
// build itself, MAPathGraph's vtable is referenced only by its constructor
// and destructor, and MAPathDB loads its graphs from the .map files), so
// the retail game never builds a graph: the build is not ported (the
// parity record lists its 15 functions). The slots are not declared here.
// Parity record: docs/parity/G11-ai-brains.md.

#include "engine/ai/MoePathGraph.h"

namespace ma::game {

class MAPathGraph : public engine::MoePathGraph {
public:
    // MA 0x0018f000 MAPathGraph::MAPathGraph: MoePathGraph's.
    MAPathGraph();
    // slot 0: MA 0x0018f030 (scalar deleting), MA 0x0018f020 (the body:
    // MoePathGraph's destructor).
    ~MAPathGraph() override;
};

} // namespace ma::game
