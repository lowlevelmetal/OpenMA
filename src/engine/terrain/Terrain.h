#pragma once

// The terrain engine (0x51dc bytes, constructor MA 0x000662b0;
// local/re/maps/world.md 2): a regular heightfield of (N+1) x (N+1) 8-bit
// samples, each an index into a 256-entry height palette, the two height
// samplers gameplay uses, the ray casts, and the cells of 16 x 16 quads the
// renderer draws, culls and streams.
//
// Gameplay reads it through MATerrain (unit G17): the physics ground height
// is getHeight (MA 0x000628a0), the slope normal getHeightAndNormal (MA
// 0x00062ad0), decals use the conforming patch meshes and rayIntersect. The
// whole translation unit (MA 0x0005ff80-0x00067400) is compiled without
// optimisation (/Od, numerics.md 7.2): every statement is evaluated on the
// x87 stack and rounded to float when it is assigned, so the port writes it
// statement by statement with float locals; the few optimised COMDAT
// functions in it (the face normals, the patch positions) keep their own
// spills, read in the listing.
//
// The meshes, vertex groups, index lists and materials are units E04's and
// E05's: until they land the renderer makes none (E03's pending managers
// return null), the terrain then draws nothing, and the calls into those
// objects go through engine/terrain/E13Pending.h. The renderer itself (E03)
// is called directly.
//
// Frame rate (PLAN 4.11): the terrain is static; its cells are drawn at
// world positions with the identity world matrix, so a drawn frame needs no
// blending. Cell visibility (and so the streaming of cell meshes) is decided
// in the drawn frame from the active camera, as in the original, and feeds
// no game state.

#include "core/Math.h"
#include "engine/render/MaterialRenderState.h"
#include "fmt/PicImage.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace ma {
struct Ray;
}

namespace ma::engine {

class IndexList;
class TerrainStats;
class VertexGroup;
class mgD3DRenderer;
class mgMaterialBase;
class mgMesh;
class mgTexture;
struct Frustum;

class Terrain {
public:
    // The flag word (+0x000).
    static constexpr std::uint32_t kLit = 0x2;               // vertex normals, the 40-byte vertices
    static constexpr std::uint32_t kDetailModulate = 0x10;   // the detail maps modulate
    static constexpr std::uint32_t kBandedStrips = 0x40;     // the 13-row strip index builder (always set)
    static constexpr std::uint32_t kWireframe = 0x10000000;  // a wireframe overlay (debug, never set)
    static constexpr std::uint32_t kUntextured = 0x20000000; // the flat material (no texture)
    static constexpr std::uint32_t kInitialized = 0x80000000;

    // The engine's vertex format flags the cell meshes use (renderer slot
    // 11): position, normal and two UV sets (40 bytes); position and two UV
    // sets (28 bytes); position and colour (16 bytes, the debug path).
    static constexpr std::uint32_t kLitFormat = 0x2003;
    static constexpr std::uint32_t kUnlitFormat = 0x2001;
    static constexpr std::uint32_t kDebugFormat = 9;
    static constexpr std::size_t kLitStride = 40;
    static constexpr std::size_t kUnlitStride = 28;
    static constexpr std::size_t kDebugStride = 16;

    // MA 0x003463f4: the most released cell meshes the pool keeps.
    static constexpr std::size_t kPoolCapacity = 32;

    // A cell record (0x28 bytes, +0x894; the constructor MA 0x00062200 only
    // constructs the centre).
    struct Cell {
        std::uint32_t flags = 0;    // +0x00 bit 0: bounds computed; bit 31: missed one visibility test
        float radius = 0.0f;        // +0x04 the bounding sphere's
        float minY = 0.0f;          // +0x08
        float midY = 0.0f;          // +0x0c
        float maxY = 0.0f;          // +0x10
        Vec3 center;                // +0x14 (x, midY, z)
        mgMesh* mesh = nullptr;     // +0x20
        mgMesh* wireMesh = nullptr; // +0x24 the wireframe overlay's
    };
    static constexpr std::uint32_t kCellBoundsComputed = 0x1;
    static constexpr std::uint32_t kCellMissed = 0x80000000;

