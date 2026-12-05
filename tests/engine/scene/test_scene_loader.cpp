// Unit E07: the .node loader on synthetic files (docs/parity/E07-scene.md).
// Each test names the original function whose rule it checks.
#include "TestData.h"
#include "core/File.h"
#include "core/Pending.h"
#include "engine/scene/SceneNode.h"
#include "engine/scene/SceneNodeFactory.h"
#include "fmt/IniFile.h"
#include "vfs/FileManager.h"
#include "vfs/XdvdfsImage.h"

#include <gtest/gtest.h>

#include <limits>
#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::node_flags;

namespace {

// The engine's INI files end their lines with CR LF (IniFile::Parse splits on CR).
std::vector<std::byte> ini(std::string_view lines) {
    std::string text;
    for (char c : lines) {
        if (c == '\n')
            text += '\r';
        text += c;
    }
    return test::bytesOf(text);
}

// A file manager with one package, D:\test.mgf, holding `files`.
std::unique_ptr<vfs::FileManager> filesWith(const std::vector<test::MgfFile>& files) {
    auto manager = std::make_unique<vfs::FileManager>();
    auto image = vfs::XdvdfsImage::openImage(
        std::make_shared<MemoryFile>(test::makeXdvdfsImage({{"test.mgf", test::makeMgfArchive(files)}})),
        "test");
    EXPECT_TRUE(image);
    manager->mapDrive('D', image);
    EXPECT_TRUE(manager->addPackage("D:\\test.mgf"));
    return manager;
}

const char* const kGroup = R"([fileinfo]
file_version = 2

[Group]
type = NODE
position = 1, 2, 3
rot_axis = 0, 1, 0
rot_angle = 1.5707964
scale = 1, 1, 1
num_children = 2
child = "Part/Part.node"

[Inner]
type = node
position = 0, 0, 5
rot_axis = 1, 0, 0
rot_angle = 0.0001
scale = 2, 2, 2
num_children = 0
)";

const char* const kPart = R"([fileinfo]
file_version = 2
[PartRoot]
type = NODE
position = 0, 1, 0
rot_axis = 0, 0, 1
rot_angle = 0
scale = 1, 1, 1
num_children = 0
)";

const char* const kGroupBv = R"([fileinfo]
file_version = 1
[Inner]
collidable = no
volumecoverschildren = yes
bv = sphere, 0, 0, 0, 1
[Group]
collidable = yes
)";

} // namespace

