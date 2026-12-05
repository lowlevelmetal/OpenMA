// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "platform/Clock.h"

#include "platform/Platform.h"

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
