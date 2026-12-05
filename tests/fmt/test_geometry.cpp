// Vertex and index data (.geomVert, .geomFace) and the vertex flags.
#include "fmt/ChunkIO.h"
#include "fmt/Geometry.h"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <vector>

using namespace ma::fmt;

namespace {

template <class T>
std::vector<std::byte> bytesOf(const std::vector<T>& values) {
    std::vector<std::byte> out(values.size() * sizeof(T));
    std::memcpy(out.data(), values.data(), out.size());
    return out;
}

struct Info {
    std::uint32_t version = 3;
    std::uint32_t count = 0;
    std::uint32_t flags = 0;
    float bounds[6] = {};
};
static_assert(sizeof(Info) == 36);

// A .geomVert with `count` vertices of `flags`, each float its own index.
std::vector<std::byte> geomVert(std::uint32_t flags, std::uint32_t count, std::uint32_t version = 3,
                                std::int64_t dataBytes = -1, bool dataFirst = false) {
    Info info;
    info.version = version;
    info.count = count;
    info.flags = flags;
    info.bounds[3] = info.bounds[4] = info.bounds[5] = 1.0f;
    std::vector<float> floats(dataBytes >= 0 ? static_cast<std::size_t>(dataBytes) / 4
                                             : std::size_t{count} * vertexStride(flags) / 4);
    for (std::size_t i = 0; i < floats.size(); ++i)
        floats[i] = static_cast<float>(i);
    ChunkWriter w;
    const auto data = bytesOf(floats);
    if (dataFirst)
        w.writeChunk(fourcc("VERS"), fourcc("data"), data);
    w.writeValue(fourcc("VERS"), fourcc("info"), info);
    if (!dataFirst)
        w.writeChunk(fourcc("VERS"), fourcc("data"), data);
    return w.finish();
}

std::vector<std::byte> geomFace(const std::vector<std::uint16_t>& indices, std::uint8_t version = 1,
                                bool countFirst = false) {
    ChunkWriter w;
    const std::uint32_t count = static_cast<std::uint32_t>(indices.size());
    if (countFirst)
        w.writeValue(fourcc("INDX"), fourcc("nidx"), count);
    w.writeValue(fourcc("INDX"), fourcc("vidx"), version);
    if (!countFirst)
        w.writeValue(fourcc("INDX"), fourcc("nidx"), count);
    w.writeChunk(fourcc("INDX"), fourcc("data"), bytesOf(indices));
    return w.finish();
}

} // namespace

// MA 0x40380 VertexData::GetStride: each UVn flag is n coordinate sets.
TEST(Geometry, StrideCountsUvFlagsAsThatManySets) {
    EXPECT_EQ(vertexStride(fvf::kPoint), 12u);
    EXPECT_EQ(vertexStride(fvf::kPoint | fvf::kNormal | fvf::kUv1), 32u); // 0x1003, retail
    EXPECT_EQ(vertexStride(fvf::kPoint | fvf::kNormal | fvf::kUv2), 40u); // 0x2003, retail
    EXPECT_EQ(vertexStride(fvf::kUv3), 24u);
    EXPECT_EQ(vertexStride(fvf::kUv4), 32u);
    EXPECT_EQ(vertexStride(fvf::kUv1 | fvf::kUv2), 24u);
    EXPECT_EQ(vertexStride(fvf::kDiffuse | fvf::kSpecular | fvf::kRhw | fvf::kPointSize), 16u);
    for (std::uint32_t flags = 0; flags < 0x10000; flags += 0x0fff)
        EXPECT_EQ(vertexLayout(flags).stride, vertexStride(flags)) << flags;
}

// MA 0x33b80 ParseFVFFlagsString: plain strstr, so FVF_POINTSIZE also says FVF_POINT.
TEST(Geometry, FlagNamesAreFoundAnywhere) {
    EXPECT_EQ(parseFvfFlags("FVF_POINT | FVF_NORMAL | FVF_UV1"), 0x1003u);
    EXPECT_EQ(parseFvfFlags("FVF_POINTSIZE"), fvf::kPoint | fvf::kPointSize);
    EXPECT_EQ(parseFvfFlags("xFVF_DIFFUSEx FVF_RHW"), fvf::kDiffuse | fvf::kRhw);
    EXPECT_EQ(parseFvfFlags(""), 0u);
    EXPECT_EQ(fvfFlagsName(0x1003), "FVF_POINT | FVF_NORMAL | FVF_UV1");
}

