#include "game/camera/MACameraNode.h"

#include "game/camera/MACamera.h"

namespace ma::game {

// MA 0x00192790 MACameraNode::MACameraNode
MACameraNode::MACameraNode(engine::mgD3DRenderer* renderer) : CameraNode(renderer) {}

// MA 0x001927d0 (the destructor), MA 0x00192850 (scalar deleting), MA
// 0x00192830 and 0x00192840 (its thunks). OpenMA: a camera that still names
// this node forgets it.
MACameraNode::~MACameraNode() {
    if (m_camera != nullptr)
        m_camera->forgetRenderNode();
}

// MA 0x001927f0 MACameraNode::BeginView
void MACameraNode::beginView() {
    if (m_viewOpen && m_camera != nullptr) { // OpenMA: see the header
        m_viewOpen = false;
        m_camera->onViewEnd(); // slot 30
    }
    CameraNode::beginView(); // MA 0x00056790
    if (m_camera == nullptr)
        return;
    m_viewOpen = true;
    m_camera->onViewBegin(); // slot 29 (+0x74)
}

// MA 0x00192810 MACameraNode::EndView
bool MACameraNode::endView() {
    const bool applied = CameraNode::endView(); // MA 0x00056900
    if (m_camera == nullptr)
        return applied;
    m_viewOpen = false;
    m_camera->onViewEnd(); // slot 30 (+0x78)
    return applied;
}

} // namespace ma::game
