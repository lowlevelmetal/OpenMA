// The terrain's mesh data: the cells' vertices (lit, unlit and the debug
// colours), their smoothed normals, the shared strip index list, and the
// terrain-conforming patch meshes of the decals (local/re/maps/world.md 2.9,
// 2.11). The vertex groups, index lists and meshes are unit E04's, called
// directly. While a lock gives no memory (the vertex buffer pool is not
// ported yet) the fills write into scratch memory, so the cells' bounds they
// compute are still the original's.
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/render/IndexData.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMesh.h"
#include "engine/terrain/Terrain.h"
#include "engine/terrain/TerrainStats.h"

#include <algorithm>
#include <bit>
#include <cstring>
#include <vector>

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

// MA 0x002e9e64
constexpr float kHalf = 0.5f;
// The empty bounds (immediates 0x7e967699 and 0xfe967699).
constexpr float kFar = std::bit_cast<float>(0x7e967699u);
// MA 0x002ea0d0, MA 0x002e8dc0
constexpr float kNormalEpsilon = 1e-6f;
constexpr float kOne = 1.0f;
// MA 0x002eb7c4, MA 0x002e8678: the debug colours' height shade.
constexpr float kShadeScale = 0.75f;
constexpr float kShadeBias = std::bit_cast<float>(0x3dcccccdu); // 0.1f
// The lock flags the fills use.
constexpr std::uint32_t kLockWrite = 2;
// The engine FVF flag of a vertex normal.
constexpr std::uint32_t kFvfNormal = 2;

void putFloat(std::byte* p, float v) {
    std::memcpy(p, &v, sizeof v);
}

float getFloat(const std::byte* p) {
    float v = 0.0f;
    std::memcpy(&v, p, sizeof v);
    return v;
}

// The vertex memory of a locked group, or scratch memory of `bytes` when the
// lock gave none (OpenMA: unit E04 pending).
std::byte* lockOrScratch(VertexGroup* vertices, std::size_t bytes, std::vector<std::byte>& scratch) {
    auto* locked =
        static_cast<std::byte*>((vertices != nullptr ? vertices->lock(kLockWrite) : nullptr)); // slot 2
    if (locked != nullptr)
        return locked;
    scratch.assign(bytes, std::byte{0});
    return scratch.data();
}

} // namespace

// --- index lists ----------------------------------------------------------------------------

std::int32_t Terrain::cellIndexCount(std::int32_t cv) {
    const std::int32_t bands = cv / 13 + (cv % 13 != 0 ? 1 : 0);
    return bands * 4 + cv * 2 + cv * 2 * cv + cv * 2 * bands + bands * (cv - 1) * 4 - 2 + bands * 2;
}

std::int32_t Terrain::cellIndexCountRows(std::int32_t cv) {
    return cv * cv * 6 + cv * 3;
}

// The indices of MA 0x00060630 Terrain::BuildCellIndexBuffer: bands of 13
// quad rows; in each, a degenerate lead-in down column 0, then one strip per
// column walking the rows down, (row r, col c) and (row r, col c + 1), the
// strips and the bands joined by repeated indices.
void Terrain::writeCellIndices(std::int32_t cv, std::uint16_t* out) {
    const std::int32_t bands = cv / 13 + (cv % 13 != 0 ? 1 : 0);
    for (std::int32_t band = 0; band < bands; ++band) {
        std::int32_t start = (cv + 1) * (band + 1) * 13;
        if ((cv + 1) * cv <= start)
            start = (cv + 1) * cv;
        const std::int32_t rows = cv - band * 13 < 14 ? cv - band * 13 : 13;
        std::int32_t v = start;
        for (std::int32_t i = 0; i < rows + 1; ++i) {
            out[0] = static_cast<std::uint16_t>(v);
            out[1] = static_cast<std::uint16_t>(v);
            out += 2;
            v -= cv + 1;
        }
        out[0] = static_cast<std::uint16_t>(start);
        out[1] = static_cast<std::uint16_t>(start);
        out += 2;
        for (std::int32_t col = 0; col < cv; ++col) {
            std::int32_t w = start + col;
            const auto next = static_cast<std::uint16_t>(w + 1);
            for (std::int32_t r = 0; r < rows + 1; ++r) {
                out[0] = static_cast<std::uint16_t>(w);
                out[1] = static_cast<std::uint16_t>(w + 1);
                out += 2;
                w -= cv + 1;
            }
            if (col != cv - 1) {
                out[0] = out[-1];
                out[1] = out[0];
                out[2] = next;
                out[3] = next;
                out += 4;
            }
        }
        if (band != bands - 1) {
            out[0] = out[-1];
            out[1] = out[0];
            out += 2;
        }
    }
}

