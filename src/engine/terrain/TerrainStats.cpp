#include "engine/terrain/TerrainStats.h"

#include <chrono>

namespace ma::engine {

namespace {

// MA 0x003684d0: the measured cycle rate, kept by the constructor. Nothing
// in the game reads it.
double g_cyclesPerSecond = 0.0;

} // namespace

// MA 0x00067f50 (unnamed)
TerrainStats::TerrainStats() {
    // OpenMA: Cpu::MeasureCyclesPerSecond (MA 0x0002cff0) times the time
    // stamp counter against the clock; the port's counter is the steady
    // clock's nanoseconds.
    cyclesPerSecond = 1e9;
    g_cyclesPerSecond = cyclesPerSecond;
}

// MA 0x00067c80 (unnamed)
void TerrainStats::resetFrame() {
    meshesReleased = 0;
    meshesMade = 0;
    cellsDrawn = 0;
    unlitFills = 0;
    poolSize = 0;
    releaseCycles = 0;
    makeCycles = 0;
    renderCycles = 0;
    unlitFillCycles = 0;
}

// MA 0x00067ef0 (unnamed)
void TerrainStats::startTimer() {
    timerStack.push_back(now());
}

// MA 0x00067e40 (unnamed)
std::int64_t TerrainStats::stopTimer() {
    // OpenMA: the original reads the slot below its deque's end even when the
    // stack is empty; the port times from the current count then.
    if (timerStack.empty())
        return 0;
    const std::int64_t start = timerStack.back();
    timerStack.pop_back();
    return now() - start;
}

double TerrainStats::measuredCyclesPerSecond() {
    return g_cyclesPerSecond;
}

std::int64_t TerrainStats::now() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}

} // namespace ma::engine
