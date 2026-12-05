#include "fmt/SceneFile.h"

#include "core/Crc32.h"
#include "core/StringUtil.h"
#include "fmt/EnginePath.h"
#include "fmt/Scan.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <utility>

namespace ma::fmt {
namespace {

constexpr std::string_view kQuoted = " \"%[^\"]";
constexpr std::string_view kVector3 = " %f, %f, %f";
constexpr std::string_view kColor = " %i, %i, %i";
constexpr int kMaxFileDepth = 64; // OpenMA: the original recurses without a limit

bool fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

// The C runtime's _ftol (MA 0x1d0a50, replaced), low 32 bits of the 64-bit
// truncation.
std::uint32_t ftolLow32(double x) {
    if (!(x > -9223372036854775808.0 && x < 9223372036854775808.0))
        return 0;
    return static_cast<std::uint32_t>(static_cast<std::uint64_t>(static_cast<std::int64_t>(x)));
}

Rgb8 rgbOf(int r, int g, int b) {
    return Rgb8{static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(g), static_cast<std::uint8_t>(b)};
}

// What the reader does with a `child = "x.node"` line: load the file (tree
// mode) or leave the child pending (one file).
using ExternalLoader =
    std::function<std::optional<NodeDesc>(const std::string& childPath, std::string* error)>;
using FileCheck = std::function<bool(const std::string& relativePath)>;

// One `bv` value: strtok(", \t") gives the kind; the floats are scanned
// from the character after the delimiter that ended it.
bool parseVolume(std::string_view value, BoundingVolumeDesc& out) {
    constexpr std::string_view kDelims = ", \t";
    const auto start = value.find_first_not_of(kDelims);
    if (start == std::string_view::npos)
        return false;
    const auto end = value.find_first_of(kDelims, start);
    const std::string_view kind = value.substr(start, end == std::string_view::npos ? end : end - start);
    // Without a delimiter after the kind the original scans whatever its
    // buffer held after the string; OpenMA scans nothing.
    const std::string_view rest = end == std::string_view::npos ? std::string_view{} : value.substr(end + 1);
    if (str::iequals(kind, "sphere")) {
        // MA 0x4d110 Volume::ParseSphere
        out.kind = BoundingVolumeDesc::Kind::Sphere;
        return fmt::scan(rest, " %f, %f, %f, %f", &out.center[0], &out.center[1], &out.center[2],
                         &out.radius) == 4;
    }
    if (str::iequals(kind, "obb")) {
        // MA 0x4d9c0 Volume::ParseOBB: centre, half extents, axis rows.
        out.kind = BoundingVolumeDesc::Kind::Obb;
        auto& a = out.axes;
        return fmt::scan(rest, " %f, %f, %f, %f, %f, %f, %f, %f, %f, %f, %f, %f, %f, %f, %f", &out.center[0],
                         &out.center[1], &out.center[2], &out.halfExtents[0], &out.halfExtents[1],
                         &out.halfExtents[2], &a[0][0], &a[0][1], &a[0][2], &a[1][0], &a[1][1], &a[1][2],
                         &a[2][0], &a[2][1], &a[2][2]) == 15;
    }
    return false;
}

class NodeReader {
public:
    NodeReader(IniFile& ini, float version, IniFile* bv, ExternalLoader external, FileCheck shadowExists)
        : m_ini(ini), m_version(version), m_bv(bv), m_external(std::move(external)),
          m_shadowExists(std::move(shadowExists)) {}

    // MA 0x50a80 SceneNodeFactory::CreateAndLoad: CreateByTypeName, then Load.
    std::optional<NodeDesc> createAndLoad(std::string* error) {
        NodeDesc node;
        if (!createByTypeName(node, error) || !load(node, error))
            return std::nullopt;
        return node;
    }

private:
    std::string where(const NodeDesc& node) const { return std::format("node {}", node.section); }

