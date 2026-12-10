// Unit E04 on the retail data (census map 4.2-4.4): every .geomVert and
// .geomFace of Mission01.mgf and Common.mgf read by VertexData::LoadBinary
// and IndexData::LoadBinary and compared with the fmt readers; every .mesh
// of Mission01 checked for indices inside its vertices; and, on a device
// (headless, the first backend that can be made), every .tif loaded by
// mgD3DTexture::LoadMGP and compared with fmt::readPic, and the index data
// made into index buffers. The vertex buffer pool (unit E05) is pending, so
// the vertex data keeps its info but not its vertices. Skips without
// OPENMA_GAME_DATA (and the device part without a backend).
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/render/IndexData.h"
#include "engine/render/MeshManager.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/TextureManager.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgD3DTexture.h"
#include "fmt/ChunkIO.h"
#include "fmt/Geometry.h"
#include "fmt/Mesh.h"
#include "fmt/PicImage.h"
#include "platform/Platform.h"
#include "render/Renderer.h"
#include "vfs/MgfArchive.h"
#include "vfs/Path.h"
#include "xgfx/Device.h"
#include "xgfx/XboxD3D.h"

#include <gtest/gtest.h>

#include <algorithm>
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

// The vertex data VertexData::LoadBinary makes of a file (its vertices left
// out: the pool is pending).
struct LoadedVertices {
    std::int32_t count = 0;
    std::uint32_t flags = 0;
    std::int32_t stride = 0;
    Vec3 min, max;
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
    return v;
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
    delete renderer;
    RenderStateCache::destroyInstance();
}
