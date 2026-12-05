#include "engine/ai/MoePath.h"

#include "engine/ai/MoeAStar.h"

namespace ma::engine {

// MA 0x0021b2d0 MoePath::MoePath
MoePath::MoePath() : m_solver(MoeAStar::get()) {}

// MA 0x0021b240 MoePath::Compute
bool MoePath::compute(MoePathNode* start, MoePathNode* goal, float budgetMs) {
    if (start == nullptr || goal == nullptr || m_solver == nullptr)
        return false;
    m_goal = goal;
    const bool reached = m_solver->search(start, goal, m_nodes, budgetMs, nullptr, nullptr);
    m_complete = reached;
    m_partial = false;
    if (!m_nodes.empty()) {
        m_cursor = 0;
        if (!reached)
            m_partial = true;
    }
    return reached;
}

// MA 0x0021b2a0
bool MoePath::advance() {
    if (m_nodes.empty())
        return false;
    ++m_cursor;
    if (m_cursor != m_nodes.size())
        return true;
    --m_cursor;
    return false;
}

} // namespace ma::engine
