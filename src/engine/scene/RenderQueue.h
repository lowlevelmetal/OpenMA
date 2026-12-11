#pragma once

// The render queue (0x40 bytes, constructor MA 0x000563b0;
// local/re/maps/scene.md 6): what the cull pass submits for one view, in
// three lists of 16-byte items: the opaque items, the lightmap-pass items
// (shadow type 5: the roads, drawn twice, the second time with the terrain's
// lightmap) and the transparent items. Flush sorts the opaque list with the
// selected strategy (by mesh unless changed), draws it with the terrain node
// held back, then the lightmap-pass list's two passes, then the terrain;
// FlushSortedAlpha draws the transparent list back to front after the
// shadows.
//
// The sorts are STLport's introsort (engine/core/StlSort.h): the order of
// items that compare equal decides the draw order, as in the original.

#include "engine/scene/SceneTypes.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace ma::engine {

class SceneMgr;
class SceneNode;

// One queued item (16 bytes).
struct RenderQueueItem {
    SceneNode* node = nullptr;  // +0x0
    float distSq = 0.0f;        // +0x4 squared distance to the camera
    std::int32_t meshCount = 0; // +0x8 an Object3D's mesh count, 100 for other nodes
    const void* key = nullptr;  // +0xc an Object3D's first mesh (compared as an address), else null
    // OpenMA: the key mesh's mgMesh::serial() (0 without one), which the "by
    // mesh" sort compares in place of the address.
    std::uint64_t keySerial = 0;
};

// The sort strategy (abstract base vtable 0x2ec0c0, one slot) and its name.
class SortStrategy {
public:
    SortStrategy() = default;
    SortStrategy(const SortStrategy&) = delete;
    SortStrategy& operator=(const SortStrategy&) = delete;
    // OpenMA: the original's vtable has only Sort; its strategies are never
    // freed (the queue's destructor frees only the vector holding them).
    virtual ~SortStrategy() = default;
    // slot 0
    virtual void sort(std::vector<RenderQueueItem>& items) = 0;

    const std::string& name() const { return m_name; } // +0x4

protected:
    std::string m_name;
};

// vtable 0x2ec0c4, "No sorting".
class NoSortStrategy final : public SortStrategy {
public:
    // MA 0x000561b0 NoSortStrategy::NoSortStrategy
    NoSortStrategy();
    // slot 0 MA 0x00011b30 (an /OPT:ICF body that does nothing)
    void sort(std::vector<RenderQueueItem>& items) override { (void)items; }
};

// vtable 0x2ec0d4, "Front to back": nearer first.
class FrontToBackSort final : public SortStrategy {
public:
    // MA 0x00056230 FrontToBackSort::FrontToBackSort
    FrontToBackSort();
    // slot 0 MA 0x0005afe0 FrontToBackSort::Sort
    void sort(std::vector<RenderQueueItem>& items) override;
    // The comparison (inlined in MA 0x0005a2a0 and the other sort helpers).
    static bool before(const RenderQueueItem& a, const RenderQueueItem& b);
};

// vtable 0x2ec0e8, "Back to front": farther first, ties within 0.001 by the
// node's address (OpenMA: by the order the nodes were made in, the later
// first; see `before`).
class BackToFrontSort final : public SortStrategy {
public:
    // MA 0x000562b0 BackToFrontSort::BackToFrontSort
    BackToFrontSort();
    // slot 0 MA 0x0005b000 BackToFrontSort::Sort
    void sort(std::vector<RenderQueueItem>& items) override;
    // The comparison (inlined in MA 0x0005a320 and the other sort helpers).
    static bool before(const RenderQueueItem& a, const RenderQueueItem& b);
};

// vtable 0x2ec0fc, "By mesh": fewer meshes first, then by first mesh (its
// address; OpenMA: the order the meshes were made in), then nearer first.
class ByMeshSort final : public SortStrategy {
public:
    // MA 0x00056330 ByMeshSort::ByMeshSort
    ByMeshSort();
    // slot 0 MA 0x0005b020 ByMeshSort::Sort
    void sort(std::vector<RenderQueueItem>& items) override;
    // The comparison (inlined in MA 0x0005a3d0 and the other sort helpers).
    static bool before(const RenderQueueItem& a, const RenderQueueItem& b);
};

class RenderQueue {
public:
    // The strategies' indices (+0x30).
    enum Strategy : std::int32_t { kNoSort = 0, kFrontToBack = 1, kBackToFront = 2, kByMesh = 3 };

    // MA 0x000563b0 RenderQueue::RenderQueue
    explicit RenderQueue(SceneMgr* sceneMgr);
    // MA 0x00055f00 RenderQueue::~RenderQueue
    ~RenderQueue();
    RenderQueue(const RenderQueue&) = delete;
    RenderQueue& operator=(const RenderQueue&) = delete;

    // MA 0x000560b0 RenderQueue::Submit: an item for `node` seen from
    // `camera`; drawn at once when the queue is off or the node bypasses it
    // (flag bit 9).
    void submit(SceneNode* node, SceneNode* camera);
    // MA 0x00056030 RenderQueue::AddItem: to the transparent list, the
    // lightmap-pass list (when that pass is on and the node's shadow type is
    // 5) or the opaque list.
    bool addItem(const RenderQueueItem& item);
    // MA 0x000558b0 RenderQueue::Flush: the opaque list and the lightmap-pass
    // list drawn and cleared; `shadowLight` (the view's directional light, or
    // null) is switched off during the lightmap pass; `zbias` is the bias the
    // view draws with.
    bool flush(SceneNode* shadowLight, float zbias);
    // MA 0x000565b0 RenderQueue::FlushSortedAlpha: the transparent list
    // sorted back to front, drawn and cleared.
    bool flushSortedAlpha();
    // MA 0x000556f0 RenderQueue::SetLightmapPassEnabled (+0x2c)
    void setLightmapPassEnabled(bool enabled) { m_lightmapPassEnabled = enabled; }

    SceneMgr* sceneMgr() const { return m_sceneMgr; }
    bool enabled() const { return m_enabled; }
    void setEnabled(bool enabled) { m_enabled = enabled; }
    bool lightmapPassEnabled() const { return m_lightmapPassEnabled; }
    std::int32_t strategy() const { return m_strategy; }
    // No writer of +0x30 was found in the executable (scene.md 12, question 1).
    void setStrategy(std::int32_t index) { m_strategy = index; }
    const std::vector<std::unique_ptr<SortStrategy>>& strategies() const { return m_strategies; }
    const std::vector<RenderQueueItem>& opaqueItems() const { return m_opaque; }
    const std::vector<RenderQueueItem>& lightmapPassItems() const { return m_lightmapPass; }
    const std::vector<RenderQueueItem>& transparentItems() const { return m_transparent; }

private:
    SceneMgr* m_sceneMgr = nullptr;                          // +0x00
    bool m_enabled = true;                                   // +0x04
    std::vector<RenderQueueItem> m_opaque;                   // +0x08
    std::vector<RenderQueueItem> m_lightmapPass;             // +0x14
    std::vector<RenderQueueItem> m_transparent;              // +0x20
    bool m_lightmapPassEnabled = false;                      // +0x2c
    std::int32_t m_strategy = kByMesh;                       // +0x30
    std::vector<std::unique_ptr<SortStrategy>> m_strategies; // +0x34
};

} // namespace ma::engine
