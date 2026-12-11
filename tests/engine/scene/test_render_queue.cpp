// Unit E08: the render queue, its three lists, its sort strategies and its
// flushes (docs/parity/E08-scene-rendering.md). The renderer (unit E03) is
// made but not initialised: the order is read from the items' own log. Each test names
// the original function whose rule it checks.
#include "RenderTestNodes.h"
#include "core/Math.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/CameraNode.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/RenderQueue.h"
#include "engine/scene/SceneMgr.h"

#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::test;
using namespace ma::engine::node_flags;

namespace {

const void* fakeKey(std::uintptr_t value) {
    return reinterpret_cast<const void*>(value);
}

// The fake keys stand for meshes made in the order of their values.
RenderQueueItem item(SceneNode* node, float distSq, std::int32_t meshCount = 100, const void* key = nullptr) {
    RenderQueueItem i;
    i.node = node;
    i.distSq = distSq;
    i.meshCount = meshCount;
    i.key = key;
    i.keySerial = reinterpret_cast<std::uintptr_t>(key);
    return i;
}

std::vector<SceneNode*> nodesOf(const std::vector<RenderQueueItem>& items) {
    std::vector<SceneNode*> nodes;
    for (const RenderQueueItem& i : items)
        nodes.push_back(i.node);
    return nodes;
}

} // namespace

// MA 0x000563b0 RenderQueue::RenderQueue and the strategies' constructors
TEST(RenderQueue, ConstructorDefaults) {
    RenderQueue queue(nullptr);
    EXPECT_TRUE(queue.enabled());
    EXPECT_FALSE(queue.lightmapPassEnabled());
    EXPECT_EQ(queue.strategy(), RenderQueue::kByMesh);
    ASSERT_EQ(queue.strategies().size(), 4u);
    EXPECT_EQ(queue.strategies()[0]->name(), "No sorting");
    EXPECT_EQ(queue.strategies()[1]->name(), "Front to back");
    EXPECT_EQ(queue.strategies()[2]->name(), "Back to front");
    EXPECT_EQ(queue.strategies()[3]->name(), "By mesh");
    EXPECT_GE(queue.opaqueItems().capacity(), 1024u);
    EXPECT_GE(queue.lightmapPassItems().capacity(), 1024u);
    EXPECT_GE(queue.transparentItems().capacity(), 256u);
}

// MA 0x0005a2a0, 0x0005a320, 0x0005a3d0: the three comparisons. Where the
// original compares addresses (a node's, a mesh's), OpenMA compares the
// order they were made in (SceneNode::serial, mgMesh::serial), the same in
// every run.
TEST(RenderQueue, TheStrategiesCompareAsTheOriginal) {
    SceneNode older;
    SceneNode newer;
    ASSERT_LT(older.serial(), newer.serial());
    SceneNode* lo = &older;
    SceneNode* hi = &newer;
    EXPECT_TRUE(FrontToBackSort::before(item(hi, 1), item(lo, 2)));
    EXPECT_FALSE(FrontToBackSort::before(item(hi, 2), item(lo, 2)));
    // Back to front: farther first; within 0.001 the higher address first
    // (OpenMA: the node made later).
    EXPECT_TRUE(BackToFrontSort::before(item(lo, 3), item(hi, 2)));
    EXPECT_TRUE(BackToFrontSort::before(item(hi, 2.0f), item(lo, 2.0005f)));
    EXPECT_FALSE(BackToFrontSort::before(item(lo, 2.0005f), item(hi, 2.0f)));
    EXPECT_TRUE(BackToFrontSort::before(item(lo, 2.002f), item(hi, 2.0f)));
    // By mesh: the count (signed), the first mesh's address (OpenMA: the
    // order the meshes were made in), the distance.
    EXPECT_TRUE(ByMeshSort::before(item(lo, 9, 1, fakeKey(0x20)), item(lo, 1, 2, fakeKey(0x10))));
    EXPECT_TRUE(ByMeshSort::before(item(lo, 9, 1, fakeKey(0x10)), item(lo, 1, 1, fakeKey(0x20))));
    EXPECT_TRUE(ByMeshSort::before(item(lo, 1, 1, fakeKey(0x10)), item(lo, 9, 1, fakeKey(0x10))));
    EXPECT_FALSE(ByMeshSort::before(item(lo, 1, 1, fakeKey(0x10)), item(hi, 1, 1, fakeKey(0x10))));
}

