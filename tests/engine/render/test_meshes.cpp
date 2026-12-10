// Unit E04: the mesh manager (MA 0x000396f0-0x00039fce), the vertex and
// index data (MA 0x00040150-0x00041180), the five mesh classes (MA
// 0x00041190-0x00042354) and the fixed-function shader reference (MA
// 0x0003b9f0-0x0003bb6b), against the rules read from the listing
// (docs/parity/E04-textures-meshes.md). Vertex data keeps its vertices in
// the vertex buffer pool's blocks (test_vertex_buffer_pool.cpp); without a
// device index data has no buffer: the parts' logic is checked through test
// doubles of the abstract vertex group and index list.
#include "engine/render/FixedFunctionShader.h"
#include "engine/render/IndexData.h"
#include "engine/render/MeshManager.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgMesh.h"
#include "fmt/ChunkIO.h"
#include "fmt/Geometry.h"
#include "fmt/IniFile.h"

#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

// The engine's INI files end their lines with CR LF.
void parseInto(fmt::IniFile& ini, std::string_view lines) {
    std::string text;
    for (const char c : lines) {
        if (c == '\n')
            text += '\r';
        text += c;
    }
    ini.parse(std::string_view(text));
}

class TestVertices : public VertexGroup, public RefCountedResource {
public:
    explicit TestVertices(std::int32_t count, std::uint32_t fvf = 0x1003) : m_count(count), m_fvf(fvf) {}
    bool setData(const void*) override { return true; }
    void* lock(std::uint32_t) override { return nullptr; }
    bool unlock() override { return true; }
    std::uint32_t fvf() const override { return m_fvf; }
    std::int32_t count() const override { return m_count; }
    std::int32_t stride() const override { return 32; }
    int refCount() const override { return RefCountedResource::refCount(); }
    void addRef() override { RefCountedResource::addRef(); }
    int release() override { return RefCountedResource::release(); }

private:
    std::int32_t m_count;
    std::uint32_t m_fvf;
};

class TestIndices : public IndexList, public RefCountedResource {
public:
    explicit TestIndices(std::vector<std::uint16_t> indices) : m_indices(std::move(indices)) {}
    std::int32_t count() const override { return static_cast<std::int32_t>(m_indices.size()); }
    bool setData(const std::uint16_t*) override { return true; }
    std::uint16_t* lock() override { return m_indices.data(); }
    bool unlock() override { return true; }
    int refCount() const override { return RefCountedResource::refCount(); }
    void addRef() override { RefCountedResource::addRef(); }
    int release() override { return RefCountedResource::release(); }

private:
    std::vector<std::uint16_t> m_indices;
};

class TestMaterial : public mgMaterialBase {
public:
    std::int32_t type() const override { return 1; }
    bool clone(mgMaterialBase** out) override {
        *out = nullptr;
        return false;
    }
    bool copyFrom(const mgMaterialBase&) override { return true; }
    bool setRenderState(const MaterialRenderState& state) override {
        m_state = state;
        return true;
    }
    const MaterialRenderState* renderState() const override { return &m_state; }
    bool setDiffuse(const std::uint8_t*) override { return true; }
    bool setSelfIllumination(const std::uint8_t*) override { return true; }
    bool setSpecular(float, float, const std::uint8_t*) override { return true; }
    void diffuse(std::uint8_t*) const override {}
    std::int32_t textureCount() const override { return 0; }
    bool texture(std::int32_t, mgTexture**) override { return false; }
    int refCount() const override { return m_refs; }
    void addRef() override { ++m_refs; }
    int release() override { return --m_refs; }
    bool setParams(const void*) override { return true; }

private:
    MaterialRenderState m_state;
    int m_refs = 0;
};

struct MeshFixture : ::testing::Test {
    void TearDown() override {
        delete mgD3DRenderer::current();
        RenderStateCache::destroyInstance();
    }
};

