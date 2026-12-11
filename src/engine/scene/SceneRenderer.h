#pragma once

// The scene renderer (0x50 bytes, constructor MA 0x0004f8e0;
// local/re/maps/scene.md 5, render.md 4 and 9): draws one view of the scene
// for each active camera (SceneRenderer::RenderViews, SceneMgr::Render).
//
// RenderView: the camera's view begins; the spatial database gives the root
// children near the frustum, those whose culling test passes are walked
// (CullAndSubmit) and their visible render items queued; the queue flushes
// the opaque items; with shadows on (and a directional light), the shadows
// are drawn: each shadow caster gets a projected (flat) shadow or a stencil
// volume by its distance and type, and a screen rectangle in the shadow
// colour darkens what the stencil marked; then the transparent items.
//
// Frame rate (local/re/port/PLAN.md 4.11): culling and the shadow choices use
// the game frame's state; the items draw the blended matrices
// (RenderItem::drawnWorld).
//
// The renderer, the camera's frustum and the light nodes are other units'
// (E03, E10): calls into them go through engine/scene/E08Pending.h.

#include "core/Math.h"
#include "engine/scene/SceneTypes.h"

#include <bit>
#include <cstdint>
#include <memory>
#include <vector>

namespace ma::engine {

class BoundingVolume;
class RenderQueue;
class SDS;
class SceneMgr;
class SceneNode;
struct Frustum;

// The handler a game can give the scene renderer (+0xc; SceneMgr::
// SetSceneRendererHelper, MA 0x0004b830): asked first for every shadow
// caster; true means it drew the shadow itself (the blob shadows).
//
// Its vtable is 0x3025a4 (2 slots; constructor MA 0x00116910, deleting
// destructor MA 0x00116920, slot 1 pure); the game's handler is unit G30's
// BlobShadowHandler (vtable 0x3025ac).
class SceneShadowHandler {
public:
    // MA 0x00116910 (unnamed)
    SceneShadowHandler() = default;
    SceneShadowHandler(const SceneShadowHandler&) = delete;
    SceneShadowHandler& operator=(const SceneShadowHandler&) = delete;
    // slot 0 (called with 1: the scalar deleting destructor) MA 0x00116920
    virtual ~SceneShadowHandler() = default;
    // slot 1: `technique` 1 none, 2 projected, 3 volume.
    virtual bool handleShadow(SceneNode* node, const Vec3& lightDir, std::int32_t technique) = 0;
};

class SceneRenderer {
public:
    // The shadow techniques a caster gets (RenderShadows).
    static constexpr std::int32_t kNoShadow = 1;
    static constexpr std::int32_t kProjectedShadow = 2;
    static constexpr std::int32_t kVolumeShadow = 3;

    // MA 0x0004f8e0 SceneRenderer::SceneRenderer: the queue (on `sceneMgr`)
    // and the shadow material made.
    SceneRenderer(SceneMgr* sceneMgr, mgD3DRenderer* renderer);
    // MA 0x0004f9b0 SceneRenderer::~SceneRenderer: the queue and the handler
    // deleted (the shadow material is not released).
    ~SceneRenderer();
    SceneRenderer(const SceneRenderer&) = delete;
    SceneRenderer& operator=(const SceneRenderer&) = delete;

    // MA 0x00050080 SceneRenderer::RenderView (read in assembly)
    bool renderView(SceneNode* root, SDS* sds, SceneNode* camera);
    // MA 0x0004fa30 SceneRenderer::CollectVisible: the database's nodes for
    // the frustum (its QueryFrustum, into +0x40) whose CullTest passes,
    // appended to `out`. Returns their number.
    std::int32_t collectVisible(SDS* sds, const Frustum& frustum, std::vector<SceneNode*>& out);
    // MA 0x0004f070 SceneRenderer::SubmitVisible: CullAndSubmit of each.
    bool submitVisible(const std::vector<SceneNode*>& visible, SceneNode* camera);
    // MA 0x0004ec70 SceneRenderer::CullAndSubmit (read in assembly): a
    // subtree without the traverse bit (1), or outside the frustum, is
    // skipped; a visible node's render item is prepared and queued; a node
    // whose render state asks for its bounds drawn turns the debug pass on;
    // the children follow, untested below a node inside the frustum.
    // OpenMA (frame rate): the preparing is skipped while prepareItems() is
    // false, and the queueing during prepareView.
    bool cullAndSubmit(SceneNode* node, SceneNode* camera, bool inside);