// MA 0x00050ae0 SceneNodeFactory::LoadNodeFile, 0x00050a80 CreateAndLoad,
// 0x000506b0 CreateByTypeName, 0x0004c5a0 Load, 0x0004e780 LoadTransform,
// 0x0004cef0 LoadChildren, 0x0004cff0 LoadBoundingVolume
TEST(SceneLoader, LoadsANodeTreeWithAChildFileAndBounds) {
    const auto files = filesWith({{"\\Models\\Group\\Group.node", ini(kGroup)},
                                  {"\\Models\\Group\\Group.bv", ini(kGroupBv)},
                                  {"\\Models\\Group\\Part\\Part.node", ini(kPart)}});
    SceneNodeFactory factory(nullptr, nullptr);
    factory.setFileManager(files.get());
    SceneNode* root = nullptr;
    ASSERT_TRUE(factory.loadNodeFile("Models\\Group\\Group.node", &root));
    ASSERT_NE(root, nullptr);
    EXPECT_EQ(files->currentDirectory().get(), "\\") << "the file's folder is popped";
    EXPECT_EQ(root->name(), "Group");
    EXPECT_EQ(root->type(), SceneNodeType::Node);
    EXPECT_EQ(root->position(), (Vec3{1, 2, 3}));
    EXPECT_EQ(root->rotation().flags(), Transform::kAxisAngle | Transform::kDirty);
    EXPECT_NE(root->flags() & kUnitScale, 0u);
    EXPECT_NE(root->flags() & (kCollidable | kCollidableChildren), 0u);
    // The child line first, then the next section.
    ASSERT_EQ(root->children().size(), 2u);
    SceneNode* part = root->children()[0];
    SceneNode* inner = root->children()[1];
    EXPECT_EQ(part->name(), "PartRoot");
    EXPECT_EQ(part->position(), (Vec3{0, 1, 0}));
    EXPECT_EQ(part->parent(), root);
    EXPECT_EQ(inner->name(), "Inner");
    EXPECT_EQ(inner->rotation().flags(), 0x203u) << "|rot_angle| <= 0.0002: no rotation";
    EXPECT_EQ(inner->flags() & kUnitScale, 0u);
    EXPECT_EQ(inner->flags() & (kCollidable | kCollidableChildren), 0u);
    EXPECT_NE(inner->flags() & kVolumeCoversChildren, 0u);
    // One sphere line: a SphereVolume (unit E18) of the .bv's sphere.
    ASSERT_NE(inner->volume(), nullptr);
    ASSERT_EQ(inner->volume()->kind(), VolumeKind::Sphere);
    const auto& sphere = static_cast<const SphereVolume&>(*inner->volume());
    EXPECT_EQ(sphere.local().center, (Vec3{0, 0, 0}));
    EXPECT_EQ(sphere.local().radius, 1.0f);
    EXPECT_EQ(inner->flags() & kNoVolume, 0u);
    EXPECT_NE(inner->flags() & kVolumeSet, 0u);
    // The part's file has no .bv.
    EXPECT_EQ(part->flags() & (kCollidable | kCollidableChildren), kCollidable | kCollidableChildren);
    // World matrices: the rotation turns the inner node's offset.
    root->updateTransforms(true);
    const Vec3 world = inner->worldPosition();
    EXPECT_NEAR(world.x, 1.0f + 5.0f, 1e-5f);
    EXPECT_NEAR(world.y, 2.0f, 1e-5f);
    EXPECT_NEAR(world.z, 3.0f, 1e-5f);
    // UpdateBounds: the volume's world sphere at the node's position (a
    // SphereVolume keeps its radius), merged into the parent's.
    EXPECT_EQ(inner->worldSphere().center, world);
    EXPECT_EQ(inner->worldSphere().radius, 1.0f);
    EXPECT_GE(root->worldSphere().radius, 1.0f);
    root->destroyTree();
}

// MA 0x00050ae0: file_version below 2 is refused; MA 0x0004cef0: no
// num_children fails the node; MA 0x000506b0: an unknown type fails.
TEST(SceneLoader, RefusesWhatTheOriginalRefuses) {
    const auto files = filesWith(
        {{"\\a.node", ini("[fileinfo]\nfile_version = 1\n[A]\ntype = NODE\nposition = 0, 0, 0\n"
                          "rot_axis = 0, 1, 0\nrot_angle = 0\nscale = 1, 1, 1\nnum_children = 0\n")},
         {"\\b.node", ini("[fileinfo]\nfile_version = 2\n[B]\ntype = NODE\nposition = 0, 0, 0\n"
                          "rot_axis = 0, 1, 0\nrot_angle = 0\nscale = 1, 1, 1\n")},
         {"\\c.node", ini("[fileinfo]\nfile_version = 2\n[C]\ntype = TEAPOT\nposition = 0, 0, 0\n"
                          "rot_axis = 0, 1, 0\nrot_angle = 0\nscale = 1, 1, 1\nnum_children = 0\n")},
         {"\\d.node", ini("[fileinfo]\nfile_version = 2\n[D]\ntype = NODE\nposition = 0, 0\n"
                          "rot_axis = 0, 1, 0\nrot_angle = 0\nscale = 1, 1, 1\nnum_children = 0\n")},
         {"\\e.node", ini("[fileinfo]\nfile_version = 2\n[E]\nposition = 0, 0, 0\n"
                          "rot_axis = 0, 1, 0\nrot_angle = 0\nscale = 1, 1, 1\nnum_children = 0\n")}});
    SceneNodeFactory factory(nullptr, nullptr);
    factory.setFileManager(files.get());
    for (const char* name : {"a.node", "b.node", "c.node", "d.node", "missing.node"}) {
        SceneNode* node = reinterpret_cast<SceneNode*>(1);
        EXPECT_FALSE(factory.loadNodeFile(name, &node)) << name;
        EXPECT_EQ(node, nullptr) << name;
    }
    // No type: 3DOBJECT (unit E08's Object3D), whose LoadMeshes (MA
    // 0x000554d0) fails without its num_meshes key.
    SceneNode* node = reinterpret_cast<SceneNode*>(1);
    EXPECT_FALSE(factory.loadNodeFile("e.node", &node));
    EXPECT_EQ(node, nullptr);
}

