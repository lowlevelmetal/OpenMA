#pragma once

// The type-2 emitter, oriented meshes (vtables 0x31fdb8 and 0x31fda4 at +4,
// 0x178 bytes, constructor MA 0x00211dd0; local/re/maps/fx.md 7.7): like
// the type-0 emitter's mesh mode, but each instance takes the particle's
// full Euler rotation through an OrientedParticleShader, and there is no
// point-sprite fallback (BD_Holesmoke_MD, BD_SmokeCol_md). Its layout is
// the type-0 emitter's; the sprite buffers are never made.
//
// Frame rate (PLAN 4.11): drawing takes each particle's blended state
// (Emitter::drawnParticle).

#include "engine/fx/Emitter.h"

#include <cstdint>

namespace ma::engine {
class mgMesh;
class SceneNode;
class VertexGroup;
} // namespace ma::engine

namespace ma::engine::mgfx {

class OrientedParticleShader;

class OrientedMeshEmitter final : public Emitter {
public:
    // MA 0x00211dd0 mgFX::OrientedMeshEmitter::OrientedMeshEmitter
    OrientedMeshEmitter(Sequencer* sequencer, mgD3DRenderer* renderer, SceneMgr* scene,
                        ParticleModule* module);
    // slot 11 MA 0x00211f00 (scalar deleting), MA 0x00211e50
    // mgFX::OrientedMeshEmitter::~OrientedMeshEmitter: as the type-0
    // emitter's.
    ~OrientedMeshEmitter() override;

    // slot 9 MA 0x00212360 mgFX::OrientedMeshEmitter::Render: the statistic
    // cleared; meshes when enabled, not empty and in mode 2; the frame
    // counter goes up either way.
    void render() override;
    // slot 10 MA 0x00211ee0 mgFX::OrientedMeshEmitter::Update: the statistic
    // cleared, then Emitter::update.
    void update(std::uint32_t t) override;
    // MA 0x00211f90 mgFX::OrientedMeshEmitter::SetParameter: as the type-0
    // emitter's, with an OrientedParticleShader for the model's first mesh.
    std::int32_t setParameter(std::uint32_t id, const float* value) override;

    // MA 0x00211f20 mgFX::OrientedMeshEmitter::FindFirstMeshNode: the same
    // code as ParticleEmitter::findFirstMeshNode.
    static mgMesh* findFirstMeshNode(SceneNode* node);
    // MA 0x00212120 mgFX::OrientedMeshEmitter::RenderMeshes
    void renderMeshes();

    SceneNode* model() const { return m_model; }
    OrientedParticleShader* shader() const { return m_shader; }
    std::uint32_t capacity() const { return m_capacity; } // stays 0
    std::uint32_t frame() const { return m_frame; }

private:
    VertexGroup* m_buffers[2] = {};             // +0x158 (never made)
    mgMesh* m_batch = nullptr;                  // +0x160 (never made)
    SceneNode* m_model = nullptr;               // +0x164
    std::uint32_t m_capacity = 0;               // +0x168
    std::uint32_t m_frame = 0;                  // +0x16c
    OrientedParticleShader* m_shader = nullptr; // +0x174
};

} // namespace ma::engine::mgfx
