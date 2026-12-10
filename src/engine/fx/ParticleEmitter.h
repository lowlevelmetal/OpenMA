#pragma once

// The type-0 emitter, "Particle Emitter" (vtables 0x31fd08 and 0x31fcf4 at
// +4, 0x178 bytes, constructor MA 0x002108b0; local/re/maps/fx.md 7.7): the
// common particles. With a material (parameter 0x1b) it draws them as point
// sprites from two vertex buffers it alternates per frame; with a model
// (parameter 0x1f) as instances of the model's first mesh facing the camera
// through a BillboardParticleShader, the quads beyond a distance as point
// sprites.
//
// Frame rate (PLAN 4.11): drawing writes each particle's state blended
// between the last two game frames (Particle::drawState); the game frame's
// state is unchanged.

#include "engine/fx/Emitter.h"

#include <cstdint>

namespace ma::engine {
class mgMesh;
class SceneNode;
class VertexGroup;
} // namespace ma::engine

namespace ma::engine::mgfx {

class BillboardParticleShader;

// A point-sprite vertex (FVF 0x200000d, 20 bytes): the position, the point
// size and a D3DCOLOR (blue, green, red, alpha in memory).
struct SpriteVertex {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    float size = 0.0f;
    std::uint8_t color[4] = {};
};
static_assert(sizeof(SpriteVertex) == 20);

// The point sprites' vertex format and the mesh kind the batch is made as
// (MeshManager MA 0x00039b30: kind 4).
inline constexpr std::uint32_t kSpriteFvf = 0x200000d;
inline constexpr std::int32_t kSpriteMeshKind = 4;
// The lock flags of the sprite buffers.
inline constexpr std::uint32_t kSpriteLockFlags = 2;

class ParticleEmitter final : public Emitter {
public:
    // MA 0x002108b0 mgFX::ParticleEmitter::ParticleEmitter
    ParticleEmitter(Sequencer* sequencer, mgD3DRenderer* renderer, SceneMgr* scene, ParticleModule* module);
    // slot 11 MA 0x002109e0 (scalar deleting), MA 0x00210930
    // mgFX::ParticleEmitter::~ParticleEmitter: the sprite batch and its
    // buffers, then the shader, released.
    ~ParticleEmitter() override;

    // slot 9 MA 0x002114a0 mgFX::ParticleEmitter::Render: the statistics
    // cleared; when enabled and not empty, sprites (mode 1) or meshes (mode
    // 2); the frame counter goes up either way.
    void render() override;
    // slot 10 MA 0x002109c0 mgFX::ParticleEmitter::Update: the sprite and
    // mesh statistics cleared, then Emitter::update.
    void update(std::uint32_t t) override;
    // MA 0x00210ba0 mgFX::ParticleEmitter::SetParameter: 0x1b the material
    // (sprite mode; -1 no mode), 0x1f the model (mesh mode, and the shader
    // for its first mesh; -1 no mode); the rest as Emitter's.
    std::int32_t setParameter(std::uint32_t id, const float* value) override;

    // MA 0x00210a00 mgFX::ParticleEmitter::EnsureVertexBuffers: grows the
    // sprite buffers (and remakes the batch) when the expected count
    // round(lifetime * rate), the capacity or the live count exceeds the
    // capacity: to round(1.5 x that), at least 32.
    void ensureVertexBuffers();
    // MA 0x00210b30 mgFX::ParticleEmitter::FindFirstMeshNode: the first mesh
    // (add-referenced) of the first Object3D or facing node of the tree, in
    // pre-order over the active children; null when there is none.
    static mgMesh* findFirstMeshNode(SceneNode* node);
    // MA 0x00210d60 mgFX::ParticleEmitter::RenderMeshes
    void renderMeshes();
    // MA 0x002112f0 mgFX::ParticleEmitter::RenderSprites
    void renderSprites();

    std::uint32_t capacity() const { return m_capacity; }
    std::uint32_t frame() const { return m_frame; }
    SceneNode* model() const { return m_model; }
    BillboardParticleShader* shader() const { return m_shader; }

private:
    VertexGroup* m_buffers[2] = {};               // +0x158
    mgMesh* m_batch = nullptr;                    // +0x160 (the point-list mesh)
    SceneNode* m_model = nullptr;                 // +0x164
    std::uint32_t m_capacity = 0;                 // +0x168
    std::uint32_t m_frame = 0;                    // +0x16c
    BillboardParticleShader* m_shader = nullptr;  // +0x174
};

} // namespace ma::engine::mgfx
