#include "engine/fx/ParticleEmitter.h"

#include "core/Scalar.h"
#include "core/Transform.h"
#include "engine/fx/E12Pending.h"
#include "engine/fx/ParticleShaders.h"
#include "engine/render/MaterialRenderState.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/scene/Object3D.h"
#include "engine/scene/RenderItem.h"
#include "engine/scene/RootNode.h"
#include "engine/scene/SceneMgr.h"
#include "engine/scene/SceneNode.h"

#include <bit>
#include <cstdint>

namespace ma::engine::mgfx {

namespace {

using pendingE12::SequencerStat;

// The constants as stored in the executable.
inline constexpr float kGrowth = 1.5f;                                         // MA 0x2ebfac
inline constexpr float kSpriteScaleFactor = std::bit_cast<float>(0x4085c28fu); // 4.18f, MA 0x31fd4c
inline constexpr float kHalf = 0.5f;                                           // MA 0x2e9e64
inline constexpr std::uint32_t kMinCapacity = 0x20;

// The size of a far quad drawn as a point sprite: float(sqrt(2) * 4.18f),
// computed once (MA 0x0052544c, its guard bit 0x00525450).
float spriteScale() {
    static const float scale = static_cast<float>(math::sqrtClamped(2.0f) * kSpriteScaleFactor);
    return scale;
}

// mgD3DRenderer slot 8 takes the mesh kind first (MeshManager MA 0x00039b30
// switches on it); unit E03 declares the parameter as a name.
const char* meshKind(std::int32_t kind) {
    return reinterpret_cast<const char*>(static_cast<std::uintptr_t>(kind));
}

} // namespace

// MA 0x002108b0 mgFX::ParticleEmitter::ParticleEmitter
ParticleEmitter::ParticleEmitter(Sequencer* sequencer, mgD3DRenderer* renderer, SceneMgr* scene,
                                 ParticleModule* module)
    : Emitter(sequencer, renderer, scene, module) {
    m_renderMode = RenderMode::None;
    m_material = nullptr;
    m_buffersBuilt = false;
    m_started = false;
}

// MA 0x00210930 mgFX::ParticleEmitter::~ParticleEmitter
ParticleEmitter::~ParticleEmitter() {
    if (m_batch != nullptr) {
        pendingE12::Mesh_Release(m_batch);
        pendingE12::VertexGroup_Release(m_buffers[0]);
        if (m_buffers[1] != nullptr)
            pendingE12::VertexGroup_Release(m_buffers[1]);
    }
    if (m_shader != nullptr)
        m_shader->release(); // slot 3
}

// MA 0x002109c0 mgFX::ParticleEmitter::Update
void ParticleEmitter::update(std::uint32_t t) {
    pendingE12::Sequencer_setStat(m_sequencer, SequencerStat::MeshesDrawn, 0);
    pendingE12::Sequencer_setStat(m_sequencer, SequencerStat::SpritesDrawn, 0);
    Emitter::update(t);
}

// MA 0x002114a0 mgFX::ParticleEmitter::Render
void ParticleEmitter::render() {
    pendingE12::Sequencer_setStat(m_sequencer, SequencerStat::MeshesDrawn, 0);
    pendingE12::Sequencer_setStat(m_sequencer, SequencerStat::SpritesDrawn, 0);
    if (m_enabled && !m_particles.empty()) {
        if (m_renderMode == RenderMode::Sprites)
            renderSprites();
        else if (m_renderMode == RenderMode::Meshes)
            renderMeshes();
    }
    ++m_frame;
}

// MA 0x00210ba0 mgFX::ParticleEmitter::SetParameter
std::int32_t ParticleEmitter::setParameter(std::uint32_t id, const float* value) {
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
            mgMesh* mesh = m_model != nullptr ? findFirstMeshNode(m_model) : nullptr;
            if (mesh != nullptr) {
                // The shader takes the mesh's vertex format.
                VertexGroup* vertices = nullptr;
                pendingE12::Mesh_GetVertexGroup(mesh, &vertices);
                auto* shader = new BillboardParticleShader(pendingE12::VertexGroup_Fvf(vertices));
                m_shader = shader;
                shader->addRef(); // slot 2
                pendingE12::VertexGroup_Release(vertices);
                pendingE12::Mesh_Release(mesh);
            }
            return 0;
        }
    } else {
        return Emitter::setParameter(id, value);
    }
    m_renderMode = RenderMode::None;
    return 0;
}

