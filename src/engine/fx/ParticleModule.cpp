#include "engine/fx/ParticleModule.h"

#include "engine/core/Memory.h"
#include "engine/fx/NodeParticleEmitter.h"
#include "engine/fx/OrientedMeshEmitter.h"
#include "engine/fx/ParticleEmitter.h"

#include <cstring>
#include <new>
#include <string_view>

namespace ma::engine::mgfx {

namespace {

// The "mgFX\ParticleModule" heap World::InitFX makes.
mem::Heap* g_particleModuleHeap = nullptr;

constexpr std::string_view kName = "ParticleFX Module"; // MA 0x31fa30

// MA 0x31fa44 and MA 0x31fa4c: the type tables (the names at 0x31fa68 and
// 0x31fa54).
constexpr ModuleTypeInfo kControllerTypes[] = {{"Sine Wave Controller", 0}};
constexpr ModuleTypeInfo kEmitterTypes[] = {{"Particle Emitter", 0}};

} // namespace

// MA 0x0020de40 mgFX::ParticleModule::ParticleModule
ParticleModule::ParticleModule(mgD3DRenderer* renderer, SceneMgr* scene)
    : m_renderer(renderer), m_scene(scene) {
    initPool();
}

// MA 0x0020dd50 mgFX::ParticleModule::~ParticleModule (the free list's
// storage released; the pool goes with the object)
ParticleModule::~ParticleModule() = default;

// The heap's creation and the allocation are inlined in MA 0x000c7510
// World::InitFX.
void* ParticleModule::operator new(std::size_t size) {
    mem::createHeapOnce(g_particleModuleHeap, 0x7fffffff, "mgFX\\ParticleModule", mem::kHeapUsePools);
    // OpenMA: the memory is the C++ allocator's; the heap is an accounting
    // category (engine/core/Memory.h).
    return ::operator new(size);
}

// MA 0x0020ded0 (the shared operator delete the scalar deleting destructors
// call)
void ParticleModule::operator delete(void* p) noexcept {
    ::operator delete(p);
}

// MA 0x0020dd80 mgFX::ParticleModule::InitPool. The free list's growth is
// STLport's vector (MA 0x0020db00 reserve, 0x0020dbc0 insert, 0x0020da50,
// 0x0020dadc, 0x0020dd2b; replaced by std::vector).
void ParticleModule::initPool() {
    m_free.reserve(kPoolSize);
    m_pool.assign(static_cast<std::size_t>(kPoolSize), Particle{});
    for (Particle& p : m_pool)
        m_free.push_back(&p);
    m_freeCount = kPoolSize;
}

// MA 0x0020d7c0 mgFX::ParticleModule::GetName
void ParticleModule::name(char* out) const {
    std::memcpy(out, kName.data(), kName.size());
    out[kName.size()] = '\0';
}

// MA 0x0020d7e0 mgFX::ParticleModule::GetNameLength
std::int32_t ParticleModule::nameLength() const {
    return static_cast<std::int32_t>(kName.size());
}

// MA 0x0020d810 (named mgFX::ParticleModule::GetControllerTypeInfo). OpenMA:
// an index past the table (the original reads the data after it) gives
// nothing.
void ParticleModule::controllerTypeInfo(std::uint16_t index, ModuleTypeInfo* out) const {
    if (index < std::size(kControllerTypes))
        *out = kControllerTypes[index];
}

// MA 0x0020d830 mgFX::ParticleModule::GetEmitterTypeInfo (an index past the
// table: as above)
void ParticleModule::emitterTypeInfo(std::uint16_t index, ModuleTypeInfo* out) const {
    if (index < std::size(kEmitterTypes))
        *out = kEmitterTypes[index];
}

// MA 0x0020d850 mgFX::ParticleModule::CreateEmitter
void ParticleModule::createEmitter(Sequencer* owner, std::int16_t type, Emitter** out) {
    switch (type) {
    case 0:
        *out = new ParticleEmitter(owner, m_renderer, m_scene, this);
        break;
    case 1:
        *out = new NodeParticleEmitter(owner, m_renderer, m_scene, this);
        break;
    case 2:
        *out = new OrientedMeshEmitter(owner, m_renderer, m_scene, this);
        break;
    default:
        *out = nullptr;
        break;
    }
}

// MA 0x0020da30 mgFX::ParticleModule::AllocParticle
Particle* ParticleModule::allocParticle() {
    if (m_free.empty())
        return nullptr;
    Particle* p = m_free.back();
    m_free.pop_back();
    --m_freeCount;
    return p;
}

// MA 0x0020de00 mgFX::ParticleModule::FreeParticle
void ParticleModule::freeParticle(Particle* p) {
    m_free.push_back(p);
    ++m_freeCount;
}

} // namespace ma::engine::mgfx