    // OpenMA (frame rate, PLAN 4.11): the game's half of RenderView. The cull
    // pass's prepare (render item slot 2) changes what the game reads: a LOD
    // switch selects its child (the scene's queries walk the selected child,
    // the sub-object damage gate reads bit 14) and an animation node marks
    // itself dirty, which gates its Granny sampling in the next scene update
    // (the bone matrices weapons and sub-objects read). The original ran it
    // once per frame between Game::Update and Game::PostUpdate. A game frame
    // that is not drawn runs this instead of RenderView at that place: the
    // camera's view as BeginView sets it (the game frame's: the draw alpha
    // is 1), the visible trees collected and walked as CullAndSubmit walks
    // them, preparing without queueing, drawing, shadows or EndView's
    // controllers.
    bool prepareView(SDS* sds, SceneNode* camera);
    // OpenMA (frame rate): whether the cull pass prepares the render items
    // (true, the original's behaviour). The frame driver turns it off for a
    // drawn frame between game frames, whose game frame prepared already,
    // so that the drawing changes nothing the game reads.
    static bool prepareItems();
    static void setPrepareItems(bool prepare);
    // OpenMA debugging aid (the frame-rate log, docs/framerate.md): the
    // camera the last view drawn (RenderView, not prepareView) was drawn
    // with, as BeginView gave it to the renderer camera, and the draw alpha.
    struct DrawnView {
        Vec3 position;
        Mat44 view;
        float alpha = 1.0f;
        std::uint64_t count = 0; // views drawn so far
    };
    static const DrawnView& lastDrawnView();
    // MA 0x0004ea40 SceneRenderer::FindShadowLight: the first active root
    // child that is a visible directional light.
    SceneNode* findShadowLight(SceneNode* root);

    // MA 0x0004fc70 SceneRenderer::RenderShadows
    bool renderShadows(const std::vector<SceneNode*>& visible, SceneNode* camera, SceneNode* light);
    // MA 0x0004f1e0 SceneRenderer::RenderShadowVolumes: the volumes with the
    // depth-fail stencil counting (Z test greater; back faces increment,
    // front faces decrement).
    bool renderShadowVolumes(const std::vector<SceneNode*>& casters, SceneNode* light);
    // MA 0x0004faf0 (named SceneRenderer::RenderShadowCasters): with the
    // camera looking along the light, the volumes the camera's near plane is
    // not inside are counted depth-pass (Z test less; front faces increment,
    // back faces decrement); the others go to `inShadow` for
    // renderShadowVolumes.
    bool renderShadowCasters(const std::vector<SceneNode*>& casters, SceneNode* light, SceneNode* camera,
                             std::vector<SceneNode*>& inShadow);
    // MA 0x0004f5b0 (named SceneRenderer::RenderProjectedShadows): the
    // casters flattened onto the plane at their feet (+0.2) into the stencil.
    bool renderProjectedShadows(const std::vector<SceneNode*>& casters, SceneNode* light);
    // MA 0x0004f300 (named SceneRenderer::ShadowHelper_4f300): shadow mode 4,
    // the volumes drawn as translucent geometry (Z bias 100, no culling).
    bool renderVisibleShadowVolumes(const std::vector<SceneNode*>& visible);
    // MA 0x0004eab0 (named SceneRenderer::ForEachRenderable_10): the
    // projected shadow of every render item of a subtree.
    bool renderProjectedShadowTree(SceneNode* node, const Mat44& projection);
    // MA 0x0004eb30 (named SceneRenderer::ForEachRenderable_0c): the shadow
    // volume of every render item of a subtree along +0x24.
    bool renderShadowVolumeTree(SceneNode* node, bool visible);
    // MA 0x0004f0b0 (named SceneRenderer::IsShadowVisible): whether the
    // node's bounding sphere lies across the ray of 250 from twice the near
    // distance in front of the camera towards the light, i.e. the camera
    // stands in the node's shadow volume.
    bool isCameraInShadow(SceneNode* node, const Vec3& lightDir, SceneNode* camera);
    // MA 0x0004ed80 (named SceneRenderer::IsLightAboveAngle): the camera's
    // and the light's directions flattened to XZ are within 60 degrees (cos
    // 1.0471976 computed once); never with the shadow flag or mode 4.
    bool isCameraAlignedWithLight(SceneNode* camera, SceneNode* light);
    // MA 0x0004f420 (named SceneRenderer::ShadowHelper_4f420): the matrix
    // that flattens along the light onto y = 0 (rows (1,0,0,0),
    // (-lx/ly, 0, -lz/ly, 0), (0,0,1,0), (0,0,0,1)).
    Mat44 shadowProjection(SceneNode* light);
    // MA 0x0004eeb0 SceneRenderer::GetClampedLightDirFromNode and MA
    // 0x0004ef70 SceneRenderer::GetClampedLightDir: the light's direction
    // with its pitch kept at least +0x20 below the horizon (and at most +0x20
    // past straight down).
    Vec3 clampedLightDir(SceneNode& light);
    Vec3 clampedLightDir(Transform& rotation);