// MA 0x00210a00 mgFX::ParticleEmitter::EnsureVertexBuffers
void ParticleEmitter::ensureVertexBuffers() {
    const auto expected = static_cast<std::uint32_t>(fistpNearest32(static_cast<X87>(m_lifetime) * m_rate));
    std::uint32_t need = m_capacity < expected ? expected : m_capacity;
    const auto live = static_cast<std::uint32_t>(m_particleCount);
    need = live < need ? need : live;
    if (need <= m_capacity)
        return;
    auto capacity = static_cast<std::uint32_t>(fistpNearest32(static_cast<X87>(need) * kGrowth));
    if (capacity <= kMinCapacity)
        capacity = kMinCapacity;
    if (m_batch != nullptr) {
        pendingE12::Mesh_Release(m_batch);
        pendingE12::VertexGroup_Release(m_buffers[0]);
        if (m_buffers[1] != nullptr)
            pendingE12::VertexGroup_Release(m_buffers[1]);
        m_batch = nullptr;
        m_buffers[0] = nullptr;
        m_buffers[1] = nullptr;
    }
    const auto count = static_cast<std::int32_t>(capacity);
    m_renderer->createVertexGroup(kSpriteFvf, count, 0, &m_buffers[0]); // slot 11
    m_renderer->createVertexGroup(kSpriteFvf, count, 0, &m_buffers[1]);
    m_frame = 0;
    m_renderer->createMesh(meshKind(kSpriteMeshKind), m_buffers[0], nullptr, m_material, &m_batch); // slot 8
    m_capacity = capacity;
}

// MA 0x00210b30 mgFX::ParticleEmitter::FindFirstMeshNode
mgMesh* ParticleEmitter::findFirstMeshNode(SceneNode* node) {
    if (node->type() == SceneNodeType::Facing || node->type() == SceneNodeType::Object3D)
        return static_cast<Object3D*>(node)->mesh(0); // MA 0x00054310 Object3D::GetMesh
    ChildIterator it{};
    node->childBegin(it, kActiveChildren); // slot 17
    for (SceneNode* child = node->childNext(it, kActiveChildren); child != nullptr;
         child = node->childNext(it, kActiveChildren)) {
        if (mgMesh* mesh = findFirstMeshNode(child))
            return mesh;
    }
    return nullptr;
}

// MA 0x002112f0 mgFX::ParticleEmitter::RenderSprites: the particles in deque
// order (at most the capacity) as point sprites of buffer frame & 1.
void ParticleEmitter::renderSprites() {
    if (m_material == nullptr)
        return;
    if (!m_buffersBuilt || m_capacity < static_cast<std::uint32_t>(m_particleCount)) {
        ensureVertexBuffers();
        m_builtRate = m_rate;
        m_builtLifetime = m_lifetime;
        m_buffersBuilt = true;
    }
    VertexGroup* buffer = m_buffers[m_frame & 1];
    if (m_batch != nullptr)
        pendingE12::Mesh_SetVertexGroup(m_batch, buffer);
    auto* vertices = static_cast<SpriteVertex*>(pendingE12::VertexGroup_Lock(buffer, kSpriteLockFlags));
    const std::uint32_t capacity = m_capacity;
    const float alpha = RenderItem::drawAlpha();
    const std::uint32_t frame = SceneNode::gameFrame();
    std::uint32_t written = 0;
    for (auto it = m_particles.begin(); written < capacity && it != m_particles.end(); ++it) {
        SpriteVertex vertex;
        // OpenMA: the original reads through a hole (a null slot, which needs
        // particles of one emitter with different lifetimes); it is written
        // as an empty vertex here.
        if (const Particle* p = *it) {
            const Particle d = p->drawState(alpha, frame); // OpenMA (frame rate)
            vertex.x = d.position.x;
            vertex.y = d.position.y;
            vertex.z = d.position.z;
            for (int i = 0; i < 4; ++i)
                vertex.color[i] = d.color[i];
            vertex.size = d.size;
        }
        if (vertices != nullptr) // OpenMA: null while unit E04 is pending
            vertices[written] = vertex;
        ++written;
        pendingE12::Sequencer_addStat(m_sequencer, SequencerStat::SpritesDrawn, 1);
    }
    pendingE12::VertexGroup_Unlock(buffer);
    pendingE12::Mesh_SetPrimitiveRange(m_batch, 0, written <= m_capacity ? written : m_capacity);
    m_renderer->drawMesh(m_batch); // slot 32
}

