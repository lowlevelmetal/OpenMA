// The terrain object: its lifetime and settings, the heightfield's row table
// and palette, the cells and their streaming, the material and the drawing
// (local/re/maps/world.md 2.1-2.3, 2.8, 2.10). The samplers and ray casts are
// in TerrainSampling.cpp, the vertices, normals and indices in
// TerrainMesh.cpp.
#include "engine/terrain/Terrain.h"

#include "core/File.h"
#include "core/Log.h"
#include "core/X87.h"
#include "engine/render/VectorOps.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgTexture.h"
#include "engine/spatial/Frustum.h"
#include "engine/spatial/Sphere.h"
#include "engine/render/IndexData.h"
#include "engine/render/VertexData.h"
#include "engine/render/materials/DetailBlendedMaterial.h"
#include "engine/render/materials/DetailMaterial.h"
#include "engine/render/mgMesh.h"
#include "engine/terrain/TerrainStats.h"
#include "engine/terrain/TerrainVertexShader.h"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cstring>
#include <string>
#include <system_error>
#include <tuple>

namespace ma::engine {

namespace {

// mgMesh slot 8 (MA 0x00041360): the mesh's vertex group, add-referenced.
// OpenMA: null for a null mesh.
[[maybe_unused]] VertexGroup* vertexGroupOf(mgMesh* mesh) {
    VertexGroup* vertices = nullptr;
    if (mesh != nullptr)
        mesh->vertexData(&vertices);
    return vertices;
}

// mgMesh slot 9 (MA 0x00041390): the mesh's index list, add-referenced.
[[maybe_unused]] IndexList* indexListOf(mgMesh* mesh) {
    IndexList* indices = nullptr;
    if (mesh != nullptr)
        mesh->indexData(&indices);
    return indices;
}

// The defaults of MA 0x000613b0 Terrain::SetDefaults.
constexpr std::int32_t kDefaultQuads = 1024;
constexpr float kDefaultMinHeight = -20.0f; // 0xc1a00000
constexpr float kDefaultMaxHeight = 100.0f; // 0x42c80000
constexpr float kDefaultSpacing = 4.0f;     // 0x40800000
constexpr std::int32_t kDefaultCellVerts = 32;
constexpr float kDefaultDetailMultiplier = 32.0f;                        // 0x42000000
constexpr float kDefaultDetailBlend = std::bit_cast<float>(0x3ea8f5c3u); // 0.33f
// MA 0x00346404..0x00346407: the wireframe overlay's colour bytes.
constexpr std::array<std::uint8_t, 4> kDefaultWireframeColor{0xff, 0xff, 0x00, 0xff};
// MA 0x002e9e64
constexpr float kHalfF = 0.5f;
// The empty bounds (0x7e967699, 1e38, and its negation; immediates).
constexpr float kFarF = std::bit_cast<float>(0x7e967699u);
// MA 0x002e8518: the linear height curve's divisor.
constexpr float kCurveScale = 255.0f;
// MA 0x00346418 (2.0f): the wireframe shader's +0x14.
constexpr float kWireframeShaderWidth = 2.0f;
// The wireframe material's alpha byte (an immediate, 0x3f) and the
// overlay's opacities (MA 0x00063e3e 0.5f, MA 0x000674f3 0.4f).
constexpr std::uint8_t kWireframeAlpha = 0x3f;
constexpr float kWireframeOpacity = 0.5f;
constexpr float kWireframeDrawOpacity = std::bit_cast<float>(0x3ecccccdu); // 0.4f
// The overlay's Z bias (an immediate).
constexpr float kWireframeZBias = 100.0f;
// The render-state shading modes (render.md 7, bits 1:0): 1 none, 3 gouraud.
constexpr std::uint32_t kShadingNone = 1;
constexpr std::uint32_t kShadingGouraud = 3;
// The material types (MaterialFactory, render.md 7): 0 SOLID, 1 BASE,
// 2 DETAIL, 3 DETAIL_BLENDED; the blend modes of MaterialRenderState::SetBlend.
constexpr std::int32_t kMaterialSolid = 0;
constexpr std::int32_t kBlendNormal = 1;
constexpr std::int32_t kBlendAlpha = 2;
// The mesh types of the renderer's slot 8 (MA 0x00039b30): 0 a triangle
// list, 1 a triangle strip, 2 the wireframe lines.
constexpr std::int32_t kMeshList = 0;
constexpr std::int32_t kMeshStrip = 1;
constexpr std::int32_t kMeshLines = 2;

// MA 0x003684bc: the pool-full message is printed once.
bool g_poolFullReported = false;
// MA 0x003684c0 (a 64-bit sum) and MA 0x003684c8: the cycles and the count
// of every cell mesh released, summed by Render for its report.
std::int64_t g_totalReleaseCycles = 0;
std::int32_t g_totalReleased = 0;

// MA 0x0005ff20 (unnamed): the first i < count - 1 with value < table[i + 1],
// else count.
std::int32_t paletteIndexOf(float value, const float* table, std::int32_t count) {
    for (std::int32_t i = 0; i < count - 1; ++i)
        if (value < table[i + 1])
            return i;
    return count;
}

// MA 0x00061350 (unnamed): the material's shading (render-state bits 1:0)
// set; the mask gets bit 0. (The local's constructor, MA 0x0003d530, is
// overwritten by the copy.)
void setShading(mgMaterialBase* material, std::uint32_t shading) {
    // OpenMA: while unit E05 is pending the renderer makes no material.
    if (material == nullptr)
        return;
    MaterialRenderState state = *material->renderState(); // slot 5
    state.bits = (state.bits & ~3u) | (shading & 3u);
    state.mask |= 1u;
    material->setRenderState(state); // slot 4
}

// MA 0x000630c0 (named Material::SetOpacity): the blend mode set
// (MaterialRenderState::SetBlend); an opacity in [0, 1] other than 1 becomes
// the alpha (mask bit 0x40) unless the blend is normal.
void setOpacity(mgMaterialBase* material, std::int32_t blend, float opacity) {
    if (material == nullptr) // OpenMA: see setShading
        return;
    MaterialRenderState state = *material->renderState();
    state.setBlend(blend);
    // The range tests reject only an opacity below 0 or above 1 (TEST AH,5
    // and TEST AH,0x41 against the doubles 0 and 1): a NaN passes them.
    if (opacity != 1.0f && blend != kBlendNormal && !(opacity < 0.0f) && !(opacity > 1.0f)) {
        state.alpha = opacity;
        state.mask |= MaterialRenderState::kAlphaSet;
    }
    material->setRenderState(state);
}

// The material's own render state, which the original changes in place
// through the pointer slot 5 returns (E03 declares it const).
MaterialRenderState& ownRenderState(mgMaterialBase* material) {
    return const_cast<MaterialRenderState&>(*material->renderState());
}

// MA 0x00063150 (named Terrain::CreateFlatMaterial): a SOLID material with
// the terrain's state defaults, the opacity (blend alpha unless 1) and the
// colour as its diffuse.
mgMaterialBase* createFlatMaterial(const std::array<std::uint8_t, 4>& color, float opacity) {
    mgD3DRenderer* renderer = nullptr;
    mgD3DRenderer::getChecked(&renderer);
    mgMaterialBase* material = nullptr;
    if (renderer != nullptr)                                 // OpenMA: the original assumes the renderer
        renderer->createMaterial(kMaterialSolid, &material); // slot 13
    if (material == nullptr)                                 // OpenMA: unit E05 pending
        return nullptr;
    (ownRenderState(material)).setDefaults();
    if (opacity != 1.0f)
        setOpacity(material, kBlendAlpha, opacity);
    material->setDiffuse(color.data()); // slot 6
    return material;
}

// MA 0x00060a30 (named Terrain::ReleaseTextureSlot)
bool releaseTextureSlot(mgTexture*& texture) {
    mgTexture* held = texture;
    if (held != nullptr) {
        held->release(); // slot 10
        texture = nullptr;
    }
    return held != nullptr;
}

// MA 0x000609f0 (named Terrain::ReleaseIndexBuffer): released until no
// reference is left.
bool releaseIndexList(IndexList*& indices) {
    while (true) {
        if (indices == nullptr)
            return false;
        if (indices->release() == 0) // slot 7
            break;
    }
    indices = nullptr;
    return true;
}

// MA 0x00060320 (unnamed): one reference of a vertex group released; the
// pointer cleared when it was the last.
bool releaseVertexGroup(VertexGroup*& vertices) {
    if (vertices == nullptr || vertices->release() != 0) // slot 9
        return false;
    vertices = nullptr;
    return true;
}

} // namespace

std::int32_t Terrain::totalReleasedMeshes() {
    return g_totalReleased;
}

std::int64_t Terrain::totalReleaseCycles() {
    return g_totalReleaseCycles;
}

// MA 0x000662b0 Terrain::Terrain
Terrain::Terrain() {
    // (The two vectors, +0x8d0 and +0x8f8, MA 0x00065c90.)
    clearFields();
    mgD3DRenderer::getChecked(&m_renderer); // MA 0x00033670
    m_stats = std::make_unique<TerrainStats>();
    // An empty mgBitmap (MA 0x001fb900) from the "mgCore\Graphics\Bitmap"
    // heap (MA 0x001fc6e0).
    m_heightBitmap = fmt::PicImage{};
    setDefaults();
}

// MA 0x00067900 Terrain::~Terrain
Terrain::~Terrain() {
    if ((m_flags & kInitialized) != 0)
        shutdown();
    m_heightMapName.reset(); // free(+0x84c)
    releaseMeshPool();       // MA 0x00065a60
    // The statistics (MA 0x00066440 destroys its deque), the bitmap (its
    // slot 0) and the two vectors (MA 0x00065d70, 0x00065cd0) go with the
    // members.
}

// MA 0x00062320 Terrain::ClearFields
void Terrain::clearFields() {
    m_flags = 0;
    m_quadsX = 0;
    m_quadsZ = 0;
    m_minHeight = 0.0f;
    m_maxHeight = 0.0f;
    m_spacing = 0.0f;
    m_cellVerts = 0;
    m_unknown830 = 0;
    m_unknown834 = 0;
    m_cellsX = 0;
    m_cellsZ = 0;
    m_unknown840 = 0;
    m_unknown844 = 0;
    m_heightMapName.reset();
    m_rowOffsets.clear();
    m_indexList = nullptr;
    m_material = nullptr;
    m_baseTextureName.reset();
    m_baseTexture = nullptr;
    // MA 0x00197b70 (an ICF Vector2 constructor) twice: (0, 0) and (0, 0).
    m_baseUv = {0.0f, 0.0f, 0.0f, 0.0f};
    m_wireframeMaterial = nullptr;
    m_detailTextureName.reset();
    m_detail1TextureName.reset();
    m_detailTexture = nullptr;
    m_detail1Texture = nullptr;
    m_detailMultiplier = 0.0f;
    m_detailBlend = 0.0f;
    m_curveName.reset();
    m_cells.clear();
    m_unknown898 = 0;
    // MA 0x0002a0c0 (a Vec3 constructor) three times.
    m_unknown89c = Vec3{0.0f, 0.0f, 0.0f};
    m_unknown8a8 = Vec3{0.0f, 0.0f, 0.0f};
    m_debugMeshes = {nullptr, nullptr, nullptr};
    m_unknown8c0 = 0;
    m_unknown8c4 = Vec3{0.0f, 0.0f, 0.0f};
    m_unknown8e4 = 0;
    m_unknown8e8 = 0;
    m_materialMode = 0;
}

// MA 0x000613b0 Terrain::SetDefaults
void Terrain::setDefaults() {
    m_unknown8e4 = 1;
    m_unknown8e8 = 1;
    m_quadsX = kDefaultQuads;
    m_quadsZ = kDefaultQuads;
    m_wireframeColor = kDefaultWireframeColor;
    m_heightMapName.reset();
    m_baseTextureName.reset();
    m_detailTextureName.reset();
    m_detail1TextureName.reset();
    m_curveName.reset();
    m_material = nullptr;
    m_baseTexture = nullptr;
    m_detailTexture = nullptr;
    m_detail1Texture = nullptr;
    m_unknown8dc = 0;
    m_detailMultiplier = kDefaultDetailMultiplier;
    m_detailBlend = kDefaultDetailBlend;
    m_maxHeight = kDefaultMaxHeight;
    m_minHeight = kDefaultMinHeight;
    m_spacing = kDefaultSpacing;
    m_cellVerts = kDefaultCellVerts;
    m_materialMode = -1;
    m_baseUv = {0.0f, 1.0f, 1.0f, 0.0f};
    m_flags |= kBandedStrips;
}

// MA 0x00064cf0 Terrain::Initialize
bool Terrain::initialize() {
    m_flags |= kInitialized;
    loadHeightCurve(m_curveName ? &*m_curveName : nullptr);
    ensureHeightRows();
    ensureMaterial(&m_material);
    rebuildCellBounds();
    return true;
}

// MA 0x00066a90 Terrain::Shutdown
bool Terrain::shutdown() {
    const bool initialized = (m_flags & kInitialized) != 0;
    if (initialized) {
        destroyCells();
        releaseMaterial(&m_material);
        releaseMaterial(&m_wireframeMaterial);
        freeRowTable();
        releaseDebugMeshes();
        // MA 0x0005ff60 (unnamed) five times: the names freed.
        m_heightMapName.reset();
        m_baseTextureName.reset();
        m_detailTextureName.reset();
        m_detail1TextureName.reset();
        m_curveName.reset();
        clearFields();
        setDefaults();
        m_flags &= ~kInitialized;
    }
    return initialized;
}

// --- settings -------------------------------------------------------------------------------

// MA 0x00066ce0 Terrain::SetSize
bool Terrain::setSize(std::int32_t width, std::int32_t depth) {
    if (width - 1 != m_quadsX || depth - 1 != m_quadsZ) {
        // The original prints "Illegal Breadth Specified - %d\nBreadth must
        // be a whole multiple of %d + 1" (and the same for the depth, with
        // the width's value) through the debug output, which retail compiles
        // to nothing, when (size - 1) is not a multiple of the cell size.
        destroyCells();
        freeRowTable();
        m_quadsX = width - 1;
        m_quadsZ = depth - 1;
        ensureHeightRows();
        buildCells();
    }
    return true;
}

// MA 0x00066dc0 Terrain::SetSampleSpacing
bool Terrain::setSampleSpacing(float spacing) {
    if (spacing != m_spacing) {
        invalidateCells();
        m_spacing = spacing;
    }
    return true;
}

// MA 0x00066e00 Terrain::SetMinHeight
bool Terrain::setMinHeight(float height) {
    if (height != m_minHeight) {
        invalidateCells();
        m_minHeight = height;
        rebuildHeightPalette();
        rebuildCellBounds();
    }
    return true;
}

// MA 0x00066e40 Terrain::SetMaxHeight
bool Terrain::setMaxHeight(float height) {
    if (height != m_maxHeight) {
        invalidateCells();
        m_maxHeight = height;
        rebuildHeightPalette();
        rebuildCellBounds();
    }
    return true;
}

// MA 0x00066e80 Terrain::SetCellVerts
bool Terrain::setCellVerts(std::int32_t cellVerts) {
    if (cellVerts != m_cellVerts) {
        destroyCells();
        m_cellVerts = cellVerts;
        rebuildCellBounds();
        updateMaterial();
    }
    return true;
}

// MA 0x00066ed0 Terrain::SetLighting: bits 1 and 2 cleared, bit 1 set when
// lit; the cells invalidated (IsLit's answer is not used).
void Terrain::setLighting(bool lit) {
    m_flags &= ~6u;
    if (lit)
        m_flags |= kLit;
    invalidateCells();
}

// MA 0x00066f10 Terrain::SetHeightBitmap
bool Terrain::setHeightBitmap(const fmt::PicImage& bitmap) {
    // MA 0x001fbb10 mgBitmap::Width, MA 0x001fbb20 Height (the bytes per
    // pixel, MA 0x001fbab0, and the two Math::PopCount32 power-of-two checks
    // are asserts the retail build drops).
    const auto width = static_cast<std::int32_t>(bitmap.width);
    const auto depth = static_cast<std::int32_t>(bitmap.height);
    destroyCells();
    // MA 0x001fd670 mgBitmap::CopyFrom. With the size it already has, the
    // original keeps its row table (made when there is none) and rewrites
    // the entries; otherwise it takes the new sample counts and makes a new
    // table. Either way the table is the new bitmap's rows.
    m_heightBitmap = bitmap;
    if (width != m_quadsX + 1 || depth != m_quadsZ + 1) {
        m_quadsZ = depth - 1;
        m_quadsX = width - 1;
    }
    buildRowTable();
    buildCells();
    rebuildCellBounds();
    return true;
}

void Terrain::buildRowTable() {
    m_rowOffsets.clear();
    if (m_quadsZ < 0)
        return;
    m_rowOffsets.assign(static_cast<std::size_t>(m_quadsZ) + 1, 0);
    // MA 0x001fbad0 mgBitmap::PixelAddress(0, j): bitmap row j is world row
    // N - j (bitmap row 0 is the maximum-z edge).
    for (std::int32_t j = 0; j <= m_quadsZ; ++j)
        m_rowOffsets[static_cast<std::size_t>(m_quadsZ - j)] =
            static_cast<std::size_t>(j) * m_heightBitmap.pitch;
}

bool Terrain::setTexture(std::optional<std::string>& name, mgTexture*& texture, std::string_view newName) {
    // MA 0x00062ff0 (named String::EqualsCStr): the same length and bytes.
    if (!name || newName != *name) {
        name = std::string(newName); // free, then _strdup
        releaseTextureSlot(texture);
        if (m_renderer != nullptr)                            // OpenMA: the original assumes the renderer
            m_renderer->findTexture(name->c_str(), &texture); // slot 16
        invalidateCells();
        updateMaterial();
    }
    return true;
}

// MA 0x000670e0 Terrain::SetBaseTexture
bool Terrain::setBaseTexture(std::string_view name) {
    return setTexture(m_baseTextureName, m_baseTexture, name);
}

// MA 0x000671a0 Terrain::SetDetailTexture
bool Terrain::setDetailTexture(std::string_view name) {
    return setTexture(m_detailTextureName, m_detailTexture, name);
}

// MA 0x00067260 Terrain::SetDetailTexture1
bool Terrain::setDetailTexture1(std::string_view name) {
    return setTexture(m_detail1TextureName, m_detail1Texture, name);
}

// MA 0x00064560 Terrain::SetDetailModulate: only the DETAIL material (mode
// 2) is updated.
bool Terrain::setDetailModulate(bool modulate) {
    if (modulate != ((m_flags & kDetailModulate) != 0)) {
        m_flags &= ~kDetailModulate;
        if (modulate)
            m_flags |= kDetailModulate;
        if (m_materialMode == 2)
            updateMaterial();
    }
    return true;
}

// MA 0x00067320 Terrain::SetDetailParams
bool Terrain::setDetailParams(float multiplier, float blend, bool modulate) {
    if (multiplier != m_detailMultiplier || blend != m_detailBlend ||
        modulate != ((m_flags & kDetailModulate) != 0)) {
        m_detailMultiplier = multiplier;
        m_flags &= ~kDetailModulate;
        if (modulate)
            m_flags |= kDetailModulate;
        m_detailBlend = blend;
        invalidateCells();
        updateMaterial();
    }
    return true;
}

// --- accessors ------------------------------------------------------------------------------

// MA 0x000611f0 Terrain::GetVertexDims
bool Terrain::vertexDims(std::int32_t* width, std::int32_t* depth) const {
    *width = m_quadsX + 1;
    *depth = m_quadsZ + 1;
    return true;
}

// MA 0x00061280 Terrain::GetWorldSizeX
X87 Terrain::worldSizeX() const {
    return static_cast<X87>(m_quadsX) * m_spacing;
}

// MA 0x000612a0 Terrain::GetWorldSizeZ
X87 Terrain::worldSizeZ() const {
    return static_cast<X87>(m_quadsZ) * m_spacing;
}

// --- heights --------------------------------------------------------------------------------

// MA 0x00062220 Terrain::LoadHeightCurve
bool Terrain::loadHeightCurve(const std::string* name) {
    std::optional<std::string> text;
    // fopen(name, "rt"). OpenMA: the name is a host path, read whole; the
    // original's name is never set in retail.
    if (name != nullptr && !name->empty())
        text = file::readText(*name);
    if (!text) {
        for (int i = 0; i < 256; ++i) {
            // FILD, FDIV by the float 255, one rounding.
            const auto value = static_cast<float>(static_cast<X87>(i) / kCurveScale);
            m_curve[static_cast<std::size_t>(i)] = value;
        }
        rebuildHeightPalette();
        return false;
    }
    // fscanf "%d\n", then that many "%f\n". OpenMA (inferred): the reading
    // stops at the first value that does not parse, and at 256 values (the
    // original writes past its array).
    const char* p = text->data();
    const char* end = p + text->size();
    const auto skipSpace = [&] {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n'))
            ++p;
    };
    skipSpace();
    std::int32_t count = 0;
    auto parsed = std::from_chars(p, end, count);
    if (parsed.ec == std::errc{}) {
        p = parsed.ptr;
        for (std::int32_t i = 0; i < count && i < 256; ++i) {
            skipSpace();
            float value = 0.0f;
            parsed = std::from_chars(p, end, value);
            if (parsed.ec != std::errc{})
                break;
            p = parsed.ptr;
            m_curve[static_cast<std::size_t>(i)] = value;
        }
    }
    rebuildHeightPalette();
    return true;
}

// MA 0x00060ee0 Terrain::RebuildHeightPalette: (max - min) * curve + min,
// rounded once.
void Terrain::rebuildHeightPalette() {
    for (std::size_t i = 0; i < 256; ++i)
        m_palette[i] =
            static_cast<float>((static_cast<X87>(m_maxHeight) - m_minHeight) * m_curve[i] + m_minHeight);
}

// MA 0x00060b40 Terrain::EnsureHeightRows
bool Terrain::ensureHeightRows() {
    if (!m_rowOffsets.empty())
        return true;
    if (m_heightMapName && !m_heightMapName->empty()) {
        // The original replaces its bitmap with the BMP file of that name
        // (MA 0x001fe1e0: StreamIO, WinBMP::LoadBMP) and builds the table
        // from it. OpenMA: no reader of the format exists (fmt) and the name
        // is never set in retail; the flat default below is made instead.
        log::warn("terrain: height map file '{}' not read (BMP files are not supported)", *m_heightMapName);
    }
    // A flat bitmap (MA 0x001fcf90 mgBitmap::Allocate, L8, one level) whose
    // every sample is the palette index whose interval holds 0.
    m_heightBitmap = fmt::allocatePic(static_cast<std::uint32_t>(m_quadsX + 1),
                                      static_cast<std::uint32_t>(m_quadsZ + 1), fmt::pic::kL8, 1);
    const auto value = static_cast<std::uint8_t>(paletteIndexOf(0.0f, m_palette.data(), 0xff));
    buildRowTable();
    for (std::int32_t j = 0; j <= m_quadsZ; ++j) {
        const std::size_t offset = static_cast<std::size_t>(j) * m_heightBitmap.pitch;
        const auto count = static_cast<std::size_t>(m_quadsX) + 1;
        if (offset + count <= m_heightBitmap.bits.size())
            std::fill_n(m_heightBitmap.bits.begin() + static_cast<std::ptrdiff_t>(offset), count,
                        static_cast<std::byte>(value));
    }
    return true;
}

// MA 0x00060ea0 Terrain::FreeRowTable
bool Terrain::freeRowTable() {
    m_rowOffsets.clear();
    return true;
}

// --- cells ----------------------------------------------------------------------------------

// MA 0x00066760 Terrain::BuildCells
bool Terrain::buildCells() {
    if ((m_flags & kInitialized) == 0)
        return false;
    // OpenMA: a cell size of 0 divides by zero in the original.
    if (m_cellVerts <= 0)
        return false;
    m_cellsX = m_quadsX / m_cellVerts;
    m_cellsZ = m_quadsZ / m_cellVerts;
    const auto count = static_cast<std::size_t>(std::max(0, m_cellsX * m_cellsZ));
    // Made once (operator new, the records' constructor MA 0x00062200 through
    // MA 0x00015fd0 vector_constructor_iterator), then cleared.
    // OpenMA: the original keeps an older, smaller array and writes past it.
    if (m_cells.size() < count)
        m_cells.resize(count);
    std::fill_n(m_cells.begin(), count, Cell{});
    if ((m_flags & kBandedStrips) == 0)
        buildCellIndexBufferRows(&m_indexList);
    else
        buildCellIndexBuffer(&m_indexList);
    for (std::size_t i = 0; i < count; ++i) {
        const auto cell = static_cast<std::int32_t>(i);
        m_cells[i].mesh = createCellMesh(cell);
        m_cells[i].flags |= kCellBoundsComputed;
        releaseCellMesh(cell);
    }
    rebuildCellBounds();
    return true;
}

// MA 0x000640f0 Terrain::RebuildCellBounds
bool Terrain::rebuildCellBounds() {
    if ((m_flags & kInitialized) == 0)
        return false;
    if (m_cellVerts <= 0) // OpenMA: see buildCells
        return false;
    m_cellsX = m_quadsX / m_cellVerts;
    m_cellsZ = m_quadsZ / m_cellVerts;
    const auto count = static_cast<std::size_t>(std::max(0, m_cellsX * m_cellsZ));
    if (m_cells.size() < count)
        m_cells.resize(count);
    std::fill_n(m_cells.begin(), count, Cell{});
    if ((m_flags & kBandedStrips) == 0)
        buildCellIndexBufferRows(&m_indexList);
    else
        buildCellIndexBuffer(&m_indexList);
    for (std::size_t i = 0; i < count; ++i) {
        computeCellBounds(static_cast<std::int32_t>(i));
        m_cells[i].flags |= kCellBoundsComputed;
    }
    return true;
}

// MA 0x00062f20 Terrain::GetCellOrigin
bool Terrain::cellOrigin(std::int32_t cell, Vec3* origin, SampleIndex* first) const {
    // OpenMA: with no cells the original divides by zero.
    if (m_cellsX == 0)
        return false;
    // The cell's column and row, each stored as a float.
    auto cx = static_cast<float>(cell % m_cellsX);
    auto cz = static_cast<float>(cell / m_cellsX);
    first->x = ftol32(cx) * m_cellVerts;
    first->z = ftol32(cz) * m_cellVerts;
    const auto size = static_cast<float>(static_cast<X87>(m_cellVerts) * m_spacing);
    cx = static_cast<float>(static_cast<X87>(cx) * size);
    cz = static_cast<float>(static_cast<X87>(cz) * size);
    *origin = Vec3{cx, 0.0f, cz}; // MA 0x0002ddc0 Vec3::Set
    return true;
}

// MA 0x00060f40 Terrain::GetCellCenter
bool Terrain::cellCenter(std::int32_t cell, Vec3* center) const {
    *center = m_cells[static_cast<std::size_t>(cell)].center;
    return true;
}

// MA 0x00063e70 Terrain::ComputeCellBounds
bool Terrain::computeCellBounds(std::int32_t cell) {
    Vec3 origin;
    SampleIndex first;
    if (!cellOrigin(cell, &origin, &first))
        return false;
    // The centre's x and z (MA 0x0002a0c0, each a by-value float).
    const auto halfSize = [&] { return static_cast<X87>(m_cellVerts) * m_spacing * kHalfF; };
    const Vec3 centre{static_cast<float>(halfSize() + origin.x), 0.0f,
                      static_cast<float>(halfSize() + origin.z)};
    float low = kFarF;
    float high = -kFarF;
    for (std::int32_t r = 0; r < m_cellVerts + 1; ++r) {
        // The rows clamped to N - 1: the far-z edge repeats row N - 1.
        const std::int32_t row = first.z + r < m_quadsZ - 1 ? first.z + r : m_quadsZ - 1;
        for (std::int32_t c = 0; c < m_cellVerts + 1; ++c) {
            const float h = m_palette[sample(row, first.x + c)];
            if (h > high)
                high = h;
            if (h < low)
                low = h;
        }
    }
    Cell& record = m_cells[static_cast<std::size_t>(cell)];
    record.minY = low;
    record.midY = static_cast<float>((static_cast<X87>(low) + high) * kHalfF);
    record.maxY = high;
    // ((cv * 0.5) * 0.5 * cv) * 2 (FILD, FMUL, FMUL, FIMUL, FADD ST0,ST0),
    // stored; then times s * s, stored.
    auto spread = static_cast<float>(
        (static_cast<X87>(m_cellVerts) * kHalfF * kHalfF * static_cast<X87>(m_cellVerts)) * 2.0);
    spread = static_cast<float>(static_cast<X87>(m_spacing) * m_spacing * spread);
    // The height half-range is stored with a non-popping FST and the
    // product takes the stored float as its second factor.
    const X87 dy = static_cast<X87>(record.maxY) - record.midY;
    const auto dyStored = static_cast<float>(dy);
    const auto radiusSq = static_cast<float>(dy * dyStored + spread);
    record.radius = static_cast<float>(math::sqrtClamped(radiusSq));
    record.center = Vec3{centre.x, record.midY, centre.z};
    return true;
}

// MA 0x00066940 Terrain::DestroyCells
bool Terrain::destroyCells() {
    if ((m_flags & kInitialized) == 0)
        return false;
    const auto count =
        std::min<std::size_t>(static_cast<std::size_t>(std::max(0, m_cellsX * m_cellsZ)), m_cells.size());
    for (std::size_t i = 0; i < count; ++i)
        releaseCellMesh(static_cast<std::int32_t>(i));
    releaseMeshPool();
    m_cells.clear(); // operator delete
    releaseIndexList(m_indexList);
    return true;
}

// MA 0x000669e0 Terrain::InvalidateCells
bool Terrain::invalidateCells() {
    if ((m_flags & kInitialized) == 0)
        return false;
    const auto count =
        std::min<std::size_t>(static_cast<std::size_t>(std::max(0, m_cellsX * m_cellsZ)), m_cells.size());
    for (std::size_t i = 0; i < count; ++i)
        releaseCellMesh(static_cast<std::int32_t>(i));
    releaseMeshPool();
    releaseIndexList(m_indexList);
    setShading(m_material, (m_flags & kLit) == 0 ? kShadingNone : kShadingGouraud);
    return true;
}

// MA 0x00065a60 (unnamed)
void Terrain::releaseMeshPool() {
    for (const auto& [mesh, wire] : m_meshPool) {
        if (mesh != nullptr) // slot 29
            mesh->release();
        if (wire != nullptr)
            if (wire != nullptr)
                wire->release();
    }
    m_meshPool.clear(); // MA 0x000659d0, 0x00065930: erase(begin, end)
}

// MA 0x00066b60 Terrain::UpdateCellVisibility
bool Terrain::updateCellVisibility(std::int32_t cell, const Frustum& frustum) {
    Vec3 center;
    cellCenter(cell, &center);
    Sphere sphere;
    Cell& record = m_cells[static_cast<std::size_t>(cell)];
    sphere.set(center, record.radius);                             // MA 0x001fac70 Sphere::Set
    if (classifySphere(sphere, frustum) == Containment::Outside) { // MA 0x001f9490
        if ((record.flags & kCellMissed) == 0) {
            record.flags |= kCellMissed;
        } else if (record.mesh != nullptr) {
            releaseCellMesh(cell);
            record.mesh = nullptr;
            record.flags &= ~kCellMissed;
        }
        return false;
    }
    if (record.mesh == nullptr)
        record.mesh = createCellMesh(cell);
    record.flags &= ~kCellMissed;
    return true;
}

// MA 0x000648d0 Terrain::CreateCellMesh
mgMesh* Terrain::createCellMesh(std::int32_t cell) {
    VertexGroup* vertices = nullptr;
    IndexList* indices = nullptr;
    mgMaterialBase* material = nullptr;
    mgMesh* mesh = nullptr;
    mgMesh* wire = nullptr;
    m_stats->startTimer();
    if (!m_meshPool.empty()) {
        // A pooled mesh: its vertices refilled for this cell.
        std::tie(mesh, wire) = m_meshPool.back();
        m_meshPool.pop_back();
        VertexGroup* pooled = vertexGroupOf(mesh); // slot 8
        fillCellVertices(cell, &pooled, false);
        if (pooled != nullptr) // slot 9
            pooled->release();
    } else {
        bool ok = fillCellVertices(cell, &vertices, true);
        if ((m_flags & kBandedStrips) == 0)
            ok = buildCellIndexBufferRows(&indices) && ok;
        else
            ok = buildCellIndexBuffer(&indices) && ok;
        ok = ensureMaterial(&material) && ok;
        if (ok) {
            // Renderer slot 8: a strip (banded indices) or a list.
            ok = m_renderer != nullptr && // OpenMA: the original assumes the renderer
                 m_renderer->createMesh((m_flags & kBandedStrips) != 0 ? kMeshStrip : kMeshList, vertices,
                                        indices, material, &mesh);
        }
        if (ok && (m_flags & kWireframe) != 0) {
            // The wireframe overlay: the same vertices and indices drawn as
            // lines with the flat material and the wireframe shader.
            mgMaterialBase* wireMaterial = nullptr;
            ok = wireframeMaterial(&wireMaterial, m_wireframeColor.data());
            ok = m_renderer->createMesh(kMeshLines, vertices, indices, wireMaterial, &wire) && ok;
            auto* shader = new TerrainVertexShader((vertices != nullptr ? vertices->fvf() : 0u)); // slot 4
            shader->setColor(std::bit_cast<std::uint32_t>(m_wireframeColor)); // MA 0x00011240 copies it
            shader->setWidth(kWireframeShaderWidth);
            wire->setVertexShader(shader); // slot 7
        }
        if (!ok) {
            // The parts released; the original prints "..." through the debug
            // output and leaves its timer on the statistics' stack.
            if (vertices != nullptr)
                releaseVertexGroup(vertices);
            if (indices != nullptr)
                releaseIndexList(indices);
            if (material != nullptr)
                releaseMaterial(&material);
            if (mesh != nullptr)
                if (mesh != nullptr)
                    mesh->release();
            if (wire != nullptr)
                if (wire != nullptr)
                    wire->release();
            return nullptr;
        }
        if (vertices != nullptr) // slot 9
            vertices->release();
    }
    Cell& record = m_cells[static_cast<std::size_t>(cell)];
    record.mesh = mesh;
    record.wireMesh = wire;
    record.flags &= 2u;
    if (record.flags != 0)
        computeCellBounds(cell);
    ++m_stats->meshesMade;
    m_stats->makeCycles += m_stats->stopTimer();
    return mesh;
}

// MA 0x00066590 Terrain::ReleaseCellMesh
bool Terrain::releaseCellMesh(std::int32_t cell) {
    Cell& record = m_cells[static_cast<std::size_t>(cell)];
    if (record.mesh == nullptr)
        return true;
    m_stats->startTimer();
    if (m_meshPool.size() < kPoolCapacity) {
        m_meshPool.emplace_back(record.mesh, record.wireMesh); // MA 0x000663b0 push_back
    } else {
        if (!g_poolFullReported) {
            // "TOO MANY VERTEX BUFFERS HAVE BEEN ALLOCATED: %d" through the
            // debug output (nothing in retail), once.
            g_poolFullReported = true;
        }
        if (record.mesh != nullptr)
            record.mesh->release();
        if (record.wireMesh != nullptr)
            if (record.wireMesh != nullptr)
                record.wireMesh->release();
    }
    record.mesh = nullptr;
    record.wireMesh = nullptr;
    ++m_stats->meshesReleased;
    m_stats->releaseCycles += m_stats->stopTimer();
    return true;
}

// --- materials ------------------------------------------------------------------------------

// MA 0x00064770 Terrain::EnsureMaterial
bool Terrain::ensureMaterial(mgMaterialBase** out) {
    if ((m_flags & kInitialized) == 0)
        return false;
    if (m_material != nullptr) {
        *out = m_material;
        return true;
    }
    mgTexture* base = nullptr;
    mgTexture* detail = nullptr;
    mgTexture* detail1 = nullptr;
    if (m_renderer != nullptr) { // OpenMA: the original assumes the renderer
        if (m_baseTextureName)
            m_renderer->findTexture(m_baseTextureName->c_str(), &base); // slot 16
        if (m_detailTextureName)
            m_renderer->findTexture(m_detailTextureName->c_str(), &detail);
        if (m_detail1TextureName)
            m_renderer->findTexture(m_detail1TextureName->c_str(), &detail1);
    }
    // (The textures held are replaced without being released.)
    m_baseTexture = base;
    m_detailTexture = detail;
    m_detail1Texture = detail1;
    updateMaterial();
    setShading(m_material, (m_flags & kLit) == 0 ? kShadingNone : kShadingGouraud);
    *out = m_material;
    return true;
}

// MA 0x00063aa0 Terrain::UpdateMaterial
bool Terrain::updateMaterial() {
    std::int32_t mode = 0;
    if (m_baseTexture != nullptr && m_detailTexture != nullptr && m_detail1Texture != nullptr)
        mode = 3;
    else if (m_baseTexture != nullptr && m_detailTexture != nullptr)
        mode = 2;
    else if (m_baseTexture != nullptr)
        mode = 1;
    if (mode != m_materialMode) {
        if (m_material != nullptr)
            m_material->release();                         // slot 14
        if (m_renderer != nullptr)                         // OpenMA: the original assumes the renderer
            m_renderer->createMaterial(mode, &m_material); // slot 13
        m_materialMode = mode;
    }
    // OpenMA: without a renderer (tests) there is no material; the original
    // always has one here.
    const bool haveMaterial = m_material != nullptr;
    if (m_materialMode == 3) {
        if (haveMaterial) {
            (ownRenderState(m_material)).setDefaults(); // slot 5, MA 0x0003d550
            DetailBlendedMaterial::Params params;
            params.base = m_baseTexture;
            params.detail1 = m_detailTexture;
            params.detail2 = m_detail1Texture;
            params.level = m_detailBlend;
            params.option = (m_flags & kDetailModulate) != 0;
            m_material->setParams(&params); // slot 15, MA 0x000449c0
        }
        m_flags &= ~kUntextured;
    } else if (m_materialMode == 2) {
        if (haveMaterial) {
            (ownRenderState(m_material)).setDefaults();
            // The block's +0x00 is left unset (not read); +0x04 is 1
            // (alphablend) unless the terrain modulates the detail (0).
            DetailMaterial::Params params;
            params.base = m_baseTexture;
            params.detail = m_detailTexture;
            params.level = m_detailBlend;
            params.blend = (m_flags & kDetailModulate) == 0 ? 1 : 0;
            m_material->setParams(&params); // slot 15, MA 0x00045020
        }
        m_flags &= ~kUntextured;
    } else if (m_materialMode == 1) {
        if (haveMaterial) {
            (ownRenderState(m_material)).setDefaults();
            MaterialTextureBinding binding; // MA 0x00033720: no texture, the flag set
            binding.texture = m_baseTexture;
            m_material->setTexture(binding); // slot 15
        }
        m_flags &= ~kUntextured;
    } else {
        if (haveMaterial) {
            (ownRenderState(m_material)).setDefaults();
            const std::uint8_t white[4] = {0xff, 0xff, 0xff, 0xff};
            m_material->setDiffuse(white); // slot 6
            setShading(m_material, kShadingNone);
            setOpacity(m_material, kBlendNormal, 1.0f);
        }
        m_materialMode = 0;
        m_flags |= kUntextured;
    }
    return true;
}

// MA 0x00060a70 Terrain::ReleaseMaterial
bool Terrain::releaseMaterial(mgMaterialBase** material) {
    if ((m_flags & kInitialized) == 0)
        return false;
    if (*material == nullptr)
        return false;
    (*material)->release(); // slot 14
    if (*material == m_material) {
        // The textures go with the terrain's own material.
        if (m_detailTexture != m_baseTexture)
            releaseTextureSlot(m_detailTexture);
        if (m_detail1Texture != m_baseTexture)
            releaseTextureSlot(m_detail1Texture);
        releaseTextureSlot(m_baseTexture);
    }
    *material = nullptr;
    m_materialMode = -1;
    return true;
}

// MA 0x00063de0 Terrain::GetWireframeMaterial
bool Terrain::wireframeMaterial(mgMaterialBase** out, const std::uint8_t* color) {
    if (m_wireframeMaterial != nullptr) {
        *out = m_wireframeMaterial;
        return true;
    }
    std::array<std::uint8_t, 4> rgba{color[0], color[1], color[2], color[3]}; // MA 0x00011240
    rgba[3] = kWireframeAlpha;
    *out = createFlatMaterial(rgba, 1.0f);
    setShading(*out, kShadingGouraud);
    setOpacity(*out, kBlendAlpha, kWireframeOpacity);
    m_wireframeMaterial = *out;
    return true;
}

// MA 0x00060f80 Terrain::ReleaseDebugMeshes
bool Terrain::releaseDebugMeshes() {
    for (mgMesh* mesh : m_debugMeshes)
        if (mesh != nullptr)
            if (mesh != nullptr) // slot 29
                mesh->release();
    m_debugMeshes = {nullptr, nullptr, nullptr};
    return true;
}

// --- drawing --------------------------------------------------------------------------------

// MA 0x000673c0 Terrain::Render
bool Terrain::render(const MaterialRenderState* params) {
    if ((m_flags & kInitialized) == 0)
        return false;
    TerrainStats& stats = *m_stats;
    if (stats.frames == 0) {
        stats.poolSize = static_cast<std::int32_t>(m_meshPool.size());
        // (MA 0x000117e0, an empty report.)
        stats.resetFrame();
        stats.startTimer();
    } else {
        stats.lastFrameCycles = stats.stopTimer();
        stats.resetFrame();
        stats.startTimer();
    }
    stats.startTimer();
    Mat44 identity;
    setIdentity(identity); // MA 0x00038180
    // OpenMA: the original assumes the renderer and an active camera.
    if (m_renderer == nullptr) {
        stats.renderCycles += stats.stopTimer();
        ++stats.frames;
        return true;
    }
    m_renderer->setWorldMatrix(identity); // slot 29
    if (m_wireframeMaterial != nullptr)
        setOpacity(m_wireframeMaterial, kBlendAlpha, kWireframeDrawOpacity);
    mgD3DCamera* camera = m_renderer->activeCamera(); // slot 37
    if (camera == nullptr || camera->frustum() == nullptr) {
        stats.renderCycles += stats.stopTimer();
        ++stats.frames;
        return true;
    }
    const Frustum& frustum = *camera->frustum(); // mgD3DCamera slot 11
    std::vector<std::int32_t> wireCells;
    const std::int32_t count = m_cellsX * m_cellsZ;
    // (The original also counts the drawn and the culled cells in locals for
    // its report.)
    for (std::int32_t i = 0; i < count; ++i) {
        if (!updateCellVisibility(i, frustum))
            continue;
        mgMesh* mesh = m_cells[static_cast<std::size_t>(i)].mesh;
        if (params == nullptr)
            m_renderer->drawMesh(mesh); // slot 32
        else
            m_renderer->drawMeshWithParams(mesh, *params); // slot 31
        if ((m_flags & kWireframe) != 0)
            wireCells.push_back(i); // MA 0x000664f0 push_back
        ++stats.cellsDrawn;
    }
    if ((m_flags & kWireframe) != 0) {
        m_renderer->setWorldMatrix(identity);
        m_renderer->setZBias(kWireframeZBias); // slot 54
        for (const std::int32_t i : wireCells)
            m_renderer->drawMesh(m_cells[static_cast<std::size_t>(i)].wireMesh);
    }
    stats.renderCycles += stats.stopTimer();
    // The report's figures: polygons (cv² · 2 per cell drawn) and the frame
    // rate from the draw's cycles. Every 128 frames the original prints
    // "Cells in Frustum: %d", " fps: %lf\n polysPerSec: %lf\n" and the
    // destroyed totals through the debug output, which retail compiles to
    // nothing.
    if (stats.meshesReleased != 0) {
        g_totalReleased += stats.meshesReleased;
        g_totalReleaseCycles += stats.releaseCycles;
    }
    ++stats.frames;
    if ((stats.frames & 0x7f) == 0)
        stats.poolSize = static_cast<std::int32_t>(m_meshPool.size());
    return true;
}

} // namespace ma::engine
