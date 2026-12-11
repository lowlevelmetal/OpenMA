#pragma once

// The sky's scene node, "Sky Node" (vtable 0x003118b8, 49 slots, 0x1e0
// bytes, constructor MA 0x0018ebd0; render item vtable 0x0031188c at +0x160,
// Subject vtable 0x003118a8 at +0x14; unit G19, local/re/maps/world.md 4.2):
// an Object3D without meshes of its own that holds the sky model (a scene
// tree from the resource cache, outside the scene graph) and follows the
// active camera with it. MASky and MASky2 make one and add it to the scene
// as a static root child that bypasses the render queue (flag bit 9), so the
// scene renderer draws it at once while culling, before every queued item:
// with the sky's own fog, Z test and Z write off.
//
// The model can roll MotionSpeed revolutions per 1000 units the camera
// moves and spin WindSpeed revolutions per second about the axis across the
// wind; the rotation accumulates in one function-local matrix (0x003894a0)
// every sky node shares. Every shipped level has both speeds 0, so the sky
// never rotates in retail.
//
// Frame rate (PLAN 4.11): the scene's update calls UpdateTransform every
// game frame (the node is a root child) before SceneMgr::Update ends the game
// frame, so the model's nodes keep their previous world matrices like any
// scene node and a drawn frame between game frames draws the sky blended,
// consistent with the blended camera it follows. The original calls it again
// at every view begin (MACamera::OnViewBegin, unit G15, through
// MASky::updateSkyTransform and MASky2::updateSkyTransform), which in OpenMA
// is drawing and comes after the game frame has ended: made in a drawn frame
// with the camera the renderer holds for it, that call puts the model exactly
// on the drawn camera, and the model is drawn as placed (SceneNode::drawWorld
// does not blend a matrix recomputed after the game frame ended). The sky's
// own rotation (the roll by the distance from the last position, the wind
// spin by the frame step) advances per call, as in the original (once per
// view), so with that call it would turn faster at drawn rates above 30 Hz.
// This is dormant: every shipped sky has MotionSpeed and WindSpeed 0.
//
// Slots it keeps from Object3D: 1-11, 14-18, 24-28, 30-47; slot 12 and 13
// (SetPosition, SetRotation) are the no-op MA 0x00011b30, so code that moves
// the node (MACorporal::SyncModelToBody for MASky2) leaves it alone. Slot 48
// MA 0x00011690 (an /OPT:ICF "return true" past Object3D's slots) has no
// caller found and is not declared. The render item's slots 2-6 are
// Object3D's; its slot 0 (MA 0x0018e530) and the Subject's (MA 0x0018e520)
// are thunks to the deleting destructor.

#include "core/Math.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/scene/Object3D.h"

#include <array>
#include <cstdint>
#include <string>

namespace ma::engine {
class SceneMgr;
class mgD3DRenderer;
} // namespace ma::engine

namespace ma::game {

class SkyNode : public engine::Object3D {
public:
    // MA 0x0018ebd0 SkyNode::SkyNode(scene, renderer): Object3D's with the
    // renderer; motion speed 1, sky fog off with colour 0x50 grey (alpha
    // 0x50 too), start 200 and end 500; wind direction (1, 0, 0) and speed
    // 0.001; frame step 0; no model; the name "Sky Node" (assigned without
    // its hash); not collidable (both bits); no shadow (bit 8 cleared) and
    // drawn outside the render queue (bit 9 set); the scene kept (+0x1d0).
    SkyNode(engine::SceneMgr* scene, engine::mgD3DRenderer* renderer);
    // slot 0 MA 0x0018e540 SkyNode::ScalarDeletingDtor, MA 0x0018e340
    // SkyNode::~SkyNode: the model's tree destroyed (its slot 4), then
    // Object3D's.
    ~SkyNode() override;

    // --- SceneNode slots ---------------------------------------------------------------------
    // slots 12, 13 MA 0x00011b30 (no-op): the node is placed by
    // UpdateTransform only.
    void setPosition(const Vec3& position) override { (void)position; }
    void setRotation(const Transform& rotation) override { (void)rotation; }
    // slots 19 and 20 MA 0x00213580 (an /OPT:ICF body, the terrain node's
    // too): always inside (2).
    std::int32_t testFrustum(const engine::Frustum& frustum) override {
        (void)frustum;
        return 2;
    }
    std::int32_t cullTest(const engine::Frustum& frustum) override {
        (void)frustum;
        return 2;
    }
    // slots 21, 22, 23 MA 0x0018e4c0, 0x0018e4e0, 0x0018e500 (unnamed;
    // OpenMA: SkyNode::Find, FindByHash, FindAll): the model's (a jump to its
    // slot), none without a model.
    engine::SceneNode* find(std::string_view name, engine::FindMode mode, std::int32_t childMode) override;
    engine::SceneNode* findByHash(std::uint32_t hash, std::int32_t childMode) override;
    std::int32_t findAll(std::string_view name, std::vector<engine::SceneNode*>& out, std::int32_t childMode,
                         engine::FindMode mode) override;
    // slot 29 MA 0x0018e790 SkyNode::UpdateTransform: see the .cpp. Always
    // true.
    bool updateTransforms(bool force) override;