    // MA 0x506b0 SceneNodeFactory::CreateByTypeName: the next section is the
    // node's; its type key picks the class (_stricmp).
    bool createByTypeName(NodeDesc& node, std::string* error) {
        const auto section = m_ini.nextSection();
        if (!section)
            return fail(error, "node: no section left for a node");
        node.section = std::string(*section);
        std::string type;
        if (m_ini.scan("type", " %s", &type) == 0)
            type = "3DOBJECT";
        else
            node.typeKey = type;
        if (str::iequals(type, "NODE")) {
            node.type = NodeType::Node;
        } else if (str::iequals(type, "3DOBJECT")) {
            node.type = NodeType::Object3D;
        } else if (str::iequals(type, "ANIMNODE")) {
            node.type = NodeType::AnimNode;
        } else if (str::iequals(type, "FACING")) {
            node.type = NodeType::Facing;
        } else if (str::iequals(type, "SWITCHBASIC")) {
            node.type = NodeType::SwitchBasic;
        } else if (str::iequals(type, "SWITCH") || str::iequals(type, "SWITCHLOD")) {
            node.type = NodeType::SwitchLod;
        } else if (str::iequals(type, "LIGHT")) {
            std::string lightType;
            if (m_ini.scan("light_type", " %s", &lightType) == 0)
                return fail(error, std::format("{}: LIGHT without a light_type", where(node)));
            if (str::iequals(lightType, "point"))
                node.type = NodeType::PointLight;
            else if (str::iequals(lightType, "spot"))
                node.type = NodeType::SpotLight;
            else if (str::iequals(lightType, "fake"))
                node.type = NodeType::FakeLight;
            else
                return fail(error, std::format("{}: unknown light_type \"{}\"", where(node), lightType));
        } else {
            return fail(error, std::format("{}: unknown type \"{}\"", where(node), type));
        }
        return true;
    }

    // MA 0x4c5a0 SceneNode::Load: LoadTransform, LoadExtra, LoadChildren,
    // then LoadBoundingVolume when there is a .bv (and PostLoad, which needs
    // the loaded resources).
    bool load(NodeDesc& node, std::string* error) {
        if (!loadTransform(node, error) || !loadExtra(node, error) || !loadChildren(node, error))
            return false;
        if (m_bv)
            loadBoundingVolume(node);
        return true;
    }

    // MA 0x4e780 SceneNode::LoadTransform
    bool loadTransform(NodeDesc& node, std::string* error) {
        if (2.0f <= m_version) {
            if (const auto section = m_ini.currentSection()) {
                std::string name;
                fmt::scan(*section, " [%[^]]", &name);
                node.name = name;
                node.nameHash = crc32::hashStringNoCase(node.name);
            }
        } else {
            std::string name;
            if (m_ini.scan("name", kQuoted, &name) != 1)
                return fail(error, std::format("{}: no name key", where(node)));
            node.name = name;
            node.nameHash = crc32::hashStringNoCase(node.name);
        }
        NodeTransform& t = node.transform;
        if (m_ini.scan("position", kVector3, &t.position[0], &t.position[1], &t.position[2]) != 3)
            return fail(error, std::format("{}: no position with three values", where(node)));
        if (m_ini.scan("rot_axis", kVector3, &t.rotAxis[0], &t.rotAxis[1], &t.rotAxis[2]) != 3)
            return fail(error, std::format("{}: no rot_axis with three values", where(node)));
        if (m_ini.scan("rot_angle", " %f", &t.rotAngle) == 0)
            return fail(error, std::format("{}: no rot_angle", where(node)));
        if (m_ini.scan("scale", kVector3, &t.scale[0], &t.scale[1], &t.scale[2]) != 3)
            return fail(error, std::format("{}: no scale with three values", where(node)));
        return true;
    }

    // SceneNode vtable +0x9c, per class.
    bool loadExtra(NodeDesc& node, std::string* error) {
        switch (node.type) {
        case NodeType::Node:
        case NodeType::SwitchBasic:
            return true; // MA 0x2134c0: nothing to read
        case NodeType::Object3D:
        case NodeType::Facing:
            return loadMeshes(node, error); // MA 0x53e00 -> 0x554d0
        case NodeType::AnimNode:
            return loadAnimNode(node, error);
        case NodeType::SwitchLod:
            // MA 0x57d80 SwitchLODNode::LoadExtra: every key optional.
            m_ini.scan("first_switch", " %f", &node.firstSwitch);
            m_ini.scan("last_switch", " %f", &node.lastSwitch);
            m_ini.scan("hysteresis", " %f", &node.hysteresis);
            return true;
        case NodeType::PointLight:
        case NodeType::SpotLight:
        case NodeType::FakeLight:
            return loadLight(node, error);
        }
        return false;
    }

