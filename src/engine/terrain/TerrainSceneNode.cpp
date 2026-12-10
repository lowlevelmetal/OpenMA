#include "engine/terrain/TerrainSceneNode.h"

#include "core/Geometry.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/LightNode.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneQuery.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/Sphere.h"
#include "engine/terrain/Terrain.h"

#include <array>
#include <bit>
#include <memory>

namespace ma::engine {

namespace {

// MA 0x002e9e64
constexpr float kHalf = 0.5f;
// The material mode of the DETAIL_BLENDED material (Terrain +0x8e0).
constexpr std::int32_t kDetailBlendedMode = 3;

} // namespace

// MA 0x002136b0 TerrainSceneNode::TerrainSceneNode
TerrainSceneNode::TerrainSceneNode(SceneMgr* scene, mgD3DRenderer* renderer, Terrain* terrain)
    : m_scene(scene), m_renderer(renderer), m_terrain(terrain) {
    m_type = static_cast<std::int32_t>(SceneNodeType::Terrain);
    // _STL basic_string assign (MA 0x00013f90): the name's string only.
    m_name = "Terrain";
    // The half extents: x and z the quads times the spacing times 0.5, y half
    // the height range (not the mid height). x is stored before its square;
    // y (stored with a non-popping FST) and z enter the sum unrounded.
    const X87 halfZ =
        static_cast<X87>(terrain->quadsZ()) * static_cast<float>(terrain->sampleSpacing()) * kHalf;
    const X87 halfY = (terrain->maxHeight() - terrain->minHeight()) * kHalf;
    const X87 halfX =
        static_cast<X87>(terrain->quadsX()) * static_cast<float>(terrain->sampleSpacing()) * kHalf;
    const Vec3 center{static_cast<float>(halfX), static_cast<float>(halfY), static_cast<float>(halfZ)};
    const X87 storedX = center.x;
    const auto radiusSq = static_cast<float>((storedX * storedX + halfY * halfY) + halfZ * halfZ);
    Sphere sphere;
    sphere.set(center, static_cast<float>(math::sqrtClamped(radiusSq))); // MA 0x001fac70 Sphere::Set
    // MA 0x001fa7c0 SphereVolume::SphereVolume in a 0x24-byte block of the
    // "Math\Volume" heap; MA 0x0004cd30 SceneNode::SetBoundingVolume(volume,
    // 0); then the shadow bit (8) cleared.
    setBoundingVolume(std::make_unique<SphereVolume>(sphere), false);
    m_flags &= ~node_flags::kCastsShadow;
}

// MA 0x0020e410 (an /OPT:ICF body)
bool TerrainSceneNode::getInterface(std::int32_t id, void** out) {
    if (id != 1)
        return false;
    *out = static_cast<RenderItem*>(this);
    return true;
}

// MA 0x00213530 (named TerrainSceneNode::SegmentTest)
void TerrainSceneNode::rayIntersect(const Vec3 (&ray)[2], float* length, SceneNode** hit) {
    const float limit = *length;
    Ray r;
    r.origin = ray[0];
    r.dir = ray[1];
    if (!m_terrain->rayIntersect(r, length))
        return;
    if (limit < *length) {
        *length = limit;
        return;
    }
    if (hit != nullptr)
        *hit = this;
}

// MA 0x002134d0 (named TerrainSceneNode::RayQuery)
bool TerrainSceneNode::intersect(const SceneQuery& query, SceneQueryResult& result) {
    Ray r;
    r.origin = query.origin;
    r.dir = query.dir;
    float length = query.length;
    if (!m_terrain->rayIntersect(r, &length))
        return false;
    // Only a distance beyond the query's fails (TEST AH,0x41/JZ: a NaN hits).
    if (length > query.length)
        return false;
    result.type = query.type;
    result.node = this;
    result.leaf = this;
    result.distance = length;
    return true;
}

// MA 0x002135d0 TerrainSceneNode::Render
bool TerrainSceneNode::render() {
    // With a shadow light (+0x168, BlobShadow::Init's) and the DETAIL_BLENDED
    // material, the light is switched off (LightNode slot 48) and its
    // transforms updated (slot 29 with true) for the draw, the scene's global
    // light colour (MA 0x0004b780 SceneMgr::GetGlobalLightColor) saved and
    // set to the bytes (0, 0, 0, 0xff) (MA 0x0004b750
    // SetGlobalLightColor); afterwards the light is switched on, updated
    // again and the colour restored. Both tests read the material mode anew.
    std::uint32_t saved = 0;
    if (m_shadowLight != nullptr && m_terrain->materialMode() == kDetailBlendedMode) {
        static_cast<LightNode*>(m_shadowLight)->setOn(false); // slot 48
        m_shadowLight->updateTransforms(true);                // slot 29
        std::uint32_t current = 0;
        saved = *m_scene->getGlobalLightColor(&current);
        const std::uint32_t black = std::bit_cast<std::uint32_t>(std::array<std::uint8_t, 4>{0, 0, 0, 0xff});
        m_scene->setGlobalLightColor(&black);
    }
    const bool drawn = m_terrain->render(nullptr); // MA 0x000673c0 Terrain::Render(0)
    if (m_shadowLight != nullptr && m_terrain->materialMode() == kDetailBlendedMode) {
        static_cast<LightNode*>(m_shadowLight)->setOn(true);
        m_shadowLight->updateTransforms(true);
        m_scene->setGlobalLightColor(&saved);
    }
    return drawn;
}

// MA 0x00213690 (unnamed)
bool TerrainSceneNode::isTransparent() {
    const std::uint32_t blend = (m_accumRenderState.bits << 27) >> 29 & 7u;
    return blend == 2 || blend == 3;
}

} // namespace ma::engine