// A .geomVert file: 'VERS' with 'info' and 'data'.
std::vector<std::byte> geomVert(std::uint32_t version, std::uint32_t count, std::uint32_t flags,
                                const std::array<float, 6>& box, std::size_t dataBytes) {
    fmt::ChunkWriter writer;
    std::array<std::byte, 36> info{};
    std::memcpy(info.data(), &version, 4);
    std::memcpy(info.data() + 4, &count, 4);
    std::memcpy(info.data() + 8, &flags, 4);
    std::memcpy(info.data() + 12, box.data(), 24);
    writer.writeChunk(fmt::fourcc("VERS"), fmt::fourcc("info"), info);
    const std::vector<std::byte> data(dataBytes, std::byte{0x11});
    writer.writeChunk(fmt::fourcc("VERS"), fmt::fourcc("data"), data);
    return writer.finish();
}

} // namespace

// MA 0x00040380 VertexData::GetStride: the same rule as fmt's reader, for
// every combination of the ten flags.
TEST(VertexData, StrideOfEveryFlagCombination) {
    constexpr std::uint32_t kBits[10] = {0x1, 0x2, 0x4, 0x8, 0x10, 0x20, 0x1000, 0x2000, 0x4000, 0x8000};
    for (std::uint32_t mask = 0; mask < 1024; ++mask) {
        std::uint32_t flags = 0;
        for (int b = 0; b < 10; ++b)
            if ((mask & (1u << b)) != 0)
                flags |= kBits[b];
        ASSERT_EQ(static_cast<std::uint32_t>(VertexData::strideOf(flags)), fmt::vertexStride(flags)) << flags;
    }
    EXPECT_EQ(VertexData::strideOf(0x1003), 32);
    EXPECT_EQ(VertexData::strideOf(0x2003), 40);
    EXPECT_EQ(VertexData::strideOf(0x8000), 32);
}

// MA 0x00040790 VertexData::Create (once), MA 0x000402a0 / 0x000402d0 (the
// lock flag: a second lock gives nothing), MA 0x00040180 (the box of the
// pool block's zeros).
TEST(VertexData, CreateOnceAndTheLockFlag) {
    VertexData data(nullptr);
    EXPECT_FALSE(data.created());
    EXPECT_TRUE(data.create(0x1003, 4, nullptr, nullptr));
    EXPECT_TRUE(data.created());
    EXPECT_FALSE(data.create(0x2003, 8, nullptr, nullptr));
    EXPECT_EQ(data.fvf(), 0x1003u);
    EXPECT_EQ(data.count(), 4);
    EXPECT_EQ(data.stride(), 32);
    EXPECT_EQ(data.d3dFvf(), 0x112u); // XYZ | NORMAL | TEX1
    EXPECT_NE(data.lock(2), nullptr); // the pool's block
    EXPECT_TRUE(data.locked());
    EXPECT_EQ(data.lock(2), nullptr);
    EXPECT_TRUE(data.unlock());
    EXPECT_FALSE(data.unlock());
    EXPECT_TRUE(data.buildBuffer());
    EXPECT_FALSE(data.locked());
}

// MA 0x00040180 VertexData::BuildBuffer with memory (a test double's lock):
// the minimum is kept only while it is less than the vertex's value and the
// maximum only while it is greater, so a NaN on either side takes the
// vertex's value, as the original's FCOMP tests do.
TEST(VertexData, BuildBufferKeepsTheComparisonsNaNPolarity) {
    class MemoryVertexData : public VertexData {
    public:
        MemoryVertexData() : VertexData(nullptr) {}
        void* lock(std::uint32_t) override { return memory.data(); }
        bool unlock() override { return true; }
        std::vector<float> memory;
    };
    const float nan = std::numeric_limits<float>::quiet_NaN();
    MemoryVertexData data;
    ASSERT_TRUE(data.create(0x1, 3, nullptr, nullptr)); // positions only, stride 12
    data.memory = {1.0f, 2.0f, 3.0f, nan, 0.0f, 5.0f, 0.0f, nan, 4.0f};
    EXPECT_TRUE(data.buildBuffer());
    Vec3 min, max;
    data.bounds(&min, &max);
    EXPECT_EQ(min.x, 0.0f); // NaN after the second vertex, then 0
    EXPECT_TRUE(std::isnan(min.y));
    EXPECT_EQ(min.z, 3.0f);
    EXPECT_EQ(max.x, 0.0f);
    EXPECT_TRUE(std::isnan(max.y));
    EXPECT_EQ(max.z, 5.0f);
    // Ordered values: the plain box.
    data.memory = {1.0f, 2.0f, 3.0f, -1.0f, 4.0f, 0.5f, 2.0f, -2.0f, 3.0f};
    EXPECT_TRUE(data.buildBuffer());
    data.bounds(&min, &max);
    EXPECT_EQ(min, (Vec3{-1.0f, -2.0f, 0.5f}));
    EXPECT_EQ(max, (Vec3{2.0f, 4.0f, 3.0f}));
}

