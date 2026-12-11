#pragma once

// Two small classes the plan files with the buildings (unit G20, by their
// addresses next to the cutter's):
//
// TerrainDecalNode (vtable 0x00312e10 with 48 slots, the Subject's 0x00312dfc
// at +0x14, the render item's 0x00312de0 at +0x160; 0x190 bytes): the
// Object3D a TerrainDecal (unit G09, MA 0x00197300) draws through. Its mesh
// is built in world space, so its world matrix keeps the identity's rotation
// and only follows its position, and its world sphere is its volume's.
//
// TargetRayFilter (vtable 0x003120f8, one slot): the scene-query filter of
// the targeting rays (the terrain, and collidable corporals other than the
// shooter: plain corporals, buildings and movers that are not projectiles).

#include "engine/scene/Object3D.h"
#include "engine/scene/SceneQuery.h"

namespace ma::engine {
class MoeEntity;
class mgD3DRenderer;
} // namespace ma::engine

namespace ma::game {

class TerrainDecalNode final : public engine::Object3D {
public:
    // MA 0x001a8850 (unnamed; OpenMA: TerrainDecalNode::TerrainDecalNode):
    // Object3D's, the decal kept (+0x180), the world matrix the identity.
    TerrainDecalNode(engine::mgD3DRenderer* renderer, void* decal);
    // slot 0 MA 0x001a88d0 (the scalar deleting destructor: Object3D's), the
    // Subject's and the render item's thunks MA 0x001a88b0, 0x001a88c0.
    ~TerrainDecalNode() override;
    // slot 29 MA 0x001a8900 (unnamed; OpenMA: TerrainDecalNode::
    // UpdateTransforms): when the local transform changed (bit 5) or forced,
    // the decal updates (its slot 6), the world matrix's translation becomes
    // the position, the world sphere the volume's, bit 5 is cleared, and when
    // the decal answered true the observers hear event 3. True.
    bool updateTransforms(bool force) override;

    void* decal() const { return m_decal; }

private:
    void* m_decal = nullptr; // +0x180 the TerrainDecal (unit G09)
};

class TargetRayFilter final : public engine::SceneQueryFilter {
public:
    explicit TargetRayFilter(engine::MoeEntity* ignored) : m_ignored(ignored) {}
    // slot 0 MA 0x001a8990 TargetRayFilter::Accept(node): the node's owner
    // must be the terrain, or a collidable corporal other than the ignored
    // one that is exactly MACorporal, kind of MABuilding, or kind of MAMover
    // but not of MAProjectile.
    bool accept(engine::SceneNode* node) override;

private:
    engine::MoeEntity* m_ignored = nullptr; // +0x04
};

} // namespace ma::game