    // A sample position: the column and row of the heightfield.
    struct SampleIndex {
        std::int32_t x = 0;
        std::int32_t z = 0;
    };

    // MA 0x000662b0 Terrain::Terrain: the two vectors, ClearFields, the
    // renderer (Renderer::GetChecked), the statistics, an empty height
    // bitmap, then the defaults.
    Terrain();
    // MA 0x00067900 Terrain::~Terrain: Shutdown when initialised, the height
    // map's name freed, the mesh pool released, the statistics and the
    // bitmap deleted.
    ~Terrain();
    Terrain(const Terrain&) = delete;
    Terrain& operator=(const Terrain&) = delete;

    // --- set-up and lifetime ---------------------------------------------------------------
    // MA 0x00064cf0 Terrain::Initialize: the initialised flag, the height
    // curve, the row table, the material and the cells' bounds.
    bool initialize();
    // MA 0x00066a90 Terrain::Shutdown: when initialised, the cells, the
    // materials, the row table, the debug meshes and the five names, then
    // ClearFields and the defaults with the initialised flag cleared.
    bool shutdown();
    // MA 0x00062320 Terrain::ClearFields (returns 0x400 in the original)
    void clearFields();
    // MA 0x000613b0 Terrain::SetDefaults
    void setDefaults();

    // --- the settings MATerrain applies (world.md 2.2) -----------------------------------
    // MA 0x00066ce0 Terrain::SetSize (only the editor's MATerrain::SetAttribute
    // MA 0x000df080 calls it): the cells and the row table rebuilt for a
    // heightfield of width x depth samples.
    bool setSize(std::int32_t width, std::int32_t depth);
    // MA 0x00066dc0 Terrain::SetSampleSpacing ("World Scale")
    bool setSampleSpacing(float spacing);
    // MA 0x00066e00 Terrain::SetMinHeight, MA 0x00066e40 Terrain::SetMaxHeight
    bool setMinHeight(float height);
    bool setMaxHeight(float height);
    // MA 0x00066e80 Terrain::SetCellVerts ("Cell Size")
    bool setCellVerts(std::int32_t cellVerts);
    // MA 0x00066ed0 Terrain::SetLighting
    void setLighting(bool lit);
    // MA 0x00066f10 Terrain::SetHeightBitmap: the bitmap copied, the sample
    // counts taken from it and the row table built (bitmap row j is world row
    // N - j), then the cells.
    bool setHeightBitmap(const fmt::PicImage& bitmap);
    // MA 0x000670e0 Terrain::SetBaseTexture, MA 0x000671a0
    // Terrain::SetDetailTexture, MA 0x00067260 Terrain::SetDetailTexture1: the
    // name kept and the texture found through the renderer (slot 16) unless
    // the name is the one held.
    bool setBaseTexture(std::string_view name);
    bool setDetailTexture(std::string_view name);
    bool setDetailTexture1(std::string_view name);
    // MA 0x00064560 Terrain::SetDetailModulate
    bool setDetailModulate(bool modulate);
    // MA 0x00067320 Terrain::SetDetailParams (only the editor calls it).
    bool setDetailParams(float multiplier, float blend, bool modulate);
    // MATerrain::ApplySettings (MA 0x000de8a0, unit G17) writes these two
    // fields directly.
    void setDetailMultiplier(float multiplier) { m_detailMultiplier = multiplier; }
    void setDetailBlend(float blend) { m_detailBlend = blend; }

