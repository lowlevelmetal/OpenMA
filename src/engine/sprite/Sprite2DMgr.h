#pragma once

// The 2D layer (render map 11): Sprite2DMgr (0x18c bytes, no vtable; the
// singleton 0x0035128c, which its constructor sets and SpriteBatch::Get, MA
// 0x000111d0, makes on first use). It draws rectangles, lines, frames,
// circles and textured quads in screen pixels of the 640x480 virtual screen
// as pre-transformed vertices (XYZRHW, with a colour and for the textured
// ones a texture coordinate), each through its own small mesh, drawn at once
// with the renderer's DrawMesh. The meshes come from four layers, pools of
// ready-made meshes (Sprite2DLayer): layer 0 (16 meshes) filled rectangles
// and thick lines, layer 1 (500) textured quads (the font glyphs, images,
// movie frames), layer 2 (16) polylines, layer 3 (16) one-pixel lines. A
// drawn mesh stays in use until the frame's FlushAll puts every layer's
// meshes back. A mesh's own material draws it: its render state is set for
// the colour's alpha (opaque, or alpha-blended without z writes) or, for the
// textured quads, for the blend mode asked for.
//
// The pools' internals (filling, handing out and releasing meshes, the four
// mesh builders) are unit E04's in the plan; they are reached through
// engine/sprite/E06Pending.h, and while they are pending no mesh is handed
// out and nothing is drawn (OpenMA: the original never runs without them).
// The vertices each call writes are built by the free functions below, which
// the tests check.
//
// Frame rate (PLAN 4.11): the 2D layer only draws, in drawn frames; it keeps
// no state between frames but the pools.

#include "engine/render/MaterialRenderState.h"

#include <array>
#include <cstdint>
#include <deque>
#include <vector>

namespace ma::engine {

class VertexGroup;
class mgD3DRenderer;
class mgMaterialBase;
class mgMesh;
class mgTexture;

// The vertex of the coloured shapes (stride 0x14): FVF XYZRHW | DIFFUSE.
struct SpriteVertex {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float rhw = 0.0f;
    std::uint32_t color = 0; // a D3DCOLOR (ARGB)
};
static_assert(sizeof(SpriteVertex) == 0x14);

// The vertex of the textured quads (stride 0x1c): XYZRHW | DIFFUSE | TEX1.
struct SpriteTexVertex {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float rhw = 0.0f;
    std::uint32_t color = 0;
    float u = 0.0f;
    float v = 0.0f;
};
static_assert(sizeof(SpriteTexVertex) == 0x1c);

// The colour arguments given as four bytes in memory order (blue, green,
// red, alpha: a D3DCOLOR's little-endian bytes), as most of the 2D calls
// take them.
using ColorBytes = std::array<std::uint8_t, 4>;
// The D3DCOLOR of four such bytes (the original assembles it byte by byte).
constexpr std::uint32_t packColor(const ColorBytes& c) {
    return static_cast<std::uint32_t>(c[0]) | static_cast<std::uint32_t>(c[1]) << 8 |
           static_cast<std::uint32_t>(c[2]) << 16 | static_cast<std::uint32_t>(c[3]) << 24;
}

// A point of the 2D layer.
struct Point2 {
    float x = 0.0f;
    float y = 0.0f;
};

// A pool of meshes (0x58 bytes): a free and a used deque of meshes, the
// number of meshes it fills itself with and the factory making them.
class Sprite2DLayer {
public:
    using Factory = mgMesh* (*)();

    // MA 0x00048990: both deques empty (their maps made by MA 0x00047530),
    // the mesh count and the factory kept.
    Sprite2DLayer(std::int32_t meshCount, Factory make);

    // MA 0x00047890 (named Sprite2DLayer::Flush; in no unit of the plan): every
    // used mesh, oldest first, back at the end of the free list.
    void flush();

    std::deque<mgMesh*>& freeMeshes() { return m_free; }
    std::deque<mgMesh*>& usedMeshes() { return m_used; }
    std::int32_t capacity() const { return m_capacity; }
    Factory factory() const { return m_factory; }

private:
    std::deque<mgMesh*> m_free; // +0x00
    std::deque<mgMesh*> m_used; // +0x28
    std::int32_t m_capacity;    // +0x50
    Factory m_factory;          // +0x54
};

class Sprite2DMgr {
public:
    static constexpr std::int32_t kLayerCount = 4;

