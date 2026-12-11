#pragma once

// A unit's path (MoePath, 0x20 bytes, no vtable): the nodes from the A*
// solver and a cursor walking them. The AI states (G12, G42) compute one
// towards a goal node with a budget of 1 or 2 ms and follow it node by node.
// Parity record: docs/parity/E17-pathfinding-ai.md.

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ma::engine {

class MoeAStar;
class MoePathGraph;
class MoePathNode;

class MoePath {
public:
    // MA 0x0021b2d0 MoePath::MoePath: empty, then the process's solver
    // (MoeAStar::get, MA 0x0021b1d0).
    MoePath();

    // MA 0x0021b240 MoePath::Compute: false without a start, a goal or a
    // solver; otherwise the goal kept, the solver's search (slot 0) into the
    // node list with no callbacks, its result kept as `complete`, and when
    // the list is not empty the cursor back on its first node and `partial`
    // set if the search did not reach the goal.
    bool compute(MoePathNode* start, MoePathNode* goal, float budgetMs);
    // MA 0x0021b2a0: the cursor one node on; false (the cursor kept on the
    // last node) at the end, and for an empty path.
    bool advance();

    // OpenMA: the node under the cursor, null when there is none.
    MoePathNode* current() const { return m_cursor < m_nodes.size() ? m_nodes[m_cursor] : nullptr; }

    std::vector<MoePathNode*> m_nodes; // +0x00
    std::size_t m_cursor = 0;          // +0x0c an iterator into the list in the original
    MoePathNode* m_goal = nullptr;     // +0x10
    bool m_complete = false;           // +0x14 the last compute reached the goal
    bool m_partial = false;            // +0x15 it stopped on the budget with a path so far
    MoeAStar* m_solver = nullptr;      // +0x18
    MoePathGraph* m_graph =
        nullptr; // +0x1c zeroed by the constructor; the AI states keep the graph the path was computed in
};

} // namespace ma::engine
