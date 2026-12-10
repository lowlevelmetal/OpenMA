#pragma once

// The "ParticleFX Module" (vtables 0x31fab0 and 0x31faa0 at +4, 0xea620
// bytes; local/re/maps/fx.md 3, 7.1): the factory of the three emitter types,
// registered by World::InitFX (unit G02) in the mgFX manager's slot 1, and
// the owner of the one particle pool every emitter of every effect shares:
// 10,000 records, zeroed, with a free list used as a stack (the last record
// freed is the next one given; at the start the highest address first).

#include "engine/fx/Module.h"
#include "engine/fx/Particle.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ma::engine {
class mgD3DRenderer;
class SceneMgr;
} // namespace ma::engine

namespace ma::engine::mgfx {

class ParticleModule final : public Module {
public:
    static constexpr std::int32_t kPoolSize = 10000;

    // MA 0x0020de40 mgFX::ParticleModule::ParticleModule(renderer, scene):
    // the renderer and the scene the emitters draw with and add their nodes
    // to, then the pool (MA 0x0020dd80 InitPool).
    ParticleModule(mgD3DRenderer* renderer, SceneMgr* scene);
    // slot 11 MA 0x0020deb0 (scalar deleting), MA 0x0020dd50
    // mgFX::ParticleModule::~ParticleModule
    ~ParticleModule() override;

    // The "mgFX\ParticleModule" heap World::InitFX (MA 0x000c7510) makes and
    // allocates the module from.
    static void* operator new(std::size_t size);
    static void operator delete(void* p) noexcept;

    // slot 2 MA 0x0020d7c0 mgFX::ParticleModule::GetName: "ParticleFX Module".
    void name(char* out) const override;
    // slot 3 MA 0x0020d7e0 mgFX::ParticleModule::GetNameLength
    std::int32_t nameLength() const override;
    // slot 5 MA 0x0020d800 mgFX::ParticleModule::GetEmitterTypeCount: 1
    // (Create accepts three).
    std::uint16_t emitterTypeCount() const override { return 1; }
    // slot 6 MA 0x0020d810 (named GetControllerTypeInfo): the table MA
    // 0x31fa44, {Sine Wave Controller 0} (the module reports no controller
    // type, so nothing asks).
    void controllerTypeInfo(std::uint16_t index, ModuleTypeInfo* out) const override;
    // slot 7 MA 0x0020d830 mgFX::ParticleModule::GetEmitterTypeInfo: the
    // table MA 0x31fa4c, {Particle Emitter 0}.
    void emitterTypeInfo(std::uint16_t index, ModuleTypeInfo* out) const override;
    // slot 9 MA 0x0020d850 mgFX::ParticleModule::CreateEmitter: type 0 a
    // ParticleEmitter, 1 a NodeParticleEmitter, 2 an OrientedMeshEmitter,
    // anything else null; each with the owner, the module's renderer and
    // scene, and the module.
    void createEmitter(Sequencer* owner, std::int16_t type, Emitter** out) override;

    // MA 0x0020da30 mgFX::ParticleModule::AllocParticle: the free list's last
    // entry (null when it is empty), one free record fewer.
    Particle* allocParticle();
    // MA 0x0020de00 mgFX::ParticleModule::FreeParticle: onto the free list,
    // one free record more. The emitters' destructors give back their holes
    // too, so the list can hold nulls (allocParticle then gives one).
    void freeParticle(Particle* p);

    mgD3DRenderer* renderer() const { return m_renderer; }
    SceneMgr* scene() const { return m_scene; }
    std::int32_t freeCount() const { return m_freeCount; }
    const std::vector<Particle*>& freeList() const { return m_free; }
    // OpenMA: record i of the pool (tests and the debug views).
    Particle* record(std::int32_t i) { return &m_pool[static_cast<std::size_t>(i)]; }

private:
    // MA 0x0020dd80 mgFX::ParticleModule::InitPool: 10,000 free records in
    // address order, all zero.
    void initPool();

    mgD3DRenderer* m_renderer = nullptr; // +0x08
    SceneMgr* m_scene = nullptr;         // +0x0c
    std::int32_t m_freeCount = 0;        // +0x10
    std::vector<Particle*> m_free;       // +0x14 (STLport vector)
    std::vector<Particle> m_pool;        // +0x20 (Particle[10000], 0x60 bytes each)
};

} // namespace ma::engine::mgfx
