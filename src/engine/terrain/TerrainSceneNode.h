#pragma once

// The terrain's scene node (vtable 0x31fee8, 47 slots, 0x180 bytes;
// constructor MA 0x002136b0; local/re/maps/world.md 2.8, scene.md 4.6): a
// SceneNode of type 10 named "Terrain" that MATerrain (unit G17) adds to the
// scene, with the render item (vtable 0x31febc at +0x160) the scene renderer
// queues and draws (it draws the whole terrain, culling its cells itself),
// and the scene's ray queries answered by the terrain's ray cast. Its Subject
// (+0x14, vtable 0x31fed8) is SceneNode's.
//
// Frame rate (PLAN 4.11): the terrain does not move; its draw uses the
// identity world matrix and needs no blending.

#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneNode.h"

#include <cstdint>

namespace ma::engine {

class SceneMgr;
class Terrain;
class mgD3DRenderer;

class TerrainSceneNode : public SceneNode, public RenderItem {
public:
    // MA 0x002136b0 TerrainSceneNode::TerrainSceneNode(scene, renderer,
    // terrain): type 10, the name "Terrain" (the string only: the name's
    // hash is not computed), a bounding sphere around half the terrain's
    // extents (a SphereVolume from the "Math\Volume" heap), no shadow casting.
    TerrainSceneNode(SceneMgr* scene, mgD3DRenderer* renderer, Terrain* terrain);
    // slot 0 MA 0x002135b0 (scalar deleting), MA 0x00213490 (the body: the
    // vtables, then SceneNode's destructor; the terrain is not deleted). The
    // Subject's and the render item's thunks are MA 0x00213590 and
    // 0x002135a0.
    ~TerrainSceneNode() override = default;

    // --- SceneNode slots ---------------------------------------------------------------------
    // slot 10 MA 0x0020e410 (an /OPT:ICF body): interface 1 is the render
    // item at +0x160.
    bool getInterface(std::int32_t id, void** out) override;
    // slot 19 MA 0x00213580 (an /OPT:ICF body, SkyNode's too): always inside
    // (2).
    std::int32_t testFrustum(const Frustum& frustum) override {
        (void)frustum;
        return 2;
    }
    // slot 25 MA 0x00213530 (named TerrainSceneNode::SegmentTest): the
    // terrain's ray cast; a hit beyond *length restores it and is no hit
    // (the original returns the hit flag in AL; the base slot's callers do
    // not read it).
    void rayIntersect(const Vec3 (&ray)[2], float* length, SceneNode** hit) override;
    // slot 26 MA 0x002134d0 (named TerrainSceneNode::RayQuery): the query's
    // ray (origin and direction at +0x04) cast on the terrain; a hit within
    // the query's length fills the result (the query's type, this node twice,
    // the distance).
    bool intersect(const SceneQuery& query, SceneQueryResult& result) override;

    // --- render item slots (vtable 0x31febc) ------------------------------------------------
    // slot 1 MA 0x002135d0 TerrainSceneNode::Render: Terrain::Render(null);
    // with a shadow light and the DETAIL_BLENDED material (mode 3), the light
    // switched off and the scene's global light colour black around the draw.
    bool render() override;
    // slot 2 MA 0x002134c0 (an /OPT:ICF "return true")
    bool prepare(const Frustum& frustum, const Vec3& eye) override {
        (void)frustum;
        (void)eye;
        return true;
    }
    // slot 4 MA 0x0021cca0 (an /OPT:ICF "return false")
    bool renderProjectedShadow(const Mat44& projection) override {
        (void)projection;
        return false;
    }
    // slot 6 MA 0x00213690 (unnamed): transparent when the accumulated render
    // state's blend bits (4:2, read without the mask) are 2 or 3.
    bool isTransparent() override;

    Terrain* terrain() const { return m_terrain; }
    SceneMgr* sceneMgr() const { return m_scene; }
    mgD3DRenderer* renderer() const { return m_renderer; }
    // +0x168: the light node BlobShadow::Init (MA 0x000ccc00, unit G02)
    // stores through MATerrain +0x98 (BlobShadow::FindShadowLight MA
    // 0x000ccba0: the first visible light child of the scene root of kind 2),
    // or null.
    SceneNode* shadowLight() const { return m_shadowLight; }
    void setShadowLight(SceneNode* light) { m_shadowLight = light; }

private:
    SceneMgr* m_scene = nullptr;         // +0x164 (the render item's +0x04)
    SceneNode* m_shadowLight = nullptr;  // +0x168 (the constructor's null; see setShadowLight)
    mgD3DRenderer* m_renderer = nullptr; // +0x16c
    Terrain* m_terrain = nullptr;        // +0x170 (the render item's +0x10)
};

} // namespace ma::engine
