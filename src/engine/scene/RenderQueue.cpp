#include "engine/scene/RenderQueue.h"

#include "engine/core/StlSort.h"
#include "engine/scene/E07Pending.h"
#include "engine/scene/E08Pending.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"

#include <functional>

namespace ma::engine {

namespace {

// The render item of a queued node (SceneNode::getInterface(1)). The
// original calls through what the slot gave without a check; every node in
// the queue gave one when the cull pass submitted it.
RenderItem* renderItemOf(SceneNode* node) {
    void* item = nullptr;
    node->getInterface(1, &item);
    return static_cast<RenderItem*>(item);
}

void renderNode(SceneNode* node) {
    if (RenderItem* item = renderItemOf(node))
        item->render(); // slot 1
}

// MA 0x002ec0bc: the lightmap pass's extra Z bias.
constexpr float kLightmapPassZBias = 16.0f;
// MA 0x002eca58 (a double): the distances BackToFrontSort calls equal.
constexpr double kSameDistance = 0.001;

} // namespace

// --- the strategies -----------------------------------------------------------------------------

// MA 0x000561b0 NoSortStrategy::NoSortStrategy
NoSortStrategy::NoSortStrategy() {
    m_name = "No sorting";
}

// MA 0x00056230 FrontToBackSort::FrontToBackSort
FrontToBackSort::FrontToBackSort() {
    m_name = "Front to back";
}

// MA 0x0005a2a0 FrontToBackSort::InsertStep (the comparison)
bool FrontToBackSort::before(const RenderQueueItem& a, const RenderQueueItem& b) {
    return a.distSq < b.distSq;
}

// MA 0x0005afe0 FrontToBackSort::Sort, MA 0x0005aef0 std_sort_FrontToBack
// and its helpers (engine/core/StlSort.h)
void FrontToBackSort::sort(std::vector<RenderQueueItem>& items) {
    stlport::sort(items.begin(), items.end(), &FrontToBackSort::before);
}

// MA 0x000562b0 BackToFrontSort::BackToFrontSort
BackToFrontSort::BackToFrontSort() {
    m_name = "Back to front";
}

// MA 0x0005a320 BackToFrontSort::InsertStep (the comparison): the difference
// is stored as a float before Math::Abs; within 0.001 (a double) the node
// with the higher address goes first.
bool BackToFrontSort::before(const RenderQueueItem& a, const RenderQueueItem& b) {
    const float diff = a.distSq - b.distSq;
    if (math::abs(diff) < kSameDistance)
        return std::greater<const SceneNode*>{}(a.node, b.node);
    return a.distSq > b.distSq;
}

// MA 0x0005b000 BackToFrontSort::Sort, MA 0x0005af40 std_sort_BackToFront
void BackToFrontSort::sort(std::vector<RenderQueueItem>& items) {
    stlport::sort(items.begin(), items.end(), &BackToFrontSort::before);
}

// MA 0x00056330 ByMeshSort::ByMeshSort
ByMeshSort::ByMeshSort() {
    m_name = "By mesh";
}

// MA 0x0005a3d0 ByMeshSort::InsertStep (the comparison, also out of line as
// MA 0x00059600): the mesh count
// (signed), then the first mesh's address (unsigned), then the distance.
bool ByMeshSort::before(const RenderQueueItem& a, const RenderQueueItem& b) {
    if (a.meshCount != b.meshCount)
        return a.meshCount < b.meshCount;
    if (a.key != b.key)
        return std::less<const void*>{}(a.key, b.key);
    return a.distSq < b.distSq;
}

// MA 0x0005b020 ByMeshSort::Sort, MA 0x0005af90 std_sort_ByMesh
void ByMeshSort::sort(std::vector<RenderQueueItem>& items) {
    stlport::sort(items.begin(), items.end(), &ByMeshSort::before);
}

// --- the queue ------------------------------------------------------------------------------

// MA 0x000563b0 RenderQueue::RenderQueue: the lists reserved for 1024, 1024
// and 256 items, the four strategies in their index order, by mesh selected.
RenderQueue::RenderQueue(SceneMgr* sceneMgr) : m_sceneMgr(sceneMgr) {
    m_opaque.reserve(0x400);
    m_lightmapPass.reserve(0x400);
    m_transparent.reserve(0x100);
    m_strategies.push_back(std::make_unique<NoSortStrategy>());
    m_strategies.push_back(std::make_unique<FrontToBackSort>());
    m_strategies.push_back(std::make_unique<BackToFrontSort>());
    m_strategies.push_back(std::make_unique<ByMeshSort>());
    m_strategy = kByMesh;
}

// MA 0x00055f00 RenderQueue::~RenderQueue: the lists cleared, the queue
// disabled, the vectors freed (the item vectors' storage by MA 0x00055700,
// STLport's node allocator; MA 0x00055fd0 is the strategy vector's
// destructor thunk of its unwinding).
RenderQueue::~RenderQueue() {
    m_opaque.clear();
    m_lightmapPass.clear();
    m_transparent.clear();
    m_enabled = false;
}

// MA 0x000560b0 RenderQueue::Submit. The offset from the node to the camera
// is stored as floats and its square summed (z, x, then y) unrounded before
// the item's float. An Object3D's first mesh is fetched (AddRef'd by GetMesh)
// and released at once: the item keeps its address only.
void RenderQueue::submit(SceneNode* node, SceneNode* camera) {
    if (!m_enabled || (node->flags() & node_flags::kBypassQueue) != 0) {
        renderNode(node);
        return;
    }
    // OpenMA (frame rate): the drawn positions, which are the world matrices'
    // (MA 0x0004c900 SceneNode::GetWorldPosition) at alpha 1.
    const Vec3 cameraPos = RenderItem::drawnWorld(*camera).row(3);
    const Vec3 nodePos = RenderItem::drawnWorld(*node).row(3);
    const float dx = cameraPos.x - nodePos.x;
    const float dy = cameraPos.y - nodePos.y;
    const float dz = cameraPos.z - nodePos.z;
    RenderQueueItem item;
    item.node = node;
    if (node->type() == SceneNodeType::Object3D) {
        auto* object = static_cast<Object3D*>(node);
        item.meshCount = static_cast<std::int32_t>(object->meshes().size());
        mgMesh* first = object->mesh(0);
        item.key = first;
        if (first != nullptr)
            pending::meshRelease(first);
    } else {
        item.meshCount = 100;
        item.key = nullptr;
    }
    item.distSq = static_cast<float>((static_cast<X87>(dz) * dz + static_cast<X87>(dx) * dx) +
                                     static_cast<X87>(dy) * dy);
    addItem(item);
}

// MA 0x00056030 RenderQueue::AddItem (each list's push_back is MA
// 0x00055fe0 RenderItemVector::PushBack)
bool RenderQueue::addItem(const RenderQueueItem& item) {
    RenderItem* renderItem = renderItemOf(item.node);
    if (renderItem != nullptr && renderItem->isTransparent()) { // slot 6
        m_transparent.push_back(item);
        return true;
    }
    if (m_lightmapPassEnabled && item.node->shadowType() == 5) { // node slot 28
        m_lightmapPass.push_back(item);
        return true;
    }
    m_opaque.push_back(item);
    return true;
}

// MA 0x000558b0 RenderQueue::Flush (read in assembly, scene.md 6.2). Only
// the last terrain node (type 10) of the opaque list is drawn, after the
// lightmap pass; the others are dropped. The lightmap pass dims the global
// light to grey with the shadow light off, draws its items, then draws them
// again with the lightmap shader: Z bias +16, Z test less-or-equal without Z
// writes, the stencil test greater-or-equal against 1 with a decrement on
// pass.
bool RenderQueue::flush(SceneNode* shadowLight, float zbias) {
    if (!m_enabled)
        return false;
    m_strategies[static_cast<std::size_t>(m_strategy)]->sort(m_opaque); // slot 0
    SceneNode* held = nullptr;
    for (const RenderQueueItem& item : m_opaque) {
        if (item.node->type() == SceneNodeType::Terrain)
            held = item.node;
        else
            renderNode(item.node);
    }
    m_opaque.clear(); // MA 0x000513f0 RenderItemVector::Copy (erase to the end)

    if (!m_lightmapPass.empty()) {
        if (shadowLight != nullptr) {
            pending::lightNodeSetOn(shadowLight, false);
            shadowLight->updateTransforms(true);
        }
        // MA 0x0004b780 SceneMgr::GetGlobalLightColor (four bytes, kept).
        std::uint32_t saved = 0;
        m_sceneMgr->getGlobalLightColor(&saved);
        const std::uint32_t grey = 0xff808080u; // B, G, R 0x80, A 0xff
        m_sceneMgr->setGlobalLightColor(&grey);
        for (const RenderQueueItem& item : m_lightmapPass)
            renderNode(item.node);
        float worldA = 0.0f;
        float worldB = 0.0f;
        SceneMgr::getGlobalParams(&worldA, &worldB);
        pending::lightmapPassShaderSetWorldSize(worldA, worldB);
        mgD3DRenderer* renderer = pending::rendererGet();
        pending::rendererSetZBias(renderer, static_cast<float>(static_cast<X87>(zbias) + kLightmapPassZBias));
        pending::rendererSetCompareFunc(renderer, 2, 3); // Z, less-or-equal
        pending::rendererSetRenderMode(renderer, 2, false);
        pending::rendererSetRenderMode(renderer, 3, true);
        pending::rendererEnable(renderer, 3, true);
        pending::rendererSetCompareFunc(renderer, 3, 5); // stencil, greater-or-equal
        pending::rendererSetStencilOps(renderer, 3, 0, 1);
        for (const RenderQueueItem& item : m_lightmapPass) {
            if (RenderItem* renderItem = renderItemOf(item.node))
                renderItem->renderLightmapPass(); // slot 5
        }
        pending::rendererSetRenderMode(renderer, 2, true);
        pending::rendererEnable(renderer, 2, true);
        pending::rendererSetRenderMode(renderer, 3, false);
        pending::rendererEnable(renderer, 3, false);
        pending::rendererSetCompareFunc(renderer, 2, 3);
        pending::rendererSetZBias(renderer, zbias);
        m_sceneMgr->setGlobalLightColor(&saved);
        if (shadowLight != nullptr) {
            pending::lightNodeSetOn(shadowLight, true);
            shadowLight->updateTransforms(true);
        }
        m_lightmapPass.clear();
    }
    if (held != nullptr)
        renderNode(held);
    return true;
}

// MA 0x000565b0 RenderQueue::FlushSortedAlpha (a BackToFrontSort of its own
// on the stack)
bool RenderQueue::flushSortedAlpha() {
    if (!m_enabled)
        return false;
    BackToFrontSort sorter;
    sorter.sort(m_transparent);
    for (const RenderQueueItem& item : m_transparent)
        renderNode(item.node);
    m_transparent.clear();
    return true;
}

} // namespace ma::engine