// The indices of MA 0x00060360 (named Terrain::BuildCellIndexBufferRows):
// bands of 12 columns; a row of degenerate triangles, then two triangles per
// quad, row by row.
void Terrain::writeCellIndicesRows(std::int32_t cv, std::uint16_t* out) {
    for (std::int32_t band = 0; band < cv / 12 + 1; ++band) {
        const std::int32_t base = band * 12;
        const std::int32_t widest = cv < 12 ? cv : 12;
        const std::int32_t columns = widest < cv - band * 12 ? widest : cv - band * 12;
        for (std::int32_t i = 0; i < columns; ++i) {
            out[0] = static_cast<std::uint16_t>(i + base);
            out[1] = static_cast<std::uint16_t>(i + 1 + base);
            out[2] = static_cast<std::uint16_t>(i + 1 + base);
            out += 3;
        }
        std::int32_t row = 0;
        for (std::int32_t r = 0; r < cv; ++r) {
            const std::int32_t next = row + 1 + cv;
            for (std::int32_t i = 0; i < columns; ++i) {
                out[0] = static_cast<std::uint16_t>(row + i + base);
                out[1] = static_cast<std::uint16_t>(next + i + base);
                out[2] = static_cast<std::uint16_t>(next + i + 1 + base);
                out[3] = static_cast<std::uint16_t>(next + i + 1 + base);
                out[4] = static_cast<std::uint16_t>(row + i + 1 + base);
                out[5] = static_cast<std::uint16_t>(row + i + base);
                out += 6;
            }
            row = next;
        }
    }
}

// MA 0x00060630 Terrain::BuildCellIndexBuffer
bool Terrain::buildCellIndexBuffer(IndexList** out) {
    if (m_indexList != nullptr) {
        *out = m_indexList;
        return true;
    }
    const std::int32_t count = cellIndexCount(m_cellVerts);
    if (m_renderer != nullptr)                            // OpenMA: the original assumes the renderer
        m_renderer->createIndexList(count, nullptr, out); // slot 12
    // OpenMA: unit E04 pending, the renderer makes no list.
    if (*out != nullptr) {
        if (std::uint16_t* indices = (*out != nullptr ? (*out)->lock() : nullptr);
            indices != nullptr) { // slot 3
            std::fill_n(indices, count, std::uint16_t{0});
            writeCellIndices(m_cellVerts, indices);
        }
        if (*out != nullptr) // slot 4
            (*out)->unlock();
    }
    m_indexList = *out;
    return true;
}

// MA 0x00060360 (named Terrain::BuildCellIndexBufferRows)
bool Terrain::buildCellIndexBufferRows(IndexList** out) {
    if (m_indexList != nullptr) {
        *out = m_indexList;
        return true;
    }
    const std::int32_t count = cellIndexCountRows(m_cellVerts);
    if (m_renderer != nullptr)
        m_renderer->createIndexList(count, nullptr, out);
    if (*out != nullptr) {
        if (std::uint16_t* indices = (*out != nullptr ? (*out)->lock() : nullptr); indices != nullptr) {
            std::fill_n(indices, count, std::uint16_t{0});
            writeCellIndicesRows(m_cellVerts, indices);
        }
        if (*out != nullptr)
            (*out)->unlock();
    }
    m_indexList = *out;
    return true;
}

// --- cell vertices --------------------------------------------------------------------------

// MA 0x00063a30 Terrain::FillCellVertices
bool Terrain::fillCellVertices(std::int32_t cell, VertexGroup** vertices, bool create) {
    if ((m_flags & kUntextured) != 0)
        return fillCellVerticesDebug(cell, vertices, create);
    if ((m_flags & kLit) == 0)
        return fillCellVerticesUnlit(cell, vertices, create);
    return fillCellVerticesLit(cell, vertices, create);
}