    // --- accessors -------------------------------------------------------------------------
    // MA 0x000611f0 Terrain::GetVertexDims: the sample counts.
    bool vertexDims(std::int32_t* width, std::int32_t* depth) const;
    // MA 0x00061220, 0x00061240, 0x00061260 (the editor's attribute getters)
    X87 sampleSpacing() const { return m_spacing; }
    X87 minHeight() const { return m_minHeight; }
    X87 maxHeight() const { return m_maxHeight; }
    // MA 0x00061280 Terrain::GetWorldSizeX, MA 0x000612a0 GetWorldSizeZ: the
    // quad count times the spacing, unrounded.
    X87 worldSizeX() const;
    X87 worldSizeZ() const;
    // MA 0x000612c0 Terrain::GetCellVerts
    std::int32_t cellVerts() const { return m_cellVerts; }
    // MA 0x000612e0 Terrain::IsLit
    bool isLit() const { return (m_flags & kLit) != 0; }

    std::uint32_t flags() const { return m_flags; }
    std::int32_t quadsX() const { return m_quadsX; }
    std::int32_t quadsZ() const { return m_quadsZ; }
    std::int32_t cellsX() const { return m_cellsX; }
    std::int32_t cellsZ() const { return m_cellsZ; }
    float detailMultiplier() const { return m_detailMultiplier; }
    float detailBlend() const { return m_detailBlend; }
    const std::array<float, 256>& palette() const { return m_palette; }
    const std::array<float, 256>& curve() const { return m_curve; }
    const std::vector<Cell>& cells() const { return m_cells; }
    std::int32_t materialMode() const { return m_materialMode; }
    mgMaterialBase* material() const { return m_material; }
    std::size_t meshPoolSize() const { return m_meshPool.size(); }
    const TerrainStats& stats() const { return *m_stats; }
    const fmt::PicImage& heightBitmap() const { return m_heightBitmap; }
    bool hasRowTable() const { return !m_rowOffsets.empty(); }
    // The sample of world row `row` (0 = the minimum-z edge), column `col`,
    // as the original reads it through its row table: rows[row][col].
    // OpenMA: reads outside the table or the bitmap (the original reads
    // memory there) give 0, and the row before the first one is the first
    // one (world.md 2.4 quirk 3).
    std::uint8_t sample(std::int32_t row, std::int32_t col) const;

    // --- heights (world.md 2.3-2.5) -------------------------------------------------------
    // MA 0x00062220 Terrain::LoadHeightCurve: the curve from a text file (a
    // count, then that many floats), else the linear i / 255; then the
    // palette. True when the file was read.
    bool loadHeightCurve(const std::string* name);
    // MA 0x00060ee0 Terrain::RebuildHeightPalette
    void rebuildHeightPalette();
    // MA 0x00060b40 Terrain::EnsureHeightRows: without a row table, the
    // height map file (never named in retail) or else a flat bitmap at the
    // palette index whose interval holds 0.
    bool ensureHeightRows();
    // MA 0x00060ea0 Terrain::FreeRowTable
    bool freeRowTable();

    // MA 0x000628a0 Terrain::GetHeight: the physics ground height under
    // p.x, p.z; written to p.y and returned. 0 outside [0, N-1) quads or
    // before Initialize.
    float getHeight(Vec3& p) const;
    // MA 0x00062ad0 Terrain::GetHeightAndNormal: the height as GetHeight
    // (floor cells, [0, N) quads) and the triangle's unit normal; outside,
    // p.y = 0 and the normal is not written.
    float getHeightAndNormal(Vec3& p, Vec3& normal) const;
    // MA 0x0005ff80 (unnamed): the sample under a point, its x and z clamped
    // to [0, N·s] and divided by the spacing, truncated (ftol).
    SampleIndex sampleIndexAt(const Vec3& p) const;