    // --- render item slots (vtable 0x0031188c) -----------------------------------------------
    // slot 1 MA 0x0018e560 SkyNode::RenderWithSkyFog: nothing unless the node
    // is visible (bit 0, false); with a model, the renderer's fog switched to
    // the sky's (or off) and Z write and Z test off around DrawSubtree, then
    // all restored. True.
    bool render() override;

    // --- non-virtual ------------------------------------------------------------------------
    // MA 0x0018e3c0 SkyNode::DrawSubtree(node): the node's render item drawn
    // (interface 1, its slot 1), then each active child's subtree, without
    // culling or visibility tests.
    static void drawSubtree(engine::SceneNode* node);
    // MA 0x0018e430 SkyNode::SetScale, MA 0x0018e450 SkyNode::SetOffset, MA
    // 0x0018e470 SkyNode::SetMotionSpeed, MA 0x0018e4b0
    // SkyNode::SetFrameDtMs: the field. True.
    bool setSkyScale(const Vec3& scale);
    bool setOffset(const Vec3& offset);
    bool setMotionSpeed(float speed);
    bool setFrameDtMs(std::int32_t dtMs);
    // MA 0x0018e480 SkyNode::SetWind(direction, speed). True.
    bool setWind(const Vec3& direction, float speed);
    // MA 0x0018e670 SkyNode::SetModel(path): the old model's tree destroyed;
    // a non-empty path instantiated through the World's resource cache
    // (InstantiateNode); without a model false. Otherwise the model's scale
    // is kept as its base scale and its render state gets shading set to 1
    // (unlit: mask bit 0, bits 1:0 = 1). True.
    bool setModel(const std::string& path);
    // OpenMA (tests): SetModel with a model tree the caller made (owned from
    // then on), for a World without a scene manager to load files.
    bool setModelNode(engine::SceneNode* model);
    // MA 0x0018e740 SkyNode::SetFog(on, start, end, colour): the colour's
    // four bytes in memory order (B, G, R, A, as the renderer's fog takes
    // them). True.
    bool setFog(bool on, float start, float end, const std::array<std::uint8_t, 4>& colour);

    // OpenMA: the node's render state with shading set to 1 (no lighting:
    // mask bit 0, bits 1:0 = 1), as SetModel and MASky2::Activate write it
    // inline.
    static engine::MaterialRenderState unlitState(const engine::SceneNode& node);

    // The rotation every sky node accumulates (MA 0x003894a0, a
    // function-local static of UpdateTransform made the identity on first
    // use, guard 0x003894e0).
    static Mat44& skyRotation();

    engine::SceneNode* model() const { return m_model; }
    const Vec3& skyScale() const { return m_skyScale; }
    const Vec3& offset() const { return m_offset; }
    const Vec3& baseScale() const { return m_baseScale; }
    float motionSpeed() const { return m_motionSpeed; }
    bool fogOn() const { return m_fogOn; }
    const std::array<std::uint8_t, 4>& fogColour() const { return m_fogColour; }
    float fogStart() const { return m_fogStart; }
    float fogEnd() const { return m_fogEnd; }
    const Vec3& windDirection() const { return m_windDirection; }
    float windSpeed() const { return m_windSpeed; }
    std::int32_t frameDtMs() const { return m_frameDtMs; }
    engine::SceneMgr* sceneMgr() const { return m_scene; }

private:
    // The end of SetModel: the model kept, its scale as the base scale, made
    // unlit. False without a model.
    bool adoptModel(engine::SceneNode* model);

    engine::SceneNode* m_model = nullptr;                            // +0x180 (owned: its tree)
    Vec3 m_skyScale;                                                 // +0x184 (not set by the constructor)
    Vec3 m_offset;                                                   // +0x190 (not set by the constructor)
    Vec3 m_baseScale;                                                // +0x19c the model's scale (SetModel)
    float m_motionSpeed = 1.0f;                                      // +0x1a8
    bool m_fogOn = false;                                            // +0x1ac
    std::array<std::uint8_t, 4> m_fogColour{0x50, 0x50, 0x50, 0x50}; // +0x1ad (B, G, R, A)
    float m_fogStart = 200.0f;                                       // +0x1b4
    float m_fogEnd = 500.0f;                                         // +0x1b8
    Vec3 m_windDirection{1.0f, 0.0f, 0.0f};                          // +0x1bc
    float m_windSpeed = 0.001f;                                      // +0x1c8 (0x3a83126f)
    std::int32_t m_frameDtMs = 0;                                    // +0x1cc
    engine::SceneMgr* m_scene = nullptr;                             // +0x1d0 (no reader found)
};

} // namespace ma::game
