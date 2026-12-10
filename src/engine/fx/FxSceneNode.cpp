#include "engine/fx/FxSceneNode.h"

#include "core/Transform.h"
#include "engine/core/Memory.h"
#include "engine/fx/Emitter.h"
#include "engine/fx/Manager.h"
#include "engine/fx/Sequencer.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/SceneMgr.h"
#include "engine/spatial/BoundingVolume.h"
#include "engine/spatial/Sphere.h"

#include <memory>
#include <new>

namespace ma::engine::mgfx {

namespace {

// The "mgFX\SceneNode" heap, MA 0x005253f4.
mem::Heap* g_fxSceneNodeHeap = nullptr;

// The radius of the node's bounding sphere until the sequencer grows it:
// 5.0f (pushed as 0x40a00000).
inline constexpr float kInitialRadius = 5.0f;

} // namespace

// MA 0x0020ea10 mgFX::SceneNode::SceneNode
SceneNode::SceneNode(mgD3DRenderer* renderer, SceneMgr* scene, Manager* manager) {
    init(renderer, scene, manager);
}

// MA 0x0020eab0 (named mgFX::SceneNode::SceneNodeDefault)
SceneNode::SceneNode() {
    init(nullptr, nullptr, nullptr);
    if (m_parent != nullptr && m_sequencer != nullptr)
        m_sequencer->setHolderNode(m_parent);
}

// MA 0x0020e700 mgFX::SceneNode::~SceneNode
SceneNode::~SceneNode() {
    if (m_sequencer != nullptr)
        m_manager->destroySequencer(m_sequencer);
}

// The heap's creation is inlined in MA 0x0020eb60 (named
// mgFX::SceneNode::CreateInstance).
void* SceneNode::operator new(std::size_t size) {
    mem::createHeapOnce(g_fxSceneNodeHeap, 0x7fffffff, "mgFX\\SceneNode", mem::kHeapUsePools);
    // OpenMA: the memory is the C++ allocator's; the heap is an accounting
    // category (engine/core/Memory.h).
    return ::operator new(size);
}

void SceneNode::operator delete(void* p) noexcept {
    ::operator delete(p);
}

// MA 0x0020e530 (named mgFX::SceneNode::Init)
void SceneNode::init(mgD3DRenderer* renderer, SceneMgr* scene, Manager* manager) {
    m_manager = manager;
    m_type = static_cast<std::int32_t>(SceneNodeType::FxNode);
    m_scene = scene;
    m_renderer = renderer;
    m_stopped = false;
    setCollidable(false, 1);
    Sphere sphere;
    sphere.set(Vec3{0.0f, 0.0f, 0.0f}, kInitialRadius);
    setBoundingVolume(std::make_unique<SphereVolume>(sphere), false);
    if (m_sequencer != nullptr) {
        m_sequencer->setOwnerNode(this);
        if (m_parent != nullptr)
            m_sequencer->setHolderNode(m_parent);
    }
}

// MA 0x0020e660 mgFX::SceneNode::Load
bool SceneNode::loadEffect(const char* path, bool start) {
    if (m_manager == nullptr) // OpenMA: a node made without a manager (tests)
        return false;
    m_sequencer = m_manager->loadSequencer(path);
    if (m_sequencer == nullptr)
        return false;
    m_slots = m_sequencer->slots().data();
    m_sequencer->addListener(this);
    m_sequencer->setOwnerNode(this);
    if (m_parent != nullptr)
        m_sequencer->setHolderNode(m_parent);
    if (start)
        m_sequencer->start();
    m_sequencer->drift() = Vec3{0.0f, 0.0f, 0.0f};
    return true;
}

// MA 0x0020e1e0 mgFX::SceneNode::CopyFrom
bool SceneNode::copyFrom(const engine::SceneNode& other) {
    engine::SceneNode::copyFrom(other); // MA 0x0004e640
    const auto& o = static_cast<const SceneNode&>(other);
    for (int i = 0; i < 4; ++i)
        m_copied17c[i] = o.m_copied17c[i];
    m_renderer = o.m_renderer;
    m_scene = o.m_scene;
    m_manager = o.m_manager;
    // OpenMA: the original copies the other node's sequencer unchecked (a
    // node whose file did not load, or made without a manager, has none).
    if (o.m_sequencer == nullptr || m_manager == nullptr)
        return true;
    m_sequencer = new Sequencer(m_manager);
    m_sequencer->cloneFrom(*o.m_sequencer);
    m_sequencer->setOwnerNode(this);
    m_manager->addSequencer(m_sequencer);
    m_slots = m_sequencer->slots().data();
    return true;
}

// MA 0x0020eb60 (named mgFX::SceneNode::CreateInstance)
engine::SceneNode* SceneNode::clone() {
    auto* copy = new SceneNode();
    copy->copyFrom(*this); // slot 9
    return copy;
}

// MA 0x0020e410 (the /OPT:ICF GetInterface)
bool SceneNode::getInterface(std::int32_t id, void** out) {
    if (id != 1)
        return false;
    *out = static_cast<RenderItem*>(this);
    return true;
}

// MA 0x0020e7b0 (named mgFX::SceneNode::OnRemove)
bool SceneNode::destroyTree() {
    if (m_stopped)
        return engine::SceneNode::destroyTree(); // MA 0x0004e090
    if (m_sequencer != nullptr)                  // OpenMA: see computeWorldMatrix
        m_sequencer->stop();
    m_stopped = true;
    // A placeholder at this node's world position (its parent's, when it has
    // one) holds the effect while its particles finish.
    auto* holder = new engine::SceneNode();
    if (m_parent != nullptr) {
        const Vec3 at = m_parent->worldPosition();
        detach();                // slot 2
        holder->setPosition(at); // slot 12
    } else {
        const Vec3 at = worldPosition();
        detach();
        holder->setPosition(at);
    }
    if (m_scene != nullptr) // OpenMA: the original reads it unchecked
        m_scene->addToScene(holder, 1, true);
    holder->addChild(this); // slot 1
    if (m_sequencer != nullptr) {
        m_sequencer->setHolderNode(holder);
        m_sequencer->setOwnerNode(nullptr);
    }
    return true;
}

// MA 0x0020e910 (named mgFX::SceneNode::UpdateWorldTransform)
bool SceneNode::computeWorldMatrix() {
    const bool result = engine::SceneNode::computeWorldMatrix();
    const Vec3 position = worldPosition();
    if (m_slots != nullptr) {
        m_slots[0] = position.x;
        m_slots[1] = position.y;
        m_slots[2] = position.z;
    }
    // OpenMA: the original writes through a null sequencer (a node whose
    // file did not load) and faults.
    if (m_sequencer != nullptr) {
        m_sequencer->position() = position;
        Transform transform;
        transform.setMatrix(m_world); // MA 0x001f5560 Transform::SetMatrix
        m_sequencer->transform() = transform;
        m_sequencer->onTransformChanged();
    }
    return result;
}

// MA 0x0020ec10 (named mgFX::SceneNode::Render): the particles are in world
// space.
bool SceneNode::render() {
    static const Mat44 identity = Mat44::identity(); // MA 0x00525400, its guard bit 0x00525440
    if (m_renderer == nullptr)                       // OpenMA: the original reads it unchecked
        return true;
    mgD3DCamera* camera = m_renderer->activeCamera(); // slot 37
    if (camera == nullptr || !camera->isOrtho()) {    // camera slot 12
        m_renderer->setWorldMatrix(identity);         // slot 29
        if (m_sequencer != nullptr)                   // OpenMA: see computeWorldMatrix
            m_sequencer->render();
    }
    return true;
}

// MA 0x0020e320 mgFX::SceneNode::OnSequencerEvent
void SceneNode::onSequencerEvent(std::int32_t id, std::int32_t a, std::int32_t b, std::int32_t c) {
    (void)a;
    (void)b;
    (void)c;
    if (id == 2)
        m_stopped = true;
}

// MA 0x0020e340 mgFX::SceneNode::Start
void SceneNode::start() {
    if (m_sequencer == nullptr)
        return;
    m_sequencer->start();
}

// MA 0x0020e330 mgFX::SceneNode::TriggerEvent
void SceneNode::triggerEvent(std::int32_t id) {
    if (m_sequencer != nullptr) // OpenMA: see computeWorldMatrix
        m_sequencer->triggerEvent(static_cast<std::uint32_t>(id));
}

// MA 0x0020e350 mgFX::SceneNode::SetEmitterVelocity
void SceneNode::setEmitterVelocity(const Vec3& velocity, std::int32_t index) {
    if (m_sequencer == nullptr)
        return;
    Emitter* emitter = m_sequencer->getEmitter(index);
    if (emitter == nullptr)
        return;
    emitter->setParameter(0x11, &velocity.x);
    emitter->setParameter(0x12, &velocity.y);
    emitter->setParameter(0x13, &velocity.z);
}

// MA 0x0020e3a0 mgFX::SceneNode::GetEmitterVelocity
void SceneNode::getEmitterVelocity(Vec3* velocity, std::int32_t index) {
    if (m_sequencer == nullptr)
        return;
    Emitter* emitter = m_sequencer->getEmitter(index);
    if (emitter == nullptr)
        return;
    emitter->getParameter(0x11, &velocity->x);
    emitter->getParameter(0x12, &velocity->y);
    emitter->getParameter(0x13, &velocity->z);
}

// MA 0x0020e3f0 mgFX::SceneNode::SetDriftVelocity
void SceneNode::setDriftVelocity(const Vec3& velocity) {
    if (m_sequencer != nullptr) // OpenMA: see computeWorldMatrix
        m_sequencer->drift() = velocity;
}

// MA 0x0020e440 mgFX::SceneNode::SetEmissionRate (the count read again
// after every emitter)
void SceneNode::setEmissionRate(float rate) {
    if (m_sequencer == nullptr)
        return;
    for (std::int32_t i = 0; i < m_sequencer->emitterCount(); ++i) {
        if (Emitter* emitter = m_sequencer->getEmitter(i))
            emitter->setParameter(0, &rate);
    }
}

// MA 0x0020e4a0 mgFX::SceneNode::GetEmissionRate
X87 SceneNode::emissionRate() {
    float rate = 0.0f;
    if (m_sequencer != nullptr) {
        for (std::int32_t i = 0; i < m_sequencer->emitterCount(); ++i) {
            if (Emitter* emitter = m_sequencer->getEmitter(i))
                emitter->getParameter(0, &rate);
        }
    }
    return rate;
}

// MA 0x0020e510 mgFX::SceneNode::IsFinished
bool SceneNode::isFinished() {
    // OpenMA: a node without a sequencer (see computeWorldMatrix) never
    // finishes.
    return m_sequencer != nullptr && m_sequencer->isFinished();
}

} // namespace ma::engine::mgfx
