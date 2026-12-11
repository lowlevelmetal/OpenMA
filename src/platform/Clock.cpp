// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "platform/Clock.h"

#include "platform/Platform.h"

#include <cmath>

namespace ma::platform {

FrameClock::FrameClock() : m_start(nowNs()), m_last(m_start) {}

void FrameClock::setClamp(double minDelta, double maxDelta) {
    m_minDelta = minDelta;
    m_maxDelta = maxDelta < minDelta ? minDelta : maxDelta;
}

double FrameClock::tick() {
    const std::uint64_t now = nowNs();
    m_lastRaw = static_cast<double>(now - m_last) * 1e-9;
    m_last = now;
    m_lastDelta = m_lastRaw < m_minDelta ? m_minDelta : (m_lastRaw > m_maxDelta ? m_maxDelta : m_lastRaw);
    return m_lastDelta;
}

double FrameClock::elapsed() const { return static_cast<double>(nowNs() - m_start) * 1e-9; }

void VsyncPacer::reset() {
    m_carry = 0.0;
    m_average = 0.0;
    m_pacing = false;
}

double VsyncPacer::frame(double rawSeconds, double period, bool enabled) {
    if (!enabled || !(period > 0.0) || !(rawSeconds >= 0.0) || rawSeconds > kMaxFrame) {
        reset();
        return rawSeconds;
    }
    m_average = m_average > 0.0 ? m_average + (rawSeconds - m_average) * kAverageRate : rawSeconds;
    const double ratio = m_average / period;
    const double periods = std::floor(ratio + 0.5);
    m_pacing = periods >= 1.0 && std::fabs(ratio - periods) <= kWholeTolerance;
    if (!m_pacing) {
        m_carry = 0.0;
        return rawSeconds;
    }
    // The frames' whole periods; the carry is then the frames' phase against
    // the refreshes (the wake-up after the blocking present wanders within a
    // period) plus what a missed refresh or a slightly wrong period adds.
    double out = periods * period;
    m_carry += rawSeconds - out;
    const double wander = kWander * period;
    if (m_carry > wander) {
        out += m_carry - wander;
        m_carry = wander;
    } else if (m_carry < -wander) {
        out += m_carry + wander;
        m_carry = -wander;
    }
    const double drift = m_carry * kDrift;
    out += drift;
    m_carry -= drift;
    return out;
}

void FrameLimiter::setTargetFps(double fps) {
    m_fps = fps > 0.0 ? fps : 0.0;
    m_next = 0;
}

void FrameLimiter::wait() {
    if (m_fps <= 0.0)
        return;
    const auto period = static_cast<std::uint64_t>(1e9 / m_fps);
    const std::uint64_t now = nowNs();
    if (m_next == 0 || now > m_next + period) {
        // First frame, or we fell far behind: resynchronise instead of bursting.
        m_next = now + period;
        return;
    }
    if (now < m_next)
        sleepPrecise(static_cast<double>(m_next - now) * 1e-9);
    m_next += period;
}

} // namespace ma::platform
