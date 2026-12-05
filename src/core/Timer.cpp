#include "core/Timer.h"

#include <chrono>

namespace ma {

namespace {

// The history slot n frames before the last one stored.
std::uint32_t slotBefore(std::uint32_t histIndex, std::uint32_t n, std::uint32_t* last) {
    int p = static_cast<int>(histIndex) - 1;
    if (p < 0)
        p += Timer::kHistory;
    int q = p - static_cast<int>(n);
    if (q < 0)
        q += Timer::kHistory;
    // OpenMA: n is at most 63 whenever more than four samples exist, so q
    // stays inside the history; the mask only guards the unreachable case.
    q &= Timer::kHistory - 1;
    *last = static_cast<std::uint32_t>(p);
    return static_cast<std::uint32_t>(q);
}

} // namespace

// MA 0x0001f070 Clock::Seconds
double realClockSeconds() {
    using Clock = std::chrono::steady_clock;
    static const double secondsPerTick = 1.0 / (static_cast<double>(Clock::period::den) / Clock::period::num);
    return static_cast<double>(Clock::now().time_since_epoch().count()) * secondsPerTick;
}

// MA 0x0001f280 Timer::Tick
void Timer::tick(bool paused, double now) {
    const double raw = m_lastNow == 0.0 ? 0.0 : now - m_lastNow;
    m_lastNow = now;
    double advance = 0.0;
    if (paused) {
        m_frameDt = 0.0;
    } else {
        if (raw > kHitch) {
            m_frameDt = m_lastDt < kMinLastDt ? kHitchFallback : m_lastDt;
            m_validSamples = 0;
            advance = m_frameDt;
        } else {
            advance = m_timeScale * raw;
            if (m_validSamples <= 4) {
                m_frameDt = advance;
            } else {
                std::uint32_t n = 4;
                if (m_frameCounter <= 4)
                    n = m_frameCounter - 1;
                std::uint32_t p = 0;
                const std::uint32_t q = slotBefore(m_histIndex, n, &p);
                m_frameDt = ((m_history[p] - m_history[q]) / static_cast<double>(n)) * m_timeScale;
            }
        }
        m_lastDt = m_frameDt;
    }
    m_gameTime = m_gameTime + advance;
    m_gameTimeMs = ftolU32(m_gameTime * kMsPerSecond);
    m_frameDtMs = ftolU32(m_frameDt * kMsPerSecond);
    pushHistory(now);
}

// MA 0x0001f1b0 Timer::Step
void Timer::step(double dt, double now) {
    m_prevNow = m_lastNow;
    m_lastNow = now;
    m_frameDt = m_timeScale * dt;
    m_lastDt = dt;
    m_gameTime = m_frameDt + m_gameTime;
    m_frameDtMs = ftolU32(m_frameDt * kMsPerSecond);
    m_gameTimeMs = ftolU32(m_gameTime * kMsPerSecond);
    pushHistory(m_lastNow);
}

// MA 0x0001f0e0 Timer::Reset
void Timer::reset(double startTime) {
    m_started = true;
    m_gameTime = startTime;
    m_lastNow = 0.0;
    m_prevNow = 0.0;
    m_frameDt = 0.0;
    m_timeScale = 1.0;
    m_gameTimeMs = ftolU32(startTime * kMsPerSecond);
    m_frameDtMs = 0;
    m_totalFrames = 0;
    m_frameCounter = 0;
    m_validSamples = 0;
}

// MA 0x0001eff0 Timer::GetFPS
X87 Timer::fps(std::uint32_t n) const {
    if (m_validSamples <= 4)
        return kDefaultFps;
    if (n < 4)
        n = 4;
    else if (n >= kHistory)
        n = kHistory - 1;
    if (m_frameCounter <= n)
        n = m_frameCounter - 1;
    std::uint32_t p = 0;
    const std::uint32_t q = slotBefore(m_histIndex, n, &p);
    return static_cast<double>(n) / (m_history[p] - m_history[q]);
}

// MA 0x0001f180 Timer::SetTimeScale
double Timer::setTimeScale(double s) {
    const double previous = m_timeScale;
    if (s > 0.0)
        m_timeScale = s;
    return previous;
}

void Timer::pushHistory(double now) {
    m_history[m_histIndex] = now;
    ++m_histIndex;
    ++m_frameCounter;
    ++m_validSamples;
    ++m_totalFrames;
    if (m_histIndex >= kHistory)
        m_histIndex = 0;
}

Stopwatch::TickSource Stopwatch::steadyClock() {
    using Clock = std::chrono::steady_clock;
    return {[] { return static_cast<std::int64_t>(Clock::now().time_since_epoch().count()); },
            static_cast<double>(Clock::period::num) / static_cast<double>(Clock::period::den)};
}

// MA 0x000241c0 mgTimer::mgTimer
Stopwatch::Stopwatch(bool start, TickSource source) : m_source(source) {
    clear();
    if (start) {
        m_running = true;
        m_start = m_source.now();
        m_lapMark = m_start;
    }
}

// MA 0x00024140 mgTimer::Start
void Stopwatch::start(bool reset) {
    if (reset)
        clear();
    m_running = true;
    m_start = m_source.now();
    m_lapMark = m_start;
}

// MA 0x00024000 mgTimer::Stop
std::int64_t Stopwatch::stop() {
    const std::int64_t now = m_source.now();
    m_running = false;
    m_last = now - m_start;
    m_total += m_last;
    ++m_laps;
    return m_last;
}

// MA 0x00024060 mgTimer::Reset
void Stopwatch::reset() {
    clear();
}

// MA 0x000240b0 mgTimer::GetElapsedSeconds
X87 Stopwatch::elapsedSeconds() const {
    if (!m_running)
        return 0.0;
    return static_cast<X87>(m_source.now() - m_start) * m_source.secondsPerTick;
}

// MA 0x000240f0 mgTimer::GetLapSeconds
X87 Stopwatch::lapSeconds() {
    if (!m_running)
        return 0.0;
    const std::int64_t now = m_source.now();
    const std::int64_t mark = m_lapMark;
    m_lapMark = now;
    return static_cast<X87>(now - mark) * m_source.secondsPerTick;
}

void Stopwatch::clear() {
    m_start = 0;
    m_last = 0;
    m_laps = 0;
    m_total = 0;
    m_running = false;
}

} // namespace ma
