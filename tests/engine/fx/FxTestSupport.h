#pragma once

// Helpers of the mgFX tests (unit E12): an emitter the tests can reach into
// (the per-particle curves are bound through the sequencer, unit E11, which
// is pending), and the shared CRT stream's bookkeeping.

#include "core/Random.h"
#include "engine/fx/Emitter.h"

#include <cstdint>

namespace ma::engine::mgfx::test {

// A concrete emitter with the base's behaviour (slot 9, drawing, is the
// types' own).
class TestEmitter : public Emitter {
public:
    using Emitter::Emitter;
    void render() override {}

    void setCurve(std::uint32_t id, Controller* c) { m_curves[id - param::kFirstCurve] = c; }
    void setPreviousPosition(const Vec3& p) { m_previousPosition = p; }
    void setEmitPoint(const Vec3& p) { m_emitPoint = p; }
    void setLastEmit(std::uint32_t t) { m_lastEmitMs = t; }
    void set(std::uint32_t id, float v) { setParameter(id, &v); }
    float get(std::uint32_t id) {
        float v = -12345.0f;
        getParameter(id, &v);
        return v;
    }
    std::deque<Particle*>& deque() { return m_particles; }
};

// The state of the shared CRT stream after `draws` more values.
inline std::uint32_t crtStateAfter(std::uint32_t state, int draws) {
    CrtRand r;
    r.seed(state);
    for (int i = 0; i < draws; ++i)
        r.next();
    return r.state();
}

} // namespace ma::engine::mgfx::test
