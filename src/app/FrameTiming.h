// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

// OpenMA debugging aid (not in MA): CPU time per frame stage, averaged and
// logged once a second while OPENMA_DEBUG_TIMING is set. A stage is timed
// by a timing::Scope; stages may nest (the log lists them in the order
// they were first seen, each total including the stages inside it).
//
// OPENMA_DEBUG_HITCHES (=1, or "=<ms>" from 2 up for a fixed bound) logs every frame that takes
// much longer than usual (over twice the running typical frame and 4 ms
// more, or over the given ms): its time, the typical one, its stages over
// 0.5 ms and the events noted in it (timing::note: textures loaded,
// pipelines made, ...), and a summary every 10 seconds. Without a fixed
// bound, after 30 such frames in a row the shortest of them becomes the
// typical frame (a lasting slowdown, not a hitch).

#include <chrono>
#include <cstdint>
#include <optional>
#include <string_view>

namespace ma::input {
class InputRecorder;
}

namespace ma::app::timing {

// OpenMA debugging aid (not in MA, docs/framerate.md): a synthetic display
// schedule, the real time each frame tells the game instead of the clock's
// (OPENMA_DEBUG_DISPLAY_RATE). "<hz>" is a fixed rate (30, 60, 144, 240 ...;
// 29.97 is the console's); "unlimited" an irregular one, the same in every
// run: 2-10 ms frames with a 45 ms frame every 61st and a 90 ms one every
// 211th (both under the GameClock's catch-up limit), as an uncapped frame
// rate with hitches would give. The game frames then follow the same
// schedule whatever the machine does, so runs at different display rates
// can be compared frame for frame.
class DisplaySchedule {
public:
    // Parses the variable's value; nothing for an empty or bad one.
    static std::optional<DisplaySchedule> parse(std::string_view text);
    // The schedule OPENMA_DEBUG_DISPLAY_RATE gives, if it is set.
    static std::optional<DisplaySchedule>& fromEnvironment();

    // The next frame's length (seconds).
    double next();
    // 0 for the irregular schedule.
    double rate() const { return m_rate; }

private:
    double m_rate = 0.0;
    std::uint32_t m_state = 0x2545f491u;
    std::uint64_t m_frame = 0;
};

// OpenMA debugging aid (not in MA): whether the game screen's GameClock runs
// in lockstep, one game frame per drawn frame (docs/architecture.md, "Frame
// rate"). It does while an input recording plays back
// (OPENMA_DEBUG_INPUT_PLAYBACK, the original's /Si), from the first drawn
// frame on: the recorder has read its file (playbackActive) before the
// first FrameClock::Now decides the mode, so the n-th drawn frame runs the
// n-th game frame however long the machine takes to start, at every frame
// cap. Not under a synthetic display schedule (OPENMA_DEBUG_DISPLAY_RATE,
// `scheduled`): its frame times are the same in every run, so the game
// frames come at the same drawn frames all the same, and the frame-rate
// harness plays a recording back to blend the drawn frames between its game
// frames at the schedule's rate.
bool playbackLockstep(const input::InputRecorder& recorder, bool scheduled);

// Whether OPENMA_DEBUG_TIMING or OPENMA_DEBUG_HITCHES is set (read once).
bool enabled();
// Adds `ms` to the stage's total this second (and this frame).
void add(std::string_view stage, double ms);
// Notes something that happened this frame, for the hitch log ("pipeline
// 1.2 ms"). Repeated notes of one kind are counted: the kind is
// the text up to its first space.
void note(std::string_view what);
// Ends a frame; once a second logs each stage's mean per frame.
void endFrame();

class Scope {
public:
    explicit Scope(std::string_view stage) : m_stage(stage) {
        if (enabled())
            m_start = std::chrono::steady_clock::now();
    }
    ~Scope() {
        if (enabled())
            add(m_stage, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - m_start).count());
    }
    Scope(const Scope&) = delete;
    Scope& operator=(const Scope&) = delete;

private:
    std::string_view m_stage;
    std::chrono::steady_clock::time_point m_start{};
};

} // namespace ma::app::timing