    // MA 0x0004f850 SceneRenderer::DebugPass: the bounds of the visible
    // trees, drawn in (0xff, 0xff, 0x32, 0x80) with the identity world.
    bool debugPass(const std::vector<SceneNode*>& visible);
    // MA 0x0004f790 (named SceneRenderer::DebugDrawNode)
    void debugDrawNode(SceneNode* node, const std::uint8_t* bgra);
    // MA 0x0004f6c0 (named SceneRenderer::ShadowHelper_4f6c0): mode 1 the
    // culling sphere of a root child, 2 the sphere of the node's volume, 3
    // the volume itself. False when a root child's sphere was drawn.
    bool debugDrawNodeVolume(SceneNode* node, std::uint32_t mode, const std::uint8_t* bgra);
    // MA 0x0004f4a0 (named SceneRenderer::ShadowHelper_4f4a0): a box, the
    // parts of a compound, or a sphere of 8 segments.
    void debugDrawVolume(const BoundingVolume& volume, const std::uint8_t* bgra);

    // MA 0x0004ebc0 SceneRenderer::SetShadowsEnabled
    void setShadowsEnabled(bool enabled) { m_shadowsEnabled = enabled; }
    // MA 0x0004ebd0 SceneRenderer::SetShadowMode: the highest shadow type
    // (4: type 3 with the volumes drawn visibly) and the flag that draws the
    // transparent items before the shadows and lets them cast volumes.
    bool setShadowMode(std::int32_t mode, bool flag);
    // MA 0x0004ec10 (named SceneRenderer::SetShadowDistances): beyond the
    // first, projected shadows only; beyond the second, none.
    bool setShadowDistances(float volumeDistance, float noShadowDistance) {
        m_volumeShadowDistance = volumeDistance;
        m_noShadowDistance = noShadowDistance;
        return true;
    }
    // MA 0x0004ec30 SceneRenderer::SetLightmapPassEnabled: the queue's.
    void setLightmapPassEnabled(bool enabled);
    // MA 0x0004ec40 (named SceneRenderer::SetHelper): a former handler is
    // deleted; the renderer owns the new one.
    void setShadowHandler(SceneShadowHandler* handler);
    // MA 0x0004f030 SceneRenderer::AreShadowsActive
    bool areShadowsActive() const;
    // MA 0x0004f050 SceneRenderer::SetShadowColor: four bytes (B, G, R, A).
    bool setShadowColor(const std::uint8_t* bgra);
    // MA 0x0021b390 (an /OPT:ICF setter of +0x20, SceneMgr MA 0x0004b740):
    // the light's pitch limit, in radians.
    bool setMaxShadowAngle(float radians) {
        m_maxShadowAngle = radians;
        return true;
    }

    mgD3DRenderer* renderer() const { return m_renderer; }
    RenderQueue* queue() const { return m_queue.get(); }
    bool shadowsEnabled() const { return m_shadowsEnabled; }
    bool shadowVolumesVisible() const { return m_shadowVolumesVisible; }
    bool transparentShadows() const { return m_transparentShadows; }
    SceneShadowHandler* shadowHandler() const { return m_shadowHandler; }
    std::int32_t maxShadowType() const { return m_maxShadowType; }
    float volumeShadowDistance() const { return m_volumeShadowDistance; }
    float noShadowDistance() const { return m_noShadowDistance; }
    const std::uint8_t* shadowColor() const { return m_shadowColor; }
    float maxShadowAngle() const { return m_maxShadowAngle; }
    const Vec3& lightDir() const { return m_lightDir; }
    mgMaterialBase* shadowMaterial() const { return m_shadowMaterial; }
    const std::vector<SceneNode*>& visible() const { return m_visible; }
    bool debugPassNeeded() const { return m_debugPass; }

private:
    // MA 0x0004f540 (named SceneRenderer::InitShadowResources): the shadow
    // rectangle's material.
    void createShadowMaterial();

    mgD3DRenderer* m_renderer = nullptr;                        // +0x00
    std::unique_ptr<RenderQueue> m_queue;                       // +0x04
    bool m_shadowsEnabled = false;                              // +0x08
    bool m_shadowVolumesVisible = false;                        // +0x09 shadow mode 4
    bool m_transparentShadows = false;                          // +0x0a SetShadowMode's flag
    SceneShadowHandler* m_shadowHandler = nullptr;              // +0x0c (owned)
    std::int32_t m_maxShadowType = 2;                           // +0x10
    float m_volumeShadowDistance = 250.0f;                      // +0x14
    float m_noShadowDistance = 350.0f;                          // +0x18
    std::uint8_t m_shadowColor[4] = {10, 10, 10, 255};          // +0x1c
    float m_maxShadowAngle = std::bit_cast<float>(0x3f060a92u); // +0x20 (0.5235988, 30 degrees)
    Vec3 m_lightDir;                                            // +0x24
    mgMaterialBase* m_shadowMaterial = nullptr;                 // +0x30
    std::vector<SceneNode*> m_visible;                          // +0x34
    std::vector<void*> m_sdsResults;                            // +0x40
    bool m_debugPass = false;                                   // +0x4c
    bool m_prepareOnly = false;                                 // OpenMA: within prepareView
};

} // namespace ma::engine