    // --- ray casts (world.md 2.7) ---------------------------------------------------------
    // MA 0x00064d50 Terrain::RayIntersect: the distance along `ray` to the
    // ground, at most *length (which receives it). A grid march with
    // bisection, not an exact triangle test.
    bool rayIntersect(const Ray& ray, float* length) const;
    // MA 0x000625d0 Terrain::RayHitsCell: the ray against the two triangles
    // of the cell under its origin (inside [0, N·s] only).
    bool rayHitsCell(const Ray& ray, float* t) const;
    // MA 0x000642b0 Terrain::RayMarchStep: 1 hit (bisected; *hitT set), 2
    // gave up, 0 go on.
    int rayMarchStep(const Ray& ray, float t, float* hitT) const;
    // The march's step (MA 0x00368410, a global the march and the steps
    // share) and the last hit point (MA 0x003684ac, a function-local static
    // of RayMarchStep): kept for tests.
    static float marchStep();
    static const Vec3& lastHitPoint();
    // MA 0x003684c8 and 0x003684c0: the cell meshes released and their
    // cycles, summed over the frames by Render for its report (debug output
    // in the original).
    static std::int32_t totalReleasedMeshes();
    static std::int64_t totalReleaseCycles();

    // --- cells (world.md 2.8) ---------------------------------------------------------------
    // MA 0x00066760 Terrain::BuildCells
    bool buildCells();
    // MA 0x000640f0 Terrain::RebuildCellBounds
    bool rebuildCellBounds();
    // MA 0x00063e70 Terrain::ComputeCellBounds
    bool computeCellBounds(std::int32_t cell);
    // MA 0x00062f20 Terrain::GetCellOrigin: the cell's world origin and its
    // first sample.
    bool cellOrigin(std::int32_t cell, Vec3* origin, SampleIndex* first) const;
    // MA 0x00060f40 Terrain::GetCellCenter
    bool cellCenter(std::int32_t cell, Vec3* center) const;
    // MA 0x00066940 Terrain::DestroyCells
    bool destroyCells();
    // MA 0x000669e0 Terrain::InvalidateCells
    bool invalidateCells();
    // MA 0x00066b60 Terrain::UpdateCellVisibility: the cell's sphere against
    // the frustum; a visible cell gets a mesh, a cell missed twice in a row
    // loses it.
    bool updateCellVisibility(std::int32_t cell, const Frustum& frustum);
    // MA 0x000648d0 Terrain::CreateCellMesh: from the pool, or new.
    mgMesh* createCellMesh(std::int32_t cell);
    // MA 0x00066590 Terrain::ReleaseCellMesh: to the pool, or released when
    // it is full.
    bool releaseCellMesh(std::int32_t cell);
    // MA 0x00065a60 (unnamed): every pooled mesh released, the pool emptied.
    void releaseMeshPool();

    // --- drawing --------------------------------------------------------------------------
    // MA 0x000673c0 Terrain::Render: every visible cell drawn (renderer slot
    // 32, or 31 with `params`) with the identity world matrix.
    bool render(const MaterialRenderState* params);
    // MA 0x00063a30 Terrain::FillCellVertices and its three paths: MA
    // 0x000636d0 FillCellVerticesLit (retail), MA 0x00063420
    // FillCellVerticesUnlit, MA 0x000631d0 FillCellVerticesDebug.
    bool fillCellVertices(std::int32_t cell, VertexGroup** vertices, bool create);
    bool fillCellVerticesLit(std::int32_t cell, VertexGroup** vertices, bool create);
    bool fillCellVerticesUnlit(std::int32_t cell, VertexGroup** vertices, bool create);
    bool fillCellVerticesDebug(std::int32_t cell, VertexGroup** vertices, bool create);
    // MA 0x00060630 Terrain::BuildCellIndexBuffer (13-row bands, flag 0x40)
    // and MA 0x00060360 BuildCellIndexBufferRows (12-row lists): the shared
    // index list, made once.
    bool buildCellIndexBuffer(IndexList** out);
    bool buildCellIndexBufferRows(IndexList** out);
    // The index count each builder writes.
    static std::int32_t cellIndexCount(std::int32_t cellVerts);
    static std::int32_t cellIndexCountRows(std::int32_t cellVerts);
    // The indices of each builder for one cell, as they are written (for the
    // builders and the tests).
    static void writeCellIndices(std::int32_t cellVerts, std::uint16_t* out);
    static void writeCellIndicesRows(std::int32_t cellVerts, std::uint16_t* out);
    // MA 0x000614a0 Terrain::ComputeRowFaceNormals: the two triangles' normals
    // (not normalised) of `count` quads from column x between rows z and
    // z + 1, rows and columns clamped to the heightfield.
    bool computeRowFaceNormals(std::int32_t x, std::int32_t z, std::int32_t count, Vec3* out);
    // MA 0x00061e00 Terrain::ComputeSmoothNormals: the vertex normals of a
    // block of samples, each the normalised sum of its six triangles with
    // the two right-angled corners counted twice.
    bool computeSmoothNormals(std::int32_t x, std::int32_t z, std::int32_t columns, std::int32_t rows,
                              std::byte* out, std::int32_t stride);

