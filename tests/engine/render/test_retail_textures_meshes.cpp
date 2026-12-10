// Unit E04 on the retail data (census map 4.2-4.4): every .geomVert and
// .geomFace of Mission01.mgf and Common.mgf read by VertexData::LoadBinary
// and IndexData::LoadBinary and compared with the fmt readers; every .mesh
// of Mission01 checked for indices inside its vertices; and, on a device
// (headless, the first backend that can be made), every .tif loaded by
// mgD3DTexture::LoadMGP and compared with fmt::readPic, the index data
// made into index buffers, the texture manager's Find (through the .mgp/.tif
// swap), CreateTexture and CreateRenderTarget, and vertex data bound as
// stream 0 from the vertex buffer pool. Skips without OPENMA_GAME_DATA (and
// the device part without a backend).
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/render/IndexData.h"
#include "engine/render/MeshManager.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/TextureManager.h"
#include "engine/render/VertexBufferPool.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgD3DTexture.h"
#include "fmt/ChunkIO.h"
#include "fmt/Geometry.h"
#include "fmt/Mesh.h"
#include "fmt/PicImage.h"
#include "platform/Platform.h"
#include "render/Renderer.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/MgfArchive.h"
#include "vfs/Path.h"
#include "xgfx/Device.h"
#include "xgfx/XboxD3D.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

// The members of Mission01.mgf and Common.mgf by lower-cased path without
// the leading separator (the level's own first).
struct Members {
    struct Entry {
        std::shared_ptr<const vfs::MgfArchive> archive;
        std::size_t index = 0;
        std::string path;
        bool own = false;
    };
    std::map<std::string, Entry> byKey;

    static std::string key(std::string_view path) {
        std::string k = str::lower(path);
        std::ranges::replace(k, '/', '\\');
        while (!k.empty() && k.front() == '\\')
            k.erase(k.begin());
        return k;
    }
    void add(const std::shared_ptr<const vfs::MgfArchive>& archive, bool own) {
        for (std::size_t i = 0; i < archive->entries().size(); ++i) {
            const std::string path = archive->entryPath(i);
            byKey.emplace(key(path), Entry{archive, i, path, own});
        }
    }
    std::optional<std::vector<std::byte>> read(std::string_view path) const {
        const auto it = byKey.find(key(path));
        if (it == byKey.end())
            return std::nullopt;
        const auto file = it->second.archive->openEntry(it->second.archive->entries()[it->second.index]);
        if (!file)
            return std::nullopt;
        return file->readAll();
    }
    std::vector<std::string> withExtension(std::string_view extension, bool ownOnly = false) const {
        std::vector<std::string> paths;
        for (const auto& [k, e] : byKey)
            if (str::iendsWith(k, extension) && (!ownOnly || e.own))
                paths.push_back(e.path);
        return paths;
    }
};

Members missionMembers() {
    Members m;
    const auto own = test::gameArchive("Mission01.mgf");
    const auto common = test::gameArchive("Common.mgf");
    EXPECT_TRUE(own && common);
    if (own)
        m.add(own, true);
    if (common)
        m.add(common, false);
    return m;
}

// The vertex data VertexData::LoadBinary makes of a file, with the bytes of
// its pool block.
struct LoadedVertices {
    std::int32_t count = 0;
    std::uint32_t flags = 0;
    std::int32_t stride = 0;
    Vec3 min, max;
    std::vector<std::byte> bytes;
};

std::optional<LoadedVertices> loadVertices(std::span<const std::byte> bytes) {
    fmt::ChunkReader reader;
    if (!reader.open(bytes))
        return std::nullopt;
    VertexData data(nullptr);
    data.loadBinary(reader, nullptr);
    if (!data.created())
        return std::nullopt;
    LoadedVertices v;
    v.count = data.count();
    v.flags = data.fvf();
    v.stride = data.stride();
    data.bounds(&v.min, &v.max);
    if (const auto* memory = static_cast<const std::byte*>(data.lock(1)))
        v.bytes.assign(memory,
                       memory + static_cast<std::size_t>(v.count) * static_cast<std::size_t>(v.stride));
    data.unlock();
    return v;
}

// The game's files through the file layer, with Mission01.mgf and
// Common.mgf as packages.
std::unique_ptr<vfs::FileManager> missionFiles() {
    const vfs::GameSource* source = test::gameSource();
    if (!source || !source->files)
        return nullptr;
    auto files = std::make_unique<vfs::FileManager>();
    files->mapDrive('D', source->files);
    if (!files->addPackage("D:\\Common.mgf") || !files->addPackage("D:\\Mission01.mgf"))
        return nullptr;
    return files;
}