// MA 0x00040800 VertexData::LoadBinary: version 3, the box from 'info', the
// count and flags through Create, the data read into the pool's block.
TEST(VertexData, LoadBinaryTakesTheInfoChunk) {
    const auto file = geomVert(3, 5, 0x2003, {-1.0f, -2.0f, -3.0f, 4.0f, 5.0f, 6.0f}, 5 * 40);
    fmt::ChunkReader reader;
    ASSERT_TRUE(reader.open(file));
    VertexData data(nullptr);
    EXPECT_TRUE(data.loadBinary(reader, nullptr));
    EXPECT_EQ(data.count(), 5);
    EXPECT_EQ(data.fvf(), 0x2003u);
    EXPECT_EQ(data.stride(), 40);
    Vec3 min, max;
    EXPECT_TRUE(data.bounds(&min, &max));
    EXPECT_EQ(min, (Vec3{-1.0f, -2.0f, -3.0f}));
    EXPECT_EQ(max, (Vec3{4.0f, 5.0f, 6.0f}));
    const auto* vertices = static_cast<const std::byte*>(data.lock(1));
    ASSERT_NE(vertices, nullptr);
    for (std::size_t i = 0; i < 5 * 40; ++i)
        ASSERT_EQ(vertices[i], std::byte{0x11}) << i;
    data.unlock();
    // Another version is refused before anything is set.
    const auto old = geomVert(2, 5, 0x2003, {}, 5 * 40);
    fmt::ChunkReader reader2;
    ASSERT_TRUE(reader2.open(old));
    VertexData other(nullptr);
    EXPECT_FALSE(other.loadBinary(reader2, nullptr));
    EXPECT_FALSE(other.created());
}

// MA 0x00040500, 0x000405a0, 0x00040640: one line per vertex into the
// buffer `stride` bytes apart; a bad line stops the parse.
TEST(VertexData, TextParsers) {
    fmt::IniFile ini;
    parseInto(ini, "[points]\n1.5, 2, 3\n4, 5, 6\n[normals]\n0, 1, 0\n0, 0, 1\n[uv2]\n0.25, 0.75\n1, 0\n"
                   "[uv1]\nx\n");
    std::array<float, 16> out{};
    auto* bytes = reinterpret_cast<std::byte*>(out.data());
    EXPECT_TRUE(VertexData::parsePoints(ini, 2, bytes, 32));
    EXPECT_EQ(out[0], 1.5f);
    EXPECT_EQ(out[2], 3.0f);
    EXPECT_EQ(out[8], 4.0f);
    EXPECT_TRUE(VertexData::parseNormals(ini, 2, bytes + 12, 32));
    EXPECT_EQ(out[4], 1.0f);
    EXPECT_EQ(out[13], 1.0f);
    EXPECT_TRUE(VertexData::parseUvs(ini, 2, 2, bytes + 24, 32));
    EXPECT_EQ(out[6], 0.25f);
    EXPECT_EQ(out[7], 0.75f);
    EXPECT_EQ(out[14], 1.0f);
    EXPECT_FALSE(VertexData::parseUvs(ini, 1, 1, bytes, 32)); // "x"
    EXPECT_FALSE(VertexData::parseUvs(ini, 3, 1, bytes, 32)); // no section
    // More vertices than lines: the section ends.
    EXPECT_FALSE(VertexData::parsePoints(ini, 3, bytes, 32));
    std::uint32_t flags = 0;
    fmt::IniFile info;
    parseInto(info, "[vertex info]\nflags = FVF_POINT | FVF_UV1\n");
    info.findSection("[vertex info]");
    EXPECT_TRUE(VertexData::parseFlags(info, &flags));
    EXPECT_EQ(flags, 0x1001u);
}