    // --- materials (world.md 2.10) ------------------------------------------------------
    // MA 0x00064770 Terrain::EnsureMaterial
    bool ensureMaterial(mgMaterialBase** out);
    // MA 0x00063aa0 Terrain::UpdateMaterial: the mode from the textures
    // present (3 base + detail + detail 1, 2 base + detail, 1 base, 0 none).
    bool updateMaterial();
    // MA 0x00060a70 Terrain::ReleaseMaterial
    bool releaseMaterial(mgMaterialBase** material);
    // MA 0x00063de0 Terrain::GetWireframeMaterial
    bool wireframeMaterial(mgMaterialBase** out, const std::uint8_t* color);
    // MA 0x00060f80 Terrain::ReleaseDebugMeshes
    bool releaseDebugMeshes();

    // --- terrain-conforming patches (world.md 2.11; the decals of unit G09) --------------
    // MA 0x00060260 Terrain::PatchVertexCount, MA 0x00060290 PatchIndexCount
    static std::int32_t patchVertexCount(std::int32_t width, std::int32_t depth);
    static std::int32_t patchIndexCount(std::int32_t width, std::int32_t depth);
    // MA 0x000602c0 Terrain::GetPatchExtent: the quads between the samples
    // under two corners.
    void patchExtent(const Vec3& min, const Vec3& max, std::int32_t* width, std::int32_t* depth) const;
    // MA 0x00062150 Terrain::BuildPatchMesh: a mesh's vertices and indices
    // filled for the patch from `min` to `max`, relative to `origin`, raised
    // by `yOffset`.
    bool buildPatchMesh(const Vec3& origin, const Vec3& min, const Vec3& max, float yOffset, mgMesh** mesh);
    // MA 0x00062060 Terrain::FillPatchVertices
    bool fillPatchVertices(const Vec3& origin, const Vec3& min, std::int32_t width, std::int32_t depth,
                           float yOffset, VertexGroup** vertices);
    // MA 0x00061b70 Terrain::FillPatchPositions
    void fillPatchPositions(std::int32_t x, std::int32_t z, std::int32_t columns, std::int32_t rows,
                            const Vec3& origin, float yOffset, std::byte* out, std::int32_t stride) const;
    // MA 0x00060100 Terrain::BuildPatchIndexStrip
    static bool buildPatchIndexStrip(std::int32_t width, std::int32_t depth, IndexList** indices);
    static void writePatchIndices(std::int32_t width, std::int32_t depth, std::uint16_t* out);

private:
    // The row table (+0x850) rebuilt over the held bitmap: world row z is
    // bitmap row quadsZ - z.
    void buildRowTable();
    bool setTexture(std::optional<std::string>& name, mgTexture*& texture, std::string_view newName);

