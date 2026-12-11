#include "game/structures/DecalNode.h"

#include "engine/bootstrap/Registry.h"
#include "engine/moe/MoeEntity.h"
#include "engine/spatial/BoundingVolume.h"
#include "game/fx/Decal.h"

namespace ma::game {

using engine::classId;
using engine::MoeEntity;

// MA 0x001a8850
TerrainDecalNode::TerrainDecalNode(engine::mgD3DRenderer* renderer, void* decal)
    : engine::Object3D(renderer), m_decal(decal) {
    m_world = Mat44::identity(); // +0x110
}

// MA 0x001a88d0, 0x001a88b0, 0x001a88c0
TerrainDecalNode::~TerrainDecalNode() = default;

// MA 0x001a8900
bool TerrainDecalNode::updateTransforms(bool force) {
    if ((m_flags & engine::node_flags::kLocalDirty) == 0 && !force)
        return true;
    const bool changed = static_cast<Decal*>(m_decal)->update(); // its slot 6
    m_world.setRow(3, m_position);                               // +0x140 = +0x30
    if (m_volume != nullptr)
        m_bounds.bounds() = m_volume->bounds(); // +0xd8 = the volume's +0x04
    m_flags &= ~engine::node_flags::kLocalDirty;
    if (changed)
        notifyObservers(3); // the Subject (+0x14) slot 3
    return true;
}

// MA 0x001a8990 TargetRayFilter::Accept
bool TargetRayFilter::accept(engine::SceneNode* node) {
    auto* owner = static_cast<MoeEntity*>(node->owner()); // +0x150
    if (owner == nullptr)
        return false;
    if (owner->isKindOf(classId("MATerrain"))) // 0x387d30
        return true;
    if (!owner->isKindOf(classId("MACorporal")) || owner == m_ignored || !owner->isCollidable()) // slot 6
        return false;
    if (owner->isExactly(classId("MACorporal")) || owner->isKindOf(classId("MABuilding")))
        return true;
    if (!owner->isKindOf(classId("MAMover")))
        return false;
    return !owner->isKindOf(classId("MAProjectile"));
}

} // namespace ma::game
