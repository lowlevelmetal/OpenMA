// Scene node files (.node) and bounding volumes (.bv).
#include "core/Crc32.h"
#include "fmt/SceneFile.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <format>
#include <map>
#include <span>
#include <string>
#include <string_view>

using namespace ma;
using namespace ma::fmt;

namespace {

std::span<const std::byte> bytesOf(std::string_view s) {
    return std::as_bytes(std::span(s.data(), s.size()));
}

std::string section(std::string_view name, std::string_view type, int children, std::string_view extra = "") {
    return std::format("[{}]\r\ntype         = {}\r\nposition     = 1.5, 2, -3\r\nrot_axis     = 0, 1, 0\r\n"
                       "rot_angle    = 0.00000000\r\nscale        = 1, 1, 1\r\nnum_children = {}\r\n{}\r\n",
                       name, type, children, extra);
}

const std::string kHeader = "[fileinfo]\r\nfile_version    = 2\r\n;MAXPort version 1.16.0.110\r\n\r\n";

std::optional<NodeFile> read(const std::string& text, std::string* error = nullptr) {
    return readNodeFile(bytesOf(text), std::nullopt, error);
}

} // namespace

// MA 0x4cef0 SceneNode::LoadChildren: with the child lines commented out,
// the children are the next sections, depth first.
TEST(SceneFile, ChildrenAreTheNextSections) {
    const std::string text = kHeader + section("Root Node", "NODE", 2, ";child       = \"a.node\"\r\n") +
                             section("a", "NODE", 1) + section("a1", "3DOBJECT", 0, "num_meshes = 0\r\n") +
                             section("b", "3DOBJECT", 0, "num_meshes = 1\r\nmesh = \"Meshes/b.mesh\"\r\n") +
                             section("orphan", "NODE", 0);
    std::string error;
    const auto file = read(text, &error);
    ASSERT_TRUE(file) << error;
    EXPECT_EQ(file->fileVersion, 2.0f);
    const NodeDesc& root = file->root;
    EXPECT_EQ(root.name, "Root Node");
    EXPECT_EQ(root.nameHash, crc32::hashStringNoCase("Root Node"));
    EXPECT_EQ(root.type, NodeType::Node);
    EXPECT_EQ(root.transform.position, (std::array<float, 3>{1.5f, 2.0f, -3.0f}));
    ASSERT_EQ(root.children.size(), 2u);
    EXPECT_EQ(root.children[0].name, "a");
    ASSERT_EQ(root.children[0].children.size(), 1u);
    EXPECT_EQ(root.children[0].children[0].name, "a1");
    EXPECT_EQ(root.children[1].name, "b");
    EXPECT_EQ(root.children[1].meshes, (std::vector<std::string>{"Meshes/b.mesh"}));
    // The section after the tree ends is never read.
    int count = 0;
    forEachNode(root, [&](const NodeDesc&, int) { ++count; });
    EXPECT_EQ(count, 4);
}

// `child = "x.node"` lines after num_children are files of their own; once
// none is left, the rest are sections.
TEST(SceneFile, ChildLinesNameFilesThenSectionsFollow) {
    const std::string text =
        kHeader + section("root", "NODE", 3, "child = \"Parts/x.node\"\r\nchild = \"y.node\"\r\n") +
        section("z", "NODE", 0);
    const auto file = read(text);
    ASSERT_TRUE(file);
    ASSERT_EQ(file->root.children.size(), 3u);
    EXPECT_TRUE(file->root.children[0].pending);
    EXPECT_EQ(file->root.children[0].childFile, "Parts/x.node");
    EXPECT_EQ(file->root.children[1].childFile, "y.node");
    EXPECT_FALSE(file->root.children[2].pending);
    EXPECT_EQ(file->root.children[2].name, "z");
}

// A child line before num_children is not found (NextKey searches on from
// the num_children line).
TEST(SceneFile, ChildLinesBeforeNumChildrenAreNotSeen) {
    std::string text = kHeader +
                       "[root]\r\ntype = NODE\r\nchild = \"x.node\"\r\nposition = 0, 0, 0\r\n"
                       "rot_axis = 1, 0, 0\r\nrot_angle = 0\r\nscale = 1, 1, 1\r\nnum_children = 1\r\n\r\n" +
                       section("next", "NODE", 0);
    const auto file = read(text);
    ASSERT_TRUE(file);
    ASSERT_EQ(file->root.children.size(), 1u);
    EXPECT_EQ(file->root.children[0].name, "next");
}