    std::uint32_t m_flags = 0;          // +0x000
    std::int32_t m_quadsX = 0;          // +0x004 samples across - 1
    std::int32_t m_quadsZ = 0;          // +0x008 samples deep - 1
    float m_minHeight = 0.0f;           // +0x00c
    float m_maxHeight = 0.0f;           // +0x010
    std::array<float, 256> m_palette{}; // +0x014 the height of each sample value
    std::array<float, 256> m_curve{};   // +0x414 0..1
    float m_spacing = 0.0f;             // +0x814 the sample spacing ("World Scale")
    // +0x818..+0x828: not written by the terrain's code.
    std::int32_t m_cellVerts = 0;                    // +0x82c quads per cell side ("Cell Size")
    std::int32_t m_unknown830 = 0;                   // +0x830 cleared only
    std::int32_t m_unknown834 = 0;                   // +0x834 cleared only
    std::int32_t m_cellsX = 0;                       // +0x838
    std::int32_t m_cellsZ = 0;                       // +0x83c
    std::int32_t m_unknown840 = 0;                   // +0x840 cleared only
    std::int32_t m_unknown844 = 0;                   // +0x844 cleared only
    mgD3DRenderer* m_renderer = nullptr;             // +0x848
    std::optional<std::string> m_heightMapName;      // +0x84c (never set in retail)
    std::vector<std::size_t> m_rowOffsets;           // +0x850 the row table: world row z at bits[offset]
    IndexList* m_indexList = nullptr;                // +0x854 shared by every cell
    mgMaterialBase* m_material = nullptr;            // +0x858
    std::optional<std::string> m_baseTextureName;    // +0x85c
    mgTexture* m_baseTexture = nullptr;              // +0x860
    std::array<float, 4> m_baseUv{};                 // +0x864 u0, v0, u1, v1
    mgMaterialBase* m_wireframeMaterial = nullptr;   // +0x874
    std::optional<std::string> m_detailTextureName;  // +0x878
    mgTexture* m_detailTexture = nullptr;            // +0x87c
    std::optional<std::string> m_detail1TextureName; // +0x880
    mgTexture* m_detail1Texture = nullptr;           // +0x884
    float m_detailMultiplier = 0.0f;                 // +0x888
    float m_detailBlend = 0.0f;                      // +0x88c
    std::optional<std::string> m_curveName;          // +0x890 (never set in retail)
    std::vector<Cell> m_cells;                       // +0x894
    std::int32_t m_unknown898 = 0;                   // +0x898 cleared only
    Vec3 m_unknown89c;                               // +0x89c cleared only
    Vec3 m_unknown8a8;                               // +0x8a8 cleared only
    std::array<mgMesh*, 3> m_debugMeshes{};          // +0x8b4 released by ReleaseDebugMeshes, never made
    std::int32_t m_unknown8c0 = 0;                   // +0x8c0 cleared only
    Vec3 m_unknown8c4;                               // +0x8c4 cleared only
    // +0x8d0: a vector of 0x110-byte records nothing in the terrain fills
    // (destroyed by MA 0x00065cd0); not kept.
    std::int32_t m_unknown8dc = 0;                       // +0x8dc cleared by SetDefaults only
    std::int32_t m_materialMode = -1;                    // +0x8e0
    std::int32_t m_unknown8e4 = 0;                       // +0x8e4 (1 by default)
    std::int32_t m_unknown8e8 = 0;                       // +0x8e8 (1 by default)
    std::array<std::uint8_t, 4> m_wireframeColor{};      // +0x8ec
    fmt::PicImage m_heightBitmap;                        // +0x8f0 (an owned mgBitmap)
    std::unique_ptr<TerrainStats> m_stats;               // +0x8f4
    std::vector<std::pair<mgMesh*, mgMesh*>> m_meshPool; // +0x8f8 released cell meshes (mesh, wireframe)
    // +0x904, +0x1528: the positions of two sample rows; +0x214c, +0x3994:
    // the face normals of two quad rows (fixed arrays of 259 entries and 259
    // quads in the original; OpenMA grows them as needed).
    std::vector<Vec3> m_rowPositionsA;
    std::vector<Vec3> m_rowPositionsB;
    std::vector<Vec3> m_faceNormalsA;
    std::vector<Vec3> m_faceNormalsB;
};

} // namespace ma::engine
