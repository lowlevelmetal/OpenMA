#pragma once

// The mgFX particle emitter base (vtable 0x31fcb0, 17 slots, and the
// parameter interface at +4, vtable 0x31fca0; constructor MA 0x00210730;
// local/re/maps/fx.md 7.3-7.6). An emitter belongs to a sequencer (unit
// E11), which updates it once per game frame with its elapsed milliseconds:
// the live particles move (updateParticles, with the game's smoothed frame
// step in seconds), then new ones are emitted for the milliseconds since the
// last emission (emit). Its particles come from the ParticleFX module's
// shared pool and stay in a deque in birth order; a dead one leaves a hole
// (null) until the holes at the front are popped.
//
// Numerics (PLAN 4.2): the particle math is the x87's (X87 intermediates,
// rounded where the original stores a float); conversions to integers are
// the library's inline FISTP (fistpNearest: round half to even); the random
// numbers are the C runtime's rand() (core::crtRand()), 12 per particle.
//
// The sequencer's state the emitters read (its position, drift, transform,
// render statistics) is unit E11's: it is reached through
// engine/fx/E12Pending.h until that unit lands.

#include "core/Math.h"
#include "core/X87.h"
#include "engine/fx/ParameterInterface.h"
#include "engine/fx/Particle.h"
#include "engine/fx/Sequencer.h"

#include <cstddef>
#include <cstdint>
#include <deque>

namespace ma::engine {
class mgD3DRenderer;
class mgMaterialBase;
class SceneMgr;
} // namespace ma::engine

namespace ma::engine::mgfx {

class Controller;
class ParticleModule;
class Sequencer;

// The parameter ids of the emitters (fx.md 7.4).
namespace param {
inline constexpr std::uint32_t kRate = 0x00;
inline constexpr std::uint32_t kGravity = 0x07;
inline constexpr std::uint32_t kSpawnBoxX = 0x08;
inline constexpr std::uint32_t kVelocityJitterX = 0x0b;
inline constexpr std::uint32_t kLifetime = 0x0f;
inline constexpr std::uint32_t kSize = 0x10;
inline constexpr std::uint32_t kVelocityX = 0x11;
inline constexpr std::uint32_t kVelocityY = 0x12;
inline constexpr std::uint32_t kVelocityZ = 0x13;
inline constexpr std::uint32_t kRed = 0x14;
inline constexpr std::uint32_t kGreen = 0x15;
inline constexpr std::uint32_t kBlue = 0x16;
inline constexpr std::uint32_t kAlpha = 0x17;
inline constexpr std::uint32_t kMaterial = 0x1b;
inline constexpr std::uint32_t kModel = 0x1f;
inline constexpr std::uint32_t kOrient = 0x26;
inline constexpr std::uint32_t kBlend = 0x27;
inline constexpr std::uint32_t kAttached = 0x2a;
inline constexpr std::uint32_t kSpriteDistanceSq = 0x32;
// The first id a controller binds to as a per-particle curve.
inline constexpr std::uint32_t kFirstCurve = 0x10;
inline constexpr int kCurveCount = 8;
} // namespace param

// The emitters' render modes (+0xe4).
enum class RenderMode : std::int32_t { None = 0, Sprites = 1, Meshes = 2 };

class Emitter : public ParameterInterface {
public:
    // MA 0x00210730 mgFX::Emitter::Emitter(sequencer, renderer, scene, module)
    Emitter(Sequencer* sequencer, mgD3DRenderer* renderer, SceneMgr* scene, ParticleModule* module);
    // slot 11 MA 0x00210650 (scalar deleting), MA 0x002104b0
    // mgFX::Emitter::~Emitter: the material released, every deque slot given
    // back to the pool (the holes too: a null goes on the free list).
    virtual ~Emitter();

    // The "mgFX\Emitter" heap (0x525448), which ParticleModule::CreateEmitter
    // (MA 0x0020d850) allocates every emitter from.
    static void* operator new(std::size_t size);
    static void operator delete(void* p) noexcept;