// MA 0x000636d0 Terrain::FillCellVerticesLit (the retail path; /Od): 40-byte
// vertices, position (+0x00), normal (+0x0c), base UV (+0x18), detail UV
// (+0x20). The detail UV starts at 0 in every cell, so a multiplier that
// does not make a cell a whole number of detail tiles breaks the detail
// pattern along the cell edges, as on the Xbox (Mission01's cliff seams:
// TerrainDetailMult 65 makes a cell 4.0625 tiles).
bool Terrain::fillCellVerticesLit(std::int32_t cell, VertexGroup** vertices, bool create) {
    const std::int32_t side = m_cellVerts + 1;
    if (create && m_renderer != nullptr) // OpenMA: the original assumes the renderer
        m_renderer->createVertexGroup(kLitFormat, side * side, 0, vertices); // slot 11
    std::vector<std::byte> scratch;
    std::byte* const first =
        lockOrScratch(*vertices, static_cast<std::size_t>(side) * side * kLitStride, scratch);
    Vec3 origin;
    SampleIndex start;
    cellOrigin(cell, &origin, &start);
    float u = m_baseUv[0];
    float v = m_baseUv[1];
    // The UV steps: the rectangle over the quad counts (FIDIV), stored.
    const auto du = static_cast<float>((static_cast<X87>(m_baseUv[2]) - m_baseUv[0]) / m_quadsX);
    const auto dv = static_cast<float>((static_cast<X87>(m_baseUv[3]) - m_baseUv[1]) / m_quadsZ);
    u = static_cast<float>(static_cast<X87>(start.x) * du + u);
    v = static_cast<float>(static_cast<X87>(start.z) * dv + v);
    // MA 0x00061060 (a Vector2 scaled copy): the detail UV's origin.
    const float detailU = u * m_detailMultiplier;
    const float detailV = v * m_detailMultiplier;
    float zStep = 0.0f;
    float low = kFar;
    float high = -kFar;
    // MA 0x00197b70 (an ICF Vector2 constructor): the UV offsets (0, 0).
    float uStep = 0.0f;
    float vStep = 0.0f;
    std::byte* p = first;
    for (std::int32_t r = 0; r < side; ++r) {
        float xStep = 0.0f;
        uStep = 0.0f;
        const std::int32_t row = start.z + r < m_quadsZ - 1 ? start.z + r : m_quadsZ - 1;
        for (std::int32_t c = 0; c < side; ++c) {
            // MA 0x0002ddc0 Vec3::Set, each coordinate a by-value float.
            putFloat(p + 0x00, static_cast<float>(static_cast<X87>(origin.x) + xStep));
            putFloat(p + 0x04, m_palette[sample(row, start.x + c)]);
            putFloat(p + 0x08, static_cast<float>(static_cast<X87>(origin.z) + zStep));
            // The base UV: the cell's start plus the offsets (MA 0x00061020,
            // a Vector2 +=); the detail UV: it times the multiplier (MA
            // 0x00061080) less the detail origin (MA 0x00061040).
            const float u0 = u + uStep;
            const float v0 = v + vStep;
            putFloat(p + 0x18, u0);
            putFloat(p + 0x1c, v0);
            const float u1 = u0 * m_detailMultiplier;
            const float v1 = v0 * m_detailMultiplier;
            putFloat(p + 0x20, u1 - detailU);
            putFloat(p + 0x24, v1 - detailV);
            xStep = static_cast<float>(static_cast<X87>(xStep) + m_spacing);
            uStep = static_cast<float>(static_cast<X87>(uStep) + du);
            const float y = getFloat(p + 0x04);
            if (y > high)
                high = y;
            if (y < low)
                low = y;
            p += kLitStride;
        }
        zStep = static_cast<float>(static_cast<X87>(zStep) + m_spacing);
        vStep = static_cast<float>(static_cast<X87>(vStep) + dv);
    }
    Cell& record = m_cells[static_cast<std::size_t>(cell)];
    record.minY = low;
    record.midY = static_cast<float>((static_cast<X87>(low) + high) * kHalf);
    record.maxY = high;
    computeSmoothNormals(start.x, start.z, side, side, first + 0x0c, static_cast<std::int32_t>(kLitStride));
    if (*vertices != nullptr) // slot 3
        (*vertices)->unlock();
    return true;
}

