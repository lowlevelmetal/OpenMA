#pragma once

// The renderer's draw statistics (0x20 bytes at mgD3DRenderer +0x34; MA
// 0x000378d0-0x00037ad0): meshes, vertices, polygons and "quad meshes"
// (meshes of at most four vertices) drawn this frame while counting is on,
// and the text of the last frame's figures, which the renderer's slot 5
// copies out for the debug overlay.

#include "core/X87.h"

#include <cstdint>
#include <string>

namespace ma::engine {

class mgMesh;

class RenderStats {
public:
    // MA 0x00037940 (classified STL by the plan's index): an empty text,
    // counting off, the counters 0.
    RenderStats() = default;

    // MA 0x00037920: counting on or off (renderer slot 4, MA 0x000337c0).
    void setEnabled(bool enabled) { m_enabled = enabled; }
    // MA 0x000378d0 RenderStats::CountMesh: while counting and for a mesh:
    // one mesh more, its vertex count (mesh slot +0x44) and polygon count
    // (slot +0x64) added, and one quad mesh more when it has at most four
    // vertices.
    void countMesh(mgMesh* mesh);
    // MA 0x00037930: the frame rate over all samples (Timer::GetFPS(0)),
    // whose printing is compiled out of the retail executable: the value is
    // dropped. Returns it (OpenMA).
    X87 sampleFrameRate();
    // MA 0x00037ad0: the text of this frame's figures (MA 0x00037990), then
    // the counters back to 0 while counting.
    void endFrame();
    // MA 0x00037990: "Meshes rendered: %i\n", "Vertices rendered: %i\n",
    // "Polygons rendered: %i\n", "Quad meshes rendered: %i\n" (MA 0x00037960
    // appends each: STLport's string append, std::string's).
    void buildText();

    bool enabled() const { return m_enabled; }
    std::int32_t meshes() const { return m_meshes; }
    std::int32_t vertices() const { return m_vertices; }
    std::int32_t polygons() const { return m_polygons; }
    std::int32_t quadMeshes() const { return m_quadMeshes; }
    const std::string& text() const { return m_text; }

private:
    std::string m_text;            // +0x00
    bool m_enabled = false;        // +0x0c
    std::int32_t m_meshes = 0;     // +0x10
    std::int32_t m_vertices = 0;   // +0x14
    std::int32_t m_polygons = 0;   // +0x18
    std::int32_t m_quadMeshes = 0; // +0x1c
};

} // namespace ma::engine
