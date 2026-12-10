#pragma once

// The type-1 emitter, a scene node per particle (vtables 0x31fd60 and
// 0x31fd50 at +4, 0x188 bytes, constructor MA 0x00211c10; local/re/maps/
// fx.md 7.7): every particle gets a clone of the model (parameter 0x1f) added
// to the scene, which follows the particle's position, rotation, size and
// alpha; the nodes draw themselves (debris, shells, flashes, shockwaves).
// The nodes sit in a second deque beside the particles, index for index.
// Taking the emitter's own oldest particle when the pool is empty pops the
// particle deque only, so the two deques then pair up shifted (as in the
// original).
//
// Frame rate (PLAN 4.11): the nodes are scene nodes, drawn blended by the
// scene (SceneNode::drawWorld).

#include "engine/fx/Emitter.h"

#include <cstddef>
#include <cstdint>
#include <deque>

namespace ma::engine {
class SceneNode;
}

namespace ma::engine::mgfx {

class NodeParticleEmitter final : public Emitter {
public:
    // MA 0x00211c10 mgFX::NodeParticleEmitter::NodeParticleEmitter
    NodeParticleEmitter(Sequencer* sequencer, mgD3DRenderer* renderer, SceneMgr* scene,
                        ParticleModule* module);
    // slot 11 MA 0x00211cc0 (scalar deleting), MA 0x00211940
    // mgFX::NodeParticleEmitter::~NodeParticleEmitter: every node destroyed
    // (slot 4), unless the level's scene is being torn down (teardown()),
    // which destroys them itself.
    ~NodeParticleEmitter() override;

    // slot 9 MA 0x000117e0 (an /OPT:ICF `ret`): the nodes draw themselves.
    void render() override {}
    // MA 0x00211690 mgFX::NodeParticleEmitter::Emit: Emitter::emit, then
    // every node synchronised with its particle (the blend from parameter
    // 0x27: 1 additive, 2 alpha, else normal).
    void emit(std::uint32_t t) override;
    // MA 0x00211ce0 mgFX::NodeParticleEmitter::AllocParticle: Emitter's,
    // then a clone of the model at the particle's position, with additive
    // blending, no z writes and an alpha of 0, added to the scene.
    Particle* allocParticle() override;
    // MA 0x00211a30 mgFX::NodeParticleEmitter::FreeParticle: the node at the
    // same deque index destroyed (slot 4) and its slot null, then
    // Emitter::freeParticle.
    void freeParticle(std::size_t index) override;
    // MA 0x00211b10 mgFX::NodeParticleEmitter::PopDeadFront: the holes at the
    // front of both deques popped together.
    void popDeadFront() override;
    // MA 0x00211500 mgFX::NodeParticleEmitter::SetParameter: 0x1f the model
    // (its shadow off); the rest as Emitter's.
    std::int32_t setParameter(std::uint32_t id, const float* value) override;

    // MA 0x00211570 mgFX::NodeParticleEmitter::SyncParticleNode: the node at
    // the particle's position, Euler angles and uniform size, with `blend`
    // and, when alpha / 255 lies in [0, 1], that alpha (the byte 255 gives a
    // little more than 1 and keeps the node's alpha), then its transforms
    // updated. Nothing for a null particle or node.
    static void syncParticleNode(const Particle* p, SceneNode* node, std::int32_t blend);

    // The byte 0x5253e0: set by Game::UnloadLevel (unit G02) around the end
    // of the level's scene, which deletes the particle nodes itself.
    static void setTeardown(bool on);
    static bool teardown();

    const std::deque<SceneNode*>& nodes() const { return m_nodes; }
    SceneNode* model() const { return m_model; }

private:
    std::deque<SceneNode*> m_nodes; // +0x158 (STLport deque)
    SceneNode* m_model = nullptr;   // +0x184
};

} // namespace ma::engine::mgfx
