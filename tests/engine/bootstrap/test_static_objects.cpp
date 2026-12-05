// Unit B01's process objects (engine/bootstrap/StaticObjects.h): constructed by
// their static initialisers in slot order, and again when those run again.
#include "engine/bootstrap/Registry.h"
#include "engine/bootstrap/StaticObjects.h"

#include <gtest/gtest.h>

#include <chrono>

using namespace ma;
using namespace ma::engine;

namespace {

Registry withB01() {
    Registry r;
    statics::addStaticInitialisers(r);
    return r;
}

} // namespace

// The slots of numerics map 9.4 that construct B01's objects.
TEST(StaticObjects, InitialisersInTheirSlots) {
    const Registry r = withB01();
    std::vector<int> slots;
    for (const StaticInitialiser& init : r.staticInitialisers()) {
        slots.push_back(init.slot);
        EXPECT_EQ(init.stub, staticInitTable()[static_cast<std::size_t>(init.slot)].stub);
    }
    EXPECT_EQ(slots,
              (std::vector<int>{9, 10, 11, 12, 13, 14, 15, 16, 17, 28, 29, 30, 31, 32, 34, 296, 297, 377}));
}

// MA 0x00234540 StaticInit_MTRandomA, MA 0x00237dc0 StaticInit_MTRandomB: both
// streams start seeded 4357, and start again when the initialisers run again
// (the original's relaunch runs the table anew).
TEST(StaticObjects, RandomStreamsSeeded4357) {
    const Registry r = withB01();
    r.runStaticInitialisers();
    MTRandom fresh;
    const std::uint32_t first = fresh.next();
    const std::uint32_t second = fresh.next();
    EXPECT_EQ(statics::randomA().seedValue(), 4357u);
    EXPECT_EQ(statics::randomB().seedValue(), 4357u);
    EXPECT_EQ(statics::randomA().next(), first);
    EXPECT_EQ(statics::randomA().next(), second);
    EXPECT_EQ(statics::randomB().next(), first); // two streams, not one
    for (int i = 0; i < 10; ++i)
        statics::randomB().next();
    r.runStaticInitialisers();
    EXPECT_EQ(statics::randomA().next(), first);
    EXPECT_EQ(statics::randomB().next(), first);
}

// MA 0x00234240 StaticInit_SecondsPerCycle: 1 / the counter's rate; the
// stopwatches (MA 0x000241c0 mgTimer::mgTimer(false)) are stopped and empty,
// and count in it.
TEST(StaticObjects, StopwatchesStoppedInSecondsPerCycle) {
    const Registry r = withB01();
    r.runStaticInitialisers();
    using Period = std::chrono::steady_clock::period;
    EXPECT_EQ(statics::secondsPerCycle(),
              1.0 / (static_cast<double>(Period::den) / static_cast<double>(Period::num)));
    EXPECT_EQ(statics::stopwatchTicks().secondsPerTick, statics::secondsPerCycle());
    for (Stopwatch* s : {&statics::loadLevelStopwatches()[0], &statics::loadLevelStopwatches()[6],
                         &statics::soundStopwatches()[0], &statics::soundStopwatches()[4],
                         &statics::aiUpdateStopwatch(), &statics::corporalExecuteStopwatch()}) {
        EXPECT_FALSE(s->isRunning());
        EXPECT_EQ(s->laps(), 0u);
        EXPECT_EQ(s->totalSeconds(), 0.0);
    }
    Stopwatch& s = statics::aiUpdateStopwatch();
    s.start(true);
    s.stop();
    EXPECT_EQ(s.laps(), 1u);
    EXPECT_GE(s.lastSeconds(), 0.0);
    r.runStaticInitialisers();
    EXPECT_EQ(statics::aiUpdateStopwatch().laps(), 0u);
}

// MA 0x00234210 StaticInit_ProfileStartTsc: the counter's reading when the
// initialiser runs.
TEST(StaticObjects, ProfileStartIsTheCounterAtInitialisation) {
    const Registry r = withB01();
    const auto before = std::chrono::steady_clock::now().time_since_epoch().count();
    r.runStaticInitialisers();
    const auto after = std::chrono::steady_clock::now().time_since_epoch().count();
    EXPECT_GE(statics::profileStartTicks(), before);
    EXPECT_LE(statics::profileStartTicks(), after);
}