// MA 0x000408e0 VertexData::Load: true whatever happens; the vertices made
// from num_verts and the flags.
TEST(VertexData, LoadTextAlwaysSucceeds) {
    const std::string text = "[vertex info]\r\nnum_verts = 3\r\nflags = FVF_POINT\r\n[points]\r\n0, 0, 0\r\n";
    const auto* begin = reinterpret_cast<const std::byte*>(text.data());
    VertexData data(nullptr);
    EXPECT_TRUE(data.loadText({begin, text.size()}, nullptr));
    EXPECT_EQ(data.count(), 3);
    EXPECT_EQ(data.stride(), 12);
    VertexData empty(nullptr);
    EXPECT_TRUE(empty.loadText({}, nullptr));
    EXPECT_FALSE(empty.created());
}

// MA 0x00040d80 IndexData::ParseFaces: count / 3 lines, each value cut to
// 16 bits.
TEST(IndexData, ParseFaces) {
    fmt::IniFile ini;
    parseInto(ini, "[faces]\n0, 1, 2\n65537, 0x10, 3\n");
    std::array<std::uint16_t, 6> out{};
    EXPECT_TRUE(IndexData::parseFaces(ini, 6, out.data()));
    EXPECT_EQ(out, (std::array<std::uint16_t, 6>{0, 1, 2, 1, 16, 3}));
    EXPECT_TRUE(IndexData::parseFaces(ini, 5, out.data())); // one line (5 / 3)
    EXPECT_FALSE(IndexData::parseFaces(ini, 9, out.data()));
    fmt::IniFile none;
    parseInto(none, "[other]\n");
    EXPECT_FALSE(IndexData::parseFaces(none, 3, out.data()));
}

// MA 0x00040bd0 IndexData::Create: without a device there is no buffer
// (the count is kept); MA 0x00040cb0 IndexData::LoadBinary.
TEST(IndexData, CreateNeedsTheDevice) {
    IndexData data(nullptr);
    EXPECT_FALSE(data.create(6, nullptr, nullptr));
    EXPECT_EQ(data.count(), 6);
    EXPECT_FALSE(data.created());
    fmt::ChunkWriter writer;
    const std::uint8_t version = 1;
    const std::uint32_t count = 3;
    const std::array<std::uint16_t, 3> indices{0, 1, 2};
    writer.writeValue(fmt::fourcc("INDX"), fmt::fourcc("vidx"), version);
    writer.writeValue(fmt::fourcc("INDX"), fmt::fourcc("nidx"), count);
    writer.writeValue(fmt::fourcc("INDX"), fmt::fourcc("data"), indices);
    const auto file = writer.finish();
    fmt::ChunkReader reader;
    ASSERT_TRUE(reader.open(file));
    IndexData loaded(nullptr);
    EXPECT_FALSE(loaded.loadBinary(reader, nullptr));
    EXPECT_EQ(loaded.count(), 3);
}