// MA 0x506b0 SceneNodeFactory::CreateByTypeName
TEST(SceneFile, TypesAreFoundWithoutCaseAndDefaultTo3dObject) {
    auto file = read(kHeader + section("f", "facing", 0, "num_meshes = 0\r\n"));
    ASSERT_TRUE(file);
    EXPECT_EQ(file->root.type, NodeType::Facing);
    std::string noType = section("n", "NODE", 0, "num_meshes = 0\r\n");
    noType.replace(noType.find("type "), 4, "tipe");
    file = read(kHeader + noType);
    ASSERT_TRUE(file);
    EXPECT_EQ(file->root.type, NodeType::Object3D);
    EXPECT_TRUE(file->root.typeKey.empty());
    std::string error;
    EXPECT_FALSE(read(kHeader + section("x", "CAMERA", 0), &error));
    EXPECT_NE(error.find("unknown type"), std::string::npos);
    file = read(kHeader + section("s", "SWITCH", 0));
    ASSERT_TRUE(file);
    EXPECT_EQ(file->root.type, NodeType::SwitchLod);
    EXPECT_EQ(file->root.firstSwitch, 40.0f);
    EXPECT_EQ(file->root.lastSwitch, 300.0f);
    EXPECT_EQ(file->root.hysteresis, 0.1f);
    file = read(kHeader + section("s", "SwitchLod", 0, "first_switch = 100\r\nlast_switch = 250\r\n"));
    ASSERT_TRUE(file);
    EXPECT_EQ(file->root.firstSwitch, 100.0f);
    EXPECT_EQ(file->root.lastSwitch, 250.0f);
}

// MA 0x50ae0: file_version 2 or more.
TEST(SceneFile, FileVersionMustBeTwo) {
    std::string error;
    EXPECT_FALSE(read("[fileinfo]\r\nfile_version = 1\r\n\r\n" + section("r", "NODE", 0), &error));
    EXPECT_FALSE(read(section("r", "NODE", 0), &error)); // no [fileinfo]: 1.0
    EXPECT_TRUE(read("[fileinfo]\r\nfile_version = 2.5\r\n" + section("r", "NODE", 0)));
}

// MA 0x4e780 SceneNode::LoadTransform: every key required; the rotation is
// used only above 0.0002 rad.
TEST(SceneFile, TransformKeysAreRequired) {
    for (const char* key : {"position", "rot_axis", "rot_angle", "scale", "num_children"}) {
        std::string text = kHeader + section("r", "NODE", 0);
        text.replace(text.find(key), 1, "_");
        std::string error;
        EXPECT_FALSE(read(text, &error)) << key;
        EXPECT_NE(error.find(std::string(key).substr(1)), std::string::npos) << error;
    }
    NodeTransform t;
    t.rotAngle = 0.0002f;
    EXPECT_FALSE(t.hasRotation());
    t.rotAngle = -0.00021f;
    EXPECT_TRUE(t.hasRotation());
}

// MA 0x554d0 Object3D::LoadMeshes
TEST(SceneFile, MeshLinesFollowNumMeshes) {
    std::string error;
    EXPECT_FALSE(read(kHeader + section("o", "3DOBJECT", 0), &error)); // no num_meshes
    EXPECT_FALSE(
        read(kHeader + section("o", "3DOBJECT", 0, "num_meshes = 2\r\nmesh = \"a.mesh\"\r\n"), &error));
    EXPECT_NE(error.find("1 mesh lines"), std::string::npos) << error;
    const auto file =
        read(kHeader +
             section("o", "3DOBJECT", 0, "num_meshes = 0x2\r\nmesh = \"a.mesh\"\r\nmesh = \"b.mesh\"\r\n"));
    ASSERT_TRUE(file);
    EXPECT_EQ(file->root.meshes, (std::vector<std::string>{"a.mesh", "b.mesh"})); // " %i" reads hex
}