// MA 0x0004e780 SceneNode::LoadTransform: version 1 takes the name key.
TEST(SceneLoader, VersionOneNamesTheNodeByItsNameKey) {
    fmt::IniFile file;
    file.parse(ini("[Section]\nname = \"Old Name\"\nposition = 1, 1, 1\nrot_axis = 0, 1, 0\n"
                   "rot_angle = -0.5\nscale = 1, 2, 1\n"));
    ASSERT_TRUE(file.findSection("[Section]"));
    SceneNode node;
    ASSERT_TRUE(node.loadTransform(file, 1.0f));
    EXPECT_EQ(node.name(), "Old Name");
    EXPECT_EQ(node.rotation().flags(), Transform::kAxisAngle | Transform::kDirty);
    EXPECT_EQ(node.scale(), (Vec3{1, 2, 1}));
    fmt::IniFile noName;
    noName.parse(ini("[S]\nposition = 1, 1, 1\n"));
    ASSERT_TRUE(noName.findSection("[S]"));
    SceneNode other;
    EXPECT_FALSE(other.loadTransform(noName, 1.0f));
}

// MA 0x0004e780 SceneNode::LoadTransform: the version test is "below 2"
// (fcomp, then jp to the version 2 path), so a NaN version names the node by
// its section, like version 2.
TEST(SceneLoader, NanVersionNamesTheNodeByItsSection) {
    fmt::IniFile file;
    file.parse(ini("[Section]\nname = \"Old Name\"\nposition = 1, 1, 1\nrot_axis = 0, 1, 0\n"
                   "rot_angle = 0\nscale = 1, 1, 1\n"));
    ASSERT_TRUE(file.findSection("[Section]"));
    SceneNode node;
    ASSERT_TRUE(node.loadTransform(file, std::numeric_limits<float>::quiet_NaN()));
    EXPECT_EQ(node.name(), "Section");
}

// MA 0x0004db60 SceneNode::ParseBoundingVolume: an unknown kind or a short
// line gives no volume; one good line gives its volume (MA 0x0004d9c0
// Volume::ParseOBB into an OBBVolume), two or more a CompoundVolume of the
// parts in order, and a bad line among them no volume at all.
TEST(SceneLoader, BoundingVolumeLines) {
    fmt::IniFile bv;
    bv.parse(
        ini("[A]\nbv = cube, 1, 2, 3\n[B]\nbv = obb, 1, 2, 3\n[C]\nbv = obb, 0, 0, 0, 1, 2, 3, 1, 0, 0, "
            "0, 1, 0, 0, 0, 1\n[D]\nbv = sphere, 1, 2, 3, 4\nbv = obb, 0, 0, 0, 1, 1, 1, 1, 0, 0, 0, 1, 0, "
            "0, 0, 1\n[E]\nbv = sphere, 1, 2, 3, 4\nbv = sphere, 1, 2\n"));
    SceneNode node;
    ASSERT_TRUE(bv.findSection("[A]"));
    EXPECT_EQ(node.parseBoundingVolume(bv), nullptr);
    ASSERT_TRUE(bv.findSection("[B]"));
    EXPECT_EQ(node.parseBoundingVolume(bv), nullptr);
    ASSERT_TRUE(bv.findSection("[C]"));
    const auto obb = node.parseBoundingVolume(bv);
    ASSERT_NE(obb, nullptr);
    ASSERT_EQ(obb->kind(), VolumeKind::Obb);
    EXPECT_EQ(static_cast<const OBBVolume&>(*obb).local().extent, (Vec3{1, 2, 3}));
    ASSERT_TRUE(bv.findSection("[D]"));
    const auto compound = node.parseBoundingVolume(bv);
    ASSERT_NE(compound, nullptr);
    ASSERT_EQ(compound->kind(), VolumeKind::Compound);
    const auto& parts = static_cast<const CompoundVolume&>(*compound);
    ASSERT_EQ(parts.partCount(), 2);
    EXPECT_EQ(parts.part(0)->kind(), VolumeKind::Sphere);
    EXPECT_EQ(parts.part(1)->kind(), VolumeKind::Obb);
    ASSERT_TRUE(bv.findSection("[E]"));
    EXPECT_EQ(node.parseBoundingVolume(bv), nullptr);
}