    // MA 0x554d0 Object3D::LoadMeshes
    bool loadMeshes(NodeDesc& node, std::string* error) {
        std::int32_t count = 0;
        if (m_ini.scan("num_meshes", " %i", &count) == 0)
            return fail(error, std::format("{}: no num_meshes", where(node)));
        std::string path; // the original's buffer: a line without quotes repeats the last path
        for (std::int32_t i = 0; i < count; ++i) {
            const auto value = m_ini.nextKey(std::string_view("mesh"));
            if (!value)
                return fail(error,
                            std::format("{}: {} mesh lines for num_meshes = {}", where(node), i, count));
            fmt::scan(*value, kQuoted, &path);
            if (path.empty())
                return fail(error, std::format("{}: a mesh line without a quoted path", where(node)));
            node.meshes.push_back(path);
            // (The original loads the mesh here; a mesh that does not load
            // fails the node.) Then "shadow/" + the path, when it exists, is
            // the shadow-volume mesh.
            const std::string shadow = "shadow/" + path;
            if (m_shadowExists && m_shadowExists(shadow))
                node.shadowMesh = shadow;
        }
        return true;
    }

    // MA 0x53c30 AnimNode::LoadExtra: MA 0x52230 LoadSkeleton, MA 0x53610
    // LoadAnimations, then back to the [node] section.
    bool loadAnimNode(NodeDesc& node, std::string* error) {
        if (m_ini.scan("skeleton", kQuoted, &node.skeleton) == 0)
            return fail(error, std::format("{}: no skeleton", where(node)));
        std::int32_t count = 0;
        if (m_ini.scan("num_animations", " %i", &count) == 0)
            return fail(error, std::format("{}: no num_animations", where(node)));
        for (std::int32_t i = 1; i <= count; ++i) {
            const std::string section = std::format("[animation{}]", i);
            if (!m_ini.findSection(section))
                return fail(error, std::format("{}: no {} section", where(node), section));
            AnimationDesc anim;
            anim.index = i;
            if (!loadAnimation(anim))
                return fail(error, std::format("{}: {} is incomplete or invalid", where(node), section));
            node.animations.push_back(std::move(anim));
        }
        if (!m_ini.findSection("[node]"))
            return fail(error, std::format("{}: no [node] section to return to", where(node)));
        return true;
    }

    // MA 0x58f00: MA 0x58d30 (the parameters), then MA 0x58b80 (the file).
    bool loadAnimation(AnimationDesc& anim) {
        if (m_ini.scan("name", kQuoted, &anim.name) == 0)
            return false;
        if (m_ini.scan("loop_count", " %i", &anim.loopCount) == 0)
            return false;
        std::string primary;
        if (m_ini.scan("primary", " %s", &primary) == 0)
            return false;
        // Compared exactly (repe cmpsb).
        if (primary == "true")
            anim.primary = true;
        else if (primary == "false")
            anim.primary = false;
        else
            return false;
        float synch = 0.0f;
        if (m_ini.scan("synch_point", " %f", &synch) == 0)
            return false;
        // MA 0x58b30: -1 (none) or 0..1.
        if (!(synch == -1.0f || (0.0f <= synch && synch <= 1.0f)))
            return false;
        anim.synchPoint = synch;
        m_ini.scan("blend_in_duration", " %f", &anim.blendIn);
        m_ini.scan("blend_out_duration", " %f", &anim.blendOut);
        m_ini.getBool("reversed", anim.reversed);
        // (The original loads the animation right after reading its name.)
        return m_ini.scan("animation", kQuoted, &anim.file) != 0;
    }

