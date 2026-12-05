#pragma once

// Scene node files (.node) and their bounding volumes (.bv): the description
// of a scene-node tree as SceneNodeFactory::LoadNodeFile (MA 0x50ae0) reads
// it. The runtime SceneNode (transforms, culling, the mesh and animation
// resources) is ported elsewhere; this reader runs the original's IniFile
// calls in the original's order and keeps what each node's loader read.
// Format notes: docs/formats/scene-node.md.
//
// A .node is an engine INI file: [fileinfo] file_version (2 or more, else the
// file is refused), then one section per node, depth first. A node's
// num_children children are, in order, the `child = "x.node"` lines found
// after its num_children line (each one a file of its own, relative to this
// file's folder), then, once no child line is left, the next sections of the
// same file. The section name is the node's name. Keys by type:
//   all        type (NODE, 3DOBJECT, FACING, ANIMNODE, SWITCHBASIC, SWITCH,
//              SWITCHLOD, LIGHT; any case; 3DOBJECT when missing), position,
//              rot_axis, rot_angle (radians), scale, num_children
//   3DOBJECT, FACING   num_meshes, then num_meshes `mesh = "x.mesh"` lines
//   ANIMNODE   skeleton, num_animations, sections [animation1].. with name,
//              animation, loop_count, primary, synch_point, blend_in_duration,
//              blend_out_duration, reversed; the node's own section must be
//              [node] (the loader goes back to it)
//   SWITCH, SWITCHLOD  first_switch, last_switch, hysteresis
//   LIGHT      light_type (point, spot, fake), light_on, light_color,
//              light_glow + light_glow_* , light_lightmap + light_lightmap_*,
//              light_radius (point, spot), light_innerangle and
//              light_outerangle (spot, degrees)
// A <name>.bv beside the .node holds, per node name, collidable,
// volumecoverschildren and `bv = sphere, cx, cy, cz, r` or `bv = obb, cx, cy,
// cz, ex, ey, ez, then the three axis rows` lines (several make a compound
// volume).