// MA 0x00063420 Terrain::FillCellVerticesUnlit: 28-byte vertices, position,
// base UV (+0x0c), detail UV (+0x14) = the base UV times the multiplier;
// timed into the statistics. (Optimised code, read in the listing: every
// value below is stored to a float where the comments say; the sums of two
// floats round once either way.)
bool Terrain::fillCellVerticesUnlit(std::int32_t cell, VertexGroup** vertices, bool create) {
    const std::int32_t side = m_cellVerts + 1;
    if (create && m_renderer != nullptr)
        m_renderer->createVertexGroup(kUnlitFormat, side * side, 0, vertices); // slot 11
    std::vector<std::byte> scratch;
    std::byte* p = lockOrScratch(*vertices, static_cast<std::size_t>(side) * side * kUnlitStride, scratch);
    m_stats->startTimer();
    Vec3 origin;
    SampleIndex start;
    cellOrigin(cell, &origin, &start);
    // The UV steps (the quad counts as floats, exact), then the cell's start
    // UV, both stored once before the loops.
    const auto du = static_cast<float>((static_cast<X87>(m_baseUv[2]) - m_baseUv[0]) / m_quadsX);
    const auto dv = static_cast<float>((static_cast<X87>(m_baseUv[3]) - m_baseUv[1]) / m_quadsZ);
    const auto uStart = static_cast<float>(static_cast<X87>(start.x) * du + m_baseUv[0]);
    const auto vStart = static_cast<float>(static_cast<X87>(start.z) * dv + m_baseUv[1]);
    float zStep = 0.0f;
    float high = -kFar;
    float vStep = 0.0f;
    float low = kFar;
    for (std::int32_t r = 0; r < side; ++r) {
        float xStep = 0.0f;
        float uStep = 0.0f;
        std::int32_t row = m_quadsZ - 1;
        if (start.z + r < row)
            row = start.z + r;
        for (std::int32_t c = 0; c < side; ++c) {
            const float y = m_palette[sample(row, start.x + c)];
            putFloat(p + 0x04, y);
            putFloat(p + 0x08, origin.z + zStep);
            putFloat(p + 0x00, origin.x + xStep);
            const float u0 = uStep + uStart;
            const float v0 = vStep + vStart;
            putFloat(p + 0x0c, u0);
            putFloat(p + 0x10, v0);
            putFloat(p + 0x14, m_detailMultiplier * u0);
            putFloat(p + 0x18, m_detailMultiplier * v0);
            xStep += m_spacing;
            uStep += du;
            if (high < y)
                high = y;
            if (y < low)
                low = y;
            p += kUnlitStride;
        }
        zStep += m_spacing;
        vStep += dv;
    }
    Cell& record = m_cells[static_cast<std::size_t>(cell)];
    record.minY = low;
    record.midY = static_cast<float>((static_cast<X87>(high) + low) * kHalf);
    record.maxY = high;
    ++m_stats->unlitFills;
    m_stats->unlitFillCycles += m_stats->stopTimer();
    if (*vertices != nullptr)
        (*vertices)->unlock();
    return true;
}

