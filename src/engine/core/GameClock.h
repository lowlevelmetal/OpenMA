#pragma once

// OpenMA: the clock that runs the game on the original's cadence while the
// picture is drawn at any rate (docs/architecture.md, "Frame rate";
// local/re/port/PLAN.md 4.11). Not in the original, which ran one whole frame
// (input, game, drawing, menus, sound) per presented picture.
//
// The original presents every second vertical blank of an NTSC television,
// one picture per 1001/30000 s, and its Timer::Tick (MA 0x0001f280, core
// Timer) turns each measured interval into whole milliseconds for the game.
// OpenMA splits that frame in two:
//
//   * game frames run everything but the drawing. They run on a virtual
//     clock that advances by one cadence step per game frame, and the ported
//     Timer::Tick reads that clock, so the game sees the console's intervals
//     and steps (33 ms, the truncation included) whatever the display does;
//   * drawn frames happen at the display rate. Real time decides how many
//     game frames are due before each.
//
// Each drawn frame:
//
//     clock.advance(realSecondsSinceTheLastDrawnFrame);
//     while (clock.pendingFrames() > 0)
//         gameFrame(timer.tick(paused, clock.beginGameFrame())); // what FrameClock() read
//     drawFrame(clock.alpha());
//
// Catch-up: an accumulator of real time runs up to kMaxCatchUp game frames
// per drawn frame. When more are due the machine has fallen behind, and the
// original's own rule applies: one game frame whose step is all the real time
// accumulated, so the game slows the way the console did (Timer::Tick treats
// a step over 0.2 s as a hitch).
//
// Drawing between game frames: alpha() is the share of a game frame the clock
// has not run yet (the time since the last game frame / the cadence step).
// A drawn frame blends every drawn state from the previous game frame to the
// current one by alpha, so the picture is one game frame behind real time.
// Nothing drawn feeds back into a game frame.
//
// Mode::Original draws once per game frame, as the console did: the due
// frames are rounded to the nearest whole number instead of down (so drawn
// frames paced at the cadence, kOriginalDrawRate, run one game frame each
// despite jitter), and alpha() is always 1, the latest game frame unblended.
//
// Pause (OpenMA's: the window is in the background with [Game]
// PauseInBackground) stops the clock: no game frames run, the real time passing is
// not counted, alpha stays. The game's own pause is not this: its frames go
// on running (menus, sound), with Timer::Tick told it is paused.
//
// Lockstep, while an input recording plays back (the original's /Si switch,
// input/Recorder.h): the recording replaces FrameClock() (MA 0x0001c5f0
// FrameClock::Now), so the original ran exactly one recorded frame per
// presented picture and real time had no say in how far the game got. In
// lockstep every drawn frame runs exactly one game frame whatever real time
// passed (a slow drawn frame, a screenshot being saved, a slower backend),
// alpha is 1 and no real time accumulates; so the n-th drawn frame of a
// playback shows the same game frame on every machine and backend. Turning
// lockstep on drops the frames due; turning it off counts real time afresh.

#include <cstdint>

namespace ma::engine {

class GameClock {
public:
    enum class Mode : std::uint8_t {
        Blended,  // drawn frames at any rate, blended by alpha
        Original, // one drawn frame per game frame, no blending
    };

    // Two NTSC fields: the original's present interval 0x80000002 at
    // 60000/1001 fields a second.
    static constexpr double kFrameSeconds = 1001.0 / 30000.0;
    // The drawn frames' rate in Mode::Original.
    static constexpr double kOriginalDrawRate = 30000.0 / 1001.0;
    // The most game frames one drawn frame runs at the cadence step.
    static constexpr int kMaxCatchUp = 4;

    explicit GameClock(Mode mode = Mode::Blended) : m_mode(mode) {}

    void setMode(Mode mode) { m_mode = mode; }
    Mode mode() const { return m_mode; }

    // Lockstep (see above): on while an input recording plays back.
    void setLockstep(bool on);
    bool lockstep() const { return m_lockstep; }

    // A drawn frame begins, `realSeconds` after the previous one (negative,
    // infinite and NaN count as 0). Returns the game frames due now, which
    // pendingFrames() also counts (with any not run yet). In lockstep exactly
    // one is due, whatever `realSeconds` is.
    int advance(double realSeconds);

    // Begins the next due game frame: the virtual clock moves on by its step
    // (kFrameSeconds, or the late step) and the new reading is returned, the
    // value the ported Timer::Tick reads as the original's FrameClock() (it is
    // never 0, which Timer::Tick takes for "no earlier reading"). With no
    // frame due it runs one anyway, a whole cadence step (single-stepping).
    double beginGameFrame();
    int pendingFrames() const { return m_pending + (m_lateStep > 0.0 ? 1 : 0); }

    // The blend of the previous game frame's drawn state (0) and the current
    // one (1) to draw now.
    double alpha() const { return m_mode == Mode::Original || m_lockstep ? 1.0 : m_alpha; }

    void setPaused(bool paused) { m_paused = paused; }
    bool paused() const { return m_paused; }

    // The virtual clock: its reading after the last game frame (seconds), the
    // step that frame took, the game frames run.
    double now() const { return m_now; }
    double lastStep() const { return m_lastStep; }
    std::uint64_t gameFrames() const { return m_gameFrames; }
    // The real time not yet run as game frames (negative in Mode::Original
    // when a frame ran early).
    double accumulated() const { return m_accumulated; }

    // Blocking work inside the last game frame (a modal dialog's own frames,
    // which read the frame clock as the game frame's reading plus the real
    // time since) took the clock up to `reading`: the virtual clock goes on
    // from there, so that the timer never sees it step back.
    void resumeAt(double reading);

    // Starts again: no time accumulated, no frame due, the virtual clock at 0.
    void reset();

private:
    Mode m_mode;
    bool m_paused = false;
    bool m_lockstep = false;
    double m_accumulated = 0.0;
    int m_pending = 0;
    double m_lateStep = 0.0;
    double m_alpha = 0.0;
    double m_now = 0.0;
    double m_lastStep = 0.0;
    std::uint64_t m_gameFrames = 0;
};

} // namespace ma::engine
