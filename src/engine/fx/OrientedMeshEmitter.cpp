#include "engine/fx/OrientedMeshEmitter.h"

#include "engine/fx/E12Pending.h"
#include "engine/fx/ParticleEmitter.h"
#include "engine/fx/ParticleShaders.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/scene/RenderItem.h"
#include "engine/scene/RootNode.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"

namespace ma::engine::mgfx {

namespace {
using pendingE12::SequencerStat;
} // namespace

// MA 0x00211dd0 mgFX::OrientedMeshEmitter::OrientedMeshEmitter
OrientedMeshEmitter::OrientedMeshEmitter(Sequencer* sequencer, mgD3DRenderer* renderer, SceneMgr* scene,
                                         ParticleModule* module)
    : Emitter(sequencer, renderer, scene, module) {
    m_renderMode = RenderMode::None;
    m_material = nullptr;
    m_buffersBuilt = false;
    m_started = false;
}

// MA 0x00211e50 mgFX::OrientedMeshEmitter::~OrientedMeshEmitter
OrientedMeshEmitter::~OrientedMeshEmitter() {
    if (m_batch != nullptr) {
        pendingE12::Mesh_Release(m_batch);
        pendingE12::VertexGroup_Release(m_buffers[0]);
        if (m_buffers[1] != nullptr)
            pendingE12::VertexGroup_Release(m_buffers[1]);
    }
    if (m_shader != nullptr)
        m_shader->release(); // slot 3
}

// MA 0x00211ee0 mgFX::OrientedMeshEmitter::Update
void OrientedMeshEmitter::update(std::uint32_t t) {
    pendingE12::Sequencer_setStat(m_sequencer, SequencerStat::OrientedDrawn, 0);
    Emitter::update(t);
}

// MA 0x00212360 mgFX::OrientedMeshEmitter::Render
void OrientedMeshEmitter::render() {
    pendingE12::Sequencer_setStat(m_sequencer, SequencerStat::OrientedDrawn, 0);
    if (m_enabled && !m_particles.empty() && m_renderMode == RenderMode::Meshes)
        renderMeshes();
    ++m_frame;
}

// MA 0x00211f90 mgFX::OrientedMeshEmitter::SetParameter. The mesh the shader
// is made for is not released (sic).
std::int32_t OrientedMeshEmitter::setParameter(std::uint32_t id, const float* value) {
    if (id == param::kMaterial) {
        const std::int32_t index = fistpNearest32(*value);
        m_materialIndex = index;
        if (index != -1) {
            if (m_material != nullptr)
                m_material->release(); // slot 14
            m_material = pendingE12::Sequencer_GetMaterial(m_sequencer, index, m_renderer);
            if (m_batch != nullptr)
                pendingE12::Mesh_SetMaterial(m_batch, m_material);
            m_renderMode = RenderMode::Sprites;
            return 0;
        }
    } else if (id == param::kModel) {
        const std::int32_t index = fistpNearest32(*value);
        m_modelIndex = index;
        if (index != -1) {
            m_model = pendingE12::Sequencer_GetModel(m_sequencer, index, m_scene);
            if (m_model != nullptr) // OpenMA: null while unit E11 is pending
                m_model->setCastShadow(false);
            m_renderMode = RenderMode::Meshes;
            if (m_model != nullptr && findFirstMeshNode(m_model) != nullptr) {
                auto* shader = new OrientedParticleShader();
                m_shader = shader;
                shader->addRef(); // slot 2
            }
            return 0;
        }
    } else {
        return Emitter::setParameter(id, value);
    }
    m_renderMode = RenderMode::None;
    return 0;
}

// MA 0x00211f20 mgFX::OrientedMeshEmitter::FindFirstMeshNode
mgMesh* OrientedMeshEmitter::findFirstMeshNode(SceneNode* node) {
    return ParticleEmitter::findFirstMeshNode(node);
}

// MA 0x00212120 mgFX::OrientedMeshEmitter::RenderMeshes
void OrientedMeshEmitter::renderMeshes() {
    mgMesh* mesh = findFirstMeshNode(m_model);
    if (mesh == nullptr)
        return;
    OrientedParticleShader* shader = m_shader;
    pendingE12::Mesh_SetVertexShader(mesh, shader);
    mgMaterialBase* material = nullptr;
    pendingE12::Mesh_GetMaterial(mesh, &material);
    if (material == nullptr) { // OpenMA: null while units E04 and E05 are pending
        pendingE12::Mesh_SetVertexShader(mesh, nullptr);
        pendingE12::Mesh_Release(mesh);
        return;
    }
    // The blend from parameter 0x27 (1 additive, 2 alpha, else normal), set
    // every time, with the scene root's bits 5-6.
    MaterialRenderState state = *material->renderState(); // slot 5
    const std::int32_t blend = m_blend == 1 ? 3 : (m_blend == 2 ? 2 : 1);
    state.setBlend(blend);
    const MaterialRenderState& root = m_scene->root()->renderState();
    if (((root.bits >> 5) & 3) == 3)
        state.bits |= 0x60;
    else
        state.bits = (state.bits & ~0x40u) | 0x20;
    state.mask |= 4;
    material->setRenderState(state); // slot 4
    // The camera's position is read and not used.
    if (mgD3DCamera* camera = m_renderer->activeCamera()) { // slot 37
        Vec3 eye;
        camera->position(&eye); // slot 6
    }
    bool drawn = false;
    const float alpha = RenderItem::drawAlpha();
    const std::uint32_t frame = SceneNode::gameFrame();
    for (const Particle* p : m_particles) {
        if (p == nullptr) // OpenMA: the original reads through a hole
            continue;
        const Particle d = p->drawState(alpha, frame); // OpenMA (frame rate)
        pendingE12::Sequencer_addStat(m_sequencer, SequencerStat::OrientedDrawn, 1);
        if (shader != nullptr) { // OpenMA: the shader is made with the model; the original assumes it
            shader->setPosition(d.position);
            shader->setSize(d.size);
            shader->setEuler(d.rotation);
            shader->setColor(static_cast<std::uint32_t>(d.color[kBlue]) |
                             static_cast<std::uint32_t>(d.color[kGreen]) << 8 |
                             static_cast<std::uint32_t>(d.color[kRed]) << 16 |
                             static_cast<std::uint32_t>(d.color[kAlpha]) << 24);
        }
        // The first instance sets the material up, the others reuse it.
        if (!drawn) {
            m_renderer->drawMesh(mesh); // slot 32
            drawn = true;
        } else {
            m_renderer->drawMeshNoMaterial(mesh); // slot 33
        }
    }
    pendingE12::Mesh_SetVertexShader(mesh, nullptr);
    material->release(); // slot 14
    pendingE12::Mesh_Release(mesh);
}

} // namespace ma::engine::mgfx