#include "fmt/IniFile.h"
#include "fmt/Material.h"

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace ma::fmt {

// The classes CreateByTypeName (MA 0x506b0) makes, with the node type number
// the runtime gives them (SceneNode+0x1c).
enum class NodeType : std::uint8_t {
    Node,        // NODE, 0x4e440, type 2
    Object3D,    // 3DOBJECT, 0x54eb0, type 3
    Facing,      // FACING, 0x582e0, type 4
    AnimNode,    // ANIMNODE, 0x53150, type 5
    SwitchBasic, // SWITCHBASIC, 0x581b0, type 7
    SwitchLod,   // SWITCH and SWITCHLOD, 0x57de0, type 8
    PointLight,  // LIGHT point, 0x572b0, type 6
    SpotLight,   // LIGHT spot, 0x57690, type 6
    FakeLight,   // LIGHT fake, 0x57880, type 6 (glow and lightmap only)
};
std::string_view nodeTypeName(NodeType type);

// MA 0x4e780 SceneNode::LoadTransform
struct NodeTransform {
    std::array<float, 3> position{};
    std::array<float, 3> rotAxis{};
    float rotAngle = 0.0f; // radians
    std::array<float, 3> scale{1.0f, 1.0f, 1.0f};
    // The rotation is applied (Transform::SetAxisAngle) only when
    // |rot_angle| > 0.0002f.
    bool hasRotation() const;
};

// MA 0x5c4f0 LightGlow::Load (defaults from the constructor, MA 0x5c080).
struct LightGlowDesc {
    bool facing = false;
    bool dynamic = false;
    float maxScale = 3.0f;
    float radius = 0.0f;
    std::string map; // the glow texture, as written
    // light_glow_color; without it the colour is 128, 128, 128 and the alpha
    // byte stays as the allocation left it.
    std::optional<Rgb8> color;
};

// MA 0x5b680 LightNode::LoadLightmapParams: the lightmap stamp the terrain
// draws for the light.
struct LightmapDesc {
    std::optional<bool> key; // light_lightmap, when present
    bool enabled = false;
    bool set = false; // false when light_lightmap = false: nothing below is written
    float minHeight = 0.0f;
    float maxHeight = 0.0f;
    float minRadius = 0.0f;
    float maxRadius = 0.0f;
    Rgb8 minColor;
    Rgb8 maxColor;
    // The alpha bytes when the loader gives them a known value: 255 with a
    // default colour, the glow colour's alpha (128) when derived from a glow
    // with light_glow_color. nullopt when the value is not defined: left as
    // it was (an explicit colour), the glow's unset alpha byte, or, for a
    // light without a glow, the top byte of the IniFile pointer the original
    // passes in the same stack slot.
    std::optional<std::uint8_t> minAlpha;
    std::optional<std::uint8_t> maxAlpha;
};

struct LightDesc {
    bool on = false;
    Rgb8 color;
    std::optional<LightGlowDesc> glow; // light_glow = true
    LightmapDesc lightmap;
    float radius = 0.0f;     // point, spot
    float innerAngle = 0.0f; // spot: degrees as written
    float outerAngle = 0.0f;
    // What SpotLightNode::LoadExtra (MA 0x575c0) passes on: degrees *
    // 0.017453292f, rounded to float.
    float innerAngleRadians() const;
    float outerAngleRadians() const;
};

// MA 0x58f00, 0x58d30, 0x58b80: one [animationN] section (defaults from MA
// 0x58c00).
struct AnimationDesc {
    std::int32_t index = 0; // N
    std::string name;
    std::string file; // the animation .gr2, as written
    std::int32_t loopCount = 0;
    bool primary = false;
    float synchPoint = -1.0f;
    float blendIn = 0.2f;
    float blendOut = 0.2f;
    bool reversed = false;
};

// One `bv` line: MA 0x4d110 Volume::ParseSphere, 0x4d9c0 Volume::ParseOBB.
struct BoundingVolumeDesc {
    enum class Kind : std::uint8_t { Sphere, Obb };
    Kind kind = Kind::Sphere;
    std::array<float, 3> center{};
    float radius = 0.0f;                        // sphere
    std::array<float, 3> halfExtents{};         // obb
    std::array<std::array<float, 3>, 3> axes{}; // obb: the three axis rows
};

// MA 0x4cff0 SceneNode::LoadBoundingVolume for one node.
struct NodeBounds {
    std::optional<bool> collidable;           // node bits 2 and 3
    std::optional<bool> volumeCoversChildren; // node bit 12
    // MA 0x4db60 SceneNode::ParseBoundingVolume: every bv line or none (one
    // bad line leaves the node without a volume); two or more make a
    // compound volume.
    std::vector<BoundingVolumeDesc> volumes;
    bool volumeError = false; // a bv line did not parse
};

struct NodeDesc {
    NodeType type = NodeType::Object3D;
    std::string typeKey;        // the type key as written ("" when missing)
    std::string section;        // the section header, "[Root Node]"
    std::string name;           // the section name (file_version 2) or the name key
    std::uint32_t nameHash = 0; // CRC-32 of the name, without case (SceneNode+0x2c)
    NodeTransform transform;
    std::int32_t numChildren = 0;
    std::vector<NodeDesc> children;

    // A child named by `child = "x.node"`: the path as written. readNodeFile
    // leaves such a child unloaded (`pending`); loadNodeTree replaces it with
    // the root of that file and keeps the path here.
    std::string childFile;
    bool pending = false;
    std::string sourceFile; // loadNodeTree: the file the node was read from (OpenMA)

    // 3DOBJECT, FACING (MA 0x554d0 Object3D::LoadMeshes)
    std::vector<std::string> meshes; // as written, relative to the file's folder
    // loadNodeTree: "shadow/<mesh>" of the last mesh whose shadow file exists
    // (the stencil shadow-volume mesh, Object3D+0x174).
    std::optional<std::string> shadowMesh;

    // LIGHT
    LightDesc light;

    // ANIMNODE (MA 0x53c30 AnimNode::LoadExtra)
    std::string skeleton;
    std::vector<AnimationDesc> animations;

    // SWITCH, SWITCHLOD (MA 0x57d80; defaults from MA 0x57de0)
    float firstSwitch = 40.0f;
    float lastSwitch = 300.0f;
    float hysteresis = 0.1f;

    // From the .bv, when the file has one and it has a section for the node.
    std::optional<NodeBounds> bounds;
    bool hasBoundsSection = false;
};

struct NodeFile {
    float fileVersion = 0.0f;
    NodeDesc root;
};

// MA 0x50ae0 SceneNodeFactory::LoadNodeFile on one file: the .node's bytes
// and, when a <name>.bv exists beside it, the .bv's. `child = "..."` children
// stay pending. Fails, with the reason, wherever the original's load fails on
// the file's contents.
std::optional<NodeFile> readNodeFile(std::span<const std::byte> node,
                                     std::optional<std::span<const std::byte>> bv = std::nullopt,
                                     std::string* error = nullptr);

// Where loadNodeTree finds files: `read` returns a file's bytes (nullopt
// when it does not exist), `exists` says whether a file exists. Paths are
// engine style: '\' separators, already joined with the including file's
// folder (joinPath).
struct NodeSource {
    std::function<std::optional<std::vector<std::byte>>(const std::string& path)> read;
    std::function<bool(const std::string& path)> exists;
};

// The whole tree of `path`: LoadNodeFile, with each `child = "x.node"`
// loaded from its own file (relative to the including file's folder) the way
// the original recurses, the <name>.bv found beside each file and each mesh's
// "shadow/" twin looked up. Meshes, materials, skeletons and animations are
// not loaded (the original fails a node whose resources do not load). A .bv
// that exists but does not read fails its file, as in the original; OpenMA
// also fails child files nested more than 64 deep or naming a file still
// being loaded (the original recurses until its stack runs out).
std::optional<NodeDesc> loadNodeTree(const std::string& path, const NodeSource& source,
                                     std::string* error = nullptr);

// MA 0x4cff0 SceneNode::LoadBoundingVolume's reads for the node called
// `nodeName`: its "[name]" section (looked up without case) in a parsed .bv;
// nullopt when the file has none.
std::optional<NodeBounds> readNodeBounds(IniFile& bv, std::string_view nodeName);

// OpenMA: calls `visit(node, depth)` for the node and its descendants, depth
// first, in file order.
void forEachNode(const NodeDesc& root, const std::function<void(const NodeDesc&, int)>& visit);

} // namespace ma::fmt