    // MA 0x5bd40 LightNode::LoadExtra, then MA 0x57250 (point) or 0x575c0
    // (spot).
    bool loadLight(NodeDesc& node, std::string* error) {
        LightDesc& light = node.light;
        if (!m_ini.getBool("light_on", light.on))
            return fail(error, std::format("{}: no light_on", where(node)));
        int r = 0, g = 0, b = 0;
        if (m_ini.scan("light_color", kColor, &r, &g, &b) != 3)
            return fail(error, std::format("{}: no light_color with three values", where(node)));
        light.color = rgbOf(r, g, b);
        bool glow = false;
        if (m_ini.getBool("light_glow", glow) && glow) {
            LightGlowDesc desc;
            if (!loadGlow(desc))
                return fail(error, std::format("{}: light_glow without light_glow_radius or light_glow_map",
                                               where(node)));
            light.glow = std::move(desc);
        }
        loadLightmap(light);
        if (node.type == NodeType::PointLight || node.type == NodeType::SpotLight) {
            if (m_ini.scan("light_radius", " %f", &light.radius) == 0)
                return fail(error, std::format("{}: no light_radius", where(node)));
        }
        if (node.type == NodeType::SpotLight) {
            if (m_ini.scan("light_innerangle", " %f", &light.innerAngle) == 0)
                return fail(error, std::format("{}: no light_innerangle", where(node)));
            if (m_ini.scan("light_outerangle", " %f", &light.outerAngle) == 0)
                return fail(error, std::format("{}: no light_outerangle", where(node)));
        }
        return true;
    }

    // MA 0x5c4f0 LightGlow::Load
    bool loadGlow(LightGlowDesc& glow) {
        m_ini.getBool("light_glow_facing", glow.facing);
        m_ini.getBool("light_glow_dynamic", glow.dynamic);
        m_ini.scan("light_glow_maxscale", " %f", &glow.maxScale);
        if (m_ini.scan("light_glow_radius", " %f", &glow.radius) == 0)
            return false;
        if (m_ini.scan("light_glow_map", kQuoted, &glow.map) == 0)
            return false;
        int r = 0, g = 0, b = 0;
        if (m_ini.scan("light_glow_color", kColor, &r, &g, &b) == 3)
            glow.color = rgbOf(r, g, b);
        // (Then the glow texture and its material; either failing fails the
        // light.)
        return true;
    }

    // MA 0x5b680 LightNode::LoadLightmapParams
    void loadLightmap(LightDesc& light) {
        LightmapDesc& lm = light.lightmap;
        bool key = false;
        if (!m_ini.getBool("light_lightmap", key)) {
            // On when the light is on or has a glow; the colours come from the
            // glow's (halved, then three quarters of that), truncated.
            lm.enabled = light.on || light.glow.has_value();
            lm.set = true;
            lm.minHeight = 2.0f;
            lm.maxHeight = 30.0f;
            lm.minRadius = 8.0f;
            lm.maxRadius = 48.0f;
            Rgb8 c;
            std::optional<std::uint8_t> alpha;
            if (light.glow) {
                c = light.glow->color.value_or(Rgb8{0x80, 0x80, 0x80});
                if (light.glow->color)
                    alpha = 0x80;
            }
            const auto scaled = [](std::uint8_t v, float k) {
                return static_cast<std::uint8_t>(ftolLow32(static_cast<double>(v) * static_cast<double>(k)));
            };
            lm.minColor = Rgb8{scaled(c.r, 0.5f), scaled(c.g, 0.5f), scaled(c.b, 0.5f)};
            lm.maxColor = Rgb8{scaled(lm.minColor.r, 0.75f), scaled(lm.minColor.g, 0.75f),
                               scaled(lm.minColor.b, 0.75f)};
            lm.minAlpha = alpha;
            lm.maxAlpha = alpha;
            return;
        }
        lm.key = key;
        if (!key)
            return;
        lm.enabled = true;
        lm.set = true;
        lm.minRadius = lm.maxRadius = lm.minHeight = lm.maxHeight = 5.0f;
        m_ini.scan("light_lightmap_min_radius", " %f", &lm.minRadius);
        m_ini.scan("light_lightmap_max_radius", " %f", &lm.maxRadius);
        m_ini.scan("light_lightmap_min_height", " %f", &lm.minHeight);
        m_ini.scan("light_lightmap_max_height", " %f", &lm.maxHeight);
        int r = 0, g = 0, b = 0;
        if (m_ini.scan("light_lightmap_min_color", kColor, &r, &g, &b) == 3) {
            lm.minColor = rgbOf(r, g, b);
        } else {
            lm.minColor = Rgb8{0x80, 0x80, 0x80};
            lm.minAlpha = 0xff;
        }
        if (m_ini.scan("light_lightmap_max_color", kColor, &r, &g, &b) == 3) {
            lm.maxColor = rgbOf(r, g, b);
        } else {
            lm.maxColor = Rgb8{0x80, 0x80, 0x80};
            lm.maxAlpha = 0xff;
        }
    }

