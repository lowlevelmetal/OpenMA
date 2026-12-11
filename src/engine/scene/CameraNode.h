#pragma once

// CameraNode (vtable 0x2ec120, 49 slots, 0x180 bytes, constructor MA
// 0x00056c90; local/re/maps/scene.md 4.9): a scene node (type 2) that owns a
// renderer camera (mgD3DCamera, renderer slot 34) and gives the camera
// interface (id 3, at +0x160), by which SceneMgr::AddNode lists it as a
// view. The game's camera classes (unit G15) derive from it.
//
// Its position and rotation setters also move the renderer camera. When the
// scene renderer draws its view, BeginView (slot 47) gives the camera the
// node's *local* position and rotation (camera nodes are children of the
// root) and makes it the renderer's active camera; EndView (slot 48) applies
// the node's controllers (CameraController, a screen overlay). Every
// computation of the world matrix updates the controllers: one that answers
// false leaves the list, a live one keeps the node dirty.
//
// Frame rate (local/re/port/PLAN.md 4.11): a view drawn between two game
// frames gives the camera the node's world matrix blended by the drawn
// frame's alpha (SceneNode::drawWorld), and EndView puts the game frame's
// pose back; at alpha 1 it is the local transform, exactly as the original.
// Lens and viewport are the current ones. The blend is skipped only when the
// node's position or rotation was set after its world matrix was last
// computed (the local pose is then newer than either matrix): a controller
// keeps the node dirty without moving it (every camera with a fade overlay
// or letterbox bars has one), so the dirty flag does not tell.

#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneNode.h"

#include <cstdint>
#include <list>

namespace ma {
struct Ray;
}

namespace ma::engine {

class CameraController;
struct ViewportRect;

class CameraNode : public SceneNode, public CameraItem {
public:
    // MA 0x00056c90 CameraNode::CameraNode: the renderer's new camera (slot
    // 34), inactive, no controllers, the name "Camera", not collidable (bit
    // 2 cleared).
    explicit CameraNode(mgD3DRenderer* renderer);
    // MA 0x000569f0 CameraNode::~CameraNode: the camera destroyed (renderer
    // slot 35), the controllers released; slot 0 MA 0x00056c70 (the scalar
    // deleting destructor; the Subject's and the camera interface's thunks
    // MA 0x00056bd0, 0x00056be0; the interface's own MA 0x000566c0).
    ~CameraNode() override;

    // --- SceneNode slots -------------------------------------------------------------------
    // slot 8 MA 0x00056da0 CameraNode::Clone
    SceneNode* clone() override;
    // slot 9 MA 0x000567d0 CameraNode::CopyFrom: SceneNode's, then the other
    // camera's near, far and field of view (perspective: the orthographic
    // flag is not copied) and viewport, and the active flag.
    bool copyFrom(const SceneNode& other) override;
    // slot 10 MA 0x000566e0 CameraNode::GetInterface: 3 is the camera
    // interface at +0x160.
    bool getInterface(std::int32_t id, void** out) override;
    // slot 12 MA 0x00056710 CameraNode::SetPosition: SceneNode's, then the
    // camera's (its slot 1).
    void setPosition(const Vec3& position) override;
    // slot 13 MA 0x00056730 CameraNode::SetRotation: SceneNode's, then the
    // camera's (its slot 2) from the node's rotation.
    void setRotation(const Transform& rotation) override;
    // slot 35 MA 0x00056970 CameraNode::ComputeWorldMatrix
    bool computeWorldMatrix() override;
    // slot 39 MA 0x002134c0, slot 42 MA 0x00011690: SceneNode's (nothing to
    // load, nothing after).

    // --- CameraNode slots ------------------------------------------------------------------
    // slot 47 MA 0x00056790 CameraNode::BeginView
    virtual void beginView();
    // slot 48 MA 0x00056900 CameraNode::EndView: the enabled controllers
    // applied to the camera (the body of ApplyControllers). Returns true.
    virtual bool endView();

    // --- non-virtual --------------------------------------------------------------------------
    // MA 0x00056750 CameraNode::SetLens: the camera's slot 4.
    bool setLens(float zNear, float zFar, float fovOrWidth, bool ortho);
    // MA 0x00056760 CameraNode::SetViewport: the camera's slot 5.
    bool setViewport(const ViewportRect& viewport);
    // MA 0x00056770 CameraNode::ScreenToRay: the camera's slot 13.
    bool screenToRay(float x, float y, Ray* out);
    // MA 0x00056780 CameraNode::WorldToScreen: the camera's slot 14.
    bool worldToScreen(const Vec3& point, Vec2* out) const;
    // MA 0x00056850 CameraNode::LookAt: the rotation turned towards `target`
    // with the up vector (0, 1, 0) (Transform::SetPosDir) and given to the
    // camera. The node is not marked dirty.
    void lookAt(const Vec3& target);
    // MA 0x000568c0 CameraNode::ApplyControllers
    bool applyControllers();
    // MA 0x00056bf0 CameraNode::InsertController: `controller` inserted before
    // the one at `position` (or at the end) with a new reference, the node
    // marked dirty; the new count, or -1 when it is already among the first
    // `position` + 1.
    std::int32_t insertController(CameraController* controller, std::int32_t position);
    // MA 0x00056910 CameraNode::RemoveController: the controller taken out
    // and released; false when it is not in the list.
    bool removeController(CameraController* controller);

    mgD3DRenderer* renderer() const { return m_renderer; }
    mgD3DCamera* camera() const { return m_camera; }
    bool active() const { return m_active; }
    void setActive(bool active) { m_active = active; }
    const std::list<CameraController*>& controllers() const { return m_controllers; }
    std::int32_t controllerCount() const { return m_controllerCount; }

private:
    mgD3DRenderer* m_renderer = nullptr;             // +0x164
    mgD3DCamera* m_camera = nullptr;                 // +0x168
    bool m_active = false;                           // +0x16c
    std::list<CameraController*> m_otherControllers; // +0x170 (only freed by the destructor)
    std::list<CameraController*> m_controllers;      // +0x174
    std::int32_t m_controllerCount = 0;              // +0x178
    bool m_viewBlended = false;                      // OpenMA (frame rate): BeginView gave a blended pose
    bool m_poseMoved = false;                        // OpenMA (frame rate): set since last computed
};

} // namespace ma::engine