// MA 0x00039e30, 0x000398f0, 0x00039a20, 0x00039ed0: the manager's lists
// follow the objects; a count of 0 makes no vertex group; the destructor
// deletes what remains.
TEST_F(MeshFixture, TheManagerKeepsItsObjects) {
    auto* manager = new MeshManager(nullptr, nullptr);
    VertexGroup* vertices = nullptr;
    EXPECT_FALSE(manager->createVertexGroup(0x1003, 0, nullptr, &vertices));
    EXPECT_EQ(vertices, nullptr);
    EXPECT_TRUE(manager->createVertexGroup(0x1003, 4, nullptr, &vertices));
    ASSERT_NE(vertices, nullptr);
    EXPECT_EQ(vertices->refCount(), 1);
    EXPECT_EQ(manager->vertexData().size(), 1u);
    IndexList* indices = nullptr;
    EXPECT_FALSE(manager->createIndexList(6, nullptr, &indices)); // no device
    EXPECT_EQ(indices, nullptr);
    EXPECT_TRUE(manager->indexData().empty());
    mgMesh* mesh = nullptr;
    EXPECT_TRUE(manager->createMesh(MeshManager::kIndexedTriangleList, vertices, nullptr, nullptr, &mesh));
    ASSERT_NE(mesh, nullptr);
    EXPECT_EQ(mesh->refCount(), 1);
    EXPECT_EQ(vertices->refCount(), 2);
    EXPECT_EQ(mesh->vertexCount(), 4);
    EXPECT_EQ(manager->meshes().size(), 1u);
    vertices->release();
    EXPECT_EQ(manager->vertexData().size(), 1u); // the mesh holds it
    mesh->release();
    EXPECT_TRUE(manager->meshes().empty());
    EXPECT_TRUE(manager->vertexData().empty()); // released with the mesh
    // What remains is deleted with the manager, meshes first.
    manager->createMesh(MeshManager::kLines, nullptr, nullptr, nullptr, &mesh);
    manager->createVertexGroup(0x1, 1, nullptr, &vertices);
    EXPECT_EQ(manager->createResource("x", MeshManager::kIndexData) != nullptr, true);
    EXPECT_EQ(manager->indexData().size(), 1u);
    EXPECT_EQ(manager->createResource("x", 9), nullptr);
    delete manager;
}

// MA 0x00039b30 and the constructors MA 0x00041bf0, 0x00042260, 0x00042140,
// 0x00042090, 0x00041e90: the type at +0x18, slot 33.
TEST_F(MeshFixture, TheFiveMeshTypes) {
    MeshManager manager(nullptr, nullptr);
    for (std::int32_t type = 0; type < 5; ++type) {
        mgMesh* mesh = manager.createMeshOfType(type);
        ASSERT_NE(mesh, nullptr) << type;
        EXPECT_EQ(mesh->type(), type);
        EXPECT_EQ(mesh->passParams(), type == MeshManager::kPointSprites ? 3 : 0);
        EXPECT_STREQ(mesh->name(), "");
        delete mesh;
    }
    EXPECT_EQ(manager.createMeshOfType(5), nullptr);
    EXPECT_EQ(manager.createMeshOfType(-1), nullptr);
    // The point sprites' parameter (MA 0x00041e70) and shader reference.
    PointSpriteMesh sprites(nullptr);
    EXPECT_EQ(sprites.parameter(), 1.0f);
    const float value = 2.5f;
    EXPECT_TRUE(sprites.setParameter(&value));
    EXPECT_EQ(sprites.parameter(), 2.5f);
    EXPECT_NE(sprites.shader(), nullptr);
    IndexedTriangleListMesh list(nullptr);
    EXPECT_FALSE(list.setParameter(&value));
}

