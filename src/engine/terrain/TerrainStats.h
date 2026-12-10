#pragma once

// The terrain's profiling counters (0x70 bytes, constructor MA 0x00067f50,
// Terrain +0x8f4; local/re/maps/world.md 2.1): how many cells were drawn,
// how many cell meshes were made and released, and the processor cycles the
// draw, the mesh making and the releasing took, timed by a stack of start
// counts. Terrain::Render reports them every 128 frames through the debug
// output, which the retail build compiles to nothing (MA 0x00011690): no
// reader sees them. Nothing in them feeds the game.
//
// OpenMA: the original reads the processor's time stamp counter (RDTSC) and
// measures its rate once (Cpu::MeasureCyclesPerSecond, MA 0x0002cff0); the
// port counts nanoseconds of a steady clock at a rate of 1e9.

#include <cstdint>
#include <vector>

namespace ma::engine {

class TerrainStats {
public:
    // MA 0x00067f50 (unnamed): the timer stack empty (its STLport deque, MA
    // 0x00067d30), the counters zero, the cycle rate measured (and kept in
    // the global MA 0x003684d0 too).
    TerrainStats();

    // MA 0x00067c80 (unnamed): the per-frame counters (+0x04 to +0x34) zero;
    // the frame count, the last frame's cycles and the rate stay.
    void resetFrame();
    // MA 0x00067ef0 (unnamed): the current count pushed on the timer stack.
    void startTimer();
    // MA 0x00067e40 (unnamed): the cycles since the top start, popped.
    std::int64_t stopTimer();

    // OpenMA: the counter the timers read (nanoseconds of a steady clock).
    static std::int64_t now();
    // MA 0x003684d0: the rate the last constructor measured.
    static double measuredCyclesPerSecond();

    std::int32_t frames = 0;              // +0x00
    std::int32_t cellsDrawn = 0;          // +0x04
    std::int32_t meshesMade = 0;          // +0x08
    std::int32_t meshesReleased = 0;      // +0x0c
    std::int32_t unlitFills = 0;          // +0x10
    std::int32_t poolSize = 0;            // +0x14
    std::int64_t renderCycles = 0;        // +0x18
    std::int64_t makeCycles = 0;          // +0x20
    std::int64_t releaseCycles = 0;       // +0x28
    std::int64_t unlitFillCycles = 0;     // +0x30
    std::int64_t lastFrameCycles = 0;     // +0x38
    double cyclesPerSecond = 0.0;         // +0x40
    std::vector<std::int64_t> timerStack; // +0x48 (an STLport deque in the original)
};

} // namespace ma::engine
