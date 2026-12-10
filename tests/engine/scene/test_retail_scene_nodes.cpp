// Unit E07 on the retail data: every .node file of Mission01 (and the .bv
// beside it) read by the scene nodes' loaders, compared with what the fmt
// reader (fmt::readNodeFile, fmt::loadNodeTree) makes of the same files
// (docs/parity/E07-scene.md). Skips without OPENMA_GAME_DATA.
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/scene/SceneNode.h"
#include "engine/scene/SceneNodeFactory.h"
#include "engine/spatial/BoundingVolume.h"
#include "fmt/IniFile.h"
#include "fmt/SceneFile.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/MgfArchive.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::node_flags;

namespace {

// The members of the archives a level runs with (its own, then Common.mgf),
// by lower-cased path without the leading separator.
struct Members {
    struct Entry {
        std::shared_ptr<const vfs::MgfArchive> archive;
        std::size_t index = 0;
    };
    std::map<std::string, Entry> byKey;
    std::vector<std::string> nodeFiles; // the level's own .node files, as stored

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
            byKey.emplace(key(path), Entry{archive, i});
            if (own && str::iendsWith(path, ".node"))
                nodeFiles.push_back(path);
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

std::string bvPathOf(const std::string& nodePath) {
    const auto dot = nodePath.rfind('.');
    return nodePath.substr(0, dot) + ".bv";
}

// Whether the factory loads the tree without a renderer: every node is a
// NODE, a switch, a 3DOBJECT or FACING without meshes (the meshes come from
// the renderer) or a light without a glow (the glow's map does); an ANIMNODE
// stops while the resource cache it finds its skeleton through is pending
// (unit E10's AnimationMgr).
bool loadsWithoutRenderer(const fmt::NodeDesc& root) {
    bool loads = true;
    fmt::forEachNode(root, [&](const fmt::NodeDesc& d, int) {
        switch (d.type) {
        case fmt::NodeType::Node:
        case fmt::NodeType::SwitchBasic:
        case fmt::NodeType::SwitchLod:
            break;
        case fmt::NodeType::Object3D:
        case fmt::NodeType::Facing:
            loads = loads && d.meshes.empty();
            break;
        case fmt::NodeType::PointLight:
        case fmt::NodeType::SpotLight:
        case fmt::NodeType::FakeLight:
            loads = loads && !d.light.glow;
            break;
        case fmt::NodeType::AnimNode:
            loads = false;
            break;
        }
    });
    return loads;
}

// The scene node type a descriptor's node is made as (SceneNode +0x1c).
SceneNodeType sceneTypeOf(fmt::NodeType type) {
    switch (type) {
    case fmt::NodeType::Node:
        return SceneNodeType::Node;
    case fmt::NodeType::Object3D:
        return SceneNodeType::Object3D;
    case fmt::NodeType::Facing:
        return SceneNodeType::Facing;
    case fmt::NodeType::AnimNode:
        return SceneNodeType::AnimNode;
    case fmt::NodeType::SwitchBasic:
        return SceneNodeType::SwitchBasic;
    case fmt::NodeType::SwitchLod:
        return SceneNodeType::SwitchLod;
    case fmt::NodeType::PointLight:
    case fmt::NodeType::SpotLight:
    case fmt::NodeType::FakeLight:
        return SceneNodeType::Light;
    }
    return SceneNodeType::Node;
}

// The volume a .bv line describes, against the one the node made (unit
// E18's classes, the local shape as the line gave it).
void expectVolume(const BoundingVolume& volume, const fmt::BoundingVolumeDesc& desc,
                  const std::string& name) {
    if (desc.kind == fmt::BoundingVolumeDesc::Kind::Sphere) {
        ASSERT_EQ(volume.kind(), VolumeKind::Sphere) << name;
        const Sphere& s = static_cast<const SphereVolume&>(volume).local();
        EXPECT_EQ(s.center, (Vec3{desc.center[0], desc.center[1], desc.center[2]})) << name;
        EXPECT_EQ(s.radius, desc.radius) << name;
    } else {
        ASSERT_EQ(volume.kind(), VolumeKind::Obb) << name;
        const Obb& b = static_cast<const OBBVolume&>(volume).local();
        EXPECT_EQ(b.center, (Vec3{desc.center[0], desc.center[1], desc.center[2]})) << name;
        EXPECT_EQ(b.extent, (Vec3{desc.halfExtents[0], desc.halfExtents[1], desc.halfExtents[2]})) << name;
        for (int i = 0; i < 3; ++i) {
            const auto& a = desc.axes[static_cast<std::size_t>(i)];
            EXPECT_EQ(b.axis[i], (Vec3{a[0], a[1], a[2]})) << name;
        }
    }
}

} // namespace

// MA 0x0004e780 SceneNode::LoadTransform and MA 0x0004cff0
// SceneNode::LoadBoundingVolume (with MA 0x0004db60 ParseBoundingVolume
// making unit E18's volumes) on every node section of every Mission01 .node
// file, against the fmt reader's description of the same section.
TEST(RetailSceneNodes, EveryMission01NodeLoadsItsTransformAndBoundsFlags) {
    MA_REQUIRE_GAME_DATA();
    const Members members = missionMembers();
    ASSERT_FALSE(members.nodeFiles.empty());
    int files = 0, nodes = 0, rotated = 0, withBounds = 0, nonCollidable = 0, covering = 0;
    int single = 0, compound = 0;
    for (const std::string& path : members.nodeFiles) {
        SCOPED_TRACE(path);
        const auto bytes = members.read(path);
        ASSERT_TRUE(bytes);
        const auto bvBytes = members.read(bvPathOf(path));
        std::string error;
        const auto desc = bvBytes ? fmt::readNodeFile(*bytes, std::span<const std::byte>(*bvBytes), &error)
                                  : fmt::readNodeFile(*bytes, std::nullopt, &error);
        ASSERT_TRUE(desc) << error;
        ++files;
        fmt::IniFile ini;
        ini.parse(*bytes);
        const float version = ini.getFileVersion();
        EXPECT_EQ(version, desc->fileVersion);
        fmt::IniFile bv;
        if (bvBytes)
            bv.parse(*bvBytes);
        // The node sections in file order (names can repeat without regard
        // to case, so they are walked, not looked up).
        ASSERT_TRUE(ini.findSection("[fileinfo]"));
        fmt::forEachNode(desc->root, [&](const fmt::NodeDesc& d, int) {
            if (d.pending)
                return;
            ++nodes;
            for (;;) {
                const auto header = ini.nextSection();
                ASSERT_TRUE(header) << d.section;
                if (*header == d.section)
                    break;
            }
            SceneNode node;
            ASSERT_TRUE(node.loadTransform(ini, version)) << d.section;
            EXPECT_EQ(node.name(), d.name);
            EXPECT_EQ(node.nameHash(), d.nameHash);
            const auto& t = d.transform;
            EXPECT_EQ(node.position(), (Vec3{t.position[0], t.position[1], t.position[2]})) << d.name;
            EXPECT_EQ(node.scale(), (Vec3{t.scale[0], t.scale[1], t.scale[2]})) << d.name;
            if (t.hasRotation()) {
                ++rotated;
                Transform expected;
                expected.setAxisAngle({t.rotAxis[0], t.rotAxis[1], t.rotAxis[2]}, t.rotAngle);
                EXPECT_EQ(node.rotation().flags(), expected.flags());
                EXPECT_EQ(node.rotation().matrix(), expected.matrix()) << d.name;
            } else {
                EXPECT_EQ(node.rotation().flags(), 0x203u) << d.name;
            }
            const bool unit = node.scale().nearlyEqual({1, 1, 1}, 0.0002f);
            EXPECT_EQ((node.flags() & kUnitScale) != 0, unit) << d.name;
            if (!bvBytes)
                return;
            SceneNode bounded;
            bounded.setName(d.name);
            EXPECT_TRUE(bounded.loadBoundingVolume(bv));
            const std::uint32_t f = bounded.flags();
            if (d.bounds) {
                ++withBounds;
                const bool collidable = d.bounds->collidable.value_or(true);
                nonCollidable += collidable ? 0 : 1;
                EXPECT_EQ((f & kCollidable) != 0, collidable) << d.name;
                EXPECT_EQ((f & kCollidableChildren) != 0, collidable) << d.name;
                const bool covers = d.bounds->volumeCoversChildren.value_or(false);
                covering += covers ? 1 : 0;
                EXPECT_EQ((f & kVolumeCoversChildren) != 0, covers) << d.name;
                const auto& volumes = d.bounds->volumes;
                if (d.bounds->volumeError || volumes.empty()) {
                    EXPECT_EQ(bounded.volume(), nullptr) << d.name;
                } else if (volumes.size() == 1) {
                    ++single;
                    ASSERT_NE(bounded.volume(), nullptr) << d.name;
                    expectVolume(*bounded.volume(), volumes[0], d.name);
                } else {
                    ++compound;
                    ASSERT_NE(bounded.volume(), nullptr) << d.name;
                    ASSERT_EQ(bounded.volume()->kind(), VolumeKind::Compound) << d.name;
                    const auto& parts = static_cast<const CompoundVolume&>(*bounded.volume());
                    ASSERT_EQ(parts.partCount(), static_cast<int>(volumes.size())) << d.name;
                    for (std::size_t i = 0; i < volumes.size(); ++i)
                        expectVolume(*parts.part(static_cast<int>(i)), volumes[i], d.name);
                }
                EXPECT_EQ((f & kNoVolume) != 0, bounded.volume() == nullptr) << d.name;
            } else {
                EXPECT_EQ(f, kInitial) << d.name;
            }
        });
    }
    EXPECT_EQ(files, static_cast<int>(members.nodeFiles.size()));
    // Mission01.mgf's own files: 381 .node files with 2,332 node sections;
    // 45 nodes are made not collidable by their .bv, 38 cover their children.
    EXPECT_EQ(files, 381);
    EXPECT_EQ(nodes, 2332);
    EXPECT_EQ(nonCollidable, 45);
    EXPECT_EQ(covering, 38);
    EXPECT_GT(rotated, 0);
    EXPECT_GT(withBounds, 0);
    EXPECT_GT(single, 0);
    RecordProperty("files", files);
    RecordProperty("singleVolumes", single);
    RecordProperty("compoundVolumes", compound);
    RecordProperty("nodes", nodes);
    RecordProperty("nonCollidable", nonCollidable);
    RecordProperty("covering", covering);
}

// MA 0x00050ae0 SceneNodeFactory::LoadNodeFile on Mission01's files through
// the engine's file layer (Common.mgf and Mission01.mgf mounted): the trees
// made only of NODE sections (the other node classes are other units',
// pending) load whole and match fmt::loadNodeTree; the others stop at their
// first node of another class.
TEST(RetailSceneNodes, Mission01NodeTreesLoadThroughTheFactory) {
    MA_REQUIRE_GAME_DATA();
    vfs::GameSource source = *test::gameSource();
    std::string error;
    std::vector<std::string> packages = vfs::bootPackagePaths();
    packages.push_back("D:\\Mission01.mgf");
    const auto files = vfs::mountPackages(source, packages, false, &error);
    ASSERT_TRUE(files) << error;
    const Members members = missionMembers();
    fmt::NodeSource nodeSource;
    nodeSource.read = [&](const std::string& p) { return members.read(p); };
    nodeSource.exists = [&](const std::string& p) { return members.read(p).has_value(); };
    SceneNodeFactory factory(nullptr, nullptr);
    factory.setFileManager(files.get());

    int whole = 0, stopped = 0, compared = 0;
    for (const std::string& path : members.nodeFiles) {
        SCOPED_TRACE(path);
        const auto desc = fmt::loadNodeTree(path, nodeSource, &error);
        ASSERT_TRUE(desc) << error;
        SceneNode* root = nullptr;
        const bool loaded = factory.loadNodeFile(path, &root);
        EXPECT_EQ(files->currentDirectory().get(), "\\");
        if (!loadsWithoutRenderer(*desc)) {
            EXPECT_FALSE(loaded);
            EXPECT_EQ(root, nullptr);
            ++stopped;
            continue;
        }
        ASSERT_TRUE(loaded);
        ASSERT_NE(root, nullptr);
        ++whole;
        // The same tree, node for node.
        std::function<void(const SceneNode*, const fmt::NodeDesc&)> compare = [&](const SceneNode* n,
                                                                                  const fmt::NodeDesc& d) {
            ++compared;
            EXPECT_EQ(n->type(), sceneTypeOf(d.type));
            EXPECT_EQ(n->name(), d.name);
            EXPECT_EQ(n->nameHash(), d.nameHash);
            EXPECT_EQ(n->position(),
                      (Vec3{d.transform.position[0], d.transform.position[1], d.transform.position[2]}));
            EXPECT_EQ(n->scale(), (Vec3{d.transform.scale[0], d.transform.scale[1], d.transform.scale[2]}));
            if (d.bounds && d.bounds->collidable) {
                EXPECT_EQ((n->flags() & kCollidable) != 0, *d.bounds->collidable);
            }
            ASSERT_EQ(n->children().size(), d.children.size()) << d.name;
            for (std::size_t i = 0; i < d.children.size(); ++i) {
                EXPECT_EQ(n->children()[i]->parent(), n);
                compare(n->children()[i], d.children[i]);
            }
        };
        compare(root, *desc);
        // The world matrices of the loaded tree: every node computed once.
        root->updateTransforms(true);
        root->destroyTree();
    }
    EXPECT_EQ(whole + stopped, static_cast<int>(members.nodeFiles.size()));
    // Without a renderer 24 trees load whole (NODE sections, switches and
    // lights without glows); the other 357 hold meshes, a glow or an ANIMNODE.
    EXPECT_EQ(whole, 24);
    EXPECT_EQ(stopped, 357);
    EXPECT_GE(compared, whole);
    RecordProperty("whole", whole);
    RecordProperty("stopped", stopped);
}