    // --- the primary vtable -------------------------------------------------------
    // slot 0 MA 0x0020eca0 mgFX::Emitter::QueryInterface (the +4 interface's
    // slot 0 MA 0x002105c0 is its thunk): 0x300 the parameter interface,
    // 0x500 the emitter, anything else null.
    std::int32_t queryInterface(const std::uint32_t* id, void** out) override;
    // slot 1 MA 0x00105c20 (an /OPT:ICF `return 0`); no caller is known.
    virtual std::int32_t unknownSlot1() { return 0; }
    // slot 2 MA 0x0020ed00 mgFX::Emitter::Destroy: deletes this.
    virtual void destroy();
    // slot 3 MA 0x0020ed10 mgFX::Emitter::GetBoundingRadius (+0x134)
    virtual X87 boundingRadius() const { return m_boundingRadius; }
    // slot 4 MA 0x00210010 mgFX::Emitter::IsEmpty: no deque slot (holes count).
    virtual bool isEmpty() const { return m_particles.empty(); }
    // slots 5, 6 MA 0x0020ed20, 0x0020ed30 (+0xda)
    virtual bool isEnabled() const { return m_enabled; }
    virtual void setEnabled(bool enabled) { m_enabled = enabled; }
    // slot 7 MA 0x0020ecf0 mgFX::Emitter::Stop: the rate 0.
    virtual void stop() { m_rate = 0.0f; }
    // slot 8 MA 0x002105b0 mgFX::Emitter::SetAlphaOverride (+0x148; fed with
    // the rain intensity by MAModSubObjectEffect, unit G22).
    virtual void setAlphaOverride(float alpha) { m_alphaOverride = alpha; }
    // slot 9 (pure): draws the particles.
    virtual void render() = 0;
    // slot 10 MA 0x0020ed40 mgFX::Emitter::Update: updateParticles(t), then
    // emit(t) (t the sequencer's elapsed milliseconds).
    virtual void update(std::uint32_t t);
    // slot 12 MA 0x0020f920 mgFX::Emitter::Emit
    virtual void emit(std::uint32_t t);
    // slot 13 MA 0x00210670 mgFX::Emitter::AllocParticle
    virtual Particle* allocParticle();
    // slot 14 MA 0x0020ff50 mgFX::Emitter::FreeParticle: the particle in deque
    // slot `index` back to the pool, the slot null, one particle fewer.
    virtual void freeParticle(std::size_t index);
    // slot 15 MA 0x002105d0 mgFX::Emitter::PopDeadFront: the holes at the
    // front of the deque popped.
    virtual void popDeadFront();
    // slot 16 MA 0x00210050 mgFX::Emitter::UpdateParticles (t is not used)
    virtual void updateParticles(std::uint32_t t);

    // --- the parameter interface (+4) -----------------------------------------------
    // MA 0x0020ed90 mgFX::Emitter::GetParameter
    std::int32_t getParameter(std::uint32_t id, float* out) override;
    // MA 0x0020f190 mgFX::Emitter::SetParameter. 0x1b and 0x1f are the
    // types' own.
    std::int32_t setParameter(std::uint32_t id, const float* value) override;
    // MA 0x0020ed60 mgFX::Emitter::BindController: ids below 0x10 are
    // driven by the sequencer (true); the others keep controller `index` of
    // the sequencer as their per-particle curve (false).
    bool bindController(std::uint32_t id, std::int32_t index) override;

    // --- non-virtual -------------------------------------------------------------
    // MA 0x0020f640 mgFX::Emitter::UpdateParticle: one particle by `dt`
    // seconds (fx.md 7.5); false when it died (age reached 1).
    bool updateParticle(Particle& p, float dt);
    // MA 0x0020ff80 mgFX::Emitter::InitSpawnPosition: the emission point plus
    // a jitter in the spawn box (three rand()).
    void initSpawnPosition(Vec3& position);

    // OpenMA (frame rate, PLAN 4.11): where a drawn frame at `alpha` shows
    // the particles, worked out once per drawing from the effect's node (the
    // sequencer's owner) and applied to each particle by drawnParticle (no
    // shifts for an emitter that is not attached).
    struct DrawnFrame {
        float alpha = 1.0f;
        std::uint32_t frame = 0; // SceneNode::gameFrame() when drawing
        bool blended = false;    // alpha < 1: between two game frames
        Vec3 newbornShift;       // the node drawn at alpha less the node at the last game frame
        Vec3 attachedShift;      // the node drawn at alpha less its game frames' positions blended
    };
    DrawnFrame drawnFrame(float alpha) const;
    // OpenMA (frame rate): the state to draw of particle `p`: its own two
    // game frames blended (Particle::drawState), and between game frames, for
    // an attached emitter (parameter 0x2a: its particles move with the
    // effect, updateParticle), the particle on the effect's drawn node:
    //   * one born in the last game frame (which has no state of the game
    //     frame before) where it is relative to the node, instead of where the
    //     game frame put it, a game frame's move ahead of the drawn node and
    //     sliding back to it (the Cougar's MD_Coolant_Glow);
    //   * an older one at its place relative to the node blended, so that it
    //     stays with the node also when the node is drawn otherwise than its
    //     game frames' positions blended (a jump drawn as it is, a node drawn
    //     on its parent).
    // A particle of an emitter that is not attached stays in the world from
    // its birth: carrying a newborn one with the node would leave it behind
    // at the next game frame, a change of its drawn speed by the node's.
    // At alpha 1 the particle as the game frame left it (the original's).
    Particle drawnParticle(const Particle& p, const DrawnFrame& f) const;

