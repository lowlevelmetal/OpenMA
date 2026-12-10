#include "engine/fx/NodeParticleEmitter.h"

#include "core/Transform.h"
#include "engine/fx/Manager.h"
#include "engine/fx/Sequencer.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"

#include <bit>

namespace ma::engine::mgfx {

namespace {

using SequencerStat = Sequencer::Stat;

// The byte 0x5253e0.
bool g_teardown = false;

// alpha / 255: the float 0x3b808081 (MA 0x2e97f4), compared with the doubles
// 0.0 (MA 0x2e8db8) and 1.0 (MA 0x2e9558).
inline constexpr float kAlphaScale = std::bit_cast<float>(0x3b808081u);

} // namespace

void NodeParticleEmitter::setTeardown(bool on) {
    g_teardown = on;
}

bool NodeParticleEmitter::teardown() {
    return g_teardown;
}

// MA 0x00211c10 mgFX::NodeParticleEmitter::NodeParticleEmitter. The node
// deque starts empty (MA 0x00211830, 0x002117b0 and 0x00211912 are STLport's
// deque map set-up and its unwinding, replaced by std::deque).
NodeParticleEmitter::NodeParticleEmitter(Sequencer* sequencer, mgD3DRenderer* renderer, SceneMgr* scene,
                                         ParticleModule* module)
    : Emitter(sequencer, renderer, scene, module) {
    m_material = nullptr;
    m_buffersBuilt = false;
    m_started = false;
}

// MA 0x00211940 mgFX::NodeParticleEmitter::~NodeParticleEmitter
NodeParticleEmitter::~NodeParticleEmitter() {
    for (SceneNode* node : m_nodes) {
        if (node != nullptr && !g_teardown)
            node->destroyTree(); // slot 4
    }
}

// MA 0x00211500 mgFX::NodeParticleEmitter::SetParameter
std::int32_t NodeParticleEmitter::setParameter(std::uint32_t id, const float* value) {
    if (id != param::kModel)
        return Emitter::setParameter(id, value);
    const std::int32_t index = fistpNearest32(*value);
    m_modelIndex = index;
    m_model = m_sequencer == nullptr ? nullptr : m_sequencer->getModel(index, m_scene);
    if (m_model != nullptr) // OpenMA: null while unit E11 is pending
        m_model->setCastShadow(false);
    return 0;
}

// MA 0x00211690 mgFX::NodeParticleEmitter::Emit
void NodeParticleEmitter::emit(std::uint32_t t) {
    Emitter::emit(t);
    const std::int32_t blend = m_blend == 1 ? 3 : (m_blend == 2 ? 2 : 1);
    for (std::size_t i = 0; i < m_particles.size(); ++i)
        syncParticleNode(m_particles[i], i < m_nodes.size() ? m_nodes[i] : nullptr, blend);
}

// MA 0x00211ce0 mgFX::NodeParticleEmitter::AllocParticle
Particle* NodeParticleEmitter::allocParticle() {
    Particle* p = Emitter::allocParticle();
    if (p == nullptr)
        return p;
    SceneNode* node = m_model != nullptr ? m_model->cloneTree() : nullptr; // slot 7
    // OpenMA: the original goes on with a null node (no model) and faults;
    // the retail data gives every type-1 emitter a model.
    if (node != nullptr) {
        node->setPositionChecked(p->position); // slot 30
        MaterialRenderState state = node->renderState();
        state.mask |= 0x142;
        state.bits = (state.bits & ~0x410u) | 0xc;
        state.alpha = 0.0f;
        node->setRenderStateChecked(state); // slot 33
        m_scene->addToScene(node, 1, true);
    }
    m_nodes.push_back(node);
    addStat(SequencerStat::ParticleNodes, 1);
    return p;
}

// MA 0x00211a30 mgFX::NodeParticleEmitter::FreeParticle
void NodeParticleEmitter::freeParticle(std::size_t index) {
    // OpenMA: the original reads past the node deque when it is shorter.
    if (index < m_nodes.size()) {
        if (SceneNode* node = m_nodes[index])
            node->destroyTree(); // slot 4
        m_nodes[index] = nullptr;
    }
    Emitter::freeParticle(index);
    addStat(SequencerStat::ParticleNodes, -1);
}

// MA 0x00211b10 mgFX::NodeParticleEmitter::PopDeadFront
void NodeParticleEmitter::popDeadFront() {
    while (!m_particles.empty() && m_particles.front() == nullptr) {
        m_particles.pop_front();
        if (!m_nodes.empty())
            m_nodes.pop_front();
    }
}

// MA 0x00211570 mgFX::NodeParticleEmitter::SyncParticleNode
void NodeParticleEmitter::syncParticleNode(const Particle* p, SceneNode* node, std::int32_t blend) {
    if (p == nullptr || node == nullptr)
        return;
    Transform rotation;
    rotation.setIdentityEuler();
    node->setPositionChecked(p->position); // slot 30
    rotation.setEuler(p->rotation.y, p->rotation.x, p->rotation.z);
    node->setRotationChecked(rotation); // slot 31
    const Vec3 scale{p->size, p->size, p->size};
    node->setScaleChecked(scale); // slot 32
    MaterialRenderState state = node->renderState();
    state.setBlend(blend);
    const X87 alpha = static_cast<X87>(p->color[kAlpha]) * kAlphaScale;
    if (!(alpha < 0.0) && !(alpha > 1.0)) {
        state.mask |= MaterialRenderState::kAlphaSet;
        state.alpha = static_cast<float>(alpha);
    }
    node->setRenderStateChecked(state); // slot 33
    node->updateTransforms(false);      // slot 29
}

} // namespace ma::engine::mgfx