// MA 0x000631d0 Terrain::FillCellVerticesDebug: 16-byte vertices, position
// and a grey by height, ((h - min) / (max - min)) * 0.75 + 0.1 times 255
// (ftol per byte), alpha 0xff. The x and z sums stay on the x87 stack.
bool Terrain::fillCellVerticesDebug(std::int32_t cell, VertexGroup** vertices, bool create) {
    const std::int32_t side = m_cellVerts + 1;
    if (create && m_renderer != nullptr)
        m_renderer->createVertexGroup(kDebugFormat, side * side, 0, vertices); // slot 11
    std::vector<std::byte> scratch;
    std::byte* p = lockOrScratch(*vertices, static_cast<std::size_t>(side) * side * kDebugStride, scratch);
    Vec3 origin;
    SampleIndex start;
    cellOrigin(cell, &origin, &start);
    X87 zStep = 0.0;
    float low = kFar;
    float high = -kFar;
    for (std::int32_t r = 0; r < side; ++r) {
        X87 xStep = 0.0;
        std::int32_t row = start.z + r;
        if (row >= m_quadsZ - 1)
            row = m_quadsZ - 1;
        for (std::int32_t c = 0; c < side; ++c) {
            const float h = m_palette[sample(row, start.x + c)];
            // The colour first written white, then each byte scaled by the
            // shade (byte 3, 2, 1, 0), then the alpha set to 0xff.
            std::uint8_t color[4] = {0xff, 0xff, 0xff, 0xff};
            putFloat(p + 0x00, static_cast<float>(origin.x + xStep));
            putFloat(p + 0x04, h);
            putFloat(p + 0x08, static_cast<float>(origin.z + zStep));
            const X87 shade =
                ((static_cast<X87>(h) - m_minHeight) / (static_cast<X87>(m_maxHeight) - m_minHeight)) *
                    kShadeScale +
                kShadeBias;
            for (int b = 3; b >= 0; --b)
                color[b] = static_cast<std::uint8_t>(ftol32(static_cast<X87>(color[b]) * shade));
            color[3] = 0xff;
            std::memcpy(p + 0x0c, color, sizeof color);
            xStep += m_spacing;
            if (h > high)
                high = h;
            if (h < low)
                low = h;
            p += kDebugStride;
        }
        zStep += m_spacing;
    }
    Cell& record = m_cells[static_cast<std::size_t>(cell)];
    record.minY = low;
    record.midY = static_cast<float>((static_cast<X87>(high) + low) * kHalf);
    record.maxY = high;
    if (*vertices != nullptr) // slot 3
        (*vertices)->unlock();
    return true;
}

// --- normals ---------------------------------------------------------------------------------

// MA 0x000614a0 Terrain::ComputeRowFaceNormals (optimised code; the spills
// read in the listing). The positions of rows z and z + 1 (+0x904, +0x1528)
// for count + 1 columns from x, rows and columns clamped to the heightfield;
// then per quad the triangles (z, x)-(z+1, x)-(z+1, x+1) and (z, x)-(z,
// x+1)-(z+1, x+1) as cross products with the diagonal.
bool Terrain::computeRowFaceNormals(std::int32_t x, std::int32_t z, std::int32_t count, Vec3* out) {
    const std::size_t columns = static_cast<std::size_t>(std::max(0, count + 1));
    if (m_rowPositionsA.size() < columns) {
        m_rowPositionsA.resize(columns);
        m_rowPositionsB.resize(columns);
    }
    // x·s rounded twice into two accumulators that advance alike.
    auto xA = static_cast<float>(static_cast<X87>(x) * m_spacing);
    auto xB = xA;
    const auto zA = static_cast<float>(static_cast<X87>(z) * m_spacing);
    const auto zB = static_cast<float>(static_cast<X87>(z + 1) * m_spacing);
    const auto clamp = [](std::int32_t v, std::int32_t hi) {
        const std::int32_t m = v < hi ? v : hi;
        return m < 0 ? 0 : m;
    };
    std::int32_t col = x;
    for (std::size_t i = 0; i < columns; ++i, ++col) {
        const float hB = m_palette[sample(clamp(z + 1, m_quadsZ), clamp(col, m_quadsX))];
        const float hA = m_palette[sample(clamp(z, m_quadsZ), clamp(col, m_quadsX))];
        m_rowPositionsB[i] = Vec3{xB, hB, zB};
        m_rowPositionsA[i] = Vec3{xA, hA, zA};
        xB = static_cast<float>(static_cast<X87>(xB) + m_spacing);
        xA = static_cast<float>(static_cast<X87>(xA) + m_spacing);
    }
    for (std::int32_t i = 0; i < count; ++i) {
        const Vec3& a0 = m_rowPositionsA[static_cast<std::size_t>(i)];
        const Vec3& a1 = m_rowPositionsA[static_cast<std::size_t>(i) + 1];
        const Vec3& b0 = m_rowPositionsB[static_cast<std::size_t>(i)];
        const Vec3& b1 = m_rowPositionsB[static_cast<std::size_t>(i) + 1];
        // e1 = b0 - a0 stays on the stack; e2 = b1 - a1 is stored; of the
        // diagonal d = b1 - a0, x and y are stored and z is stored with a
        // non-popping FST (its first use is the unrounded value).
        const X87 e1x = static_cast<X87>(b0.x) - a0.x;
        const X87 e1y = static_cast<X87>(b0.y) - a0.y;
        const X87 e1z = static_cast<X87>(b0.z) - a0.z;
        const auto e2x = static_cast<float>(static_cast<X87>(b1.x) - a1.x);
        const auto e2y = static_cast<float>(static_cast<X87>(b1.y) - a1.y);
        const auto e2z = static_cast<float>(static_cast<X87>(b1.z) - a1.z);
        const auto dx = static_cast<float>(static_cast<X87>(b1.x) - a0.x);
        const auto dy = static_cast<float>(static_cast<X87>(b1.y) - a0.y);
        const X87 dzWide = static_cast<X87>(b1.z) - a0.z;
        const auto dz = static_cast<float>(dzWide);
        Vec3& n0 = out[2 * i];
        Vec3& n1 = out[2 * i + 1];
        n0.x = static_cast<float>(dzWide * e1y - static_cast<X87>(dy) * e1z);
        n0.y = static_cast<float>(e1z * dx - static_cast<X87>(dz) * e1x);
        n0.z = static_cast<float>(static_cast<X87>(dy) * e1x - e1y * dx);
        n1.x = static_cast<float>(static_cast<X87>(dz) * e2y - static_cast<X87>(dy) * e2z);
        n1.y = static_cast<float>(static_cast<X87>(e2z) * dx - static_cast<X87>(dz) * e2x);
        n1.z = static_cast<float>(static_cast<X87>(dy) * e2x - static_cast<X87>(e2y) * dx);
    }
    return true;
}

