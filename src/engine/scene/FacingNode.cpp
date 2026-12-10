#include "engine/scene/FacingNode.h"

#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"

namespace ma::engine {

using namespace node_flags;

// MA 0x000582e0 FacingNode::FacingNode
FacingNode::FacingNode(mgD3DRenderer* renderer) : Object3D(renderer) {
    m_flags &= ~(kCollidable | kCastsShadow);
    m_type = static_cast<std::int32_t>(SceneNodeType::Facing);
}

// MA 0x00058330 FacingNode::~FacingNode, MA 0x000584a0 (slot 0)
FacingNode::~FacingNode() = default;

// MA 0x00058350 FacingNode::Clone (CopyFrom's answer is not checked).
SceneNode* FacingNode::clone() {
    auto* node = new FacingNode(renderer());
    node->setFileManager(fileManager()); // OpenMA (Object3D's shadow-mesh lookups)
    node->copyFrom(*this);
    return node;
}

// MA 0x00058440 FacingNode::CopyFrom. Called only with facing nodes (Clone).
bool FacingNode::copyFrom(const SceneNode& other) {
    Object3D::copyFrom(other);
    m_facingFlags = static_cast<const FacingNode&>(other).m_facingFlags;
    return true;
}

// MA 0x00058470 FacingNode::SetRotation
void FacingNode::setRotation(const Transform& rotation) {
    m_facingFlags |= kRotationSet;
    SceneNode::setRotation(rotation);
}

// MA 0x000584c0 FacingNode::Render: a visible node's basis is the direction
// to the active camera with the camera's up vector (Transform::SetPosDir,
// MA 0x001f56e0); with its rotation set, the node's own roll about Z comes
// first (Matrix4::RotationZ MA 0x001f7e90, times the basis MA 0x001f6830).
// The rows are scaled by the world scale (MA 0x001f8540), the translation is
// the world position, and every mesh is drawn with the accumulated render
// state (renderer slots +0x74 and +0x7c).
bool FacingNode::render() {
    if ((m_flags & kVisible) == 0)
        return true;
    mgD3DRenderer* r = renderer();
    mgD3DCamera* camera = r->activeCamera(); // renderer slot +0x94
    if (camera == nullptr)                   // OpenMA: the original has a camera whenever it draws
        return true;
    Vec3 eye;
    camera->position(&eye); // camera slot +0x18
    // OpenMA (frame rate): the blended world matrix (the current one at
    // alpha 1).
    const Mat44 world = RenderItem::drawnWorld(*this);
    const Vec3 position = world.row(3);
    Transform cameraRotation;
    cameraRotation.setIdentityEuler();
    camera->transform(&cameraRotation); // camera slot +0x1c
    Vec3 cameraForward;
    Vec3 cameraUp;
    cameraRotation.getDirectionUp(&cameraForward, &cameraUp);
    const Vec3 toCamera{eye.x - position.x, eye.y - position.y, eye.z - position.z};

    Transform facing;
    facing.setDirectionUp(toCamera, cameraUp);
    Mat44 m;
    if ((m_facingFlags & kRotationSet) != 0) {
        float yaw = 0.0f;
        float pitch = 0.0f;
        float roll = 0.0f;
        m_rotation.getEuler(&yaw, &pitch, &roll);
        const Mat44 rollMatrix = Mat44::rotationZ(roll);
        m = rollMatrix * facing.matrix();
    } else {
        m = facing.matrix();
    }
    m.scaleRows(m_worldScale);
    m.setRow(3, position);
    m.m[3][3] = 1.0f;
    r->setWorldMatrix(m);
    for (mgMesh* mesh : meshes())
        r->drawMeshWithParams(mesh, m_accumRenderState);
    return true;
}

} // namespace ma::engine
