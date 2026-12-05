#pragma once

// The game clock and the profiling stopwatch (local/re/maps/boot.md section 6).
//
// Timer is the original's frame timer (MA 0x0001eff0-0x0001f430, global state
// at 0x3643e0-0x364628 and 0x33d8c0-0x33d8cc): a variable step smoothed over
// the last four frames, with hitch protection, fed to the game in whole
// milliseconds. Each call takes the frame clock's reading in seconds, so the
// caller decides where time comes from (the real clock, or a recording
// played back, as the original's FrameClock 0x0001c5f0 can).

#include "core/X87.h"

#include <cstdint>

namespace ma {

// MA 0x0001f070 Clock::Seconds: QueryPerformanceCounter * (1 /
// QueryPerformanceFrequency) as a double. OpenMA reads the platform's steady
// clock (std::chrono::steady_clock) the same way.
double realClockSeconds();

class Timer {
public:
    static constexpr int kHistory = 64;
    // The constants of Timer::Tick and its neighbours, as the executable
    // stores them (doubles unless noted).
    static constexpr double kHitch = 0.2;                         // MA 0x2e9570
    static constexpr double kMinLastDt = 0.00019999999494757503;  // 0.0002f as a double, MA 0x2e9568
    static constexpr double kHitchFallback = 0.03;                // MA 0x2e9560
    static constexpr double kMsPerSecond = 1000.0;                // MA 0x2e8dc8
    static constexpr float kDefaultFps = 30.0f;                   // MA 0x2e9550 (float)
    static constexpr double kInitialLastDt = 0.2;                 // MA 0x33d8c8
    static constexpr double kInitialTimeScale = 1.0;              // MA 0x33d8c0

    // MA 0x0001f280 Timer::Tick(paused), `now` being FrameClock()'s reading:
    //  1. raw = now - lastNow (0 on the first tick), lastNow = now;
    //  2. paused: frameDt = 0 and the game time stands still;
    //  3. raw > 0.2 s (a hitch): frameDt = lastDt (0.03 when lastDt <
    //     0.0002), the sample count restarts, the game time advances by it;
    //  4. otherwise the game time advances by timeScale * raw and frameDt is
    //     that too until more than four samples exist, then the average of
    //     the four intervals before this frame (from the history) times
    //     timeScale;
    //  5. lastDt = frameDt (not when paused); the integer copies are
    //     ftol(gameTime * 1000) and ftol(frameDt * 1000) (truncation);
    //  6. now goes into the 64-entry history, every counter goes up by one.
    void tick(bool paused, double now);
    // OpenMA: tick() with realClockSeconds() (the live frame clock).
    void tick(bool paused) { tick(paused, realClockSeconds()); }

    // MA 0x0001f1b0 Timer::Step(dt): a fixed step (the debug free camera
    // uses 0.2): frameDt = timeScale * dt, lastDt = dt, the game time
    // advances by frameDt, the history and counters as tick().
    void step(double dt, double now);

    // MA 0x0001f0e0 Timer::Reset(startTime) (at level load): gameTime =
    // startTime, the clocks and counters 0, timeScale 1. The history, its
    // index and lastDt are kept.
    void reset(double startTime);

    // MA 0x0001eff0 Timer::GetFPS(n): 30 until more than four samples exist;
    // otherwise n frames over the time they took, n clamped to [4, 63] and
    // to frameCounter - 1.
    X87 fps(std::uint32_t n) const;

    // MA 0x0001f180 Timer::SetTimeScale(s): only s > 0 is taken. Returns the
    // previous scale (left in ST0).
    double setTimeScale(double s);

    double frameDt() const { return m_frameDt; }        // seconds, smoothed and scaled
    double gameTime() const { return m_gameTime; }      // seconds
    std::uint32_t frameDtMs() const { return m_frameDtMs; }
    std::uint32_t gameTimeMs() const { return m_gameTimeMs; }
    double timeScale() const { return m_timeScale; }
    double lastDt() const { return m_lastDt; }
    double lastNow() const { return m_lastNow; }
    std::uint32_t totalFrames() const { return m_totalFrames; }
    std::uint32_t frameCounter() const { return m_frameCounter; }
    std::uint32_t validSamples() const { return m_validSamples; }
    std::uint32_t historyIndex() const { return m_histIndex; }
    bool started() const { return m_started; }

private:
    void pushHistory(double now);

    double m_history[kHistory] = {}; // 0x3643e0
    double m_prevNow = 0.0;          // 0x3645e0 (Step and Reset only)
    double m_lastNow = 0.0;          // 0x3645e8
    bool m_started = false;          // 0x3645f0
    std::uint32_t m_totalFrames = 0; // 0x3645f4
    std::uint32_t m_frameDtMs = 0;   // 0x3645f8
    double m_frameDt = 0.0;          // 0x364600
    std::uint32_t m_gameTimeMs = 0;  // 0x364608
    double m_gameTime = 0.0;         // 0x364610
    std::uint32_t m_histIndex = 0;   // 0x364618
    std::uint32_t m_frameCounter = 0;  // 0x36461c
    std::uint32_t m_validSamples = 0;  // 0x364620
    double m_timeScale = kInitialTimeScale; // 0x33d8c0
    double m_lastDt = kInitialLastDt;       // 0x33d8c8
};

// The engine's RDTSC stopwatch (mgTimer, MA 0x00024000-0x000241c0), used for
// profiling, the session start time and the renderer's housekeeping. Ticks
// come from a tick source (by default the steady clock in nanoseconds; the
// original reads the CPU's time-stamp counter and converts with the seconds
// per cycle measured at boot, 0x365388).
class Stopwatch {
public:
    struct TickSource {
        std::int64_t (*now)() = nullptr;
        double secondsPerTick = 0.0;
    };
    // OpenMA: the steady clock.
    static TickSource steadyClock();

    // MA 0x000241c0 mgTimer::mgTimer(start).
    explicit Stopwatch(bool start = false, TickSource source = steadyClock());

    // MA 0x00024140 mgTimer::Start(reset): optionally clears everything,
    // then runs from now (the lap mark too).
    void start(bool reset);
    // MA 0x00024000 mgTimer::Stop: stops; last = now - start, total += last,
    // one more lap. Returns last in ticks.
    std::int64_t stop();
    // MA 0x00024060 mgTimer::Reset: clears everything but the lap mark.
    void reset();
    // MA 0x000240a0 mgTimer::IsRunning.
    bool isRunning() const { return m_running; }
    // MA 0x00024080 mgTimer::GetLastSeconds, 0x00024090 GetTotalSeconds.
    X87 lastSeconds() const { return static_cast<X87>(m_last) * m_source.secondsPerTick; }
    X87 totalSeconds() const { return static_cast<X87>(m_total) * m_source.secondsPerTick; }
    // MA 0x000240b0 mgTimer::GetElapsedSeconds: since start, 0 when stopped.
    X87 elapsedSeconds() const;
    // MA 0x000240f0 mgTimer::GetLapSeconds: since the lap mark, which moves
    // to now; 0 when stopped.
    X87 lapSeconds();
    std::uint32_t laps() const { return m_laps; }

private:
    void clear();

    TickSource m_source;
    bool m_running = false;   // +0
    std::int64_t m_start = 0; // +8
    std::int64_t m_last = 0;  // +0x10
    std::int64_t m_total = 0; // +0x18
    std::uint32_t m_laps = 0; // +0x20
    std::int64_t m_lapMark = 0; // +0x28
};

} // namespace ma