// MA 0x00061e00 Terrain::ComputeSmoothNormals (optimised code; the spills
// read in the listing).
bool Terrain::computeSmoothNormals(std::int32_t x, std::int32_t z, std::int32_t columns, std::int32_t rows,
                                   std::byte* out, std::int32_t stride) {
    const std::size_t faces = 2 * static_cast<std::size_t>(std::max(0, columns + 1));
    if (m_faceNormalsA.size() < faces) {
        m_faceNormalsA.resize(faces);
        m_faceNormalsB.resize(faces);
    }
    // The face rows above and below the first vertex row (+0x214c, +0x3994),
    // one quad to the left of the block; they swap as the rows go down.
    Vec3* above = m_faceNormalsA.data();
    Vec3* below = m_faceNormalsB.data();
    computeRowFaceNormals(x - 1, z - 1, columns + 1, above);
    computeRowFaceNormals(x - 1, z, columns + 1, below);
    for (std::int32_t r = 0; r < rows; ++r) {
        for (std::int32_t c = 0; c < columns; ++c) {
            // The quads around the vertex: above-left (both triangles),
            // above-right (its first, doubled), below-left (its first,
            // doubled), below-right (both). The sums keep the listing's
            // stores: x rounds after 2, 3, 4 and 5 terms, y after 1, 4 and 5,
            // z after 1, 2 and 5 (the doublings are exact).
            const Vec3& al0 = above[2 * c];
            const Vec3& al1 = above[2 * c + 1];
            const Vec3& ar0 = above[2 * c + 2];
            const Vec3& bl0 = below[2 * c];
            const Vec3& br0 = below[2 * c + 2];
            const Vec3& br1 = below[2 * c + 3];
            const auto x1 =
                static_cast<float>((static_cast<X87>(al0.x) + al1.x) + static_cast<X87>(ar0.x) * 2.0);
            const auto x2 = static_cast<float>(static_cast<X87>(x1) + static_cast<X87>(bl0.x) * 2.0);
            const auto x3 = static_cast<float>(static_cast<X87>(x2) + br0.x);
            const auto sx = static_cast<float>(static_cast<X87>(x3) + br1.x);
            const auto y0 = static_cast<float>(static_cast<X87>(al0.y) + al1.y);
            const X87 y2 =
                (static_cast<X87>(y0) + static_cast<X87>(ar0.y) * 2.0) + static_cast<X87>(bl0.y) * 2.0;
            const auto y3 = static_cast<float>(y2 + br0.y);
            const auto sy = static_cast<float>(static_cast<X87>(y3) + br1.y);
            const auto z0 = static_cast<float>(static_cast<X87>(al0.z) + al1.z);
            const auto z1 = static_cast<float>(static_cast<X87>(z0) + static_cast<float>(ar0.z * 2.0f));
            const X87 z3 = (static_cast<X87>(z1) + static_cast<float>(bl0.z * 2.0f)) + br0.z;
            const auto sz = static_cast<float>(z3 + br1.z);
            // (z z + y y) + x x, the by-value float of Math::SqrtClamped.
            const auto lengthSq = static_cast<float>((static_cast<X87>(sz) * sz + static_cast<X87>(sy) * sy) +
                                                     static_cast<X87>(sx) * sx);
            const X87 length = math::sqrtClamped(lengthSq);
            const X87 scale = length > kNormalEpsilon ? kOne / length : 0.0; // a NaN gives 0
            std::byte* n = out + static_cast<std::ptrdiff_t>(r * columns + c) * stride;
            putFloat(n + 0, static_cast<float>(static_cast<X87>(sx) * scale));
            putFloat(n + 4, static_cast<float>(static_cast<X87>(sy) * scale));
            putFloat(n + 8, static_cast<float>(static_cast<X87>(sz) * scale));
        }
        // The next row of faces goes into the row above's memory.
        std::swap(above, below);
        computeRowFaceNormals(x - 1, z + 1 + r, columns + 1, below);
    }
    return true;
}