    // MA 0x00048a20 Sprite2DMgr::Sprite2DMgr: becomes the singleton; the four
    // layers (16 meshes from MA 0x00047470, 500 from 0x00047480, 16 from
    // 0x00047490, 16 from 0x000474a0), not attached, z 0.
    Sprite2DMgr();
    // MA 0x00048ae0: when still attached the meshes are released as by
    // detach; the singleton cleared.
    ~Sprite2DMgr();
    Sprite2DMgr(const Sprite2DMgr&) = delete;
    Sprite2DMgr& operator=(const Sprite2DMgr&) = delete;

    // The singleton (0x0035128c) as it is, not made (SpriteBatch::Get, which
    // makes it, is unit G01's).
    static Sprite2DMgr* current();

    // MA 0x00048bf0: counted; the first attach keeps the renderer, fills the
    // layers 0 and 1, makes the line mesh (+0x18) and fills the layers 2 and
    // 3. Returns true.
    bool attach(mgD3DRenderer* renderer);
    // MA 0x00048e50: counted; the last detach releases every layer's meshes
    // and the line mesh, then deletes the singleton (this). False while
    // attached by others, true when deleted.
    bool detach();
    // MA 0x00048960 Sprite2DMgr::FlushAll: each layer's used meshes freed.
    void flushAll();

    // MA 0x00047a20 Sprite2DMgr::DrawRect: a filled rectangle (layer 0)
    // covering the pixels x .. x+w, y .. y+h, drawn with `material` when
    // given (the mesh's own material put back after), else with the mesh's
    // material in the colour's blend (opaque for alpha 0xff, else alpha).
    // Returns DrawMesh's answer.
    bool drawRect(const std::int32_t* rect, const ColorBytes& color, mgMaterialBase* material);
    // MA 0x00047c00 Sprite2DMgr::DrawQuad: a textured quad (layer 1) with
    // `material` and the corners top-right, top-left, bottom-right,
    // bottom-left (each moved by half a pixel), texture coordinates u0..u1,
    // v0..v1 and the D3DCOLOR `color`.
    bool drawQuad(mgMaterialBase* material, float u0, float v0, float u1, float v1, const Point2& topRight,
                  const Point2& topLeft, const Point2& bottomRight, const Point2& bottomLeft,
                  std::uint32_t color);
    // MA 0x00047dc0: drawQuad over `rect` turned by `angle` radians about its
    // centre (the corners from MA 0x00046f60, unit E04).
    bool drawRotatedQuad(mgMaterialBase* material, float u0, float v0, float u1, float v1,
                         const std::int32_t* rect, std::uint32_t color, float angle);
    // MA 0x00047e40: a line `width` pixels thick from p0 to p1 as a quad
    // (layer 0); false (nothing drawn) for a width below 1.
    bool drawThickLine(const Point2& p0, const Point2& p1, const ColorBytes& color, std::int32_t width);
    // MA 0x000480a0: a frame `width` thick inside `rect`: its left and right
    // edges, then its top and bottom ones (drawThickLine). Returns true.
    bool drawThickFrame(const std::int32_t* rect, const ColorBytes& color, std::int32_t width);
    // MA 0x000481e0: `texture` over `rect` (layer 1, the mesh's own material
    // with `texture` given to it for the draw) with texture coordinates
    // u0..u1, v0..v1, the D3DCOLOR `color` and the blend mode `blend`
    // (MaterialRenderState::setBlend; modes 1 and 2 also point-filter the
    // texture without z writes, and mode 2 is opaque for alpha 0xff).
    bool drawTexturedRect(mgTexture* texture, float u0, float v0, float u1, float v1,
                          const std::int32_t* rect, std::uint32_t color, std::int32_t blend);
    // MA 0x00048470: a one-pixel line (layer 3). Returns DrawMesh's answer.
    bool drawLine(const Point2& p0, const Point2& p1, const ColorBytes& color);
    // MA 0x000485b0: a closed polyline through `count` points (layer 2; its
    // vertex group replaced by a larger one, FVF 0x29, when it holds fewer
    // than count + 1 vertices); false for fewer than 2 points.
    bool drawPolyline(const Point2* points, std::int32_t count, const ColorBytes& color);
    // MA 0x00048780: the outline of `rect` (a closed polyline of its corners).
    // Returns false, whatever was drawn.
    bool drawFrame(const std::int32_t* rect, const ColorBytes& color);
    // MA 0x00048810: a circle of `segments` straight segments starting at the
    // top (pi/2); false for fewer than 3 segments or a radius below 1.
    bool drawCircleSegments(const Point2& center, std::int32_t radius, std::uint32_t segments,
                            const ColorBytes& color);
    // MA 0x00048e00: drawCircleSegments with 20 segments plus one for every
    // 10 pixels of radius above 20.
    bool drawCircle(const Point2& center, std::int32_t radius, const ColorBytes& color);
    // MA 0x00048c40 Sprite2DMgr::DrawImage: drawQuad over the pixels of
    // `rect` (its far edges one pixel further: x .. x+w+1, y .. y+h+1).
    bool drawImage(mgMaterialBase* material, float u0, float v0, float u1, float v1, const std::int32_t* rect,
                   std::uint32_t color);
    // MA 0x00048d00: drawTexturedRect of the texels of `rect` (texture
    // coordinates over the texture's size, or the texels themselves for a
    // linear texture). The third argument is not read.
    bool drawTexture(mgTexture* texture, const std::int32_t* rect, std::int32_t unused, std::uint32_t color,
                     std::int32_t blend);

