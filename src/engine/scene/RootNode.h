#pragma once

// The scene's root (local/re/maps/scene.md 2.1, 4.5): a SceneNode of type 1
// (vtable 0x2ebd00, 0x170 bytes, constructor MA 0x00050dd0) that hands its
// children to the scene manager's observer. A child inserted at the root is
// brought up to date (UpdateTransforms(true)), observed and announced
// (Added); a child removed is announced (Removed) and no longer observed.
// Its children are in world space (their matrices skip the root), and it has
// no bounds of its own.

#include "engine/scene/SceneNode.h"

namespace ma::engine {

class RootNode : public SceneNode {
public:
    // MA 0x00050dd0 RootNode::RootNode
    explicit RootNode(SceneObserver* observer);
    // slot 0 MA 0x00050e80 (the scalar deleting dtor, no Ghidra function),
    // MA 0x00050e00 RootNode::~RootNode; the Subject's slot 0 is MA
    // 0x00050e70 RootNode::Subject_dtor.
    ~RootNode() override;

    // slot 5 MA 0x00050ee0 RootNode::InsertChildRaw
    bool insertChildRaw(SceneNode* child) override;
    // slot 6 MA 0x00050ea0 RootNode::RemoveChildRaw
    bool removeChildRaw(SceneNode* child) override;
    // slot 36 MA 0x00011690 (an /OPT:ICF body): the root has no bounds.
    bool updateBounds() override { return true; }

    // MA 0x00050e20 RootNode::UpdateChildren (not the virtual slot):
    // updateTransforms(force) of each active child. The spatial database
    // argument is not used.
    void updateRootChildren(bool force, Sds* sds);

    SceneObserver* observer() const { return m_observer; }

private:
    SceneObserver* m_observer = nullptr; // +0x160
};

} // namespace ma::engine