// --- patches --------------------------------------------------------------------------------

// MA 0x00060260 Terrain::PatchVertexCount
std::int32_t Terrain::patchVertexCount(std::int32_t width, std::int32_t depth) {
    return (width + 1) * (depth + 1);
}

// MA 0x00060290 Terrain::PatchIndexCount
std::int32_t Terrain::patchIndexCount(std::int32_t width, std::int32_t depth) {
    return (depth * 2 + 2) * width - 4 + width * 4;
}

// MA 0x000602c0 Terrain::GetPatchExtent: the quads from the sample under
// `min` to the one under `max`, both included.
void Terrain::patchExtent(const Vec3& min, const Vec3& max, std::int32_t* width, std::int32_t* depth) const {
    const SampleIndex lo = sampleIndexAt(min);
    const SampleIndex hi = sampleIndexAt(max);
    *width = (hi.x + 1) - lo.x;
    *depth = (hi.z + 1) - lo.z;
}

// The indices of MA 0x00060100 Terrain::BuildPatchIndexStrip: one strip per
// column walking the rows down, joined by repeated indices.
void Terrain::writePatchIndices(std::int32_t width, std::int32_t depth, std::uint16_t* out) {
    for (std::int32_t col = 0; col < width; ++col) {
        std::int32_t v = (width + 1) * depth + col;
        const auto next = static_cast<std::uint16_t>(v + 1);
        for (std::int32_t r = 0; r < depth + 1; ++r) {
            out[0] = static_cast<std::uint16_t>(v);
            out[1] = static_cast<std::uint16_t>(v + 1);
            out += 2;
            v -= width + 1;
        }
        if (col != width - 1) {
            out[0] = out[-1];
            out[1] = out[0];
            out[2] = next;
            out[3] = next;
            out += 4;
        }
    }
}

// MA 0x00060100 Terrain::BuildPatchIndexStrip
bool Terrain::buildPatchIndexStrip(std::int32_t width, std::int32_t depth, IndexList** indices) {
    if (*indices != nullptr) // slot 1
        (*indices)->count();
    if (std::uint16_t* out = (*indices != nullptr ? (*indices)->lock() : nullptr); out != nullptr) // slot 3
        writePatchIndices(width, depth, out);
    if (*indices != nullptr) // slot 4
        (*indices)->unlock();
    return true;
}