// A .mesh's part, named relative to the .mesh's folder (Path::PushDir).
std::string partPath(const std::string& meshPath, const std::string& name) {
    const auto split = vfs::path::split(meshPath);
    std::string dir = split ? split->dir : std::string();
    if (dir.empty() || dir.front() != '\\')
        dir.insert(dir.begin(), '\\');
    return vfs::path::makeAbsolute(name, dir);
}

} // namespace

// MA 0x00040800 VertexData::LoadBinary and MA 0x00040cb0 IndexData::LoadBinary
// on every distinct file: the count, flags, stride and box of fmt's reader;
// the box is the positions' (census 4.3).
TEST(RetailTexturesMeshes, GeometryFilesLoad) {
    MA_REQUIRE_GAME_DATA();
    const Members members = missionMembers();
    const std::vector<std::string> vertexFiles = members.withExtension(".geomvert");
    ASSERT_GT(vertexFiles.size(), 1000u);
    for (const std::string& path : vertexFiles) {
        const auto bytes = members.read(path);
        ASSERT_TRUE(bytes) << path;
        const auto ref = fmt::readGeomVert(*bytes);
        ASSERT_TRUE(ref) << path;
        const auto loaded = loadVertices(*bytes);
        ASSERT_TRUE(loaded) << path;
        EXPECT_EQ(static_cast<std::uint32_t>(loaded->count), ref->count) << path;
        EXPECT_EQ(loaded->flags, ref->flags) << path;
        EXPECT_EQ(static_cast<std::uint32_t>(loaded->stride), ref->stride) << path;
        EXPECT_EQ(loaded->min, (Vec3{ref->boundsMin[0], ref->boundsMin[1], ref->boundsMin[2]})) << path;
        EXPECT_EQ(loaded->max, (Vec3{ref->boundsMax[0], ref->boundsMax[1], ref->boundsMax[2]})) << path;
        EXPECT_TRUE(loaded->bytes == ref->bytes) << path << ": the vertices in the pool's block";
        // The box BuildBuffer would make of the positions is the file's.
        Vec3 low{std::numeric_limits<float>::max(), std::numeric_limits<float>::max(),
                 std::numeric_limits<float>::max()};
        Vec3 high = low * -1.0f;
        const int position = ref->layout().position;
        for (std::uint32_t i = 0; i < ref->count && position >= 0; ++i) {
            const Vec3 p{ref->floatAt(i, position), ref->floatAt(i, position + 4),
                         ref->floatAt(i, position + 8)};
            low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
            high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
        }
        if (ref->count > 0) {
            EXPECT_EQ(loaded->min, low) << path;
            EXPECT_EQ(loaded->max, high) << path;
        }
    }
    const std::vector<std::string> faceFiles = members.withExtension(".geomface");
    ASSERT_GT(faceFiles.size(), 1000u);
    for (const std::string& path : faceFiles) {
        const auto bytes = members.read(path);
        ASSERT_TRUE(bytes) << path;
        const auto ref = fmt::readGeomFace(*bytes);
        ASSERT_TRUE(ref) << path;
        fmt::ChunkReader reader;
        ASSERT_TRUE(reader.open(*bytes)) << path;
        IndexData data(nullptr);
        data.loadBinary(reader, nullptr); // no device: no buffer, the count kept
        EXPECT_EQ(static_cast<std::uint32_t>(data.count()), ref->count) << path;
        EXPECT_EQ(data.count() % 3, 0) << path; // every mesh is a triangle list
    }
}

// MA 0x00041880 mgMesh::ParseIni's parts (census 4.4): each .mesh of
// Mission01 whose parts are there has its indices inside its vertices.
TEST(RetailTexturesMeshes, MeshIndicesStayInsideTheirVertices) {
    MA_REQUIRE_GAME_DATA();
    const Members members = missionMembers();
    std::size_t checked = 0;
    for (const std::string& path : members.withExtension(".mesh", true)) {
        const auto bytes = members.read(path);
        ASSERT_TRUE(bytes) << path;
        const auto desc = fmt::readMesh(*bytes);
        if (!desc)
            continue;
        const auto vertexBytes = members.read(partPath(path, desc->vertices));
        const auto faceBytes = members.read(partPath(path, desc->faces));
        if (!vertexBytes || !faceBytes)
            continue; // shadow meshes of other skins (census 5.3)
        const auto vertices = loadVertices(*vertexBytes);
        const auto faces = fmt::readGeomFace(*faceBytes);
        ASSERT_TRUE(vertices && faces) << path;
        const auto maxIndex = std::ranges::max_element(faces->indices);
        if (maxIndex != faces->indices.end()) {
            EXPECT_LT(static_cast<std::int32_t>(*maxIndex), vertices->count) << path;
        }
        ++checked;
    }
    EXPECT_GT(checked, 1000u);
}

