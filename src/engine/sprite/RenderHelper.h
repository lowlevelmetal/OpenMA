#pragma once

// The debug and marker geometry (MA 0x00048ec0-0x0004aea0): RenderHelper (0x38
// bytes, no vtable; the singleton 0x00352488, set by its constructor and made
// by RenderHelper::Get, MA 0x00011900, unit G01). Attached to the renderer it
// makes a few fixed meshes (two quads, a box, a wire cube, a point, a line, a
// line list); it builds meshes from the procedural shapes (ProcShape.h)
// sampled on a grid (boxes, spheres, capped cylinders, arrows), each with a
// material of one colour; and it draws a wire box round an oriented box and
// spheres and arrows placed in the world. The scene's debug view (unit E08),
// the AI's and the triggers' debug draws and the disabled-entity marker
// (G04) use it.
//
// Meshes, vertex groups and index lists are unit E04's and materials unit
// E05's, reached directly and through the renderer (unit E03). The
// vertices the builders write are computed by the free functions below,
// which the tests check.

#include "core/Geometry.h"
#include "core/Vector.h"
#include "engine/sprite/Sprite2DMgr.h"

#include <array>
#include <cstdint>
#include <vector>

namespace ma {
class Transform;
}

namespace ma::engine {

class ProcShape;
class mgD3DRenderer;
class mgMaterialBase;
class mgMesh;

// The vertex of the shape meshes (stride 0x20): position, normal, u, v.
struct ShapeVertex {
    Vec3 position;
    Vec3 normal;
    float u = 0.0f;
    float v = 0.0f;
};
static_assert(sizeof(ShapeVertex) == 0x20);

class RenderHelper {
public:
    // MA 0x00048fa0: becomes the singleton; not attached, no meshes.
    RenderHelper();
    ~RenderHelper();
    RenderHelper(const RenderHelper&) = delete;
    RenderHelper& operator=(const RenderHelper&) = delete;

    // The singleton (0x00352488) as it is, null when none was made.
    static RenderHelper* current();
    // MA 0x00011900 RenderHelper::Get: the singleton, made on first use (0x38
    // bytes; the constructor makes itself the singleton).
    static RenderHelper* get();

    // MA 0x0004ae80: counted; the first attach keeps the renderer and makes
    // the fixed meshes (MA 0x0004aa60). True, or the meshes' result.
    bool attach(mgD3DRenderer* renderer);
    // OpenMA (the soft relaunch, which stands in for XLaunchNewImage): the
    // original has no detach, its helper lives until the process ends. Here
    // counted like Sprite2DMgr's (MA 0x00048e50): the last detach gives the
    // fixed meshes back while the renderer they came from still exists and
    // deletes the singleton, so the next boot's attach is a first one again.
    // False while attached by others, true when deleted.
    bool detach();
    // MA 0x0004aa60: the quads (+0x08, +0x10), the box (+0x18), the wire
    // cube of size 1 (+0x20), the point (+0x24), the line (+0x28) and the
    // 40-vertex line list (+0x2c).
    bool makeFixedMeshes();

    // MA 0x00048ec0: an empty indexed mesh of the given vertex (FVF 0x1003)
    // and index counts with `material` (type 0); null when it fails.
    mgMesh* createMesh(std::int32_t vertexCount, std::int32_t indexCount, mgMaterialBase* material);
    // MA 0x00048fd0: a wire cube 2*size wide round the origin (8 vertices of
    // position and normal, FVF 3, 15 line pairs, type 2) with a new material
    // drawn flat; the second argument is not read. Returns the mesh's result.
    bool makeWireCube(float size, std::int32_t unused, mgMesh** out);
    // MA 0x00049670: a quad of four zeroed vertices (FVF 9), indices 0 1 2 3
    // 2 1, a SOLID material drawn flat and point-filtered.
    mgMesh* makeQuad();
    // MA 0x00049790: likewise with FVF 0x1009, the first vertex's colour word
    // 0x0fffffff and a BASE material.
    mgMesh* makeColorQuad();
    // MA 0x000498b0: one point (FVF 9, type 3).
    mgMesh* makePoint();
    // MA 0x00049990: one line (FVF 9, two vertices, type 2).
    mgMesh* makeLine();
    // MA 0x00049a70: a line list of `count` vertices without indices (type 2).
    mgMesh* makeLines(std::int32_t count);