    Sequencer* sequencer() const { return m_sequencer; }
    ParticleModule* module() const { return m_module; }
    const std::deque<Particle*>& particles() const { return m_particles; }
    std::int32_t particleCount() const { return m_particleCount; }
    RenderMode renderMode() const { return m_renderMode; }
    float rate() const { return m_rate; }
    float alphaOverride() const { return m_alphaOverride; }
    std::uint32_t lastEmitMs() const { return m_lastEmitMs; }
    const Vec3& emitPoint() const { return m_emitPoint; }
    const Vec3& previousPosition() const { return m_previousPosition; }
    Controller* curve(std::uint32_t id) const { return m_curves[id - param::kFirstCurve]; }

protected:
    // The sequencer's state (unit E11).
    Vec3 sequencerPosition() const;
    // The owner's render statistics (+0x10..+0x1c).
    void addStat(Sequencer::Stat stat, std::int32_t delta);
    void setStat(Sequencer::Stat stat, std::int32_t value);
    Vec3 sequencerDrift() const;

    Vec3 m_emissionOffset;                         // +0x08 (0x1c-0x1e)
    float m_rate = 0.0f;                           // +0x14 (0x00) particles per second
    float m_lifetime = 0.0f;                       // +0x18 (0x0f) seconds
    Vec3 m_unusedParams4;                          // +0x1c (0x04-0x06) stored only
    float m_gravity = 0.0f;                        // +0x28 (0x07)
    Vec3 m_spawnBox;                               // +0x2c (0x08-0x0a)
    float m_unusedParamE = 0.0f;                   // +0x38 (0x0e) stored only
    Vec3 m_velocityJitter;                         // +0x3c (0x0b-0x0d)
    Vec3 m_angularJitter;                          // +0x48 (0x23-0x25)
    std::int32_t m_blend = -1;                     // +0x54 (0x27) 1 additive, 2 alpha, other normal
    std::int32_t m_materialIndex = -1;             // +0x58 (0x1b)
    std::int32_t m_modelIndex = -1;                // +0x5c (0x1f)
    bool m_unusedParam19 = false;                  // +0x60 (0x19) stored only
    float m_unusedParam1a = 0.0f;                  // +0x64 (0x1a) stored only
    std::uint32_t m_unusedParam18 = 0x21;          // +0x68 (0x18) stored only
    bool m_orient = false;                         // +0x6c (0x26)
    bool m_unusedParam28 = false;                  // +0x6d (0x28) stored only
    float m_unusedParam29 = 0.0f;                  // +0x70 (0x29) stored only
    float m_size = 0.0f;                           // +0x74 (0x10)
    Vec3 m_velocity;                               // +0x78 (0x11-0x13)
    Vec3 m_angularVelocity;                        // +0x84 (0x20-0x22)
    float m_color[4] = {};                         // +0x90 (0x14-0x17) red, green, blue, alpha
    Vec3 m_deceleration;                           // +0xa0 (0x2c-0x2e)
    Vec3 m_rotationJitter;                         // +0xac (0x2f-0x31)
    Controller* m_curves[param::kCurveCount] = {}; // +0xb8 (0x10-0x17)
    bool m_buffersBuilt = false;                   // +0xd8
    bool m_started = false;                        // +0xd9 (the first update done)
    bool m_enabled = true;                         // +0xda
    std::uint32_t m_lastEmitMs = 0;                // +0xdc
    std::int32_t m_particleCount = 0;              // +0xe0
    RenderMode m_renderMode = RenderMode::None;    // +0xe4 (set by the types)
    Sequencer* m_sequencer = nullptr;              // +0xe8
    ParticleModule* m_module = nullptr;            // +0xec
    std::deque<Particle*> m_particles;             // +0xf0 (STLport deque, 32 per block)
    mgMaterialBase* m_material = nullptr;          // +0x118
    Vec3 m_emitPoint;                              // +0x11c
    Vec3 m_previousPosition;                       // +0x128 (the effect's at the last emission)
    float m_boundingRadius = 0.0f;                 // +0x134
    float m_builtRate = 0.0f;                      // +0x138 (type 0's sprite buffers)
    float m_builtLifetime = 0.0f;                  // +0x13c
    bool m_attached = false;                       // +0x140 (0x2a)
    float m_unusedParam2b = 0.0f;                  // +0x144 (0x2b) stored only
    float m_alphaOverride = -1.0f;                 // +0x148 (-1 off)
    std::uint32_t m_spriteDistanceSq = 0x1fa4;     // +0x14c (0x32) 8100
    mgD3DRenderer* m_renderer = nullptr;           // +0x150
    SceneMgr* m_scene = nullptr;                   // +0x154
};

} // namespace ma::engine::mgfx
