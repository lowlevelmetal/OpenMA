#include "engine/fx/Emitter.h"

#include "core/Random.h"
#include "core/Scalar.h"
#include "core/Transform.h"
#include "engine/core/GameTimer.h"
#include "engine/core/Memory.h"
#include "engine/fx/Controller.h"
#include "engine/fx/Manager.h"
#include "engine/fx/ParticleModule.h"
#include "engine/fx/Sequencer.h"
#include "engine/render/VertexData.h"
#include "engine/render/mgMaterialBase.h"
#include "engine/render/mgMesh.h"
#include "engine/scene/SceneNode.h"

#include <bit>
#include <new>

namespace ma::engine::mgfx {

namespace {

// The "mgFX\Emitter" heap, MA 0x00525448.
mem::Heap* g_emitterHeap = nullptr;

// The constants as stored in the executable.
inline constexpr float kHalf = 0.5f;                                       // MA 0x2e9e64
inline constexpr float kOne = 1.0f;                                        // MA 0x2e8dc0
inline constexpr float kDriftRamp = 5.0f;                                  // MA 0x2e9de8
inline constexpr float kMsToSeconds = std::bit_cast<float>(0x3a83126fu);   // 0.001f, MA 0x2e9b94
inline constexpr float kThrottleScale = std::bit_cast<float>(0x3583126fu); // 0.001f / 1024, MA 0x31fc9c
inline constexpr float kThrottleSlope = std::bit_cast<float>(0x3f333333u); // 0.7f, MA 0x2eba1c
inline constexpr float kThrottleFloor = std::bit_cast<float>(0x3e99999au); // 0.3f, MA 0x2eba20
// The free memory below which no particle is emitted, and below which the
// emission is scaled down (MA 0x0020f920).
inline constexpr std::int32_t kNoEmissionBytes = 0x96000;
inline constexpr std::int32_t kFullEmissionBytes = 0x190000;

// A jitter of the emission (MA 0x0020f920): rand() scaled to [0, 1] times
// the width, less half the width, stored as a float.
float jitter(float width) {
    const int r = crtRand().next();
    return static_cast<float>(static_cast<X87>(r) * kRandScale * width - static_cast<X87>(width) * kHalf);
}

// The colour byte of an inline FISTP qword: its low byte (fx.md 7.5).
std::uint8_t colorByte(X87 v) {
    return static_cast<std::uint8_t>(static_cast<std::uint64_t>(fistpNearest(v)));
}

// A float of an unsigned integer as the x87 loads one (FILD and 2^32 when
// the sign bit is set): exact in double, rounded once.
float unsignedToFloat(std::uint32_t v) {
    return static_cast<float>(static_cast<X87>(v));
}

// One axis of the deceleration toward zero (fx.md 7.5): from above when the
// initial velocity is positive, from below otherwise (also for a NaN).
void decelerate(float& velocity, float deceleration, float initial, float dt) {
    if (!(deceleration > 0.0f))
        return;
    const X87 step = static_cast<X87>(dt) * deceleration;
    X87 v;
    if (initial > 0.0f) {
        v = static_cast<X87>(velocity) - step;
        if (v < 0.0)
            v = 0.0;
    } else {
        v = step + velocity;
        if (v > 0.0)
            v = 0.0;
    }
    velocity = static_cast<float>(v);
}

} // namespace

// MA 0x00210730 mgFX::Emitter::Emitter. The deque starts empty (MA
// 0x002103a0, STLport's map initialisation, with MA 0x00210320 its node
// allocation and MA 0x00210482 its unwinding; replaced by std::deque).
Emitter::Emitter(Sequencer* sequencer, mgD3DRenderer* renderer, SceneMgr* scene, ParticleModule* module)
    : m_sequencer(sequencer), m_module(module), m_renderer(renderer), m_scene(scene) {}

// MA 0x002104b0 mgFX::Emitter::~Emitter. The deque's storage goes with it
// (MA 0x0006f040, MA 0x002102d0 and MA 0x00035c70 are STLport's deque
// teardown, replaced by std::deque).
Emitter::~Emitter() {
    if (m_material != nullptr)
        m_material->release(); // slot 14
    // Every slot, the holes too: a null goes on the pool's free list.
    for (Particle* p : m_particles)
        m_module->freeParticle(p);
}

// The heap's creation is inlined in MA 0x0020d850
// mgFX::ParticleModule::CreateEmitter.
void* Emitter::operator new(std::size_t size) {
    mem::createHeapOnce(g_emitterHeap, 0x7fffffff, "mgFX\\Emitter", mem::kHeapUsePools);
    // OpenMA: the memory is the C++ allocator's; the heap is an accounting
    // category (engine/core/Memory.h).
    return ::operator new(size);
}

void Emitter::operator delete(void* p) noexcept {
    ::operator delete(p);
}

// MA 0x0020eca0 mgFX::Emitter::QueryInterface (and its thunk MA 0x002105c0)
std::int32_t Emitter::queryInterface(const std::uint32_t* id, void** out) {
    if (*id == iid::kParameters)
        *out = static_cast<ParameterInterface*>(this);
    else if (*id == iid::kEmitter)
        *out = this;
    else
        *out = nullptr;
    return 0;
}

// MA 0x0020ed00 mgFX::Emitter::Destroy
void Emitter::destroy() {
    delete this;
}

// MA 0x0020ed40 mgFX::Emitter::Update
void Emitter::update(std::uint32_t t) {
    updateParticles(t); // slot 16
    emit(t);            // slot 12
}

// MA 0x0020ed60 mgFX::Emitter::BindController
bool Emitter::bindController(std::uint32_t id, std::int32_t index) {
    if (id < param::kFirstCurve)
        return true;
    Controller* controller = m_sequencer == nullptr ? nullptr : m_sequencer->getController(index);
    // OpenMA: the original writes ids past 0x17 over the fields after the
    // curves (+0xd8 on); the retail data binds 0x10-0x17 only.
    if (id - param::kFirstCurve < static_cast<std::uint32_t>(param::kCurveCount))
        m_curves[id - param::kFirstCurve] = controller;
    return false;
}

// MA 0x0020ed90 mgFX::Emitter::GetParameter
std::int32_t Emitter::getParameter(std::uint32_t id, float* out) {
    switch (id) {
    case 0x00:
        *out = m_rate;
        break;
    case 0x04:
        *out = m_unusedParams4.x;
        break;
    case 0x05:
        *out = m_unusedParams4.y;
        break;
    case 0x06:
        *out = m_unusedParams4.z;
        break;
    case 0x07:
        *out = m_gravity;
        break;
    case 0x08:
        *out = m_spawnBox.x;
        break;
    case 0x09:
        *out = m_spawnBox.y;
        break;
    case 0x0a:
        *out = m_spawnBox.z;
        break;
    case 0x0b:
        *out = m_velocityJitter.x;
        break;
    case 0x0c:
        *out = m_velocityJitter.y;
        break;
    case 0x0d:
        *out = m_velocityJitter.z;
        break;
    case 0x0e:
        *out = m_unusedParamE;
        break;
    case 0x0f:
        *out = m_lifetime;
        break;
    case 0x10:
        *out = m_size;
        break;
    case 0x11:
        *out = m_velocity.x;
        break;
    case 0x12:
        *out = m_velocity.y;
        break;
    case 0x13:
        *out = m_velocity.z;
        break;
    case 0x14:
        *out = m_color[0];
        break;
    case 0x15:
        *out = m_color[1];
        break;
    case 0x16:
        *out = m_color[2];
        break;
    case 0x17:
        *out = m_color[3];
        break;
    case 0x18:
        *out = unsignedToFloat(m_unusedParam18);
        break;
    case 0x19:
        *out = m_unusedParam19 ? 1.0f : 0.0f;
        break;
    case 0x1a:
        *out = m_unusedParam1a;
        break;
    case 0x1b:
        *out = static_cast<float>(m_materialIndex);
        break;
    case 0x1c:
        *out = m_emissionOffset.x;
        break;
    case 0x1d:
        *out = m_emissionOffset.y;
        break;
    case 0x1e:
        *out = m_emissionOffset.z;
        break;
    case 0x1f:
        *out = static_cast<float>(m_modelIndex);
        break;
    case 0x20:
        *out = m_angularVelocity.x;
        break;
    case 0x21:
        *out = m_angularVelocity.y;
        break;
    case 0x22:
        *out = m_angularVelocity.z;
        break;
    case 0x23:
        *out = m_angularJitter.x;
        break;
    case 0x24:
        *out = m_angularJitter.y;
        break;
    case 0x25:
        *out = m_angularJitter.z;
        break;
    case 0x26:
        *out = m_orient ? 1.0f : 0.0f;
        break;
    case 0x27:
        *out = static_cast<float>(m_blend);
        break;
    case 0x28:
        *out = m_unusedParam28 ? 1.0f : 0.0f;
        break;
    case 0x29:
        *out = m_unusedParam29;
        break;
    case 0x2a:
        *out = m_attached ? 1.0f : 0.0f;
        break;
    case 0x2b:
        *out = m_unusedParam2b;
        break;
    case 0x2c:
        *out = m_deceleration.x;
        break;
    case 0x2d:
        *out = m_deceleration.y;
        break;
    case 0x2e:
        *out = m_deceleration.z;
        break;
    case 0x2f:
        *out = m_rotationJitter.x;
        break;
    case 0x30:
        *out = m_rotationJitter.y;
        break;
    case 0x31:
        *out = m_rotationJitter.z;
        break;
    case 0x32:
        *out = unsignedToFloat(m_spriteDistanceSq);
        break;
    default:
        break;
    }
    return 0;
}

// MA 0x0020f190 mgFX::Emitter::SetParameter. Floats are copied as they are,
// the integers rounded to nearest (FISTP), the flags set when the value is
// not 0 (a NaN sets them).
std::int32_t Emitter::setParameter(std::uint32_t id, const float* value) {
    const float v = *value;
    switch (id) {
    case 0x00:
        m_rate = v;
        break;
    case 0x04:
        m_unusedParams4.x = v;
        break;
    case 0x05:
        m_unusedParams4.y = v;
        break;
    case 0x06:
        m_unusedParams4.z = v;
        break;
    case 0x07:
        m_gravity = v;
        break;
    case 0x08:
        m_spawnBox.x = v;
        break;
    case 0x09:
        m_spawnBox.y = v;
        break;
    case 0x0a:
        m_spawnBox.z = v;
        break;
    case 0x0b:
        m_velocityJitter.x = v;
        break;
    case 0x0c:
        m_velocityJitter.y = v;
        break;
    case 0x0d:
        m_velocityJitter.z = v;
        break;
    case 0x0e:
        m_unusedParamE = v;
        break;
    case 0x0f:
        m_lifetime = v;
        break;
    case 0x10:
        m_size = v;
        break;
    case 0x11:
        m_velocity.x = v;
        break;
    case 0x12:
        m_velocity.y = v;
        break;
    case 0x13:
        m_velocity.z = v;
        break;
    case 0x14:
        m_color[0] = v;
        break;
    case 0x15:
        m_color[1] = v;
        break;
    case 0x16:
        m_color[2] = v;
        break;
    case 0x17:
        m_color[3] = v;
        break;
    case 0x18:
        m_unusedParam18 = static_cast<std::uint32_t>(fistpNearest32(v));
        break;
    case 0x19:
        m_unusedParam19 = !(v == 0.0f);
        break;
    case 0x1a:
        m_unusedParam1a = v;
        break;
    case 0x1c:
        m_emissionOffset.x = v;
        break;
    case 0x1d:
        m_emissionOffset.y = v;
        break;
    case 0x1e:
        m_emissionOffset.z = v;
        break;
    case 0x20:
        m_angularVelocity.x = v;
        break;
    case 0x21:
        m_angularVelocity.y = v;
        break;
    case 0x22:
        m_angularVelocity.z = v;
        break;
    case 0x23:
        m_angularJitter.x = v;
        break;
    case 0x24:
        m_angularJitter.y = v;
        break;
    case 0x25:
        m_angularJitter.z = v;
        break;
    case 0x26:
        m_orient = !(v == 0.0f);
        break;
    case 0x27:
        m_blend = fistpNearest32(v);
        break;
    case 0x28:
        m_unusedParam28 = !(v == 0.0f);
        break;
    case 0x29:
        m_unusedParam29 = v;
        break;
    case 0x2a:
        m_attached = !(v == 0.0f);
        break;
    case 0x2b:
        m_unusedParam2b = v;
        break;
    case 0x2c:
        m_deceleration.x = v;
        break;
    case 0x2d:
        m_deceleration.y = v;
        break;
    case 0x2e:
        m_deceleration.z = v;
        break;
    case 0x2f:
        m_rotationJitter.x = v;
        break;
    case 0x30:
        m_rotationJitter.y = v;
        break;
    case 0x31:
        m_rotationJitter.z = v;
        break;
    case 0x32:
        m_spriteDistanceSq = static_cast<std::uint32_t>(fistpNearest32(v));
        break;
    default:
        break; // 1-3, 0x1b, 0x1f and the rest: nothing
    }
    return 0;
}

// MA 0x0020f640 mgFX::Emitter::UpdateParticle (fx.md 7.5)
bool Emitter::updateParticle(Particle& p, float dt) {
    const float age = static_cast<float>(static_cast<X87>(dt) * p.ageRate + p.age);
    p.age = age;
    if (age >= kOne)
        return false;
    if (Controller* size = m_curves[0])
        p.size = static_cast<float>(size->evaluate(age));
    p.rotation.x = static_cast<float>(static_cast<X87>(dt) * p.angularVelocity.x + p.rotation.x);
    p.rotation.y = static_cast<float>(static_cast<X87>(dt) * p.angularVelocity.y + p.rotation.y);
    p.rotation.z = static_cast<float>(static_cast<X87>(dt) * p.angularVelocity.z + p.rotation.z);

    // X and Z decelerate toward zero; Y decelerates by a constant and falls.
    if (Controller* vx = m_curves[1])
        p.velocity.x = static_cast<float>(vx->evaluate(p.age));
    else
        decelerate(p.velocity.x, p.deceleration.x, p.initialVelocity.x, dt);
    if (Controller* vy = m_curves[2]) {
        p.velocity.y = static_cast<float>(vy->evaluate(p.age));
    } else {
        // The first difference is stored, and goes on unrounded.
        const X87 vyDecel = static_cast<X87>(p.velocity.y) - static_cast<X87>(dt) * p.deceleration.y;
        p.velocity.y = static_cast<float>(vyDecel);
        p.velocity.y = static_cast<float>(vyDecel - static_cast<X87>(dt) * m_gravity);
    }
    if (Controller* vz = m_curves[3])
        p.velocity.z = static_cast<float>(vz->evaluate(p.age));
    else
        decelerate(p.velocity.z, p.deceleration.z, p.initialVelocity.z, dt);

    // The z product is stored first.
    const X87 moveX = static_cast<X87>(dt) * p.velocity.x;
    const X87 moveY = static_cast<X87>(dt) * p.velocity.y;
    const float moveZ = static_cast<float>(static_cast<X87>(dt) * p.velocity.z);
    p.position.x = static_cast<float>(moveX + p.position.x);
    p.position.y = static_cast<float>(moveY + p.position.y);
    p.position.z = static_cast<float>(static_cast<X87>(moveZ) + p.position.z);

    if (m_attached) {
        // Attached: the effect's move since the last emission.
        const Vec3 pos = sequencerPosition();
        const X87 dx = static_cast<X87>(pos.x) - m_previousPosition.x;
        const X87 dy = static_cast<X87>(pos.y) - m_previousPosition.y;
        const float dz = static_cast<float>(static_cast<X87>(pos.z) - m_previousPosition.z);
        p.position.x = static_cast<float>(dx + p.position.x);
        p.position.y = static_cast<float>(dy + p.position.y);
        p.position.z = static_cast<float>(static_cast<X87>(dz) + p.position.z);
    } else {
        // The drift, ramped in by min(5 age^2, 1); y and z go through floats.
        X87 ramp = static_cast<X87>(p.age) * p.age * kDriftRamp;
        if (kOne < ramp)
            ramp = kOne;
        const Vec3 drift = sequencerDrift();
        const X87 wx = ramp * drift.x;
        const float wy = static_cast<float>(ramp * drift.y);
        const float wz = static_cast<float>(ramp * drift.z);
        const X87 driftX = wx * dt;
        const X87 driftY = static_cast<X87>(wy) * dt;
        const float driftZ = static_cast<float>(static_cast<X87>(wz) * dt);
        p.position.x = static_cast<float>(driftX + p.position.x);
        p.position.y = static_cast<float>(driftY + p.position.y);
        p.position.z = static_cast<float>(static_cast<X87>(driftZ) + p.position.z);
    }

    // The colour curves, each byte the low byte of the rounded value (values
    // outside 0-255 wrap).
    if (Controller* red = m_curves[4])
        p.color[kRed] = colorByte(red->evaluate(p.age));
    if (Controller* green = m_curves[5])
        p.color[kGreen] = colorByte(green->evaluate(p.age));
    if (Controller* blue = m_curves[6])
        p.color[kBlue] = colorByte(blue->evaluate(p.age));
    if (Controller* alpha = m_curves[7])
        p.color[kAlpha] = colorByte(alpha->evaluate(p.age));
    return true;
}

// MA 0x0020f920 mgFX::Emitter::Emit (fx.md 7.6)
void Emitter::emit(std::uint32_t t) {
    const std::uint32_t lastEmit = m_lastEmitMs;
    const float elapsed =
        static_cast<float>(static_cast<X87>(static_cast<std::int32_t>(t - lastEmit)) * kMsToSeconds);
    float scale = 1.0f;
    const auto freeBytes = static_cast<std::int32_t>(mem::availablePhysicalMemory());
    if (freeBytes < kNoEmissionBytes) {
        m_lastEmitMs = t;
        return;
    }
    if (freeBytes < kFullEmissionBytes)
        scale = static_cast<float>(static_cast<X87>(freeBytes - kNoEmissionBytes) * kThrottleScale *
                                       kThrottleSlope +
                                   kThrottleFloor);

    // The effect's orientation: its Euler angles and its matrix.
    Transform* transform = m_sequencer != nullptr ? &m_sequencer->transform() : nullptr;
    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
    if (transform != nullptr) { // OpenMA: no sequencer (tests)
        if ((transform->flags() & Transform::kDirty) != 0)
            transform->updateMatrix();
        transform->getEuler(&yaw, &pitch, &roll);
    }
    Vec3 velocity = m_velocity;
    Vec3 angular = m_angularVelocity;
    Vec3 deceleration = m_deceleration;
    if (m_orient && transform != nullptr) {
        const Mat44& m = transform->cachedMatrix();
        m.rotateInPlace(velocity); // MA 0x001f6770 Vec3::RotateByMatrix3
        m.rotateInPlace(angular);
        m.rotateInPlace(deceleration);
    }

    // The emission point walks along the effect's move since the last
    // emission, one step per particle.
    const Vec3 pos = sequencerPosition();
    const X87 dx = static_cast<X87>(pos.x) - m_previousPosition.x;
    const X87 dy = static_cast<X87>(pos.y) - m_previousPosition.y;
    const float dz = static_cast<float>(static_cast<X87>(pos.z) - m_previousPosition.z);
    const std::int32_t count = fistpNearest32(static_cast<X87>(scale) * m_rate * elapsed);
    // 1 / 0 is infinite (and the steps NaN or infinite) when nothing is emitted.
    const float inv = static_cast<float>(1.0 / static_cast<X87>(count));
    const Vec3 step{static_cast<float>(dx * inv), static_cast<float>(dy * inv),
                    static_cast<float>(static_cast<X87>(dz) * inv)};
    m_emitPoint.x = static_cast<float>(static_cast<X87>(step.x) + m_previousPosition.x);
    m_emitPoint.y = static_cast<float>(static_cast<X87>(step.y) + m_previousPosition.y);
    m_emitPoint.z = static_cast<float>(static_cast<X87>(step.z) + m_previousPosition.z);

    if (count > 0) {
        const std::uint32_t frame = SceneNode::gameFrame();
        for (std::int32_t i = count; i != 0; --i) {
            Particle* p = allocParticle(); // slot 13 (three rand() for its position)
            if (p != nullptr) {
                // Nine more rand(), in this order; the jitters are in world axes.
                const float jitterVz = jitter(m_velocityJitter.z);
                const float jitterVy = jitter(m_velocityJitter.y);
                const float jitterVx = jitter(m_velocityJitter.x);
                const float jitterAz = jitter(m_angularJitter.z);
                const float jitterAy = jitter(m_angularJitter.y);
                const float jitterAx = jitter(m_angularJitter.x);
                const float jitterRoll = jitter(m_rotationJitter.z);
                const float jitterYaw = jitter(m_rotationJitter.y);
                const float jitterPitch = jitter(m_rotationJitter.x);
                p->age = 0.0f;
                p->ageRate = static_cast<float>(static_cast<X87>(kOne) / m_lifetime);
                p->color[kRed] = colorByte(m_curves[4] != nullptr ? m_curves[4]->evaluate(0.0f) : m_color[0]);
                p->color[kGreen] =
                    colorByte(m_curves[5] != nullptr ? m_curves[5]->evaluate(0.0f) : m_color[1]);
                p->color[kBlue] =
                    colorByte(m_curves[6] != nullptr ? m_curves[6]->evaluate(0.0f) : m_color[2]);
                p->color[kAlpha] =
                    colorByte(m_curves[7] != nullptr ? m_curves[7]->evaluate(0.0f) : m_color[3]);
                p->size = m_curves[0] != nullptr ? static_cast<float>(m_curves[0]->evaluate(0.0f)) : m_size;
                p->velocity = velocity;
                p->deceleration = deceleration;
                p->rotation = {};
                if (m_orient)
                    p->rotation = {pitch, yaw, roll};
                p->rotation.x = static_cast<float>(static_cast<X87>(jitterPitch) + p->rotation.x);
                p->rotation.y = static_cast<float>(static_cast<X87>(jitterYaw) + p->rotation.y);
                p->rotation.z = static_cast<float>(static_cast<X87>(jitterRoll) + p->rotation.z);
                p->angularVelocity = angular;
                p->velocity.x = static_cast<float>(static_cast<X87>(jitterVx) + p->velocity.x);
                p->velocity.y = static_cast<float>(static_cast<X87>(jitterVy) + p->velocity.y);
                p->velocity.z = static_cast<float>(static_cast<X87>(jitterVz) + p->velocity.z);
                p->initialVelocity = p->velocity;
                p->angularVelocity.x = static_cast<float>(static_cast<X87>(jitterAx) + p->angularVelocity.x);
                p->angularVelocity.y = static_cast<float>(static_cast<X87>(jitterAy) + p->angularVelocity.y);
                p->angularVelocity.z = static_cast<float>(static_cast<X87>(jitterAz) + p->angularVelocity.z);
                // OpenMA (frame rate): a new particle has no previous state;
                // over its first game frame an attached one is drawn with
                // the emitter's node (drawnParticle).
                p->resetPrevious(frame);
                p->bornFrame = frame;
            }
            m_emitPoint.x = static_cast<float>(static_cast<X87>(step.x) + m_emitPoint.x);
            m_emitPoint.y = static_cast<float>(static_cast<X87>(step.y) + m_emitPoint.y);
            m_emitPoint.z = static_cast<float>(static_cast<X87>(step.z) + m_emitPoint.z);
        }
    }
    // (sic) The effect's position is added to the walked point; the next
    // update sets the point again.
    m_emitPoint.x = static_cast<float>(static_cast<X87>(m_emitPoint.x) + pos.x);
    m_emitPoint.y = static_cast<float>(static_cast<X87>(pos.y) + m_emitPoint.y);
    m_emitPoint.z = static_cast<float>(static_cast<X87>(pos.z) + m_emitPoint.z);
    // The clock of the emission only moves when something was emitted (or
    // the rate is 0), so low rates emit about twice as often as asked.
    if (count != 0 || m_rate == 0.0f)
        m_lastEmitMs = t;
    m_previousPosition = pos;
}

// MA 0x0020ff50 mgFX::Emitter::FreeParticle
void Emitter::freeParticle(std::size_t index) {
    m_module->freeParticle(m_particles[index]);
    --m_particleCount;
    m_particles[index] = nullptr;
}

// MA 0x0020ff80 mgFX::Emitter::InitSpawnPosition
void Emitter::initSpawnPosition(Vec3& position) {
    const int rx = crtRand().next();
    position.x = static_cast<float>((static_cast<X87>(rx) * kRandScale - kHalf) * m_spawnBox.x);
    const int ry = crtRand().next();
    position.y = static_cast<float>((static_cast<X87>(ry) * kRandScale - kHalf) * m_spawnBox.y);
    const int rz = crtRand().next();
    position.z = static_cast<float>((static_cast<X87>(rz) * kRandScale - kHalf) * m_spawnBox.z);
    position.x = static_cast<float>(static_cast<X87>(m_emitPoint.x) + position.x);
    position.y = static_cast<float>(static_cast<X87>(m_emitPoint.y) + position.y);
    position.z = static_cast<float>(static_cast<X87>(m_emitPoint.z) + position.z);
}

// MA 0x00210050 mgFX::Emitter::UpdateParticles. Its deque walk is STLport's
// (MA 0x00210020, the iterator's advance, replaced by std::deque).
void Emitter::updateParticles(std::uint32_t t) {
    (void)t;
    const auto dt = static_cast<float>(gameTimer().frameDt()); // the double 0x364600
    const Vec3 pos = sequencerPosition();
    m_emitPoint.x = static_cast<float>(static_cast<X87>(pos.x) + m_emissionOffset.x);
    m_emitPoint.y = static_cast<float>(static_cast<X87>(m_emissionOffset.y) + pos.y);
    m_emitPoint.z = static_cast<float>(static_cast<X87>(m_emissionOffset.z) + pos.z);
    if (!m_started) {
        m_started = true;
        m_previousPosition = m_emitPoint;
    }
    m_boundingRadius = 0.0f;
    const std::uint32_t frame = SceneNode::gameFrame();
    for (std::size_t i = 0; i < m_particles.size(); ++i) {
        Particle* p = m_particles[i];
        if (p == nullptr)
            continue;
        p->keepPrevious(frame); // OpenMA (frame rate)
        if (!updateParticle(*p, dt))
            freeParticle(i); // slot 14
        // The particle is measured dead or alive (the record stays valid).
        const X87 dx = static_cast<X87>(p->position.x) - pos.x;
        const X87 dy = static_cast<X87>(p->position.y) - pos.y;
        const X87 dz = static_cast<X87>(p->position.z) - pos.z;
        const float distanceSq = static_cast<float>((dz * dz + dy * dy) + dx * dx);
        if (m_boundingRadius < distanceSq)
            m_boundingRadius = distanceSq;
    }
    m_boundingRadius = static_cast<float>(math::sqrtClamped(m_boundingRadius));
    popDeadFront(); // slot 15
}

// MA 0x002105d0 mgFX::Emitter::PopDeadFront
void Emitter::popDeadFront() {
    while (!m_particles.empty() && m_particles.front() == nullptr)
        m_particles.pop_front();
}

// MA 0x00210670 mgFX::Emitter::AllocParticle. With the pool empty (or giving
// a null), the emitter takes its own oldest particle (its count unchanged);
// otherwise its count goes up, also when no particle comes back.
Particle* Emitter::allocParticle() {
    Particle* p = m_module->allocParticle();
    if (p == nullptr && !m_particles.empty()) {
        popDeadFront(); // slot 15
        if (!m_particles.empty()) {
            p = m_particles.front();
            m_particles.pop_front();
        }
    } else {
        ++m_particleCount;
    }
    if (p != nullptr) {
        m_particles.push_back(p);
        initSpawnPosition(p->position);
    }
    return p;
}

void Emitter::addStat(Sequencer::Stat stat, std::int32_t delta) {
    if (m_sequencer != nullptr) // OpenMA: no sequencer (tests)
        m_sequencer->stats()[static_cast<int>(stat)] += delta;
}

void Emitter::setStat(Sequencer::Stat stat, std::int32_t value) {
    if (m_sequencer != nullptr) // OpenMA: no sequencer (tests)
        m_sequencer->stats()[static_cast<int>(stat)] = value;
}

// OpenMA (frame rate): see the header.
Emitter::DrawnFrame Emitter::drawnFrame(float alpha) const {
    DrawnFrame f;
    f.alpha = alpha;
    f.frame = SceneNode::gameFrame();
    f.blended = alpha < 1.0f;
    const SceneNode* node = m_sequencer != nullptr ? m_sequencer->ownerNode() : nullptr;
    // Only attached particles are drawn with the node (drawnParticle).
    if (!f.blended || node == nullptr || !m_attached)
        return f;
    const Vec3 now = node->world().row(3);
    const Vec3 drawn = node->drawWorld(alpha).row(3);
    f.newbornShift = drawn - now;
    // A node drawn blended carries the attached particles' own blend.
    if (node->movedLastGameFrame() && !node->drawsBlended()) {
        const Vec3 before = node->previousWorld().row(3);
        const Vec3 blended = before + (now - before) * alpha;
        f.attachedShift = drawn - blended;
    }
    return f;
}

// OpenMA (frame rate): see the header.
Particle Emitter::drawnParticle(const Particle& p, const DrawnFrame& f) const {
    Particle d = p.drawState(f.alpha, f.frame);
    if (!f.blended || !m_attached)
        return d;
    d.position = d.position + (p.bornFrame + 1 == f.frame ? f.newbornShift : f.attachedShift);
    return d;
}

Vec3 Emitter::sequencerPosition() const {
    return m_sequencer != nullptr ? m_sequencer->position() : Vec3{}; // OpenMA: no sequencer (tests)
}

Vec3 Emitter::sequencerDrift() const {
    return m_sequencer != nullptr ? m_sequencer->drift() : Vec3{}; // OpenMA: no sequencer (tests)
}

} // namespace ma::engine::mgfx
