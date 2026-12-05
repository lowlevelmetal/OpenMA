// matool obj: export the meshes of a scene node tree (.node, with its child
// files) to a Wavefront OBJ file and its .mtl, for looking at models in other
// tools. The node transforms are composed the way SceneNode builds world
// matrices (MA 0x4c9d0: rotation rows scaled, translation = position, world
// = local x parent world, row vectors; MA 0x1f8230 Matrix4::FromAxisAngle);
// the result is converted from the game's left-handed space to OBJ's
// right-handed one by negating Z, which also reverses the triangles' winding.
// Of a LOD switch only the first (nearest) child is exported unless
// --all-lods is given. Textures are named in the .mtl as the materials write
// them (PIC files: convert them with matool tex).
#include "Command.h"
#include "GameFiles.h"
#include "core/File.h"
#include "core/StringUtil.h"
#include "fmt/EnginePath.h"
#include "fmt/Geometry.h"
#include "fmt/Material.h"
#include "fmt/Mesh.h"
#include "fmt/SceneFile.h"

#include <array>
#include <cmath>
#include <format>
#include <map>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::tool {
namespace {

using Matrix = std::array<float, 16>; // row-major, row vectors, translation in row 3

Matrix identity() {
    return {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
}

Matrix multiply(const Matrix& a, const Matrix& b) {
    Matrix r{};
    for (int i = 0; i < 4; ++i)
        for (int j = 0; j < 4; ++j) {
            float s = 0.0f;
            for (int k = 0; k < 4; ++k)
                s += a[static_cast<std::size_t>(i * 4 + k)] * b[static_cast<std::size_t>(k * 4 + j)];
            r[static_cast<std::size_t>(i * 4 + j)] = s;
        }
    return r;
}

// The node's local matrix, after MA 0x1f8230 (rotation by -angle in the
// formula's convention, axis normalised) and the scaling of MA 0x4c9d0.
Matrix localMatrix(const fmt::NodeTransform& t) {
    Matrix m = identity();
    if (t.hasRotation()) {
        float x = t.rotAxis[0], y = t.rotAxis[1], z = t.rotAxis[2];
        const float len = std::sqrt(x * x + y * y + z * z);
        if (len > 0.0f) {
            x /= len;
            y /= len;
            z /= len;
        }
        const float s = std::sin(-t.rotAngle);
        const float c = std::cos(-t.rotAngle);
        const float k = 1.0f - c;
        m = {x * x * k + c,
             y * x * k - z * s,
             z * x * k + y * s,
             0,
             z * s + y * x * k,
             y * y * k + c,
             z * y * k - x * s,
             0,
             z * x * k - y * s,
             x * s + z * y * k,
             z * z * k + c,
             0,
             0,
             0,
             0,
             1};
    }
    for (int r = 0; r < 3; ++r)
        for (int col = 0; col < 3; ++col)
            m[static_cast<std::size_t>(r * 4 + col)] *= t.scale[static_cast<std::size_t>(r)];
    m[12] = t.position[0];
    m[13] = t.position[1];
    m[14] = t.position[2];
    return m;
}

struct Exporter {
    const GameFiles& files;
    bool allLods = false;
    std::string out;
    std::map<std::string, std::string> materials; // engine path -> mtl block
    std::uint32_t vertexBase = 1;
    std::uint32_t normalBase = 1;
    std::uint32_t uvBase = 1;
    int meshes = 0;
    int missing = 0;

    std::string materialName(const std::string& path) {
        std::string name = path;
        for (char& c : name)
            if (c == '\\' || c == '/' || c == ' ')
                c = '_';
        if (!materials.contains(path)) {
            std::string block = std::format("newmtl {}\n", name);
            std::string error;
            if (const auto bytes = files.read(path)) {
                if (const auto m = fmt::readMaterial(*bytes, &error)) {
                    block += std::format("Kd {:.6f} {:.6f} {:.6f}\n", m->baseDiffuse[0], m->baseDiffuse[1],
                                         m->baseDiffuse[2]);
                    if (m->state.blend() == 2)
                        block += std::format("d {:.6f}\n", m->state.opacity);
                    if (!m->base.empty()) {
                        std::string tex = fmt::joinPath(fmt::directoryOf(path), m->base);
                        for (char& c : tex)
                            if (c == '\\')
                                c = '/';
                        block += std::format("map_Kd {}\n", tex);
                    }
                }
            }
            materials.emplace(path, block);
        }
        return name;
    }

    void exportMesh(const fmt::NodeDesc& node, const std::string& meshPath, const Matrix& world) {
        std::string error;
        const auto meshBytes = files.read(meshPath);
        const auto mesh = meshBytes ? fmt::readMesh(*meshBytes, &error) : std::nullopt;
        if (!mesh) {
            std::println(stderr, "  {}: {}", meshPath, meshBytes ? error : "not found");
            ++missing;
            return;
        }
        const std::string dir = fmt::directoryOf(meshPath);
        const auto vb = files.read(fmt::joinPath(dir, mesh->vertices));
        const auto ib = files.read(fmt::joinPath(dir, mesh->faces));
        const auto v = vb ? fmt::readGeomVert(*vb, &error) : std::nullopt;
        const auto d = ib ? fmt::readGeomFace(*ib, &error) : std::nullopt;
        if (!v || !d) {
            std::println(stderr, "  {}: geometry {}", meshPath, (vb && ib) ? error : "not found");
            ++missing;
            return;
        }
        const fmt::VertexLayout layout = v->layout();
        out += std::format("o {}_{}\n", node.name, meshes);
        out += std::format("usemtl {}\n", materialName(fmt::joinPath(dir, mesh->material)));
        for (std::uint32_t i = 0; i < v->count; ++i) {
            const float x = v->floatAt(i, layout.position), y = v->floatAt(i, layout.position + 4),
                        z = v->floatAt(i, layout.position + 8);
            const float wx = x * world[0] + y * world[4] + z * world[8] + world[12];
            const float wy = x * world[1] + y * world[5] + z * world[9] + world[13];
            const float wz = x * world[2] + y * world[6] + z * world[10] + world[14];
            out += std::format("v {:.6f} {:.6f} {:.6f}\n", wx, wy, -wz);
        }
        if (layout.normal >= 0) {
            for (std::uint32_t i = 0; i < v->count; ++i) {
                const float x = v->floatAt(i, layout.normal), y = v->floatAt(i, layout.normal + 4),
                            z = v->floatAt(i, layout.normal + 8);
                float nx = x * world[0] + y * world[4] + z * world[8];
                float ny = x * world[1] + y * world[5] + z * world[9];
                float nz = x * world[2] + y * world[6] + z * world[10];
                const float len = std::sqrt(nx * nx + ny * ny + nz * nz);
                if (len > 0.0f) {
                    nx /= len;
                    ny /= len;
                    nz /= len;
                }
                out += std::format("vn {:.5f} {:.5f} {:.5f}\n", nx, ny, -nz);
            }
        }
        if (layout.uvSets > 0) {
            for (std::uint32_t i = 0; i < v->count; ++i)
                out += std::format("vt {:.6f} {:.6f}\n", v->floatAt(i, layout.uv[0]),
                                   1.0f - v->floatAt(i, layout.uv[0] + 4));
        }
        const auto ref = [&](std::uint16_t index) {
            const std::uint32_t vi = vertexBase + index;
            if (layout.normal >= 0 && layout.uvSets > 0)
                return std::format("{}/{}/{}", vi, uvBase + index, normalBase + index);
            if (layout.normal >= 0)
                return std::format("{}//{}", vi, normalBase + index);
            if (layout.uvSets > 0)
                return std::format("{}/{}", vi, uvBase + index);
            return std::format("{}", vi);
        };
        for (std::size_t t = 0; t + 2 < d->indices.size(); t += 3)
            out += std::format("f {} {} {}\n", ref(d->indices[t]), ref(d->indices[t + 2]),
                               ref(d->indices[t + 1]));
        vertexBase += v->count;
        if (layout.normal >= 0)
            normalBase += v->count;
        if (layout.uvSets > 0)
            uvBase += v->count;
        ++meshes;
    }

    void walk(const fmt::NodeDesc& node, const Matrix& parent, bool hasParent) {
        const Matrix local = localMatrix(node.transform);
        const Matrix world = hasParent ? multiply(local, parent) : local;
        const std::string dir = fmt::directoryOf(node.sourceFile);
        for (const auto& mesh : node.meshes)
            exportMesh(node, fmt::joinPath(dir, mesh), world);
        for (std::size_t i = 0; i < node.children.size(); ++i) {
            if (node.type == fmt::NodeType::SwitchLod && !allLods && i > 0)
                break;
            walk(node.children[i], world, true);
        }
    }
};

int cmdObj(std::span<char* const> args) {
    GameFiles files;
    std::vector<std::string> rest;
    if (!parseGameFileOptions(args, files, rest)) {
        std::println(stderr, "matool obj: --root and --also need a folder");
        return 2;
    }
    bool allLods = false;
    std::vector<std::string> positional;
    for (const auto& a : rest) {
        if (a == "--all-lods")
            allLods = true;
        else
            positional.push_back(a);
    }
    if (positional.size() != 2) {
        std::println(stderr,
                     "usage: matool obj <file.node> <out.obj> [--all-lods] [--root dir] [--also dir]...");
        return 2;
    }
    std::string error;
    const auto root = fmt::loadNodeTree(files.enginePath(positional[0]), files.nodeSource(), &error);
    if (!root) {
        std::println(stderr, "{}: {}", positional[0], error);
        return 1;
    }
    Exporter exporter{files, allLods};
    const std::filesystem::path objPath = str::toPath(positional[1]);
    std::filesystem::path mtlPath = objPath;
    mtlPath.replace_extension(".mtl");
    exporter.out =
        std::format("# {} (matool obj)\nmtllib {}\n", positional[0], str::fromPath(mtlPath.filename()));
    exporter.walk(*root, identity(), false);
    std::string mtl;
    for (const auto& [path, block] : exporter.materials)
        mtl += block + "\n";
    if (!file::writeAtomic(objPath, exporter.out) || !file::writeAtomic(mtlPath, mtl)) {
        std::println(stderr, "{}: cannot write", positional[1]);
        return 1;
    }
    std::println("{}: {} meshes, {} vertices, {} materials{}", positional[1], exporter.meshes,
                 exporter.vertexBase - 1, exporter.materials.size(),
                 exporter.missing ? std::format(" ({} meshes not found)", exporter.missing) : "");
    return 0;
}

const Registrar reg({"obj", "<file.node> <out.obj> [--all-lods] [--root dir] [--also dir]...",
                     "export a node tree's meshes as Wavefront OBJ", &cmdObj});

} // namespace
} // namespace ma::tool