// MA 0x53c30 AnimNode::LoadExtra: [animation1].. then back to [node].
TEST(SceneFile, AnimNodesReadTheirAnimationsAndReturnToNode) {
    const std::string anim =
        "[animation1]\r\nname = \"walk\"\r\nanimation = \"anims/walk.gr2\"\r\n"
        "loop_count = -1\r\nprimary = true\r\nsynch_point = 0.5\r\nreversed = true\r\n\r\n"
        "[animation2]\r\nname = \"hit\"\r\nanimation = \"anims/hit.gr2\"\r\nloop_count = 1\r\n"
        "primary = false\r\nsynch_point = -1\r\nblend_in_duration = 0.4\r\n\r\n";
    const std::string node = section("node", "ANIMNODE", 1,
                                     "skeleton = \"anims/skel.gr2\"\r\nnum_animations = 2\r\n"
                                     "child = \"body.node\"\r\n");
    std::string error;
    const auto file = read(kHeader + node + anim, &error);
    ASSERT_TRUE(file) << error;
    const NodeDesc& n = file->root;
    EXPECT_EQ(n.type, NodeType::AnimNode);
    EXPECT_EQ(n.skeleton, "anims/skel.gr2");
    ASSERT_EQ(n.animations.size(), 2u);
    EXPECT_EQ(n.animations[0].name, "walk");
    EXPECT_EQ(n.animations[0].file, "anims/walk.gr2");
    EXPECT_EQ(n.animations[0].loopCount, -1);
    EXPECT_TRUE(n.animations[0].primary);
    EXPECT_EQ(n.animations[0].synchPoint, 0.5f);
    EXPECT_TRUE(n.animations[0].reversed);
    EXPECT_EQ(n.animations[0].blendIn, 0.2f);
    EXPECT_EQ(n.animations[1].blendIn, 0.4f);
    EXPECT_FALSE(n.animations[1].primary);
    ASSERT_EQ(n.children.size(), 1u);
    EXPECT_EQ(n.children[0].childFile, "body.node");

    // The node's own section must be [node]; primary must be exactly
    // true/false; synch_point -1 or 0..1.
    EXPECT_FALSE(
        read(kHeader + section("root", "ANIMNODE", 0, "skeleton = \"s\"\r\nnum_animations = 0\r\n")));
    std::string bad = anim;
    bad.replace(bad.find("primary = true"), 14, "primary = TRUE");
    EXPECT_FALSE(read(kHeader + node + bad));
    bad = anim;
    bad.replace(bad.find("synch_point = 0.5"), 17, "synch_point = 1.5");
    EXPECT_FALSE(read(kHeader + node + bad));
}

// MA 0x5bd40 LightNode::LoadExtra, 0x5c4f0 LightGlow::Load, 0x5b680
// LoadLightmapParams.
TEST(SceneFile, LightsReadGlowAndLightmap) {
    const std::string glow = "light_type = fake\r\nlight_on = false\r\nlight_color = 255, 128, 300\r\n"
                             "light_glow = true\r\nlight_glow_map = \"glow.tif\"\r\nlight_glow_radius = 2\r\n"
                             "light_glow_color = 200, 101, 50\r\nlight_glow_facing = yes\r\n";
    std::string error;
    auto file = read(kHeader + section("l", "LIGHT", 0, glow), &error);
    ASSERT_TRUE(file) << error;
    const LightDesc& l = file->root.light;
    EXPECT_EQ(file->root.type, NodeType::FakeLight);
    EXPECT_FALSE(l.on);
    EXPECT_EQ(l.color, (Rgb8{255, 128, 44})); // the low byte of 300
    ASSERT_TRUE(l.glow);
    EXPECT_EQ(l.glow->map, "glow.tif");
    EXPECT_EQ(l.glow->radius, 2.0f);
    EXPECT_EQ(l.glow->maxScale, 3.0f);
    EXPECT_TRUE(l.glow->facing);
    // No light_lightmap key: on because of the glow, colours from the glow's.
    EXPECT_TRUE(l.lightmap.enabled);
    EXPECT_EQ(l.lightmap.minHeight, 2.0f);
    EXPECT_EQ(l.lightmap.maxRadius, 48.0f);
    EXPECT_EQ(l.lightmap.minColor, (Rgb8{100, 50, 25}));
    EXPECT_EQ(l.lightmap.maxColor, (Rgb8{75, 37, 18}));
    EXPECT_EQ(l.lightmap.minAlpha, std::optional<std::uint8_t>(0x80));

    // A point light needs a radius; light_lightmap = true takes its defaults.
    file = read(kHeader +
                section("p", "LIGHT", 0,
                        "light_type = POINT\r\nlight_on = 1\r\nlight_color = 1, 2, 3\r\n"
                        "light_lightmap = yes\r\nlight_lightmap_max_radius = 9\r\nlight_radius = 12\r\n"));
    ASSERT_TRUE(file);
    EXPECT_EQ(file->root.type, NodeType::PointLight);
    EXPECT_EQ(file->root.light.radius, 12.0f);
    EXPECT_EQ(file->root.light.lightmap.minRadius, 5.0f);
    EXPECT_EQ(file->root.light.lightmap.maxRadius, 9.0f);
    EXPECT_EQ(file->root.light.lightmap.minColor, (Rgb8{0x80, 0x80, 0x80}));
    EXPECT_EQ(file->root.light.lightmap.minAlpha, std::optional<std::uint8_t>(0xff));
    EXPECT_FALSE(read(kHeader + section("p", "LIGHT", 0,
                                        "light_type = point\r\nlight_on = 1\r\n"
                                        "light_color = 1, 2, 3\r\n")));
    // A glow without a map fails the light.
    EXPECT_FALSE(read(kHeader + section("g", "LIGHT", 0,
                                        "light_type = fake\r\nlight_on = 1\r\n"
                                        "light_color = 1, 2, 3\r\nlight_glow = true\r\n"
                                        "light_glow_radius = 1\r\n")));
    // Spot cones in degrees, passed on as radians.
    file = read(kHeader + section("s", "LIGHT", 0,
                                  "light_type = spot\r\nlight_on = 1\r\nlight_color = 1, 2, 3\r\n"
                                  "light_lightmap = false\r\nlight_radius = 4\r\n"
                                  "light_innerangle = 30\r\nlight_outerangle = 45\r\n"));
    ASSERT_TRUE(file);
    EXPECT_FALSE(file->root.light.lightmap.set);
    EXPECT_FLOAT_EQ(file->root.light.innerAngleRadians(), 0.5235988f);
    EXPECT_EQ(file->root.light.outerAngle, 45.0f);
    EXPECT_FALSE(read(kHeader + section("x", "LIGHT", 0, "light_type = directional\r\n")));
}