// MA 0x00056030 RenderQueue::AddItem
TEST(RenderQueue, AddItemSortsItemsIntoTheThreeLists) {
    RenderQueue queue(nullptr);
    ItemNode opaque("opaque", nullptr);
    ItemNode glass("glass", nullptr);
    glass.transparent = true;
    ItemNode road("road", nullptr);
    road.shadow = Object3D::kShadowLightmapPass;
    EXPECT_TRUE(queue.addItem(item(&opaque, 1)));
    EXPECT_TRUE(queue.addItem(item(&glass, 1)));
    EXPECT_TRUE(queue.addItem(item(&road, 1)));
    EXPECT_EQ(nodesOf(queue.opaqueItems()), (std::vector<SceneNode*>{&opaque, &road}))
        << "the lightmap pass is off";
    EXPECT_EQ(nodesOf(queue.transparentItems()), std::vector<SceneNode*>{&glass});
    queue.setLightmapPassEnabled(true);
    EXPECT_TRUE(queue.addItem(item(&road, 1)));
    EXPECT_EQ(nodesOf(queue.lightmapPassItems()), std::vector<SceneNode*>{&road});
    // A transparent item goes to the transparent list whatever its shadow type.
    glass.shadow = Object3D::kShadowLightmapPass;
    EXPECT_TRUE(queue.addItem(item(&glass, 1)));
    EXPECT_EQ(queue.transparentItems().size(), 2u);
}

// MA 0x000560b0 RenderQueue::Submit: (dz dz + dx dx) + dy dy of the offset
// to the camera; 100 meshes and no key for a node that is not an Object3D;
// an Object3D's mesh count and first mesh.
TEST(RenderQueue, SubmitMeasuresTheSquaredDistance) {
    RenderQueue queue(nullptr);
    CameraNode camera(nullptr);
    camera.setPosition({1, 2, 3});
    camera.updateTransforms(true);
    ItemNode node("n", nullptr);
    node.setPosition({4, 6, 3});
    node.updateTransforms(true);
    queue.submit(&node, &camera);
    ASSERT_EQ(queue.opaqueItems().size(), 1u);
    EXPECT_EQ(queue.opaqueItems()[0].distSq, 25.0f);
    EXPECT_EQ(queue.opaqueItems()[0].meshCount, 100);
    EXPECT_EQ(queue.opaqueItems()[0].key, nullptr);
    EXPECT_EQ(queue.opaqueItems()[0].keySerial, 0u);
    auto* object = new Object3D(nullptr);
    mgMesh* first = new IndexedTriangleListMesh(nullptr); // unit E04's, kept alive by the test
    mgMesh* second = new IndexedTriangleListMesh(nullptr);
    first->addRef();
    second->addRef();
    object->addMesh(first, true);
    object->addMesh(second, true);
    object->updateTransforms(true);
    queue.submit(object, &camera);
    ASSERT_EQ(queue.opaqueItems().size(), 2u);
    EXPECT_EQ(queue.opaqueItems()[1].meshCount, 2);
    EXPECT_EQ(queue.opaqueItems()[1].key, first);
    EXPECT_EQ(queue.opaqueItems()[1].keySerial, first->serial()); // OpenMA
    EXPECT_LT(first->serial(), second->serial());
    EXPECT_EQ(queue.opaqueItems()[1].distSq, 14.0f);
    object->destroyTree();
}

// MA 0x000560b0: a disabled queue, or a node with the bypass bit (9), draws
// at once.
TEST(RenderQueue, SubmitDrawsAtOnceWhenDisabledOrBypassed) {
    DrawLog log;
    RenderQueue queue(nullptr);
    CameraNode camera(nullptr);
    ItemNode bypass("bypass", &log);
    bypass.setFlags(bypass.flags() | kBypassQueue);
    queue.submit(&bypass, &camera);
    queue.setEnabled(false);
    ItemNode plain("plain", &log);
    queue.submit(&plain, &camera);
    EXPECT_EQ(log.entries, (std::vector<std::string>{"render bypass", "render plain"}));
    EXPECT_TRUE(queue.opaqueItems().empty());
    EXPECT_FALSE(queue.flush(nullptr, 0.0f));
    EXPECT_FALSE(queue.flushSortedAlpha());
}