// MA 0x000412b0, 0x000412f0 (the ranges become the whole part), MA
// 0x00041460, 0x000414b0 (a range inside the part), the counts of each
// class (MA 0x00041c40, 0x00041c70, 0x000422b0, 0x000422d0, 0x00042190,
// 0x000421b0).
TEST_F(MeshFixture, PartsRangesAndPrimitiveCounts) {
    auto* vertices = new TestVertices(10);
    auto* indices = new TestIndices(std::vector<std::uint16_t>(12, 0));
    IndexedTriangleListMesh list(nullptr);
    list.setVertexData(vertices);
    list.setIndexData(indices);
    EXPECT_EQ(vertices->refCount(), 1);
    EXPECT_EQ(list.firstVertex(), 0);
    EXPECT_EQ(list.drawnVertexCount(), 10);
    EXPECT_EQ(list.indexCount(), 12);
    EXPECT_EQ(list.drawnIndexCount(), 12);
    EXPECT_EQ(list.primitiveCount(), 4);
    EXPECT_TRUE(list.setIndexRange(3, 9));
    EXPECT_EQ(list.firstIndex(), 3);
    EXPECT_EQ(list.drawnPrimitiveCount(), 3);
    EXPECT_FALSE(list.setIndexRange(4, 9));
    EXPECT_FALSE(list.setIndexRange(-1, 2));
    EXPECT_TRUE(list.setVertexRange(2, 8));
    EXPECT_FALSE(list.setVertexRange(3, 8));
    EXPECT_EQ(list.firstVertex(), 2);
    // A new part resets its range (setting the same one again would release
    // it before taking it, as the original does).
    auto* other = new TestIndices(std::vector<std::uint16_t>(6, 0));
    indices->addRef(); // the test's, so that the switch does not delete it
    list.setIndexData(other);
    EXPECT_EQ(list.firstIndex(), 0);
    EXPECT_EQ(list.drawnIndexCount(), 6);
    list.setIndexData(indices);
    EXPECT_EQ(list.drawnIndexCount(), 12);
    indices->release();

    IndexedTriangleStripMesh strip(nullptr);
    EXPECT_EQ(strip.primitiveCount(), 0);
    strip.setIndexData(indices);
    EXPECT_EQ(strip.primitiveCount(), 10);
    EXPECT_EQ(strip.drawnPrimitiveCount(), 10);

    LineMesh lines(nullptr);
    lines.setVertexData(vertices);
    EXPECT_EQ(lines.primitiveCount(), 0);
    EXPECT_EQ(lines.drawnPrimitiveCount(), 9); // a strip of 10 vertices
    lines.setIndexData(indices);
    EXPECT_EQ(lines.primitiveCount(), 6);
    EXPECT_EQ(lines.drawnPrimitiveCount(), 6);

    PointMesh points(nullptr);
    points.setVertexData(vertices);
    EXPECT_EQ(points.primitiveCount(), 0);
    EXPECT_EQ(vertices->refCount(), 3);
    // The getters hand out a reference (MA 0x00041360, 0x00041390).
    VertexGroup* v = nullptr;
    points.vertexData(&v);
    EXPECT_EQ(v, vertices);
    EXPECT_EQ(vertices->refCount(), 4);
    v->release();
    IndexList* i = nullptr;
    points.indexData(&i);
    EXPECT_EQ(i, nullptr);
    points.setVertexData(nullptr);
    EXPECT_EQ(vertices->refCount(), 2);
    EXPECT_EQ(points.vertexCount(), 0);
    lines.setVertexData(nullptr);
    list.setVertexData(nullptr); // the last reference: deleted
    strip.setIndexData(nullptr);
    lines.setIndexData(nullptr);
    list.setIndexData(nullptr);
}