// MA 0x4cff0, 0x4db60, 0x4d110, 0x4d9c0: the .bv section named after the node.
TEST(SceneFile, BoundsComeFromTheBvSectionOfTheNodesName) {
    const std::string node = kHeader + section("Root", "NODE", 1) + section("Part B", "NODE", 0);
    const std::string bv =
        "[fileinfo]\r\nfile_version = 1\r\n\r\n[root]\r\ncollidable = no\r\nvolumecoverschildren = yes\r\n"
        "bv = sphere, 1, 2, 3, 4\r\n\r\n[part b]\r\n"
        "bv = obb, 0, 0.5, 0,  2.5, 0.08, 2.5,  0.5, 0, 0.8,  0, 1, 0,  -0.8, 0, 0.5\r\n"
        "bv = sphere, 0, 0, 0, 1\r\n";
    std::string error;
    const auto file = readNodeFile(bytesOf(node), bytesOf(bv), &error);
    ASSERT_TRUE(file) << error;
    const auto& rb = file->root.bounds;
    ASSERT_TRUE(rb);
    EXPECT_EQ(rb->collidable, false);
    EXPECT_EQ(rb->volumeCoversChildren, true);
    ASSERT_EQ(rb->volumes.size(), 1u);
    EXPECT_EQ(rb->volumes[0].kind, BoundingVolumeDesc::Kind::Sphere);
    EXPECT_EQ(rb->volumes[0].radius, 4.0f);
    const auto& cb = file->root.children[0].bounds;
    ASSERT_TRUE(cb);
    ASSERT_EQ(cb->volumes.size(), 2u); // a compound volume
    EXPECT_EQ(cb->volumes[0].kind, BoundingVolumeDesc::Kind::Obb);
    EXPECT_EQ(cb->volumes[0].halfExtents[1], 0.08f);
    EXPECT_EQ(cb->volumes[0].axes[2][0], -0.8f);

    // One bad line leaves the node without a volume (but loads it).
    IniFile ini;
    ini.parse(std::string_view("[a]\r\nbv = sphere, 1, 2, 3, 4\r\nbv = box, 1\r\n[b]\r\nbv = sphere\r\n"));
    auto bounds = readNodeBounds(ini, "A");
    ASSERT_TRUE(bounds);
    EXPECT_TRUE(bounds->volumeError);
    EXPECT_TRUE(bounds->volumes.empty());
    bounds = readNodeBounds(ini, "b");
    ASSERT_TRUE(bounds);
    EXPECT_TRUE(bounds->volumeError);
    EXPECT_FALSE(readNodeBounds(ini, "c"));
}

