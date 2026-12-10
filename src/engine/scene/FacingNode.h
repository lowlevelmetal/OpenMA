#pragma once

// FacingNode (FACING, type 4; vtable 0x2ec890, 48 slots, 0x190 bytes,
// constructor MA 0x000582e0; local/re/maps/scene.md 4.5): an Object3D drawn
// as a billboard. Its render item turns the meshes to face the active
// camera (the direction from the node to the camera, with the camera's up
// vector); a node whose rotation was set explicitly keeps its own roll about
// that direction. It neither collides nor casts a shadow.

#include "engine/scene/Object3D.h"

#include <cstdint>

namespace ma::engine {

class FacingNode : public Object3D {
public:
    // The flag word (+0x180).
    static constexpr std::uint32_t kRotationSet = 0x1;

    // MA 0x000582e0 FacingNode::FacingNode: Object3D's, then bits 2
    // (collidable) and 8 (casts a shadow) cleared, type 4, no flags.
    explicit FacingNode(mgD3DRenderer* renderer);
    // MA 0x00058330 FacingNode::~FacingNode (Object3D's), slot 0 MA
    // 0x000584a0 (the scalar deleting destructor; the Subject's and the
    // render item's thunks MA 0x00058480, 0x00058490).
    ~FacingNode() override;

    // slot 8 MA 0x00058350 FacingNode::Clone: a new FacingNode on the same
    // renderer (the constructor inlined), CopyFrom this.
    SceneNode* clone() override;
    // slot 9 MA 0x00058440 FacingNode::CopyFrom: Object3D's, then the flags.
    bool copyFrom(const SceneNode& other) override;
    // slot 13 MA 0x00058470 FacingNode::SetRotation: the rotation-set flag,
    // then SceneNode's.
    void setRotation(const Transform& rotation) override;

    // render item slot 1 MA 0x000584c0 FacingNode::Render
    bool render() override;

    std::uint32_t facingFlags() const { return m_facingFlags; }

private:
    std::uint32_t m_facingFlags = 0; // +0x180
};

} // namespace ma::engine
