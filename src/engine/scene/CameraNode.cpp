#include "engine/scene/CameraNode.h"

#include "core/Geometry.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/CameraController.h"

#include <algorithm>

namespace ma::engine {

using namespace node_flags;

// MA 0x00056c90 CameraNode::CameraNode
CameraNode::CameraNode(mgD3DRenderer* renderer) : m_renderer(renderer) {
    if (m_renderer != nullptr)               // OpenMA: a camera node without a renderer (tests)
        m_renderer->createCamera(&m_camera); // slot 34
    m_name = "Camera";
    m_flags &= ~kCollidable;
}

// MA 0x000569f0 CameraNode::~CameraNode
CameraNode::~CameraNode() {
    if (m_renderer != nullptr)
        m_renderer->destroyCamera(m_camera); // slot 35
    for (CameraController* controller : m_controllers)
        controller->release(); // slot 3
    m_controllers.clear();
    m_otherControllers.clear();
}

// MA 0x00056da0 CameraNode::Clone (CopyFrom's answer is not checked)
SceneNode* CameraNode::clone() {
    auto* node = new CameraNode(m_renderer);
    node->copyFrom(*this);
    return node;
}

// MA 0x000567d0 CameraNode::CopyFrom. Called only with camera nodes (Clone).
bool CameraNode::copyFrom(const SceneNode& other) {
    SceneNode::copyFrom(other);
    const auto& camera = static_cast<const CameraNode&>(other);
    if (m_camera != nullptr && camera.m_camera != nullptr) { // OpenMA: cameras without a renderer
        float zNear = 0.0f;
        float zFar = 0.0f;
        float fov = 0.0f;
        camera.m_camera->projection(&zNear, &zFar, &fov); // slot 9
        m_camera->setProjection(zNear, zFar, fov, false); // slot 4
        ViewportRect viewport;
        camera.m_camera->viewport(&viewport); // slot 10
        m_camera->setViewport(viewport);      // slot 5
    }
    m_active = camera.m_active;
    return true;
}

// MA 0x000566e0 CameraNode::GetInterface
bool CameraNode::getInterface(std::int32_t id, void** out) {
    if (id != 3)
        return false;
    *out = static_cast<CameraItem*>(this);
    return true;
}

// MA 0x00056710 CameraNode::SetPosition
void CameraNode::setPosition(const Vec3& position) {
    SceneNode::setPosition(position);
    m_poseMoved = true;
    if (m_camera != nullptr)
        m_camera->setPosition(position); // slot 1
}

// MA 0x00056730 CameraNode::SetRotation
void CameraNode::setRotation(const Transform& rotation) {
    SceneNode::setRotation(rotation);
    m_poseMoved = true;
    if (m_camera != nullptr)
        m_camera->setTransform(m_rotation); // slot 2
}

// MA 0x00056970 CameraNode::ComputeWorldMatrix: SceneNode's; then each
// enabled controller's update (slot 4). One that answers false is taken out
// of the list (without its release or the count, as in the original); one
// that answers true marks the node dirty, once.
bool CameraNode::computeWorldMatrix() {
    const bool computed = SceneNode::computeWorldMatrix();
    m_poseMoved = false; // OpenMA (frame rate): the world matrix has the local pose
    bool marked = false;
    for (auto it = m_controllers.begin(); it != m_controllers.end();) {
        CameraController* controller = *it;
        if (!controller->enabled()) { // MA 0x0005b140
            ++it;
            continue;
        }
        if (controller->update()) {
            if (!marked) {
                markDirty();
                marked = true;
            }
            ++it;
        } else {
            it = m_controllers.erase(it);
        }
    }
    return computed;
}

// MA 0x00056790 CameraNode::BeginView: the camera's position (slot 1) and
// rotation (slot 2) from the node's local ones, then the renderer's active
// camera (slot 36).
void CameraNode::beginView() {
    if (m_camera == nullptr) // OpenMA: no renderer (tests)
        return;
    // OpenMA (frame rate): between game frames the blended world matrix of
    // the node, unless its position or rotation was set since its world
    // matrix was last computed (then its local transform is newer than either
    // matrix). Not the dirty flag: the controllers keep it set (see the
    // header).
    m_viewBlended = RenderItem::drawAlpha() < 1.0f && !m_poseMoved;
    if (m_viewBlended) {
        const Mat44 world = RenderItem::drawnWorld(*this);
        Transform rotation;
        rotation.setMatrix(world);
        m_camera->setPosition(world.row(3));
        m_camera->setTransform(rotation);
    } else {
        m_camera->setPosition(m_position);
        m_camera->setTransform(m_rotation);
    }
    m_renderer->setActiveCamera(m_camera);
}

// MA 0x00056900 CameraNode::EndView (a copy of ApplyControllers' body)
bool CameraNode::endView() {
    const bool applied = applyControllers();
    // OpenMA (frame rate): a blended view leaves the camera as the game frame
    // has it, so that nothing the game reads from it (WorldToScreen, the
    // frustum) comes from a drawn frame.
    if (m_viewBlended && m_camera != nullptr) {
        m_camera->setPosition(m_position);
        m_camera->setTransform(m_rotation);
    }
    m_viewBlended = false;
    return applied;
}

// MA 0x00056750 CameraNode::SetLens
bool CameraNode::setLens(float zNear, float zFar, float fovOrWidth, bool ortho) {
    return m_camera->setProjection(zNear, zFar, fovOrWidth, ortho);
}

// MA 0x00056760 CameraNode::SetViewport
bool CameraNode::setViewport(const ViewportRect& viewport) {
    return m_camera->setViewport(viewport);
}

// MA 0x00056770 CameraNode::ScreenToRay
bool CameraNode::screenToRay(float x, float y, Ray* out) {
    return m_camera->screenToRay(x, y, out);
}

// MA 0x00056780 CameraNode::WorldToScreen
bool CameraNode::worldToScreen(const Vec3& point, Vec2* out) const {
    return m_camera->worldToScreen(point, out);
}

// MA 0x00056850 CameraNode::LookAt
void CameraNode::lookAt(const Vec3& target) {
    const Vec3 direction{target.x - m_position.x, target.y - m_position.y, target.z - m_position.z};
    m_rotation.setDirectionUp(direction, Vec3{0.0f, 1.0f, 0.0f}); // MA 0x001f55a0
    m_poseMoved = true;
    if (m_camera != nullptr)
        m_camera->setTransform(m_rotation); // slot 2
}

// MA 0x000568c0 CameraNode::ApplyControllers
bool CameraNode::applyControllers() {
    for (CameraController* controller : m_controllers) {
        if (controller->enabled())
            controller->apply(m_camera); // slot 5
    }
    return true;
}

// MA 0x00056bf0 CameraNode::InsertController
std::int32_t CameraNode::insertController(CameraController* controller, std::int32_t position) {
    auto it = m_controllers.begin();
    for (std::int32_t i = 0; i < position && it != m_controllers.end(); ++i, ++it) {
        if (*it == controller)
            return -1;
    }
    // The entry at the insertion place is compared too (at the end the
    // original reads the list head's uninitialised value, which is no
    // controller).
    if (it != m_controllers.end() && *it == controller)
        return -1;
    m_controllers.insert(it, controller);
    controller->addRef(); // slot 2
    ++m_controllerCount;
    markDirty();
    return m_controllerCount;
}

// MA 0x00056910 CameraNode::RemoveController
bool CameraNode::removeController(CameraController* controller) {
    const auto it = std::find(m_controllers.begin(), m_controllers.end(), controller);
    if (it == m_controllers.end())
        return false;
    m_controllers.erase(it);
    controller->release(); // slot 3
    --m_controllerCount;
    return true;
}

} // namespace ma::engine
