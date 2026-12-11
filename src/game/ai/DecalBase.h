#pragma once

// The decals' base (vtable 0x0031185c: slot 0 _purecall, slot 1 MA
// 0x0018d840): a scene observer of the decal's scene node (+0x04), which
// SurfaceDecal, TerrainDecal and ConformingTerrainDecal (unit G09) derive
// from, with the static the decals read their manager from (0x00389440,
// which DecalMgr's constructor sets). Its functions lie in unit G11's
// address range (between the brains), so the plan gives them to G11; their
// natural place is with G09's decals. Parity record:
// docs/parity/G11-ai-brains.md.

#include "engine/scene/Subject.h"

#include <cstdint>

namespace ma::engine {
class SceneNode;
} // namespace ma::engine

namespace ma::game {

class DecalBase : public engine::SceneObserver {
public:
    // MA 0x0018d8b0 (the constructor's body: the vtable 0x0031185c), no node.
    DecalBase();
    // The original's slot 0 is _purecall in the base; the subclasses'
    // destructors fill it.
    ~DecalBase() override;

    // slot 1 MA 0x0018d840 (unnamed; OpenMA: Notify)(subject, event): the
    // node being destroyed (event 2) is forgotten. True.
    bool notify(engine::Subject* subject, std::int32_t event) override;

    // MA 0x0018d870 (unnamed; OpenMA: SetVisible)(visible): the node's
    // SceneNode::SetVisible(visible, 1) when there is a node.
    void setVisible(bool visible);
    // MA 0x0018d890 (unnamed; OpenMA: Draw): the node's render item (+0x160)
    // slot 1 when there is a node. OpenMA reaches the render item through
    // SceneNode::getInterface(1).
    void draw();

    // MA 0x0018d860 (unnamed; OpenMA: SetManager)(manager): the static
    // 0x00389440 (DecalMgr::DecalMgr, MA 0x00182620, passes itself).
    static void setManager(void* manager);
    static void* manager();

    engine::SceneNode* node() const { return m_node; }
    void setNode(engine::SceneNode* node) { m_node = node; }

protected:
    engine::SceneNode* m_node = nullptr; // +0x04
};

} // namespace ma::game
