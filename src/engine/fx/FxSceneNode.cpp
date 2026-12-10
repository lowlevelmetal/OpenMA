#include "engine/fx/FxSceneNode.h"

#include "core/Transform.h"
#include "engine/core/Memory.h"
#include "engine/fx/E12Pending.h"
#include "engine/fx/Emitter.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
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
        pendingE12::Sequencer_SetHolderNode(m_sequencer, m_parent);
}

// MA 0x0020e700 mgFX::SceneNode::~SceneNode
SceneNode::~SceneNode() {
    if (m_sequencer != nullptr)
        pendingE12::Manager_DestroySequencer(m_manager, m_sequencer);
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
        pendingE12::Sequencer_SetOwnerNode(m_sequencer, this);
        if (m_parent != nullptr)
            pendingE12::Sequencer_SetHolderNode(m_sequencer, m_parent);
    }
}

// MA 0x0020e660 mgFX::SceneNode::Load
bool SceneNode::loadEffect(const char* path, bool start) {
    m_sequencer = pendingE12::Manager_LoadSequencer(m_manager, path);
    if (m_sequencer == nullptr)
        return false;
    m_slots = pendingE12::Sequencer_slots(m_sequencer);
    pendingE12::Sequencer_AddListener(m_sequencer, this);
    pendingE12::Sequencer_SetOwnerNode(m_sequencer, this);
    if (m_parent != nullptr)
        pendingE12::Sequencer_SetHolderNode(m_sequencer, m_parent);
    if (start)
        pendingE12::Sequencer_Start(m_sequencer);
    pendingE12::Sequencer_setDrift(m_sequencer, Vec3{0.0f, 0.0f, 0.0f});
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
    m_sequencer = pendingE12::Sequencer_Create(m_manager);
    pendingE12::Sequencer_CloneFrom(m_sequencer, o.m_sequencer);
    pendingE12::Sequencer_SetOwnerNode(m_sequencer, this);
    pendingE12::Manager_AddSequencer(m_manager, m_sequencer);
    m_slots = pendingE12::Sequencer_slots(m_sequencer);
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
    pendingE12::Sequencer_Stop(m_sequencer);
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
    pendingE12::Sequencer_SetHolderNode(m_sequencer, holder);
    pendingE12::Sequencer_SetOwnerNode(m_sequencer, nullptr);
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
        pendingE12::Sequencer_setPosition(m_sequencer, position);
        Transform transform;
        transform.setMatrix(m_world); // MA 0x001f5560 Transform::SetMatrix
        pendingE12::Sequencer_setTransform(m_sequencer, transform);
        pendingE12::Sequencer_OnTransformChanged(m_sequencer);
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
        pendingE12::Sequencer_Render(m_sequencer);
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
    pendingE12::Sequencer_Start(m_sequencer);
}

// MA 0x0020e330 mgFX::SceneNode::TriggerEvent
void SceneNode::triggerEvent(std::int32_t id) {
    pendingE12::Sequencer_TriggerEvent(m_sequencer, id);
}

// MA 0x0020e350 mgFX::SceneNode::SetEmitterVelocity
void SceneNode::setEmitterVelocity(const Vec3& velocity, std::int32_t index) {
    if (m_sequencer == nullptr)
        return;
    Emitter* emitter = pendingE12::Sequencer_GetEmitter(m_sequencer, index);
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
    Emitter* emitter = pendingE12::Sequencer_GetEmitter(m_sequencer, index);
    if (emitter == nullptr)
        return;
    emitter->getParameter(0x11, &velocity->x);
    emitter->getParameter(0x12, &velocity->y);
    emitter->getParameter(0x13, &velocity->z);
}

// MA 0x0020e3f0 mgFX::SceneNode::SetDriftVelocity
void SceneNode::setDriftVelocity(const Vec3& velocity) {
    pendingE12::Sequencer_setDrift(m_sequencer, velocity);
}

// MA 0x0020e440 mgFX::SceneNode::SetEmissionRate (the count read again
// after every emitter)
void SceneNode::setEmissionRate(float rate) {
    if (m_sequencer == nullptr)
        return;
    for (std::int32_t i = 0; i < pendingE12::Sequencer_GetEmitterCount(m_sequencer); ++i) {
        if (Emitter* emitter = pendingE12::Sequencer_GetEmitter(m_sequencer, i))
            emitter->setParameter(0, &rate);
    }
}

// MA 0x0020e4a0 mgFX::SceneNode::GetEmissionRate
X87 SceneNode::emissionRate() {
    float rate = 0.0f;
    if (m_sequencer != nullptr) {
        for (std::int32_t i = 0; i < pendingE12::Sequencer_GetEmitterCount(m_sequencer); ++i) {
            if (Emitter* emitter = pendingE12::Sequencer_GetEmitter(m_sequencer, i))
                emitter->getParameter(0, &rate);
        }
    }
    return rate;
}

// MA 0x0020e510 mgFX::SceneNode::IsFinished
bool SceneNode::isFinished() {
    return pendingE12::Sequencer_IsFinished(m_sequencer);
}

} // namespace ma::engine::mgfx