// loadNodeTree follows child files relative to the including file, reads
// the .bv beside each file and finds the meshes' shadow twins.
TEST(SceneFile, TreesFollowChildFiles) {
    std::map<std::string, std::string> files;
    files["Models\\Tank\\Tank.NODE"] =
        kHeader + section("Tank", "NODE", 1, "child = \"Parts/Turret.node\"\r\n");
    files["Models\\Tank\\Parts\\Turret.node"] =
        kHeader + section("Turret", "3DOBJECT", 0, "num_meshes = 1\r\nmesh = \"Meshes/turret.mesh\"\r\n");
    files["Models\\Tank\\Parts\\Turret.bv"] =
        "[fileinfo]\r\nfile_version = 1\r\n[Turret]\r\nbv = sphere, 0, 1, 0, 2\r\n";
    files["Models\\Tank\\Parts\\shadow\\Meshes\\turret.mesh"] = "";
    NodeSource source;
    std::vector<std::string> asked;
    source.read = [&](const std::string& path) -> std::optional<std::vector<std::byte>> {
        const auto it = files.find(path);
        if (it == files.end())
            return std::nullopt;
        const auto b = bytesOf(it->second);
        return std::vector<std::byte>(b.begin(), b.end());
    };
    source.exists = [&](const std::string& path) {
        asked.push_back(path);
        return files.contains(path);
    };
    std::string error;
    const auto root = loadNodeTree("Models\\Tank\\Tank.NODE", source, &error);
    ASSERT_TRUE(root) << error;
    ASSERT_EQ(root->children.size(), 1u);
    const NodeDesc& turret = root->children[0];
    EXPECT_FALSE(turret.pending);
    EXPECT_EQ(turret.childFile, "Parts/Turret.node");
    EXPECT_EQ(turret.sourceFile, "Models\\Tank\\Parts\\Turret.node");
    EXPECT_EQ(root->sourceFile, "Models\\Tank\\Tank.NODE");
    ASSERT_TRUE(turret.bounds);
    EXPECT_EQ(turret.bounds->volumes[0].center[1], 1.0f);
    // "shadow/" + the mesh path, joined with the file's folder.
    EXPECT_NE(std::find(asked.begin(), asked.end(), "Models\\Tank\\Parts\\shadow\\Meshes\\turret.mesh"),
              asked.end());
    EXPECT_EQ(turret.shadowMesh, std::optional<std::string>("shadow/Meshes/turret.mesh"));

    files.erase("Models\\Tank\\Parts\\Turret.node");
    EXPECT_FALSE(loadNodeTree("Models\\Tank\\Tank.NODE", source, &error));
    EXPECT_NE(error.find("Turret.node: cannot open"), std::string::npos) << error;
}

// A child file that names itself (or an including file) is refused, where the
// original recurses until its stack runs out; a .bv that exists but does not
// open fails its file, as in the original.
TEST(SceneFile, TreesRefuseFilesThatIncludeThemselves) {
    std::map<std::string, std::string> files;
    files["a\\Loop.node"] =
        kHeader + section("Loop", "NODE", 2, "child = \"Inner.node\"\r\nchild = \"Inner.node\"\r\n");
    files["a\\Inner.node"] = kHeader + section("Inner", "NODE", 1, "child = \"LOOP.node\"\r\n");
    bool bvReadable = true;
    NodeSource source;
    source.read = [&](const std::string& path) -> std::optional<std::vector<std::byte>> {
        if (path.ends_with(".bv") && !bvReadable)
            return std::nullopt;
        const auto it = std::find_if(files.begin(), files.end(), [&](const auto& f) {
            return std::equal(f.first.begin(), f.first.end(), path.begin(), path.end(),
                              [](char x, char y) { return std::tolower(x) == std::tolower(y); });
        });
        if (it == files.end())
            return std::nullopt;
        const auto b = bytesOf(it->second);
        return std::vector<std::byte>(b.begin(), b.end());
    };
    source.exists = [&](const std::string& path) {
        return source.read(path).has_value() || path.ends_with(".bv");
    };
    std::string error;
    EXPECT_FALSE(loadNodeTree("a\\Loop.node", source, &error));
    bvReadable = false;
    files["a\\Inner.node"] = kHeader + section("Inner", "NODE", 0);
    EXPECT_FALSE(loadNodeTree("a\\Loop.node", source, &error));
    EXPECT_NE(error.find("Loop.bv: cannot open"), std::string::npos) << error;
    bvReadable = true;
    files["a\\Loop.bv"] = "[Loop]\r\nbv = sphere, 0, 0, 0, 1\r\n";
    files["a\\Inner.bv"] = "";
    ASSERT_TRUE(loadNodeTree("a\\Loop.node", source, &error)) << error;
    files["a\\Inner.node"] = kHeader + section("Inner", "NODE", 1, "child = \"LOOP.node\"\r\n");
    EXPECT_FALSE(loadNodeTree("a\\Loop.node", source, &error));
    EXPECT_NE(error.find("includes itself"), std::string::npos) << error;
}