    // MA 0x4cef0 SceneNode::LoadChildren
    bool loadChildren(NodeDesc& node, std::string* error) {
        if (m_ini.scan("num_children", " %i", &node.numChildren) == 0)
            return fail(error, std::format("{}: no num_children", where(node)));
        bool external = true;
        std::string path; // the original's buffer: a line without quotes repeats the last path
        for (std::int32_t i = 0; i < node.numChildren; ++i) {
            if (external) {
                if (const auto value = m_ini.nextKey(std::string_view("child"))) {
                    fmt::scan(*value, kQuoted, &path);
                    if (path.empty())
                        return fail(error,
                                    std::format("{}: a child line without a quoted path", where(node)));
                    // MA 0x50ae0, recursively, with its own IniFile.
                    std::optional<NodeDesc> child;
                    if (m_external) {
                        child = m_external(path, error);
                        if (!child)
                            return false;
                    } else {
                        child.emplace();
                        child->pending = true;
                    }
                    child->childFile = path;
                    node.children.push_back(std::move(*child));
                    continue;
                }
                external = false;
            }
            auto child = createAndLoad(error);
            if (!child)
                return false;
            node.children.push_back(std::move(*child));
        }
        return true;
    }

    // MA 0x4cff0 SceneNode::LoadBoundingVolume
    void loadBoundingVolume(NodeDesc& node) {
        node.bounds = readNodeBounds(*m_bv, node.name);
        node.hasBoundsSection = node.bounds.has_value();
    }

