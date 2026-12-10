#pragma once

// The mgFX controllers of the "Standard Controller Module" (local/re/maps/
// fx.md 6): curves of one float. The emitters evaluate them at a particle's
// normalised age (per-particle size, velocity and colour curves); the
// sequencer (unit E11) at its elapsed milliseconds for the parameters bound
// to them. Evaluate's result is the x87's (X87), rounded by the caller
// where it stores it.
//
//   Controller            vtable 0x31fdfc (7 slots), constructor MA 0x00212450
//   SineWaveController    vtable 0x31fe18, 0x1c bytes, MA 0x00212580
//   LinearFadeController  vtable 0x31fe38, 0x1c bytes, MA 0x002125d0
//   ExpFadeController     vtable 0x31fe54, 0x1c bytes, MA 0x002128e0
//
// The sine wave and the exponential fade draw from the C runtime's rand()
// (core::crtRand(), the one stream the AI shares, PLAN 4.3): the sine on
// every evaluation, the exponential fade twice in its constructor and once
// for its jitter parameters.

#include "core/X87.h"
#include "engine/fx/ParameterInterface.h"

#include <cstddef>
#include <cstdint>

namespace ma::engine::mgfx {

// The scale of a CRT rand() value to [0, 1]: the float 0x38000100
// (3.0518509e-05, 1 / 32767), MA 0x2e97f0.
inline constexpr float kRandScale = 3.0518509e-05f;

class Controller : public ParameterInterface {
public:
    // MA 0x00212450 mgFX::Controller::Controller
    Controller() = default;
    // slot 6 MA 0x00212430 (scalar deleting), MA 0x002123b0
    // mgFX::Controller::~Controller
    virtual ~Controller() = default;

    // The "mgFX\Controller" heap (0x525458), which StdCtrlModule::
    // CreateController (MA 0x0020df60) allocates every controller from.
    static void* operator new(std::size_t size);
    static void operator delete(void* p) noexcept;

    // slot 0 MA 0x002123c0 mgFX::Controller::QueryInterface: the controller
    // itself for the ids 0, 0x200 and 0x300, null otherwise.
    std::int32_t queryInterface(const std::uint32_t* id, void** out) override;
    // slots 1 and 2: MA 0x00212410 (an /OPT:ICF `return 0`): no parameters.
    std::int32_t getParameter(std::uint32_t id, float* out) override {
        (void)id;
        (void)out;
        return 0;
    }
    std::int32_t setParameter(std::uint32_t id, const float* value) override {
        (void)id;
        (void)value;
        return 0;
    }
    // slot 3 is pure here; the three controllers share MA 0x002134c0 (an
    // /OPT:ICF `return true`).
    // slot 4 MA 0x00212400 mgFX::Controller::Destroy: deletes this.
    virtual void destroy();
    // slot 5 MA 0x00212420 mgFX::Controller::Evaluate: 0.
    virtual X87 evaluate(float t) {
        (void)t;
        return 0.0;
    }
};

class SineWaveController final : public Controller {
public:
    // MA 0x00212580: amplitude 1, frequency 1, phase 0, noise 0.
    SineWaveController() = default;
    // slot 6 MA 0x002125b0 (scalar deleting), MA 0x00212460
    ~SineWaveController() override = default;

    // slot 1 MA 0x00212470, slot 2 MA 0x002124d0: 0 amplitude, 1 frequency,
    // 2 phase, 3 noise.
    std::int32_t getParameter(std::uint32_t id, float* out) override;
    std::int32_t setParameter(std::uint32_t id, const float* value) override;
    // slot 3 MA 0x002134c0
    bool bindController(std::uint32_t id, std::int32_t index) override {
        (void)id;
        (void)index;
        return true;
    }
    // slot 5 MA 0x00212530 mgFX::SineWaveController::Evaluate:
    // sin(float(t * frequency * 6.28318f + phase)) * amplitude + n, with the
    // noise term n = float(rand() * k * noise) drawn first, always (also with
    // no noise).
    X87 evaluate(float t) override;

private:
    float m_amplitude = 1.0f; // +0x08
    float m_frequency = 1.0f; // +0x0c
    float m_phase = 0.0f;     // +0x10
    float m_noise = 0.0f;     // +0x14
};

class LinearFadeController final : public Controller {
public:
    // MA 0x002125d0: from 0 at t0 = 0 to 0 at t1 = 1 (1 / (t1 - t0) = 1).
    LinearFadeController() = default;
    // slot 6 MA 0x00212730 (scalar deleting), MA 0x00212600
    ~LinearFadeController() override = default;

    // slot 1 MA 0x00212610: 0 v0, 1 v1, 2 t0, 3 t1.
    std::int32_t getParameter(std::uint32_t id, float* out) override;
    // slot 2 MA 0x00212670: as above; t0 and t1 recompute the reciprocal
    // float(1 / (t1 - t0)) from the value as given.
    std::int32_t setParameter(std::uint32_t id, const float* value) override;
    // slot 3 MA 0x002134c0
    bool bindController(std::uint32_t id, std::int32_t index) override {
        (void)id;
        (void)index;
        return true;
    }
    // slot 5 MA 0x002126f0 mgFX::LinearFadeController::Evaluate: v1 when t
    // is after t1 or before t0, otherwise ((t - t0) * inv) * (v1 - v0) + v0
    // (a NaN t takes the second).
    X87 evaluate(float t) override;

private:
    float m_t0 = 0.0f;  // +0x08
    float m_t1 = 1.0f;  // +0x0c
    float m_inv = 1.0f; // +0x10
    float m_v0 = 0.0f;  // +0x14
    float m_v1 = 0.0f;  // +0x18
};

class ExpFadeController final : public Controller {
public:
    // MA 0x002128e0 mgFX::ExpFadeController::ExpFadeController: v0 = v1 =
    // 1, no duration (its reciprocal 1e38), then both ends "jittered" by 0
    // (rand() * k * 0.0f added), which draws two rand() values.
    ExpFadeController();
    // slot 6 MA 0x00212970 (scalar deleting), MA 0x00212750
    ~ExpFadeController() override = default;

    // slot 1 MA 0x00212760: 0 v0, 1 v1, 2 the duration.
    std::int32_t getParameter(std::uint32_t id, float* out) override;
    // slot 2 MA 0x002127a0: 0 v0, 1 v1 (each recomputing the scale
    // (v1 - v0) * 0.1f), 2 the duration (its reciprocal 1e38 below 1e-6),
    // 3 and 4 add a random jitter of +-value/2 to v0 or v1 (one rand()).
    std::int32_t setParameter(std::uint32_t id, const float* value) override;
    // slot 3 MA 0x002134c0
    bool bindController(std::uint32_t id, std::int32_t index) override {
        (void)id;
        (void)index;
        return true;
    }
    // slot 5 MA 0x00212890 mgFX::ExpFadeController::Evaluate: v1 after the
    // duration, otherwise (10 - FastExpSSE(float(t * inv * -7 + 2.3056f))) *
    // scale + v0.
    X87 evaluate(float t) override;

private:
    float m_v0 = 1.0f;          // +0x08
    float m_v1 = 1.0f;          // +0x0c
    float m_duration = 0.0f;    // +0x10
    float m_invDuration = 0.0f; // +0x14
    float m_scale = 0.0f;       // +0x18
};

} // namespace ma::engine::mgfx
