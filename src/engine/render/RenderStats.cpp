#include "engine/render/RenderStats.h"

#include "engine/core/GameTimer.h"
#include "engine/render/E03Pending.h"

#include <format>

namespace ma::engine {

// MA 0x000378d0 RenderStats::CountMesh
void RenderStats::countMesh(mgMesh* mesh) {
    if (!m_enabled || mesh == nullptr)
        return;
    ++m_meshes;
    const std::int32_t vertices = e03pending::meshVertexCount(mesh);
    m_vertices += vertices;
    m_polygons += e03pending::meshPolygonCount(mesh);
    if (vertices <= 4)
        ++m_quadMeshes;
}

// MA 0x00037930
X87 RenderStats::sampleFrameRate() {
    return gameTimer().fps(0);
}

// MA 0x00037990
void RenderStats::buildText() {
    m_text.assign("");
    m_text += std::format("Meshes rendered: {}\n", m_meshes);
    m_text += std::format("Vertices rendered: {}\n", m_vertices);
    m_text += std::format("Polygons rendered: {}\n", m_polygons);
    m_text += std::format("Quad meshes rendered: {}\n", m_quadMeshes);
}

// MA 0x00037ad0
void RenderStats::endFrame() {
    buildText();
    if (m_enabled) {
        m_meshes = 0;
        m_vertices = 0;
        m_polygons = 0;
        m_quadMeshes = 0;
    }
}

} // namespace ma::engine
