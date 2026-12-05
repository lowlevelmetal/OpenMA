// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include <cstdint>

namespace ma::platform {

// Measures frame times. tick() returns the seconds since the previous tick,
// clamped to [minDelta, maxDelta] (setClamp; by default kMinFrameSeconds ..
// kMaxFrameSeconds).
//
// OpenMA: this clock paces OpenMA's own screens (setup, settings page). It
// is not the game's clock: the original measures and smooths its frame time
// itself (MA 0x0001f280 Timer::Tick: a 4-frame moving average, hitches over
// 0.2 s replaced by the previous step, the game fed whole milliseconds), and
// that is ported with the game from a raw time source (nowNs). The default
// clamp only keeps a stalled frame (a window drag, a breakpoint) from
// becoming one huge step in OpenMA's own animations.
inline constexpr double kMinFrameSeconds = 0.0;
inline constexpr double kMaxFrameSeconds = 0.25;

class FrameClock {
public:
    FrameClock();
    // Sets the clamp tick() applies; minDelta <= maxDelta.
    void setClamp(double minDelta, double maxDelta);
    double minDelta() const { return m_minDelta; }
    double maxDelta() const { return m_maxDelta; }
    double tick();
    double elapsed() const; // seconds since construction
    double lastDelta() const { return m_lastDelta; }
    double lastRawDelta() const { return m_lastRaw; } // before the clamp

private:
    std::uint64_t m_start;
    std::uint64_t m_last;
    double m_lastDelta = 0.0;
    double m_lastRaw = 0.0;
    double m_minDelta = kMinFrameSeconds;
    double m_maxDelta = kMaxFrameSeconds;
};

// Optional frame-rate cap, independent of vsync. A target of 0 disables it.
// Call wait() once per frame, just before presenting.
class FrameLimiter {
public:
    void setTargetFps(double fps);
    double targetFps() const { return m_fps; }
    void wait();

private:
    double m_fps = 0.0;
    std::uint64_t m_next = 0;
};

} // namespace ma::platform