// MA 0x000558b0 RenderQueue::Flush: the opaque list by mesh, the last
// terrain node held back; the lightmap-pass list drawn, then drawn again in
// its second pass; then the terrain; the lists emptied.
TEST(RenderQueue, FlushDrawsByMeshThenTheLightmapPassThenTheTerrain) {
    mgD3DRenderer d3d; // Renderer::Get's singleton for the lightmap pass, not initialised
    DrawLog log;
    SceneMgr sceneMgr(nullptr);
    RenderQueue queue(&sceneMgr);
    queue.setLightmapPassEnabled(true);
    ItemNode a("a", &log), b("b", &log), c("c", &log), d("d", &log);
    ItemNode t1("t1", &log), t2("t2", &log);
    t1.setNodeType(SceneNodeType::Terrain);
    t2.setNodeType(SceneNodeType::Terrain);
    ItemNode l1("l1", &log), l2("l2", &log);
    l1.shadow = l2.shadow = Object3D::kShadowLightmapPass;
    queue.addItem(item(&a, 5, 2, fakeKey(0x10)));
    queue.addItem(item(&t1, 50));
    queue.addItem(item(&l1, 7));
    queue.addItem(item(&b, 9, 1, fakeKey(0x20)));
    queue.addItem(item(&c, 7, 1, fakeKey(0x10)));
    queue.addItem(item(&t2, 40));
    queue.addItem(item(&l2, 1));
    queue.addItem(item(&d, 3, 1, fakeKey(0x10)));
    EXPECT_TRUE(queue.flush(nullptr, 0.0f));
    EXPECT_EQ(log.entries,
              (std::vector<std::string>{"render d", "render c", "render b", "render a", "render l1",
                                        "render l2", "lightmap l1", "lightmap l2", "render t1"}));
    EXPECT_TRUE(queue.opaqueItems().empty());
    EXPECT_TRUE(queue.lightmapPassItems().empty());
    // Another strategy: front to back.
    log.entries.clear();
    queue.setStrategy(RenderQueue::kFrontToBack);
    queue.addItem(item(&a, 5));
    queue.addItem(item(&b, 1));
    queue.addItem(item(&c, 3));
    queue.flush(nullptr, 0.0f);
    EXPECT_EQ(log.entries, (std::vector<std::string>{"render b", "render c", "render a"}));
}

// MA 0x000565b0 RenderQueue::FlushSortedAlpha: back to front, within 0.001
// the higher node address first (OpenMA: the node made later).
TEST(RenderQueue, FlushSortedAlphaDrawsBackToFront) {
    DrawLog log;
    RenderQueue queue(nullptr);
    ItemNode near("near", &log), far("far", &log), mid("mid", &log), twinA("twinA", &log),
        twinB("twinB", &log);
    for (ItemNode* n : {&near, &far, &mid, &twinA, &twinB})
        n->transparent = true;
    queue.addItem(item(&near, 10));
    queue.addItem(item(&twinA, 20.0005f));
    queue.addItem(item(&far, 30));
    queue.addItem(item(&twinB, 20.0f));
    queue.addItem(item(&mid, 25));
    EXPECT_TRUE(queue.flushSortedAlpha());
    EXPECT_EQ(log.entries, (std::vector<std::string>{"render far", "render mid", "render twinB", "render twinA",
                                                     "render near"}));
    EXPECT_TRUE(queue.transparentItems().empty());
}

// OpenMA: the tie-break of the alpha list follows the order the nodes were
// made in, wherever the allocator put them. It compared their addresses, as
// the original does: an explosion's emitters share their effect's position,
// and in two runs of one input recording their blending order changed with
// the host's heap (docs/parity/E08-scene-rendering.md).
TEST(RenderQueue, AlphaTiesDoNotDependOnAddresses) {
    DrawLog log;
    RenderQueue queue(nullptr);
    std::array<std::optional<ItemNode>, 2> slots;
    slots[1].emplace("first", &log); // made first, at the higher address
    slots[0].emplace("second", &log);
    ASSERT_GT(static_cast<SceneNode*>(&*slots[1]), static_cast<SceneNode*>(&*slots[0]));
    for (std::optional<ItemNode>& node : slots)
        node->transparent = true;
    for (const bool firstAdded : {true, false}) {
        log.entries.clear();
        queue.addItem(item(&*slots[firstAdded ? 1 : 0], 20.0f));
        queue.addItem(item(&*slots[firstAdded ? 0 : 1], 20.0004f));
        EXPECT_TRUE(queue.flushSortedAlpha());
        EXPECT_EQ(log.entries, (std::vector<std::string>{"render second", "render first"}));
    }
}