// MA 0x00210d60 mgFX::ParticleEmitter::RenderMeshes: each particle an
// instance of the model's first mesh facing the camera, except, for a quad
// (4 vertices) with a sprite distance, the particles at or beyond it, which
// become point sprites of half the colour and sqrt(2) * 4.18 times the
// size, drawn together after the meshes.
void ParticleEmitter::renderMeshes() {
    mgMesh* mesh = findFirstMeshNode(m_model);
    if (mesh == nullptr)
        return;
    mgD3DCamera* camera = m_renderer->activeCamera(); // slot 37
    if (camera == nullptr) {                          // OpenMA: the original reads it unchecked
        pendingE12::Mesh_Release(mesh);
        return;
    }
    // The camera-facing basis.
    Transform cameraTransform;
    cameraTransform.setIdentityEuler();
    camera->transform(&cameraTransform); // slot 7
    Vec3 dir;
    Vec3 up;
    cameraTransform.getDirectionUp(&dir, &up);
    const Mat44 basis = Mat44::fromDirectionUp(Vec3{-dir.x, -dir.y, -dir.z}, up);
    BillboardParticleShader* shader = m_shader;
    pendingE12::Mesh_SetVertexShader(mesh, shader);
    mgMaterialBase* material = nullptr;
    pendingE12::Mesh_GetMaterial(mesh, &material);
    if (material == nullptr) { // OpenMA: null while units E04 and E05 are pending
        pendingE12::Mesh_SetVertexShader(mesh, nullptr);
        pendingE12::Mesh_Release(mesh);
        return;
    }
    std::uint8_t unusedDiffuse[4] = {};
    material->diffuse(unusedDiffuse); // slot 9, not used
    // OpenMA: the shader is made with the model; the original assumes it.
    if (shader != nullptr)
        shader->setBasis(basis);

    // The material's blend from parameter 0x27 (1 additive, 2 alpha, else
    // normal), set when it differs, with the scene root's bits 5-6.
    MaterialRenderState state = *material->renderState(); // slot 5
    const std::int32_t blend = m_blend == 1 ? 3 : (m_blend == 2 ? 2 : 1);
    if (blend != static_cast<std::int32_t>((state.bits >> 2) & 7)) {
        state.setBlend(blend);
        const MaterialRenderState& root = m_scene->root()->renderState();
        if (((root.bits >> 5) & 3) == 3)
            state.bits |= 0x60;
        else
            state.bits = (state.bits & ~0x40u) | 0x20;
        state.mask |= 4;
        material->setRenderState(state); // slot 4
    }

    ensureVertexBuffers();
    std::uint32_t sprites = 0;
    Vec3 eye;
    camera->position(&eye); // slot 6
    VertexGroup* buffer = m_buffers[m_frame & 1];
    if (m_batch != nullptr)
        pendingE12::Mesh_SetVertexGroup(m_batch, buffer);
    auto* vertices = static_cast<SpriteVertex*>(pendingE12::VertexGroup_Lock(buffer, kSpriteLockFlags));
    bool drawn = false;
    const std::int32_t vertexCount = pendingE12::Mesh_VertexCount(mesh);
    const float alpha = RenderItem::drawAlpha();
    const std::uint32_t frame = SceneNode::gameFrame();
    for (const Particle* p : m_particles) {
        if (p == nullptr) // OpenMA: the original reads through a hole
            continue;
        const Particle d = p->drawState(alpha, frame); // OpenMA (frame rate)
        const auto dz = static_cast<float>(static_cast<X87>(d.position.z) - eye.z);
        const auto dy = static_cast<float>(static_cast<X87>(d.position.y) - eye.y);
        const auto dx = static_cast<float>(static_cast<X87>(d.position.x) - eye.x);
        bool sprite = false;
        if (vertexCount == 4 && m_spriteDistanceSq != 0) {
            const X87 distanceSq =
                (static_cast<X87>(dx) * dx + static_cast<X87>(dy) * dy) + static_cast<X87>(dz) * dz;
            sprite = !(static_cast<X87>(m_spriteDistanceSq) > distanceSq);
        }
        if (sprite) {
            SpriteVertex vertex;
            vertex.x = d.position.x;
            vertex.y = d.position.y;
            vertex.z = d.position.z;
            vertex.color[kRed] =
                static_cast<std::uint8_t>(fistpNearest(static_cast<X87>(d.color[kRed]) * kHalf));
            vertex.color[kGreen] =
                static_cast<std::uint8_t>(fistpNearest(static_cast<X87>(d.color[kGreen]) * kHalf));
            vertex.color[kBlue] =
                static_cast<std::uint8_t>(fistpNearest(static_cast<X87>(d.color[kBlue]) * kHalf));
            vertex.color[kAlpha] =
                static_cast<std::uint8_t>(fistpNearest(static_cast<X87>(d.color[kAlpha]) * kHalf));
            vertex.size = static_cast<float>(static_cast<X87>(spriteScale()) * d.size);
            // OpenMA: the original writes past the buffer when more particles
            // than its capacity become sprites.
            if (vertices != nullptr && sprites < m_capacity)
                vertices[sprites] = vertex;
            ++sprites;
            pendingE12::Sequencer_addStat(m_sequencer, SequencerStat::SpritesDrawn, 1);
        } else {
            pendingE12::Sequencer_addStat(m_sequencer, SequencerStat::MeshesDrawn, 1);
            if (shader != nullptr) {
                shader->setPosition(d.position);
                shader->setSize(d.size);
                shader->setRoll(d.rotation.z);
                std::uint8_t color[4] = {d.color[kBlue], d.color[kGreen], d.color[kRed], d.color[kAlpha]};
                if (m_alphaOverride > 0.0f)
                    color[kAlpha] = static_cast<std::uint8_t>(fistpNearest(m_alphaOverride));
                shader->setColor(color);
            }
            // The first instance sets the material up, the others reuse it.
            if (!drawn) {
                m_renderer->drawMesh(mesh); // slot 32
                drawn = true;
            } else {
                m_renderer->drawMeshNoMaterial(mesh); // slot 33
            }
        }
    }
    pendingE12::VertexGroup_Unlock(buffer);
    if (sprites != 0) {
        pendingE12::Mesh_SetMaterial(m_batch, material);
        pendingE12::Mesh_SetPrimitiveRange(m_batch, 0, sprites < m_capacity ? sprites : m_capacity);
        m_renderer->drawMesh(m_batch); // slot 32
        pendingE12::Mesh_SetMaterial(m_batch, nullptr);
    }
    pendingE12::Mesh_SetVertexShader(mesh, nullptr);
    material->release(); // slot 14
    pendingE12::Mesh_Release(mesh);
}

} // namespace ma::engine::mgfx
