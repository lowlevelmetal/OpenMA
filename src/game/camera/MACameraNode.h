#pragma once

// MACameraNode (primary vtable 0x00311ac8 with 49 slots, the camera
// interface's 0x00311ab0 at +0x160, the Subject's 0x00311ab4 at +0x14; 0x190
// bytes from the "SceneMgr\SceneNode" pool; local/re/maps/camera.md 1.1): the
// render camera an MACamera makes for itself (MACamera::CreateRenderCamera).
// A CameraNode that knows its camera entity (+0x180) and hands the scene
// renderer's BeginView and EndView of its view on to the camera's slots 29 and
// 30 (OnViewBegin, OnViewEnd).
//
// Slots it keeps: every CameraNode slot but 0, 47 and 48. The Subject's and
// the camera interface's slot 0 (MA 0x00192830, 0x00192840) are thunks to the
// scalar deleting destructor MA 0x00192850.

#include "engine/scene/CameraNode.h"

namespace ma::game {

class MACamera;

class MACameraNode final : public engine::CameraNode {
public:
    // MA 0x00192790 MACameraNode::MACameraNode(renderer): CameraNode's, no
    // camera entity.
    explicit MACameraNode(engine::mgD3DRenderer* renderer);
    // slot 0 MA 0x00192850 (unnamed: the scalar deleting destructor), MA
    // 0x001927d0 (unnamed: the destructor, CameraNode's).
    ~MACameraNode() override;

    // slot 47 MA 0x001927f0 MACameraNode::BeginView: CameraNode's, then the
    // camera entity's slot 29 (OnViewBegin) when there is one.
    void beginView() override;
    // slot 48 MA 0x00192810 MACameraNode::EndView: CameraNode's, then the
    // camera entity's slot 30 (OnViewEnd) when there is one. The original
    // answers what the camera's slot leaves in AL (nothing in particular);
    // OpenMA answers CameraNode's answer.
    bool endView() override;

    MACamera* ownerCamera() const { return m_camera; }
    void setOwnerCamera(MACamera* camera) { m_camera = camera; }

private:
    MACamera* m_camera = nullptr; // +0x180
    // OpenMA (frame rate): the camera's OnViewBegin ran and its OnViewEnd has
    // not yet. The scene renderer's preparing of a game frame that is not
    // drawn (SceneRenderer::prepareView) begins a view without ending it; the
    // next BeginView then ends it first, so that the camera's hooks stay
    // paired (the third-person camera restores the blockers it made
    // transparent).
    bool m_viewOpen = false;
};

} // namespace ma::game