// MA 0x00061b70 Terrain::FillPatchPositions (optimised code; the spills read
// in the listing): positions relative to `origin`, y raised by `yOffset`.
// The x and z running sums stay on the x87 stack. Columns are written four
// at a time while four remain, with the row's z sum rounded to float, then
// one at a time with it unrounded.
void Terrain::fillPatchPositions(std::int32_t x, std::int32_t z, std::int32_t columns, std::int32_t rows,
                                 const Vec3& origin, float yOffset, std::byte* out,
                                 std::int32_t stride) const {
    const auto xBase = static_cast<float>(static_cast<X87>(x) * m_spacing);
    const auto zBase = static_cast<float>(static_cast<X87>(z) * m_spacing);
    X87 zStep = 0.0;
    for (std::int32_t r = 0; r < rows; ++r) {
        X87 xStep = 0.0;
        std::int32_t c = 0;
        // (The rows are not clamped here.) The unrolled loop runs columns / 4
        // times when there are at least four columns.
        if (columns >= 4) {
            const auto zRow = static_cast<float>(zBase + zStep);
            const std::int32_t unrolled = (columns / 4) * 4;
            for (; c < unrolled; ++c) {
                const float h = m_palette[sample(z + r, x + c)];
                putFloat(out + 0, static_cast<float>((xBase + xStep) - origin.x));
                putFloat(out + 4, static_cast<float>((static_cast<X87>(yOffset) + h) - origin.y));
                putFloat(out + 8, static_cast<float>(static_cast<X87>(zRow) - origin.z));
                xStep += m_spacing;
                out += stride;
            }
        }
        const X87 zRow = zBase + zStep;
        for (; c < columns; ++c) {
            const float h = m_palette[sample(z + r, x + c)];
            putFloat(out + 0, static_cast<float>((xBase + xStep) - origin.x));
            putFloat(out + 4, static_cast<float>((static_cast<X87>(yOffset) + h) - origin.y));
            putFloat(out + 8, static_cast<float>(zRow - origin.z));
            xStep += m_spacing;
            out += stride;
        }
        zStep += m_spacing;
    }
}

// MA 0x00062060 Terrain::FillPatchVertices
bool Terrain::fillPatchVertices(const Vec3& origin, const Vec3& min, std::int32_t width, std::int32_t depth,
                                float yOffset, VertexGroup** vertices) {
    const std::int32_t columns = width + 1;
    const std::int32_t rows = depth + 1;
    if (*vertices != nullptr) // slot 5 (its result is not used)
        (*vertices)->count();
    const std::int32_t stride = (*vertices != nullptr ? (*vertices)->stride() : 0); // slot 6
    auto* p =
        static_cast<std::byte*>((*vertices != nullptr ? (*vertices)->lock(kLockWrite) : nullptr)); // slot 2
    const SampleIndex start = sampleIndexAt(min);
    // OpenMA: while unit E04 is pending there is no vertex memory (and the
    // patch keeps nothing it computes), so nothing is written.
    if (p != nullptr && stride >= static_cast<std::int32_t>(3 * sizeof(float))) {
        fillPatchPositions(start.x, start.z, columns, rows, origin, yOffset, p, stride);
        if (((*vertices != nullptr ? (*vertices)->fvf() : 0u) & kFvfNormal) != 0) // slot 4
            computeSmoothNormals(start.x, start.z, columns, rows, p + 0x0c, stride);
    }
    if (*vertices != nullptr) // slot 3
        (*vertices)->unlock();
    return true;
}

// MA 0x00062150 Terrain::BuildPatchMesh
bool Terrain::buildPatchMesh(const Vec3& origin, const Vec3& min, const Vec3& max, float yOffset,
                             mgMesh** mesh) {
    std::int32_t width = 0;
    std::int32_t depth = 0;
    patchExtent(min, max, &width, &depth);
    VertexGroup* vertices = vertexGroupOf(*mesh); // slot 8
    fillPatchVertices(origin, min, width, depth, yOffset, &vertices);
    if (vertices != nullptr) // slot 9
        vertices->release();
    IndexList* indices = indexListOf(*mesh); // slot 9
    buildPatchIndexStrip(width, depth, &indices);
    if (indices != nullptr) // slot 7
        indices->release();
    return true;
}

} // namespace ma::engine
