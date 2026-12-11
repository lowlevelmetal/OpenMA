#include "game/world/sky/SkyNode.h"

#include "core/Scalar.h"
#include "core/Transform.h"
#include "core/X87.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/RenderItem.h"
#include "game/mission/ResourceCache.h"
#include "game/world/World.h"

namespace ma::game {

using engine::SceneNode;

namespace {

// MA 0x0031197c: 2 pi / 1000, the radians of one revolution per 1000 (per
// thousand units moved, or per thousand milliseconds).
constexpr float kTwoPiPerThousand = 0.006283186f;

// The axis across a horizontal direction as UpdateTransform builds it: the
// cross product of (0, 1, 0) and `d` with its literal products by 0.0f kept
// (0x002e83ac), negated. The first component stays at 53 bits until it is
// negated and stored; the other two are stored, then negated.
Vec3 axisAcross(const Vec3& d) {
    const X87 a = static_cast<X87>(d.z) - static_cast<X87>(d.y) * 0.0f;
    const auto b = static_cast<float>(static_cast<X87>(d.x) * 0.0f - static_cast<X87>(d.z) * 0.0f);
    const auto c = static_cast<float>(static_cast<X87>(d.y) * 0.0f - static_cast<X87>(d.x));
    return {static_cast<float>(-a), -b, -c};
}

} // namespace

// MA 0x0018ebd0 SkyNode::SkyNode
SkyNode::SkyNode(engine::SceneMgr* scene, engine::mgD3DRenderer* renderer)
    : Object3D(renderer), m_scene(scene) {
    m_name = "Sky Node";     // the string only: the name's hash is not computed
    setCollidable(false, 1); // MA 0x0004c1c0
    m_flags = (m_flags & ~engine::node_flags::kCastsShadow) | engine::node_flags::kBypassQueue;
}

// MA 0x0018e540 SkyNode::ScalarDeletingDtor, MA 0x0018e340 SkyNode::~SkyNode
SkyNode::~SkyNode() {
    if (m_model != nullptr)
        m_model->destroyTree(); // slot 4
    m_model = nullptr;
}

// MA 0x0018e4c0 (unnamed)
SceneNode* SkyNode::find(std::string_view name, engine::FindMode mode, std::int32_t childMode) {
    if (m_model == nullptr)
        return nullptr;
    return m_model->find(name, mode, childMode); // slot 21
}

// MA 0x0018e4e0 (unnamed)
SceneNode* SkyNode::findByHash(std::uint32_t hash, std::int32_t childMode) {
    if (m_model == nullptr)
        return nullptr;
    return m_model->findByHash(hash, childMode); // slot 22
}

// MA 0x0018e500 (unnamed)
std::int32_t SkyNode::findAll(std::string_view name, std::vector<SceneNode*>& out, std::int32_t childMode,
                              engine::FindMode mode) {
    if (m_model == nullptr)
        return 0;
    return m_model->findAll(name, out, childMode, mode); // slot 23
}

Mat44& SkyNode::skyRotation() {
    static Mat44 rotation = Mat44::identity(); // 0x003894a0, guard 0x003894e0
    return rotation;
}

// The inline code of MA 0x0018e670 SkyNode::SetModel and MA 0x0011af90
// MASky2::Activate: a MaterialRenderState constructed (MA 0x0003d530), then
// overwritten whole by the node's.
engine::MaterialRenderState SkyNode::unlitState(const SceneNode& node) {
    engine::MaterialRenderState state;
    state.construct();
    state = node.renderState(); // MA 0x0004c290
    state.mask |= 1u;
    state.bits = (state.bits & ~2u) | 1u;
    return state;
}

// MA 0x0018e790 SkyNode::UpdateTransform. With a model: the active camera's
// position plus the offset is where the model goes; the effective scale is
// the scale times the model's base scale. The camera's rotation is fetched
// too and not used. A horizontal move from the last position rolls the
// shared rotation about the axis across the move by the 3D distance times
// the motion speed (2 pi per 1000 units at speed 1); a wind speed and a
// non-zero wind direction spin it by the frame step times the speed (2 pi
// per second at speed 1). Each rotation multiplies the shared matrix on the
// right. A copy of it, its rows normalised and its columns scaled by the
// effective scale, becomes the model's rotation; the model gets the
// position and a unit scale, and its own transform update. The position is
// kept (+0x30) for the next call.
bool SkyNode::updateTransforms(bool force) {
    if (m_model == nullptr)
        return true;
    const Vec3 previous = m_position;
    engine::mgD3DRenderer* renderer = World::get().renderer();                              // MA 0x000c6eb0
    engine::mgD3DCamera* camera = renderer != nullptr ? renderer->activeCamera() : nullptr; // slot 37
    if (camera == nullptr) // OpenMA: no renderer or camera (tests); the original has one
        return true;
    Vec3 pos;
    camera->position(&pos); // slot 6
    pos.x = static_cast<float>(static_cast<X87>(pos.x) + m_offset.x);
    pos.y = static_cast<float>(static_cast<X87>(pos.y) + m_offset.y);
    pos.z = static_cast<float>(static_cast<X87>(pos.z) + m_offset.z);
    const Vec3 scale{static_cast<float>(static_cast<X87>(m_skyScale.x) * m_baseScale.x),
                     static_cast<float>(static_cast<X87>(m_skyScale.y) * m_baseScale.y),
                     static_cast<float>(static_cast<X87>(m_skyScale.z) * m_baseScale.z)};
    Transform cameraRotation;
    cameraRotation.setIdentityEuler();  // MA 0x001f56a0
    camera->transform(&cameraRotation); // slot 7, not read afterwards
    cameraRotation.updateMatrix();      // MA 0x001f55e0 when dirty

    // The move since the last call, its height dropped.
    Vec3 flat{static_cast<float>(static_cast<X87>(pos.x) - previous.x), 0.0f,
              static_cast<float>(static_cast<X87>(pos.z) - previous.z)};
    Mat44& rotation = skyRotation();
    Transform step;
    const X87 flatLength = math::sqrtClamped(
        static_cast<float>(static_cast<X87>(flat.z) * flat.z + static_cast<X87>(flat.x) * flat.x));
    if (!(flatLength == 0.0)) {
        flat.normalize(); // MA 0x00037c50
        const Vec3 axis = axisAcross(flat);
        const Vec3 back{static_cast<float>(static_cast<X87>(previous.x) - pos.x),
                        static_cast<float>(static_cast<X87>(previous.y) - pos.y),
                        static_cast<float>(static_cast<X87>(previous.z) - pos.z)};
        const X87 distance = math::sqrtClamped(
            static_cast<float>((static_cast<X87>(back.z) * back.z + static_cast<X87>(back.y) * back.y) +
                               static_cast<X87>(back.x) * back.x));
        step.setAxisAngle(axis,
                          static_cast<float>(distance * m_motionSpeed * kTwoPiPerThousand)); // MA 0x001f5720
        rotation *= step.matrix();                                                           // MA 0x001f6460
    }
    if (!(m_windSpeed == 0.0f)) {
        const Vec3& w = m_windDirection;
        const X87 windLength = math::sqrtClamped(static_cast<float>(
            (static_cast<X87>(w.x) * w.x + static_cast<X87>(w.y) * w.y) + static_cast<X87>(w.z) * w.z));
        if (!(windLength == 0.0)) {
            const Vec3 axis = axisAcross(w);
            step.setAxisAngle(
                axis, static_cast<float>(static_cast<X87>(m_frameDtMs) * m_windSpeed * kTwoPiPerThousand));
            rotation *= step.matrix();
        }
    }
    Mat44 matrix = rotation;
    matrix.normalizeRows();                    // MA 0x001f65d0
    matrix.scaleColumns(scale);                // MA 0x001f85a0
    step.setMatrix(matrix);                    // MA 0x001f5560
    m_model->setRotation(step);                // slot 13
    m_model->setPosition(pos);                 // slot 12
    m_model->setScale(Vec3{1.0f, 1.0f, 1.0f}); // slot 14
    m_model->updateTransforms(force);          // slot 29
    m_position = pos;                          // a plain store: the node itself is not marked dirty
    return true;
}

// MA 0x0018e560 SkyNode::RenderWithSkyFog
bool SkyNode::render() {
    if ((m_flags & engine::node_flags::kVisible) == 0)
        return false;
    if (m_model == nullptr)
        return true;
    engine::mgD3DRenderer* renderer = World::get().renderer(); // MA 0x000c6eb0
    if (renderer == nullptr)                                   // OpenMA: no renderer (tests)
        return true;
    std::array<std::uint8_t, 4> savedColour{};
    float savedStart = 0.0f;
    float savedEnd = 0.0f;
    const bool fogWasOn = renderer->isFogEnabled(); // slot 50
    if (m_fogOn) {
        renderer->getFog(savedColour.data(), &savedStart, &savedEnd); // slot 51
        renderer->setFogEnable(true);                                 // slot 48
        renderer->setFog(m_fogColour.data(), m_fogStart, m_fogEnd);   // slot 49
    } else {
        renderer->setFogEnable(false);
    }
    renderer->setRenderMode(2, false); // slot 24: Z write off
    renderer->enableTest(2, false);    // slot 25: Z test off
    drawSubtree(m_model);
    renderer->enableTest(2, true);
    renderer->setRenderMode(2, true);
    renderer->setFogEnable(fogWasOn);
    if (m_fogOn)
        renderer->setFog(savedColour.data(), savedStart, savedEnd);
    return true;
}

// MA 0x0018e3c0 SkyNode::DrawSubtree
void SkyNode::drawSubtree(SceneNode* node) {
    void* item = nullptr;
    if (node->getInterface(1, &item))                     // slot 10
        static_cast<engine::RenderItem*>(item)->render(); // render item slot 1
    engine::ChildIterator it = 0;
    node->childBegin(it, engine::kActiveChildren); // slot 17
    for (SceneNode* child = node->childNext(it, engine::kActiveChildren); child != nullptr;
         child = node->childNext(it, engine::kActiveChildren)) // slot 18
        drawSubtree(child);
}

// MA 0x0018e430 SkyNode::SetScale
bool SkyNode::setSkyScale(const Vec3& scale) {
    m_skyScale = scale;
    return true;
}

// MA 0x0018e450 SkyNode::SetOffset
bool SkyNode::setOffset(const Vec3& offset) {
    m_offset = offset;
    return true;
}

// MA 0x0018e470 SkyNode::SetMotionSpeed
bool SkyNode::setMotionSpeed(float speed) {
    m_motionSpeed = speed;
    return true;
}

// MA 0x0018e480 SkyNode::SetWind
bool SkyNode::setWind(const Vec3& direction, float speed) {
    m_windDirection = direction;
    m_windSpeed = speed;
    return true;
}

// MA 0x0018e4b0 SkyNode::SetFrameDtMs
bool SkyNode::setFrameDtMs(std::int32_t dtMs) {
    m_frameDtMs = dtMs;
    return true;
}

// MA 0x0018e670 SkyNode::SetModel
bool SkyNode::setModel(const std::string& path) {
    if (m_model != nullptr)
        m_model->destroyTree(); // slot 4
    m_model = nullptr;
    // The path is read as a C string: up to its first NUL.
    const std::string_view text(path.c_str());
    SceneNode* model = nullptr;
    if (!text.empty()) {
        if (ResourceCache* cache = World::get().resourceCache()) // World +0x58; OpenMA: checked
            model = cache->instantiateNode(text);                // MA 0x000fc7e0
    }
    return adoptModel(model);
}

// OpenMA (tests): SetModel with a tree the caller made.
bool SkyNode::setModelNode(SceneNode* model) {
    if (m_model != nullptr && m_model != model)
        m_model->destroyTree(); // slot 4
    m_model = nullptr;
    return adoptModel(model);
}

// The end of MA 0x0018e670 SkyNode::SetModel.
bool SkyNode::adoptModel(SceneNode* model) {
    m_model = model;
    if (m_model == nullptr)
        return false;
    m_baseScale = m_model->scale();                // MA 0x0004c240
    m_model->setRenderState(unlitState(*m_model)); // slot 15
    return true;
}

// MA 0x0018e740 SkyNode::SetFog
bool SkyNode::setFog(bool on, float start, float end, const std::array<std::uint8_t, 4>& colour) {
    m_fogOn = on;
    m_fogColour = colour;
    m_fogEnd = end;
    m_fogStart = start;
    return true;
}

} // namespace ma::game
