#pragma once

// The process-lifetime objects of the original's static initialisers that no
// class owns (unit B01; numerics map sections 9.2 and 10.5, boot map 2.4 and
// 6.1): the boot-time clock readings, the profiling stopwatches, and the two
// MT19937 streams seeded at boot.
//
// Each is constructed by its slot's static initialiser (StaticObjects.cpp,
// added to the registry by registerB01), so game::registerAll makes them in
// slot order and makes them again when it runs again (the original relaunches
// its executable instead of returning from main, which runs the table anew).
// Used before that, an object is as its static initialiser leaves it.

#include "core/Random.h"
#include "core/Timer.h"

#include <array>
#include <cstdint>

namespace ma::engine {

class Registry;

namespace statics {

// MA 0x00234210 StaticInit_ProfileStartTsc (slot 9, 0x33d8e0 and 0x33d900):
// the time-stamp counter's reading at static construction. Read only by the
// exit-time profiling report, which never runs in retail.
std::int64_t profileStartTicks();

// MA 0x00234240 StaticInit_SecondsPerCycle (slot 10, 0x365388): seconds per
// tick of the stopwatches' counter, 1.0 / ticks per second. The stopwatches
// below count in it.
double secondsPerCycle();
// The stopwatches' tick source: the counter, and secondsPerCycle().
Stopwatch::TickSource stopwatchTicks();

// The stopwatches (MA 0x000241c0 mgTimer::mgTimer(false): stopped, zero),
// by their users:
// slots 11-17, 0x3663a8 + 0x30 * i: App::LoadLevel's phase timers (G01).
std::array<Stopwatch, 7>& loadLevelStopwatches();
// slots 28-32, 0x367510, 0x367548, 0x367578, 0x3675a8, 0x3675d8: the sound
// statistics (SoundMgr::EndFrameStats; SoundVoice::BindResource, Release,
// SetPosition, SetVelocity time one each) (E02).
std::array<Stopwatch, 5>& soundStopwatches();
// slot 296, 0x3893a0: reset by MAGameState::BeginFrame (G02), runs around
// MAAIBrain::FireAtTarget (G11).
Stopwatch& aiFireStopwatch();
// slot 297, 0x3893d0: reset by MAGameState::BeginFrame (G02), runs around
// MACorporal::Execute (G04).
Stopwatch& corporalExecuteStopwatch();

// The MT19937 streams constructed at boot (MA 0x001f71c0 MTRandom::MTRandom,
// seed 4357) and never reseeded:
// slot 34, 0x3679c8: used by the material code (E05: 0x00042bc0, 0x00043050).
MTRandom& randomA();
// slot 377, 0x5254c8: the AI's and the weapons' aim (G11 MAAIBrain, G12 and
// G42 attack states, G43 MAWpnGrp::ApplyInaccuracy).
MTRandom& randomB();

// Adds the static initialisers of these objects to the registry, each in its
// slot (registerB01 calls it).
void addStaticInitialisers(Registry& registry);

} // namespace statics
} // namespace ma::engine
