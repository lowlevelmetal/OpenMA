// OpenMA: see GameClock.h.
#include "engine/core/GameClock.h"

#include <algorithm>
#include <cmath>

namespace ma::engine {

void GameClock::setLockstep(bool on) {
    if (on == m_lockstep)
        return;
    m_lockstep = on;
    // Nothing carries over: frames due by real time before the recording took
    // over are dropped, and real time counts afresh once it ends.
    m_accumulated = 0.0;
    m_lateStep = 0.0;
    if (on)
        m_pending = 0;
}

int GameClock::advance(double realSeconds) {
    if (m_paused)
        return 0;
    if (m_lockstep) {
        // One game frame per drawn frame, as the original ran a recording
        // back: one recorded frame per presented picture.
        m_pending = 1;
        m_alpha = 1.0;
        return 1;
    }
    if (!std::isfinite(realSeconds) || realSeconds < 0.0)
        realSeconds = 0.0;
    m_accumulated += realSeconds;
    const double due = m_accumulated / kFrameSeconds;
    // Blended: the frames whose whole step has passed. Original: the nearest
    // whole number, so that frames drawn at the cadence run one each.
    const double whole = m_mode == Mode::Original ? std::floor(due + 0.5) : std::floor(due);
    int frames = 0;
    if (whole > static_cast<double>(kMaxCatchUp)) {
        // Fallen behind: one game frame with all the real time, as the
        // original's variable step.
        m_lateStep += m_accumulated;
        m_accumulated = 0.0;
        frames = 1;
    } else if (whole >= 1.0) {
        frames = static_cast<int>(whole);
        m_pending += frames;
        m_accumulated -= static_cast<double>(frames) * kFrameSeconds;
    }
    m_alpha = std::clamp(m_accumulated / kFrameSeconds, 0.0, 1.0);
    return frames;
}

double GameClock::beginGameFrame() {
    // Frames due at the cadence come first: they were due before a late one.
    double step = kFrameSeconds;
    if (m_pending > 0)
        --m_pending;
    else if (m_lateStep > 0.0) {
        step = m_lateStep;
        m_lateStep = 0.0;
    }
    m_now += step;
    m_lastStep = step;
    ++m_gameFrames;
    return m_now;
}

void GameClock::resumeAt(double reading) {
    if (reading > m_now)
        m_now = reading;
}

void GameClock::reset() {
    m_accumulated = 0.0;
    m_pending = 0;
    m_lateStep = 0.0;
    m_alpha = 0.0;
    m_now = 0.0;
    m_lastStep = 0.0;
    m_gameFrames = 0;
}

} // namespace ma::engine