// MA 0x00041330, 0x000413c0 (the material's references), MA 0x000411f0
// (unique: with a material, when it has a shader or the material is unique;
// otherwise the resource's flag), MA 0x000417a0 (copy), MA 0x00041260 and
// MA 0x00039ca0 (clones through the manager).
TEST_F(MeshFixture, MaterialUniquenessAndCopies) {
    MeshManager manager(nullptr, nullptr);
    TestMaterial material;
    mgMesh* mesh = nullptr;
    auto* vertices = new TestVertices(3);
    ASSERT_TRUE(manager.createMesh(MeshManager::kIndexedTriangleList, vertices, nullptr, &material, &mesh));
    EXPECT_EQ(material.refCount(), 1);
    mgMaterialBase* got = nullptr;
    mesh->material(&got);
    EXPECT_EQ(got, &material);
    EXPECT_EQ(material.refCount(), 2);
    got->release();
    mesh->setName("rock");
    EXPECT_FALSE(mesh->isUnique());
    mesh->setUnique(true);
    EXPECT_TRUE(mesh->isUnique());
    mesh->setUnique(false);
    VertexShaderRef* shader = new VertexShaderRef();
    mesh->setVertexShader(shader);
    EXPECT_EQ(shader->refCount(), 1);
    EXPECT_TRUE(mesh->isUnique()); // a material and a shader
    VertexShaderRef* gotShader = nullptr;
    EXPECT_TRUE(mesh->vertexShader(&gotShader));
    EXPECT_EQ(gotShader, shader);
    EXPECT_EQ(shader->refCount(), 2);
    gotShader->release();
    // A clone: the same type, parts and name; unique as the source is.
    mgMesh* copy = nullptr;
    ASSERT_TRUE(mesh->clone(&copy));
    ASSERT_NE(copy, nullptr);
    EXPECT_EQ(copy->type(), MeshManager::kIndexedTriangleList);
    EXPECT_STREQ(copy->name(), "rock");
    EXPECT_EQ(copy->vertices(), vertices);
    EXPECT_EQ(copy->currentMaterial(), &material);
    EXPECT_EQ(copy->shader(), shader); // VertexShaderRef's slot 6 is false: shared
    EXPECT_TRUE(copy->isUnique());
    EXPECT_EQ(copy->refCount(), 1);
    EXPECT_EQ(material.refCount(), 2);
    copy->release();
    EXPECT_EQ(material.refCount(), 1);
    // The manager's clone: nothing when the out value is the mesh already.
    mgMesh* same = mesh;
    EXPECT_TRUE(manager.clone(mesh, &same));
    EXPECT_EQ(same, mesh);
    mgMesh* other = nullptr;
    EXPECT_TRUE(manager.clone(mesh, &other));
    ASSERT_NE(other, nullptr);
    EXPECT_EQ(other->vertexCount(), 3);
    other->release();
    mesh->setVertexShader(nullptr);
    EXPECT_FALSE(mesh->isUnique()); // the material is not unique (pending: false)
    mesh->release();
    EXPECT_EQ(material.refCount(), 0);
}

// MA 0x00041c90 (a body without a Ghidra function): the FIFO's hits per
// triangle. Two triangles sharing an edge hit twice.
TEST_F(MeshFixture, VertexCacheStatistics) {
    auto* shared = new TestIndices({0, 1, 2, 2, 1, 3});
    IndexedTriangleListMesh mesh(nullptr);
    mesh.setIndexData(shared);
    float stats[2] = {-1.0f, -1.0f};
    mesh.cacheStats(stats);
    EXPECT_EQ(stats[0], 1.0f);
    EXPECT_EQ(stats[1], 0.0f);
    // The 14-byte memmove loses the fifth entry: after 0..4 the FIFO no
    // longer holds 0, so the second triangle's 0 misses (a true FIFO of 15
    // would hit: 0.5).
    auto* lost = new TestIndices({0, 1, 2, 3, 4, 0});
    mesh.setIndexData(lost);
    mesh.cacheStats(stats);
    EXPECT_EQ(stats[0], 0.0f);
    // The other classes have none (MA 0x000413f0).
    IndexedTriangleStripMesh strip(nullptr);
    strip.cacheStats(stats);
    EXPECT_EQ(stats[0], 0.0f);
    EXPECT_EQ(stats[1], 0.0f);
    mesh.setIndexData(nullptr);
}

// MA 0x0003b9f0: the FVF flags 0x1003 (the shader needs a device: none
// here); MA 0x0003baa0: a clone of the same class.
TEST_F(MeshFixture, FixedFunctionShader) {
    auto* shader = new FixedFunctionShader();
    shader->addRef();
    EXPECT_EQ(shader->fvf(), FixedFunctionShader::kFvf);
    VertexShaderRef* copy = nullptr;
    EXPECT_TRUE(shader->clone(&copy));
    ASSERT_NE(copy, nullptr);
    EXPECT_EQ(copy->fvf(), 0x1003u);
    copy->addRef();
    copy->release();
    shader->release();
    // The renderer's slot 57 gives one with a reference.
    VertexShaderRef* fixed = mgD3DRenderer::instance()->fixedFunctionShader(0);
    ASSERT_NE(fixed, nullptr);
    EXPECT_EQ(fixed->refCount(), 1);
    EXPECT_EQ(fixed->fvf(), 0x1003u);
    fixed->release();
    EXPECT_EQ(mgD3DRenderer::instance()->fixedFunctionShader(1), nullptr);
}