    // MA 0x00049b20: the (cols+1) x (rows+1) grid of `shape` written into
    // `mesh`'s vertices from `firstVertex` (u = col/cols, v = row/rows;
    // normals negated when `flip`).
    void fillShapeGrid(const ProcShape& shape, std::int32_t cols, std::int32_t rows, mgMesh* mesh,
                       std::int32_t firstVertex, bool flip);
    // MA 0x00049c60: the grid's two triangles per cell into `mesh`'s indices
    // from `firstIndex` (winding reversed when `flip`).
    void fillShapeIndices(std::int32_t cols, std::int32_t rows, mgMesh* mesh, std::int32_t baseVertex,
                          std::int32_t firstIndex, bool flip);
    // MA 0x0004a350: both, then the cursors moved past what was written.
    void fillShape(const ProcShape& shape, std::int32_t cols, std::int32_t rows, mgMesh* mesh, bool flip,
                   std::int32_t* vertexCursor, std::int32_t* indexCursor);
    // MA 0x00049e60: the 24 vertices of a box (each face's four corners, its
    // normal and texture corners) from `box` into `*mesh`. Returns the
    // unlock's answer.
    bool fillBox(const Obb& box, mgMesh** mesh);

    // MA 0x00049d60: `mesh` drawn with the world matrix of `transform` (its
    // matrix updated when dirty) with rows scaled by `scale` and the
    // translation `position`; the world matrix is the identity again after.
    bool drawMeshAt(mgMesh* mesh, const Vec3& position, Transform& transform, const Vec3& scale);
    // MA 0x0004a250: a new SOLID material of the colour (bytes blue, green,
    // red, alpha in memory; diffuse set from the first three), drawn flat
    // and point-filtered, opaque for alpha 0xff, else alpha-blended with the
    // alpha alpha/255.
    mgMaterialBase* createColorMaterial(const ColorBytes& color);
    // MA 0x0004a3d0: the world matrix of `box`: its axes scaled by its
    // extents, its centre.
    void setWorldFromObb(const Obb& box);
    // MA 0x0004a490: the wire cube (+0x20) drawn over `box` in the colour.
    // Returns true.
    bool drawObb(const Obb& box, const ColorBytes& color);

    // MA 0x0004a520: an arrow along +z: a shaft (cylinder, its base disc)
    // `shaftLength` long and `shaftRadius` wide, then a head (cone, its base
    // disc at the shaft's end), `sides` around. True when the mesh was made.
    bool buildArrowMesh(float shaftLength, float shaftRadius, float headLength, float headRadius,
                        std::int32_t sides, mgMaterialBase* material, mgMesh** out);
    // MA 0x0004a720: an arrow `length` long (shaft 0.7, head 0.3 of it),
    // shaft radius `radius` and head radius 1.25 of it, 40 sides, in the
    // colour.
    bool buildColoredArrowMesh(float length, float radius, const ColorBytes& color, mgMesh** out);
    // MA 0x0004a790: the unit box (24 vertices of FVF 0x1003, 36 indices,
    // type 0, no material) filled from a box of extents 1.
    mgMesh* makeBoxMesh();
    // MA 0x0004a9f0: `shape` on a cols x rows grid as a new mesh.
    mgMesh* buildShapeMesh(const ProcShape& shape, std::int32_t cols, std::int32_t rows,
                           mgMaterialBase* material);
    // MA 0x0004aac0: an arrow (MA 0x0004a720) drawn at `position` with
    // `transform`, then released.
    bool drawArrow(const Vec3& position, Transform& transform, float length, float radius,
                   const ColorBytes& color);
    // MA 0x0004ab30: a box `size` wide (extents size/2) with `material`.
    bool buildBoxMesh(float size, mgMaterialBase* material, mgMesh** out);
    // MA 0x0004abb0 (G04 calls it its "procedural sphere"): buildBoxMesh in
    // the colour.
    bool buildColoredBoxMesh(float size, const ColorBytes& color, mgMesh** out);
    // MA 0x0004abf0: a sphere of `radius` on a segments x segments grid;
    // false (nothing made) for a radius at or below 0.
    bool buildSphereMesh(float radius, std::int32_t segments, mgMaterialBase* material, mgMesh** out);
    // MA 0x0004acc0: a cylinder of `radius` and `height` along +z, `sides`
    // around, with its two end discs when `capped`.
    bool buildCylinderMesh(float radius, float height, std::int32_t sides, mgMaterialBase* material,
                           bool capped, mgMesh** out);
    // MA 0x0004ae30 (G04 calls it its "procedural cone"): buildCylinderMesh in
    // the colour.
    bool buildColoredCylinderMesh(float radius, float height, std::int32_t sides, const ColorBytes& color,
                                  bool capped, mgMesh** out);
    // MA 0x0004aea0: a sphere drawn at `center` (identity orientation, scale
    // 1), then released; true without drawing for a radius at or below
    // 0.0002 (0x002eba28).
    bool drawSphere(const Vec3& center, float radius, std::int32_t segments, const ColorBytes& color);

