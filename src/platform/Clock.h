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

// OpenMA: the frame time to give a clock that blends drawn frames
// (docs/framerate.md) when the presentation waits for vertical blanks. Each
// picture is then shown for a whole number of refresh periods, but the time
// between two frames' starts, around the blocking present, wanders by up to
// a period either way (measured: 1 to 13 ms at 180 Hz); frames blended by
// those times would show the motion unevenly at a steady refresh. So each
// frame is given the whole number of periods the frames take on average; the
// difference from the real time is carried: beyond a period either way (a
// missed refresh) it is given out at once, within it a hundredth a frame (the
// period SDL reports may be off by a little), so nothing is lost or gained
// over time. While the frames do not keep to whole periods on average (a
// variable refresh display, frames slower than the display, vsync without
// waiting), and for a frame over 0.25 s, the real time goes through.
class VsyncPacer {
public:
    // `period`: the display's refresh period (seconds); 0 or less, or
    // `enabled` false, passes the time through (and starts again).
    double frame(double rawSeconds, double period, bool enabled = true);
    void reset();
    // Whether the last frame was paced (rather than passed through).
    bool pacing() const { return m_pacing; }

    static constexpr double kDrift = 0.01;         // the share of the carry given out per frame
    static constexpr double kWander = 1.0;         // the carry kept, in periods either way
    static constexpr double kMaxFrame = 0.25;      // longer frames go through
    static constexpr double kAverageRate = 0.02;   // the frame-time average's weight per frame
    static constexpr double kWholeTolerance = 0.1; // how near a whole number of periods the average must be

private:
    double m_carry = 0.0;
    double m_average = 0.0; // the frames' real time, averaged
    bool m_pacing = false;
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
