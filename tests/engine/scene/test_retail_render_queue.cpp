// Unit E08 on the retail data: Mission01's scene trees, one Object3D for
// each .node file's root (at its position, with its meshes and its .bv
// sphere), filed static in the world's loose quadtree (origin 0, side 4096,
// 8 levels), collected and submitted by the scene renderer and sorted by
// mesh as RenderQueue::Flush sorts them. The renderer (unit E03) is made but
// not initialised and the meshes are pending (unit E04): the meshes are interned addresses, so the
// "by mesh" key is the same in every run. Two runs on fresh objects give
// the same order, and every item's distance is the original's formula
// (docs/parity/E08-scene-rendering.md). Skips without OPENMA_GAME_DATA.
#include "TestData.h"
#include "core/Math.h"
#include "core/StringUtil.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/CameraNode.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/RenderQueue.h"
#include "engine/scene/SceneRenderer.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/Frustum.h"
#include "engine/spatial/LQTSDS.h"
#include "fmt/SceneFile.h"
#include "vfs/MgfArchive.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

struct Root {
    std::string name;
    Vec3 position;
    std::vector<std::string> meshes; // the tree's, in file order
    std::optional<Sphere> sphere;    // the root's first .bv sphere
};

std::vector<Root> missionRoots() {
    std::vector<Root> roots;
    const auto archive = test::gameArchive("Mission01.mgf");
    EXPECT_TRUE(archive);
    if (!archive)
        return roots;
    std::map<std::string, std::size_t> byPath;
    for (std::size_t i = 0; i < archive->entries().size(); ++i)
        byPath.emplace(str::lower(archive->entryPath(i)), i);
    auto read = [&](const std::string& path) -> std::optional<std::vector<std::byte>> {
        const auto it = byPath.find(str::lower(path));
        if (it == byPath.end())
            return std::nullopt;
        const auto file = archive->openEntry(archive->entries()[it->second]);
        if (!file)
            return std::nullopt;
        return file->readAll();
    };
    for (const auto& [lowered, index] : byPath) {
        if (!str::iendsWith(lowered, ".node"))
            continue;
        const std::string path = archive->entryPath(index);
        const auto bytes = read(path);
        if (!bytes)
            continue;
        const auto bv = read(path.substr(0, path.size() - 5) + ".bv");
        const auto desc = bv ? fmt::readNodeFile(*bytes, std::span<const std::byte>(*bv))
                             : fmt::readNodeFile(*bytes, std::nullopt);
        if (!desc)
            continue;
        Root root;
        root.name = path;
        const auto& p = desc->root.transform.position;
        root.position = {p[0], p[1], p[2]};
        fmt::forEachNode(desc->root, [&](const fmt::NodeDesc& node, int) {
            for (const std::string& mesh : node.meshes)
                root.meshes.push_back(str::lower(mesh));
        });
        if (desc->root.bounds) {
            for (const fmt::BoundingVolumeDesc& v : desc->root.bounds->volumes) {
                if (v.kind == fmt::BoundingVolumeDesc::Kind::Sphere) {
                    root.sphere = Sphere{Vec3{v.center[0], v.center[1], v.center[2]}, v.radius};
                    break;
                }
            }
        }
        roots.push_back(std::move(root));
    }
    return roots;
}

// One run: the queue's opaque items after the by-mesh sort, as text.
std::vector<std::string> queueOrder(const std::vector<Root>& roots,
                                    const std::map<std::string, mgMesh*>& keys, const Vec3& eye) {
    LQTSDS sds(Vec3{0, 0, 0}, 4096.0f, 8);
    std::vector<Object3D*> nodes;
    std::map<const SceneNode*, std::string> names;
    for (const Root& root : roots) {
        auto* object = new Object3D(nullptr);
        object->setName(root.name);
        for (const std::string& mesh : root.meshes)
            object->addMesh(keys.at(mesh), true);
        if (root.sphere)
            object->setBoundingVolume(std::make_unique<SphereVolume>(*root.sphere), false);
        object->setPosition(root.position);
        object->updateTransforms(true);
        object->setSdsHandle(
            sds.insert(object, object->worldSphere().center, object->worldSphere().radius, kSdsStatic));
        names[object] = root.name;
        nodes.push_back(object);
    }
    CameraNode camera(nullptr);
    camera.setPosition(eye);
    camera.updateTransforms(true);
    mgD3DRenderer d3d; // unit E03, not initialised
    SceneRenderer renderer(nullptr, &d3d);
    std::vector<SceneNode*> visible;
    renderer.collectVisible(&sds, Frustum{}, visible);
    EXPECT_EQ(visible.size(), nodes.size()) << "static nodes are filed at the root";
    renderer.submitVisible(visible, &camera);
    std::vector<RenderQueueItem> items = renderer.queue()->opaqueItems();
    ByMeshSort().sort(items);
    std::vector<std::string> order;
    for (const RenderQueueItem& item : items) {
        // The original's distance: the offset stored as floats, (z z + x x) + y y.
        const Vec3 at = item.node->worldPosition();
        const float dx = eye.x - at.x;
        const float dy = eye.y - at.y;
        const float dz = eye.z - at.z;
        const float distSq = static_cast<float>(
            (static_cast<double>(dz) * dz + static_cast<double>(dx) * dx) + static_cast<double>(dy) * dy);
        EXPECT_EQ(item.distSq, distSq) << names[item.node];
        std::ostringstream line;
        line << names[item.node] << ' ' << item.meshCount << ' ' << reinterpret_cast<std::uintptr_t>(item.key)
             << ' ' << item.distSq;
        order.push_back(line.str());
    }
    for (std::size_t i = 1; i < items.size(); ++i)
        EXPECT_FALSE(ByMeshSort::before(items[i], items[i - 1])) << "sorted at " << i;
    for (Object3D* node : nodes)
        node->destroyTree();
    return order;
}

} // namespace

TEST(RetailRenderQueue, Mission01QueueOrderIsTheSameEveryRun) {
    MA_REQUIRE_GAME_DATA();
    const std::vector<Root> roots = missionRoots();
    ASSERT_GT(roots.size(), 100u);
    // The meshes, one per name (unit E04's, without data; the test keeps a
    // reference to each).
    std::map<std::string, mgMesh*> keys;
    for (const Root& root : roots) {
        for (const std::string& mesh : root.meshes) {
            if (keys.contains(mesh))
                continue;
            mgMesh* m = new IndexedTriangleListMesh(nullptr);
            m->addRef();
            keys.emplace(mesh, m);
        }
    }
    // A view from above the middle of the level's roots.
    Vec3 middle;
    for (const Root& root : roots)
        middle += root.position * (1.0f / static_cast<float>(roots.size()));
    middle.y += 100.0f;
    const std::vector<std::string> first = queueOrder(roots, keys, middle);
    const std::vector<std::string> second = queueOrder(roots, keys, middle);
    ASSERT_EQ(first.size(), roots.size());
    EXPECT_EQ(first, second);
    for (auto& [name, mesh] : keys)
        mesh->release();
}