    std::int32_t attachCount() const { return m_attachCount; }
    mgD3DRenderer* renderer() const { return m_renderer; }
    mgMesh* wireCube() const { return m_wireCube; }
    // +0x30, +0x34: 500 and 0 from the constructor; nothing reads them.
    std::int32_t unknown30() const { return m_unknown30; }
    std::int32_t unknown34() const { return m_unknown34; }

private:
    // OpenMA: the fixed meshes released (detach).
    void releaseFixedMeshes();

    std::int32_t m_attachCount = 0;      // +0x00
    mgD3DRenderer* m_renderer = nullptr; // +0x04
    mgMesh* m_quad = nullptr;            // +0x08
    void* m_quadVertices = nullptr;      // +0x0c (always null)
    mgMesh* m_colorQuad = nullptr;       // +0x10
    void* m_colorQuadVertices = nullptr; // +0x14 (while filled)
    mgMesh* m_box = nullptr;             // +0x18
    void* m_boxVertices = nullptr;       // +0x1c (always null)
    mgMesh* m_wireCube = nullptr;        // +0x20
    mgMesh* m_point = nullptr;           // +0x24
    mgMesh* m_line = nullptr;            // +0x28
    mgMesh* m_lines = nullptr;           // +0x2c
    std::int32_t m_unknown30 = 500;      // +0x30 (not read)
    std::int32_t m_unknown34 = 0;        // +0x34
};

// The data the builders write (OpenMA: split out for the tests).

// MA 0x00048fd0: the wire cube's eight vertices (position size*(+-1), the
// unnormalized normal (+-1, +-1, +-1)) and its 30 indices.
std::array<float, 48> wireCubeVertices(float size);
const std::array<std::uint16_t, 30>& wireCubeIndices();
// MA 0x0004a790: the box's 36 indices.
const std::array<std::uint16_t, 36>& boxIndices();
// MA 0x00049e60: the box's 24 vertices from its corners and axes.
std::array<ShapeVertex, 24> boxVertices(const Vec3 (&corners)[8], const Obb& box);
// MA 0x00049b20: the shape's grid of vertices.
std::vector<ShapeVertex> shapeGridVertices(const ProcShape& shape, std::int32_t cols, std::int32_t rows,
                                           bool flip);
// MA 0x00049c60: the grid's indices.
std::vector<std::uint16_t> shapeGridIndices(std::int32_t cols, std::int32_t rows, std::int32_t baseVertex,
                                            bool flip);
// MA 0x0004a250: the colour material's render state from its own.
MaterialRenderState colorMaterialState(const MaterialRenderState& own, std::uint8_t alpha);
// MA 0x0004a3d0: the world matrix of an oriented box.
Mat44 obbWorldMatrix(const Obb& box);

} // namespace ma::engine