    // +0x188: the z every vertex gets.
    float z() const { return m_z; }
    void setZ(float z) { m_z = z; }
    std::int32_t attachCount() const { return m_attachCount; }
    mgD3DRenderer* renderer() const { return m_renderer; }
    Sprite2DLayer& layer(std::int32_t index) { return m_layers[static_cast<std::size_t>(index)]; }
    // +0x24: 500 from the constructor; nothing reads it.
    std::int32_t unknown24() const { return m_unknown24; }

private:
    // The release common to detach and the destructor.
    void releaseMeshes();
    // The render state every coloured shape is drawn with: the mesh
    // material's own, with the blend for the colour's alpha.
    static void setColorBlend(MaterialRenderState& state, std::uint8_t alpha);
    // Draws `mesh` with its own material in the colour's blend (the tail of
    // DrawRect, DrawLine, the polylines).
    bool drawWithColorBlend(mgMesh* mesh, std::uint8_t alpha, bool releaseBeforeDraw);

    std::int32_t m_attachCount = 0;                  // +0x00
    mgD3DRenderer* m_renderer = nullptr;             // +0x04
    mgMesh* m_rectMesh = nullptr;                    // +0x08 (layer 0)
    void* m_rectVertices = nullptr;                  // +0x0c (while locked)
    mgMesh* m_quadMesh = nullptr;                    // +0x10 (layer 1)
    void* m_quadVertices = nullptr;                  // +0x14 (while locked)
    mgMesh* m_lineMesh = nullptr;                    // +0x18 (MA 0x00047180)
    mgMesh* m_thinLineMesh = nullptr;                // +0x1c (layer 3)
    mgMesh* m_polylineMesh = nullptr;                // +0x20 (layer 2)
    std::int32_t m_unknown24 = 500;                  // +0x24 (not read)
    std::array<Sprite2DLayer, kLayerCount> m_layers; // +0x28, +0x80, +0xd8, +0x130
    float m_z = 0.0f;                                // +0x188
};

// The vertices the 2D calls write (OpenMA: split out for the tests).

// MA 0x00047a20: the four corners of `rect` (x, y), (x+w, y), (x, y+h),
// (x+w, y+h), rhw left as the mesh has it (0 here).
std::array<SpriteVertex, 4> rectVertices(const std::int32_t* rect, std::uint32_t color, float z);
// MA 0x00047c00: the quad's corners, each moved by -0.5.
std::array<SpriteTexVertex, 4> quadVertices(float u0, float v0, float u1, float v1, const Point2& topRight,
                                            const Point2& topLeft, const Point2& bottomRight,
                                            const Point2& bottomLeft, std::uint32_t color, float z);
// MA 0x00047e40: the thick line's quad; false for a width below 1.
bool thickLineVertices(const Point2& p0, const Point2& p1, std::uint32_t color, std::int32_t width, float z,
                       std::array<SpriteVertex, 4>* out);
// MA 0x000481e0: the textured rectangle (corners moved by -0.5).
std::array<SpriteTexVertex, 4> texturedRectVertices(float u0, float v0, float u1, float v1,
                                                    const std::int32_t* rect, std::uint32_t color, float z);
// MA 0x00048810: the circle's `segments` points and the first again.
std::vector<Point2> circlePoints(const Point2& center, std::int32_t radius, std::uint32_t segments);
// MA 0x00048e00: the segments drawCircle uses for `radius` (>= 1).
std::uint32_t circleSegments(std::int32_t radius);
// MA 0x000481e0: the render state of a textured rectangle, from the
// material's own.
MaterialRenderState texturedRectState(const MaterialRenderState& own, std::int32_t blend,
                                      std::uint32_t color);

} // namespace ma::engine
