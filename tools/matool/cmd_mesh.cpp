// matool mesh: describe a mesh (.mesh) and the geometry it names, or a
// .geomVert / .geomFace file on its own.
#include "Command.h"
#include "GameFiles.h"
#include "core/File.h"
#include "core/StringUtil.h"
#include "fmt/ChunkIO.h"
#include "fmt/EnginePath.h"
#include "fmt/Geometry.h"
#include "fmt/Mesh.h"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::tool {
namespace {

void describeVertices(const fmt::VertexData& v, std::uint32_t show) {
    const fmt::VertexLayout layout = v.layout();
    std::println("  vertices     {} x {} bytes, {} (D3DFVF {:#x})", v.count, v.stride,
                 fmt::fvfFlagsName(v.flags), fmt::d3dFvf(v.flags));
    std::println("  bounds       ({}, {}, {}) .. ({}, {}, {})", v.boundsMin[0], v.boundsMin[1],
                 v.boundsMin[2], v.boundsMax[0], v.boundsMax[1], v.boundsMax[2]);
    for (std::uint32_t i = 0; i < std::min(show, v.count); ++i) {
        std::string line = std::format("    {:5}", i);
        if (layout.position >= 0)
            line += std::format("  p {:.6f} {:.6f} {:.6f}", v.floatAt(i, layout.position),
                                v.floatAt(i, layout.position + 4), v.floatAt(i, layout.position + 8));
        if (layout.normal >= 0)
            line += std::format("  n {:.4f} {:.4f} {:.4f}", v.floatAt(i, layout.normal),
                                v.floatAt(i, layout.normal + 4), v.floatAt(i, layout.normal + 8));
        for (int s = 0; s < layout.uvSets; ++s) {
            const int at = layout.uv[static_cast<std::size_t>(s)];
            line += std::format("  uv{} {:.4f} {:.4f}", s, v.floatAt(i, at), v.floatAt(i, at + 4));
        }
        std::println("{}", line);
    }
}

void describeIndices(const fmt::IndexData& d) {
    int maxIndex = -1;
    for (const auto i : d.indices)
        maxIndex = std::max(maxIndex, static_cast<int>(i));
    std::println("  indices      {} ({} triangles), largest {}", d.count, d.count / 3, maxIndex);
}

int cmdMesh(std::span<char* const> args) {
    GameFiles files;
    std::vector<std::string> rest;
    std::uint32_t show = 0;
    if (!parseGameFileOptions(args, files, rest)) {
        std::println(stderr, "matool mesh: --root and --also need a folder");
        return 2;
    }
    std::vector<std::string> positional;
    for (std::size_t i = 0; i < rest.size(); ++i) {
        if (rest[i] == "--vertices" && i + 1 < rest.size()) {
            std::from_chars(rest[i + 1].data(), rest[i + 1].data() + rest[i + 1].size(), show);
            ++i;
        } else {
            positional.push_back(rest[i]);
        }
    }
    if (positional.size() != 1) {
        std::println(stderr, "usage: matool mesh <file.mesh|.geomVert|.geomFace> [--vertices N] [--root dir] "
                             "[--also dir]...");
        return 2;
    }
    const std::string& path = positional[0];
    const auto file = OsFile::open(str::toPath(path));
    if (!file) {
        std::println(stderr, "{}: cannot open", path);
        return 1;
    }
    const auto bytes = file->readAll();
    std::string error;
    if (fmt::isChunkFile(bytes)) {
        fmt::ChunkReader reader;
        if (reader.open(bytes) && reader.openChunk(fmt::fourcc("VERS"))) {
            const auto v = fmt::readGeomVert(bytes, &error);
            if (!v) {
                std::println(stderr, "{}: {}", path, error);
                return 1;
            }
            std::println("{}: vertex data, version {}", path, v->version);
            describeVertices(*v, show);
            return 0;
        }
        const auto d = fmt::readGeomFace(bytes, &error);
        if (!d) {
            std::println(stderr, "{}: {}", path, error);
            return 1;
        }
        std::println("{}: index data, version {}", path, d->version);
        describeIndices(*d);
        return 0;
    }
    const auto mesh = fmt::readMesh(bytes, &error);
    if (!mesh) {
        std::println(stderr, "{}: {}", path, error);
        return 1;
    }
    std::println("{}: mesh{}", path, mesh->name ? std::format(" \"{}\"", *mesh->name) : "");
    std::println("  vertices     {}", mesh->vertices);
    std::println("  faces        {}", mesh->faces);
    std::println("  material     {}", mesh->material);
    if (mesh->shader)
        std::println("  shader       {}", *mesh->shader);
    // The geometry, relative to the mesh's folder.
    const std::string dir = fmt::directoryOf(files.enginePath(path));
    if (const auto vb = files.read(fmt::joinPath(dir, mesh->vertices))) {
        if (const auto v = fmt::readGeomVert(*vb, &error))
            describeVertices(*v, show);
        else
            std::println("  vertices: {}", error);
    } else {
        std::println("  vertices: not found");
    }
    if (const auto ib = files.read(fmt::joinPath(dir, mesh->faces))) {
        if (const auto d = fmt::readGeomFace(*ib, &error))
            describeIndices(*d);
        else
            std::println("  faces: {}", error);
    } else {
        std::println("  faces: not found");
    }
    return 0;
}

const Registrar reg({"mesh", "<file.mesh|.geomVert|.geomFace> [--vertices N] [--root dir] [--also dir]...",
                     "describe a mesh and its vertex and index data", &cmdMesh});

} // namespace
} // namespace ma::tool
