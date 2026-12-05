// matool node: describe a scene node file (.node) and its bounding volumes
// (.bv), one file or, with --tree, the whole tree its child files make.
#include "Command.h"
#include "GameFiles.h"
#include "core/File.h"
#include "core/StringUtil.h"
#include "fmt/EnginePath.h"
#include "fmt/SceneFile.h"

#include <format>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::tool {
namespace {

std::string vec(const std::array<float, 3>& v) {
    return std::format("{}, {}, {}", v[0], v[1], v[2]);
}

std::string rgb(const fmt::Rgb8& c) {
    return std::format("{}, {}, {}", c.r, c.g, c.b);
}

void printNode(const fmt::NodeDesc& n, int depth) {
    const std::string pad(static_cast<std::size_t>(depth) * 2, ' ');
    if (n.pending) {
        std::println("{}- child file {}", pad, n.childFile);
        return;
    }
    std::println("{}- {} {}{}{}", pad, fmt::nodeTypeName(n.type), n.section,
                 n.childFile.empty() ? "" : std::format("  (from {})", n.childFile),
                 n.typeKey.empty() ? "  (no type key)" : "");
    const auto& t = n.transform;
    std::println("{}    position {}  scale {}", pad, vec(t.position), vec(t.scale));
    if (t.hasRotation())
        std::println("{}    rotation {} rad about {}", pad, t.rotAngle, vec(t.rotAxis));
    for (const auto& mesh : n.meshes)
        std::println("{}    mesh {}", pad, mesh);
    if (n.shadowMesh)
        std::println("{}    shadow mesh {}", pad, *n.shadowMesh);
    switch (n.type) {
    case fmt::NodeType::AnimNode:
        std::println("{}    skeleton {}", pad, n.skeleton);
        for (const auto& a : n.animations)
            std::println("{}    animation{} \"{}\" {} loops {} primary {} synch {} blend {}/{}{}", pad,
                         a.index, a.name, a.file, a.loopCount, a.primary, a.synchPoint, a.blendIn, a.blendOut,
                         a.reversed ? " reversed" : "");
        break;
    case fmt::NodeType::SwitchLod:
        std::println("{}    LOD switch {} .. {}, hysteresis {}", pad, n.firstSwitch, n.lastSwitch,
                     n.hysteresis);
        break;
    case fmt::NodeType::PointLight:
    case fmt::NodeType::SpotLight:
    case fmt::NodeType::FakeLight: {
        const auto& l = n.light;
        std::println("{}    light {} colour {}{}", pad, l.on ? "on" : "off", rgb(l.color),
                     n.type == fmt::NodeType::FakeLight ? "" : std::format(" radius {}", l.radius));
        if (n.type == fmt::NodeType::SpotLight)
            std::println("{}    cone {} .. {} degrees", pad, l.innerAngle, l.outerAngle);
        if (l.glow)
            std::println("{}    glow {} radius {} max scale {}{}{}{}", pad, l.glow->map, l.glow->radius,
                         l.glow->maxScale, l.glow->color ? " colour " + rgb(*l.glow->color) : "",
                         l.glow->facing ? " facing" : "", l.glow->dynamic ? " dynamic" : "");
        if (l.lightmap.set)
            std::println("{}    lightmap {} height {}..{} radius {}..{} colour {} .. {}", pad,
                         l.lightmap.enabled ? "on" : "off", l.lightmap.minHeight, l.lightmap.maxHeight,
                         l.lightmap.minRadius, l.lightmap.maxRadius, rgb(l.lightmap.minColor),
                         rgb(l.lightmap.maxColor));
        break;
    }
    default:
        break;
    }
    if (n.bounds) {
        const auto& b = *n.bounds;
        std::println(
            "{}    bounds{}{}{}", pad, b.collidable ? std::format(" collidable {}", *b.collidable) : "",
            b.volumeCoversChildren ? std::format(" covers children {}", *b.volumeCoversChildren) : "",
            b.volumeError ? " (a bv line does not parse: no volume)" : "");
        for (const auto& v : b.volumes) {
            if (v.kind == fmt::BoundingVolumeDesc::Kind::Sphere)
                std::println("{}      sphere {} r {}", pad, vec(v.center), v.radius);
            else
                std::println("{}      obb {} half {} axes [{}] [{}] [{}]", pad, vec(v.center),
                             vec(v.halfExtents), vec(v.axes[0]), vec(v.axes[1]), vec(v.axes[2]));
        }
    }
}

int cmdNode(std::span<char* const> args) {
    GameFiles files;
    std::vector<std::string> rest;
    if (!parseGameFileOptions(args, files, rest)) {
        std::println(stderr, "matool node: --root and --also need a folder");
        return 2;
    }
    bool tree = false;
    std::vector<std::string> positional;
    for (const auto& a : rest) {
        if (a == "--tree")
            tree = true;
        else
            positional.push_back(a);
    }
    if (positional.size() != 1) {
        std::println(stderr, "usage: matool node <file.node> [--tree] [--root dir] [--also dir]...");
        return 2;
    }
    const std::string path = files.enginePath(positional[0]);
    std::string error;
    std::optional<fmt::NodeDesc> root;
    float version = 0.0f;
    if (tree) {
        root = fmt::loadNodeTree(path, files.nodeSource(), &error);
    } else {
        const auto bytes = files.read(path);
        if (!bytes) {
            std::println(stderr, "{}: cannot open", positional[0]);
            return 1;
        }
        const fmt::SplitPath parts = fmt::splitPath(path);
        const auto bv = files.read(parts.drive + parts.dir + parts.name + ".bv");
        auto file = fmt::readNodeFile(
            *bytes, bv ? std::optional<std::span<const std::byte>>(*bv) : std::nullopt, &error);
        if (file) {
            version = file->fileVersion;
            root = std::move(file->root);
        }
        if (bv)
            std::println("{}: with {}.bv", positional[0], parts.name);
    }
    if (!root) {
        std::println(stderr, "{}: {} (the game would not load this node)", positional[0], error);
        return 1;
    }
    if (!tree)
        std::println("{}: file_version {}", positional[0], version);
    int count = 0;
    fmt::forEachNode(*root, [&](const fmt::NodeDesc& n, int depth) {
        printNode(n, depth);
        ++count;
    });
    std::println("{} node{}", count, count == 1 ? "" : "s");
    return 0;
}

const Registrar reg({"node", "<file.node> [--tree] [--root dir] [--also dir]...",
                     "describe a scene node file and its bounding volumes", &cmdNode});

} // namespace
} // namespace ma::tool