// MA 0x33b20 FVFFlagsToD3DFVF
TEST(Geometry, D3dFvfOrsTheTextureCounts) {
    EXPECT_EQ(d3dFvf(0x1003), 0x112u);
    EXPECT_EQ(d3dFvf(0x2003), 0x212u);
    EXPECT_EQ(d3dFvf(fvf::kPoint | fvf::kRhw), 0x4u);          // XYZRHW replaces XYZ
    EXPECT_EQ(d3dFvf(fvf::kUv1 | fvf::kUv2), 0x300u);          // TEX1 | TEX2 = TEX3
    EXPECT_EQ(d3dFvf(fvf::kPointSize | fvf::kDiffuse), 0x40u); // no bit for the point size
}

TEST(Geometry, LayoutFollowsTheD3dOrder) {
    const auto l = vertexLayout(fvf::kPoint | fvf::kNormal | fvf::kDiffuse | fvf::kUv2);
    EXPECT_EQ(l.position, 0);
    EXPECT_EQ(l.normal, 12);
    EXPECT_EQ(l.diffuse, 24);
    EXPECT_EQ(l.uvSets, 2);
    EXPECT_EQ(l.uv[0], 28);
    EXPECT_EQ(l.uv[1], 36);
    EXPECT_EQ(l.stride, 44u);
}

// MA 0x40800 VertexData::LoadBinary
TEST(Geometry, VertexDataReads) {
    const auto file = geomVert(0x1003, 3);
    std::string error;
    const auto v = readGeomVert(file, &error);
    ASSERT_TRUE(v) << error;
    EXPECT_EQ(v->version, 3u);
    EXPECT_EQ(v->count, 3u);
    EXPECT_EQ(v->flags, 0x1003u);
    EXPECT_EQ(v->stride, 32u);
    EXPECT_EQ(v->bytes.size(), 96u);
    EXPECT_EQ(v->boundsMax[2], 1.0f);
    // Vertex 1's normal y is float 8 + 4 = 12.
    EXPECT_EQ(v->floatAt(1, v->layout().normal + 4), 12.0f);
}

TEST(Geometry, VertexDataNeedsVersionThreeAndInfoBeforeData) {
    std::string error;
    EXPECT_FALSE(readGeomVert(geomVert(0x1003, 3, 2), &error));
    EXPECT_NE(error.find("version 2"), std::string::npos);
    // 'data' is looked for after 'info' (FindChunk continues from the hit).
    EXPECT_FALSE(readGeomVert(geomVert(0x1003, 3, 3, -1, true), &error));
    EXPECT_NE(error.find("'data'"), std::string::npos);
}

TEST(Geometry, VertexDataOfTheWrongSizeIsRefused) {
    std::string error;
    EXPECT_FALSE(readGeomVert(geomVert(0x1003, 3, 3, 64), &error));
    EXPECT_FALSE(readGeomVert(geomVert(0x1003, 3, 3, 128), &error));
}

TEST(Geometry, NotAChunkFileIsNotVertexData) {
    const std::string text = "[vertex info]\r\nnum_verts = 3\r\n";
    std::string error;
    EXPECT_FALSE(readGeomVert(std::as_bytes(std::span(text.data(), text.size())), &error));
}

// MA 0x40cb0 IndexData::LoadBinary
TEST(Geometry, IndexDataReads) {
    std::string error;
    const auto d = readGeomFace(geomFace({0, 1, 2, 2, 1, 3}), &error);
    ASSERT_TRUE(d) << error;
    EXPECT_EQ(d->version, 1);
    EXPECT_EQ(d->count, 6u);
    EXPECT_EQ(d->indices, (std::vector<std::uint16_t>{0, 1, 2, 2, 1, 3}));
}

TEST(Geometry, IndexDataNeedsVersionOneAndItsChunksInOrder) {
    std::string error;
    EXPECT_FALSE(readGeomFace(geomFace({0, 1, 2}, 2), &error));
    EXPECT_FALSE(readGeomFace(geomFace({0, 1, 2}, 1, true), &error)); // 'nidx' before 'vidx'
    // A count that disagrees with the data is refused.
    ChunkWriter w;
    w.writeValue(fourcc("INDX"), fourcc("vidx"), std::uint8_t{1});
    w.writeValue(fourcc("INDX"), fourcc("nidx"), std::uint32_t{4});
    w.writeChunk(fourcc("INDX"), fourcc("data"), bytesOf(std::vector<std::uint16_t>{0, 1, 2}));
    EXPECT_FALSE(readGeomFace(w.finish(), &error));
}