    IniFile& m_ini;
    float m_version;
    IniFile* m_bv;
    ExternalLoader m_external;
    FileCheck m_shadowExists;
};

// MA 0x50a20 IniFile::GetFileVersion: 1.0 without [fileinfo], 0 when the
// section has no file_version.
float fileVersionOf(IniFile& ini) {
    if (!ini.findSection("[fileinfo]"))
        return 1.0f;
    float version = 0.0f;
    ini.scan("file_version", " %f", &version);
    return version;
}

// MA 0x50ae0 SceneNodeFactory::LoadNodeFile after the file is open.
std::optional<NodeFile> readParsed(IniFile& ini, IniFile* bv, ExternalLoader external, FileCheck shadowExists,
                                   std::string* error) {
    NodeFile file;
    file.fileVersion = fileVersionOf(ini);
    if (!(2.0f <= file.fileVersion)) {
        fail(error, std::format("node: file_version {} (the loader needs 2 or more)", file.fileVersion));
        return std::nullopt;
    }
    NodeReader reader(ini, file.fileVersion, bv, std::move(external), std::move(shadowExists));
    auto root = reader.createAndLoad(error);
    if (!root)
        return std::nullopt;
    file.root = std::move(*root);
    return file;
}

// The nodes read from `path`: the node and its children from the same file.
void markSource(NodeDesc& node, const std::string& path) {
    node.sourceFile = path;
    for (NodeDesc& child : node.children)
        if (child.childFile.empty())
            markSource(child, path);
}

// `open` holds the files being loaded above this one (lower case): OpenMA
// refuses a file that names itself or an including file as a child, where the
// original recurses until its stack runs out.
std::optional<NodeDesc> loadTreeFile(const std::string& path, const NodeSource& source,
                                     std::vector<std::string>& open, std::string* error) {
    if (static_cast<int>(open.size()) > kMaxFileDepth) {
        fail(error, std::format("{}: child files nested more than {} deep", path, kMaxFileDepth));
        return std::nullopt;
    }
    const std::string key = str::lower(path);
    if (std::find(open.begin(), open.end(), key) != open.end()) {
        fail(error, std::format("{}: a child file includes itself", path));
        return std::nullopt;
    }
    const auto bytes = source.read ? source.read(path) : std::nullopt;
    if (!bytes) {
        fail(error, std::format("{}: cannot open", path));
        return std::nullopt;
    }
    // MA 0x50ae0: Path::Split(path, folder, name, -, extension), PushDir
    // (folder), then <name>.bv beside the file.
    const SplitPath parts = splitPath(path);
    const std::string dir = parts.drive + parts.dir;
    IniFile ini;
    ini.parse(*bytes);
    std::optional<IniFile> bv;
    const std::string bvPath = dir + parts.name + ".bv";
    if (source.exists && source.exists(bvPath)) {
        // A .bv that exists but does not open fails the file, as in the
        // original.
        const auto bvBytes = source.read ? source.read(bvPath) : std::nullopt;
        if (!bvBytes) {
            fail(error, std::format("{}: cannot open", bvPath));
            return std::nullopt;
        }
        bv.emplace();
        bv->parse(*bvBytes);
    }
    std::string childError;
    open.push_back(key);
    auto file = readParsed(
        ini, bv ? &*bv : nullptr,
        [&](const std::string& child, std::string* err) {
            return loadTreeFile(joinPath(dir, child), source, open, err);
        },
        [&](const std::string& rel) { return source.exists && source.exists(joinPath(dir, rel)); },
        &childError);
    open.pop_back();
    if (!file) {
        fail(error, std::format("{}: {}", path, childError));
        return std::nullopt;
    }
    markSource(file->root, path);
    return std::move(file->root);
}

} // namespace

std::string_view nodeTypeName(NodeType type) {
    switch (type) {
    case NodeType::Node:
        return "NODE";
    case NodeType::Object3D:
        return "3DOBJECT";
    case NodeType::Facing:
        return "FACING";
    case NodeType::AnimNode:
        return "ANIMNODE";
    case NodeType::SwitchBasic:
        return "SWITCHBASIC";
    case NodeType::SwitchLod:
        return "SWITCHLOD";
    case NodeType::PointLight:
        return "LIGHT point";
    case NodeType::SpotLight:
        return "LIGHT spot";
    case NodeType::FakeLight:
        return "LIGHT fake";
    }
    return "?";
}

bool NodeTransform::hasRotation() const {
    // MA 0x4e780: Math::Abs(rot_angle) compared with the float 0.0002 (0x2eba28).
    return std::fabs(rotAngle) > 0.0002f;
}

float LightDesc::innerAngleRadians() const {
    return static_cast<float>(static_cast<double>(innerAngle) * static_cast<double>(0.017453292f));
}

float LightDesc::outerAngleRadians() const {
    return static_cast<float>(static_cast<double>(outerAngle) * static_cast<double>(0.017453292f));
}

std::optional<NodeFile> readNodeFile(std::span<const std::byte> node,
                                     std::optional<std::span<const std::byte>> bv, std::string* error) {
    IniFile ini;
    ini.parse(node);
    std::optional<IniFile> bvIni;
    if (bv) {
        bvIni.emplace();
        bvIni->parse(*bv);
    }
    return readParsed(ini, bvIni ? &*bvIni : nullptr, nullptr, nullptr, error);
}

std::optional<NodeDesc> loadNodeTree(const std::string& path, const NodeSource& source, std::string* error) {
    std::vector<std::string> open;
    return loadTreeFile(path, source, open, error);
}

// MA 0x4cff0 SceneNode::LoadBoundingVolume (the reads), MA 0x4db60
// SceneNode::ParseBoundingVolume
std::optional<NodeBounds> readNodeBounds(IniFile& bv, std::string_view nodeName) {
    if (!bv.findSection(std::format("[{}]", nodeName)))
        return std::nullopt;
    NodeBounds bounds;
    bool value = false;
    if (bv.getBool("collidable", value))
        bounds.collidable = value;
    if (bv.getBool("volumecoverschildren", value))
        bounds.volumeCoversChildren = value;
    auto line = bv.findKey("bv");
    while (line) {
        BoundingVolumeDesc volume;
        if (!parseVolume(*line, volume)) {
            bounds.volumes.clear();
            bounds.volumeError = true;
            break;
        }
        bounds.volumes.push_back(volume);
        line = bv.nextKey(std::string_view("bv"));
    }
    return bounds;
}

void forEachNode(const NodeDesc& root, const std::function<void(const NodeDesc&, int)>& visit) {
    const std::function<void(const NodeDesc&, int)> walk = [&](const NodeDesc& node, int depth) {
        visit(node, depth);
        for (const NodeDesc& child : node.children)
            walk(child, depth + 1);
    };
    walk(root, 0);
}

} // namespace ma::fmt