// MA 0x0003ea70 mgD3DTexture::LoadMGP on a device, MA 0x00040bd0 and 0x00040cb0
// with one: every .tif's size, levels and format index as the PIC says,
// linear for the formats 6-11, its data size the levels' and the
// compression class of its format; the index data in a buffer.
TEST(RetailTexturesMeshes, TexturesAndIndexBuffersOnADevice) {
    MA_REQUIRE_GAME_DATA();
    std::optional<render::Renderer> rhi;
    for (const render::Backend backend : {render::Backend::OpenGL, render::Backend::Vulkan}) {
        render::RendererConfig config;
        config.settings.backend = backend;
        config.settings.windowMode = platform::WindowMode::Windowed;
        config.settings.windowWidth = 320;
        config.settings.windowHeight = 240;
        config.settings.msaa = 1;
        config.settings.renderScale = 1.0f;
        config.settings.vsync = render::VsyncMode::Off;
        config.hiddenWindow = true;
        std::string error;
        rhi = render::createRenderer(config, &error);
        if (rhi)
            break;
    }
    if (!rhi)
        GTEST_SKIP() << "no backend";
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    ASSERT_TRUE(renderer->init({0, rhi->device.get()}, DisplaySettings{}));
    ASSERT_NE(renderer->textureManager(), nullptr);
    ASSERT_NE(renderer->meshManager(), nullptr);
    const Members members = missionMembers();
    const std::vector<std::string> textures = members.withExtension(".tif");
    ASSERT_GT(textures.size(), 1000u);
    for (const std::string& path : textures) {
        const auto bytes = members.read(path);
        ASSERT_TRUE(bytes) << path;
        const auto pic = fmt::readPic(*bytes, fmt::pic::kContiguous);
        ASSERT_TRUE(pic) << path;
        auto* texture = new mgD3DTexture(renderer->device(), renderer->textureManager());
        texture->addRef();
        ASSERT_TRUE(texture->loadMgp(*bytes, path.c_str())) << path;
        EXPECT_EQ(static_cast<std::uint32_t>(texture->width()), pic->width) << path;
        EXPECT_EQ(static_cast<std::uint32_t>(texture->height()), pic->height) << path;
        EXPECT_EQ(static_cast<std::uint32_t>(texture->levels()), pic->levels) << path;
        EXPECT_EQ(texture->levelCount(), texture->levels()) << path;
        const std::uint32_t d3d = fmt::picD3DFormat(pic->flags);
        const auto index = static_cast<std::int32_t>(fmt::engineTextureFormat(d3d));
        EXPECT_EQ(texture->format(), index) << path;
        EXPECT_EQ(texture->isLinear(), index > 5 && index < 12) << path;
        std::int32_t width = 0, height = 0;
        ASSERT_TRUE(texture->getSize(&width, &height));
        EXPECT_EQ(width, texture->width());
        std::size_t expected = 0;
        for (const fmt::PicLevel& level : fmt::picLevels(*pic))
            expected += level.size;
        if (pic->isDxt() || pic->isSwizzled()) { // linear rows: the pitch of either may differ
            EXPECT_EQ(static_cast<std::size_t>(texture->dataSize()), expected) << path;
        }
        texture->computeCompressionClass();
        std::int32_t compression = 0;
        if (d3d == xgfx::D3DFMT_DXT1 || d3d == xgfx::D3DFMT_A1R5G5B5)
            compression = 1;
        else if (d3d == xgfx::D3DFMT_DXT3 || d3d == xgfx::D3DFMT_A4R4G4B4)
            compression = 4;
        else if (d3d == xgfx::D3DFMT_DXT5 || d3d == xgfx::D3DFMT_A8R8G8B8)
            compression = 8;
        EXPECT_EQ(texture->compressionClass(), compression) << path;
        texture->release();
    }
    EXPECT_TRUE(renderer->textureManager()->textures().empty());
    // The index data of every .geomFace, in index buffers (the renderer's
    // full-screen quad has one already).
    const std::size_t lists = renderer->meshManager()->indexData().size();
    for (const std::string& path : members.withExtension(".geomface", true)) {
        const auto bytes = members.read(path);
        ASSERT_TRUE(bytes) << path;
        const auto ref = fmt::readGeomFace(*bytes);
        fmt::ChunkReader reader;
        ASSERT_TRUE(ref && reader.open(*bytes)) << path;
        auto* data = new IndexData(renderer->meshManager());
        data->addRef();
        ASSERT_TRUE(data->loadBinary(reader, renderer->device())) << path;
        ASSERT_NE(data->indices(), nullptr);
        EXPECT_TRUE(std::equal(ref->indices.begin(), ref->indices.end(), data->indices())) << path;
        data->release();
    }
    EXPECT_EQ(renderer->meshManager()->indexData().size(), lists);

    // MA 0x0003b0e0 TextureManager::Find (renderer slot 16): a .mgp that is
    // not there found as its .tif, the same content shared.
    const auto files = missionFiles();
    ASSERT_NE(files, nullptr);
    renderer->setFileManager(files.get());
    TextureManager* manager = renderer->textureManager();
    std::string tif;
    for (const std::string& path : members.withExtension(".tif", true))
        if (str::iendsWith(path, ".tif")) {
            tif = path;
            break;
        }
    ASSERT_FALSE(tif.empty());
    const std::string mgp = tif.substr(0, tif.size() - 4) + ".MGP";
    mgTexture* found = nullptr;
    ASSERT_TRUE(renderer->findTexture(mgp.c_str(), &found)) << mgp;
    mgTexture* again = nullptr;
    ASSERT_TRUE(renderer->findTexture(tif.c_str(), &again)) << tif;
    EXPECT_EQ(found, again);
    EXPECT_EQ(found->refCount(), 2);
    EXPECT_EQ(manager->textures().size(), 1u);
    mgTexture* missing = nullptr;
    EXPECT_FALSE(renderer->findTexture("\\no\\such.tif", &missing));
    EXPECT_FALSE(renderer->findTexture("\\no\\such.dds", &missing));
    EXPECT_EQ(missing, nullptr);
    EXPECT_TRUE(renderer->findTexture("", &missing)); // `out` left alone
    EXPECT_EQ(missing, nullptr);
    found->release();
    again->release();
    EXPECT_TRUE(manager->textures().empty());

    // MA 0x0003b300, 0x0003b3b0, 0x0003b240 and 0x0003b210.
    mgTexture* made = nullptr;
    ASSERT_TRUE(manager->createTexture(64, 48, 3, 6, 0, &made)); // LIN_A8R8G8B8
    auto* texture = static_cast<mgD3DTexture*>(made);
    EXPECT_EQ(texture->levels(), 1); // a side not a power of two: one level
    EXPECT_TRUE(texture->isLinear());
    EXPECT_EQ(texture->refCount(), 1);
    EXPECT_EQ(manager->memoryUsed(), 0x20 + texture->dataSize());
    mgTexture* target = nullptr;
    ASSERT_TRUE(manager->createRenderTarget(32, 32, false, &target));
    EXPECT_EQ(target->format(), 1); // X8R8G8B8: the default display settings' 32-bit colour
    EXPECT_FALSE(target->isLinear());
    EXPECT_EQ(static_cast<mgD3DTexture*>(target)->usageIndex(), 1);
    mgTexture* linear = renderer->createRenderTargetTexture(16, 16, true); // slot 61
    ASSERT_NE(linear, nullptr);
    EXPECT_EQ(linear->format(), 7); // LIN_X8R8G8B8
    EXPECT_TRUE(linear->isLinear());
    EXPECT_EQ(manager->memoryUsed(), 0x60 + texture->dataSize() + target->dataSize() + linear->dataSize());
    EXPECT_TRUE(manager->beforeReset());
    made->release();
    target->release();
    linear->release();
    EXPECT_TRUE(manager->textures().empty());

    // MA 0x00040790 and 0x000404a0 with the vertex buffer pool: xgfx's copy
    // of the block bound as stream 0; MA 0x00046680: the dummy buffer bound
    // instead when the vertex data goes.
    {
        const float positions[9] = {0.0f, 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f};
        auto* vertices = new VertexData(renderer->meshManager());
        vertices->addRef();
        ASSERT_TRUE(vertices->create(0x1, 3, positions, renderer->device()));
        ASSERT_TRUE(vertices->setStream(renderer->device()));
        std::uint32_t stride = 0;
        const xgfx::VertexBuffer* bound = renderer->device()->GetStreamSource(0, &stride);
        ASSERT_NE(bound, nullptr);
        EXPECT_EQ(stride, 12u);
        ASSERT_EQ(bound->size(), sizeof(positions));
        EXPECT_EQ(std::memcmp(bound->data(), positions, sizeof(positions)), 0);
        vertices->release();
        EXPECT_EQ(renderer->device()->GetStreamSource(0, &stride), VertexBufferPool::instance().dummy());
        EXPECT_NE(VertexBufferPool::instance().dummy(), nullptr);
        EXPECT_EQ(stride, VertexBufferPool::kDummyStride);
    }
    renderer->setFileManager(nullptr);
    delete renderer;
    EXPECT_EQ(VertexBufferPool::instance().dummy(), nullptr); // let go of with the device
    RenderStateCache::destroyInstance();
}
