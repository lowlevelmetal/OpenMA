// The static initialisers of unit B01, in slot order. Those that construct an
// object of their own are ported here; the others construct an object that
// belongs to a class or subsystem another unit or module ports, where it is an
// ordinary C++ object (a member or static of its owner, constructed empty),
// so they need no code here: each has its line below saying whose it is.
// local/re/port/units/B01.tsv lists them; the parity record is
// docs/parity/B01-bootstrap.md.
#include "engine/bootstrap/StaticObjects.h"

#include "engine/bootstrap/Registry.h"

#include <chrono>

namespace ma::engine::statics {
namespace {

using Clock = std::chrono::steady_clock;

std::int64_t counterNow() {
    return static_cast<std::int64_t>(Clock::now().time_since_epoch().count());
}

// What MA 0x0002cff0 Cpu::MeasureCyclesPerSecond measures, for OpenMA's counter.
double countsPerSecond() {
    return static_cast<double>(Clock::period::den) / static_cast<double>(Clock::period::num);
}

// What the static initialisers construct. A default-constructed State is what
// they leave (the clock readings taken when it is made), so an object used
// before game::registerAll runs is already as the original's would be.
struct State {
    std::int64_t profileStart = counterNow();
    double secondsPerCycle = 1.0 / countsPerSecond();
    std::array<Stopwatch, 7> loadLevel;
    std::array<Stopwatch, 5> sound;
    MTRandom randomA;
    Stopwatch aiUpdate;
    Stopwatch corporalExecute;
    MTRandom randomB;

    State() {
        // The stopwatches count in the seconds per cycle measured before them.
        for (Stopwatch& s : loadLevel)
            s = Stopwatch(false, ticks());
        for (Stopwatch& s : sound)
            s = Stopwatch(false, ticks());
        aiUpdate = Stopwatch(false, ticks());
        corporalExecute = Stopwatch(false, ticks());
    }
    Stopwatch::TickSource ticks() const { return {&counterNow, secondsPerCycle}; }
};

State& state() {
    static State s;
    return s;
}

// MA 0x002341b0 StaticInit_Object_352468 (slot 5): an empty std::list at
//   0x352468, App::LoadLevel's (through 0x00013c20): G01's.
// MA 0x002341f0 StaticInit_Crc32TableA (slot 8): the CRC-32 table 0x355770,
//   Crc32Table::Init(0xEDB88320) (0x0001c2d0): every user (the file layer,
//   the sound, scene and Moe code, the game) hashes with core's constant
//   table (core/Crc32.cpp), the same 256 entries.

// MA 0x00234210 StaticInit_ProfileStartTsc (slot 9): the time-stamp counter
// stored twice (0x33d8e0, 0x33d900) for the exit-time profiling report; its
// atexit routine 0x00237e40 never runs in retail (main relaunches the
// executable). OpenMA reads the stopwatches' counter, the steady clock.
void initProfileStart() {
    state().profileStart = counterNow();
}

// MA 0x00234240 StaticInit_SecondsPerCycle (slot 10): 1.0 (the double at
// 0x2e9558) divided by Cpu::MeasureCyclesPerSecond (0x0002cff0, which times
// the CPU's counter against QueryPerformanceCounter: about 733 MHz on a
// retail Xbox), stored as a double. OpenMA's counter is the steady clock,
// whose rate is known, so nothing is measured: 1.0 / ticks per second.
void initSecondsPerCycle() {
    state().secondsPerCycle = 1.0 / countsPerSecond();
}

// MA 0x00234260, 0x00234280, 0x002342a0, 0x002342c0, 0x002342e0, 0x00234300,
// 0x00234320 StaticInit_Stopwatch_3663a8 .. _3664c8 (slots 11-17):
// mgTimer::mgTimer(false) (0x000241c0) on the seven timers App::LoadLevel
// resets.
void initLoadLevelStopwatch(int i) {
    State& s = state();
    s.loadLevel[static_cast<std::size_t>(i)] = Stopwatch(false, s.ticks());
}

// MA 0x00234340 StaticInit_Object_3664f8 (slot 18): the content cache's map
//   (a 100-bucket hash_map, 0x00026610) that ContentCache::Clear and Add
//   (0x00025d30, 0x00025e20) use: the vfs module's, not ported yet
//   (docs/parity/files.md, Missing).
// MA 0x00234360 StaticInit_Object_366d34 (slot 19): an empty std::map
//   (_Rb_tree header), App::PreloadAllowableMechs's (through 0x00027510): G01's.
// MA 0x00234380 StaticInit_Object_366eec (slot 20): an empty deque (0x00028e60),
//   the directories Path::PopDir (0x00028e00) restores: the vfs module's
//   CurrentDirectory.
// MA 0x002343a0 StaticInit_Object_366f7c (slot 21): an empty std::list, the
//   FileCopy thread's queue (0x00029570-0x00029760).
// MA 0x002343c0, 0x002343e0, 0x00234400 StaticInit_Stopwatch_366f80, _366fb0,
//   _366fe0 (slots 22-24): mgTimer::mgTimer(false) on FileCopy's timers.
// MA 0x00234420 StaticInit_Crc32TableB (slot 25): the CRC-32 table 0x367010
//   (Crc32Table::CrcTable 0x0001c3c0, the same polynomial) of
//   FileCopy::DecompressAndWrite.
//   The FileCopy thread, which copied the packed archives to the cache drive,
//   is replaced: OpenMA reads them in place (docs/parity/files.md); the
//   packed blocks' checksums use core's table.

// MA 0x00234480, 0x002344a0, 0x002344c0, 0x002344e0, 0x00234500
// StaticInit_Stopwatch_367510 .. _3675d8 (slots 28-32): mgTimer::mgTimer(false)
// on the sound statistics' five timers (SoundMgr::Update's and four of
// SoundVoice's, reset by SoundMgr::EndFrameStats).
void initSoundStopwatch(int i) {
    State& s = state();
    s.sound[static_cast<std::size_t>(i)] = Stopwatch(false, s.ticks());
}

// MA 0x00234540 StaticInit_MTRandomA (slot 34): MTRandom::MTRandom
// (0x001f71c0, seed 4357) on 0x3679c8.
void initRandomA() {
    state().randomA = MTRandom();
}

// MA 0x00235020 StaticInit_Object_3845e0 (slot 122): an empty vector (0x000fd5b0),
//   MAComponentCycleMechs::Initialize's: G35's.
// MA 0x00235120 StaticInit_Object_384930 (slot 130): an empty vector,
//   MAComponentRadar::RefreshBlips's: G37's.
// MA 0x00235200 StaticInit_Object_387af0 (slot 137): an empty std::string,
//   Game::RestartLevel's and Game::RequestLevelChange's: G02's.
// MA 0x00235220 StaticInit_Object_387bfc (slot 138): an empty vector nothing but
//   its destructor refers to: nothing to port.
// MA 0x00235280 StaticInit_Object_387c20 (slot 141): a vector of 512 zero dwords
//   (0x000cd220), 0x000ce1a0's and 0x000ce220's: G02's.
// MA 0x002352c0 StaticInit_Object_387c40 (slot 143): an empty vector, the
//   power-ups' list (0x000cf000-0x000cfd10): G21's.
// MA 0x002352e0 StaticInit_Object_387c4c (slot 144): an empty deque (0x000cfc10),
//   MAPowerUp::EnforceActiveLimit's: G21's.
// MA 0x00235320 StaticInit_Object_387cf4 (slot 146): an empty vector, the
//   players' list (MAPlayer, 0x000d2700-0x000d3f60), read across the game
//   (the stats, the cameras, the HUD, the menus, d1Net): G03's.
// MA 0x002353e0 StaticInit_Object_387e0c (slot 152): an empty vector,
//   Game::RefreshTrackedNodeFlags's: G02's.
// MA 0x00235470 StaticInit_Object_388ab0 (slot 156): an empty vector,
//   0x000fd800's and 0x000fda40's: G27's.
// MA 0x00236190 StaticInit_Object_389168 (slot 261): an empty vector,
//   MAActionSound::StopInterruptibleSounds's: G29's.
// MA 0x002363b0 StaticInit_Object_389238 (slot 278): an empty vector,
//   MAObjectiveType's (0x00177d00, Deactivate): G27's.
// MA 0x002363d0 StaticInit_Object_38924c (slot 279): an empty vector,
//   MAResourceUpdate::Deactivate's and 0x000e7930's: G27's.
// MA 0x00236430 StaticInit_Object_389270 (slot 282): an empty vector, the spawn
//   points (MALevelStart::OnRemove, Game::GetSpawnPoint, ComputeRespawnPoint,
//   PickTeamSpawnPoint, 0x001b28b0): G27's.
// MA 0x00236490 StaticInit_Object_389290 (slot 285): an empty deque,
//   MACorporalDestroyed::EnforceWreckLimit's: G21's.

// MA 0x002365f0 StaticInit_Stopwatch_3893a0 (slot 296: MAAIBrain::Update's
// timer) and MA 0x00236610 StaticInit_Stopwatch_3893d0 (slot 297:
// MACorporal::Execute's): mgTimer::mgTimer(false).
void initAiUpdateStopwatch() {
    State& s = state();
    s.aiUpdate = Stopwatch(false, s.ticks());
}
void initCorporalExecuteStopwatch() {
    State& s = state();
    s.corporalExecute = Stopwatch(false, s.ticks());
}

// MA 0x00236650 StaticInit_Object_389494 (slot 299): an empty vector,
//   BuildingHoleCutter::Cut's and End's: G20's.
// MA 0x00236da0 StaticInit_Object_238320 (slot 319) and MA 0x00237630
//   StaticInit_Object_2383e0 (slot 342): register a destructor (0x00238320,
//   0x002383e0) of a static with a trivial constructor, and nothing else;
//   destructors registered with atexit never run in retail.
// MA 0x00237760 StaticInit_Object_34ea10 (slot 349): stores one message-map
//   entry {0x001c9d00, 0} at 0x34ea10, the lobby's (0x001c8b80): a constant
//   table of N03's.
// MA 0x00237960 StaticInit_Object_34ea78 (slot 360): stores the four entries
//   of the message map at 0x34ea78 that 0x001cc2b0 dispatches through: Xbox
//   Live code, not ported.
// MA 0x00237ce0 StaticInit_Crc32TableC (slot 370): the CRC-32 table 0x4f8008
//   (Crc32Table::CrcTable) of IniFile::HashKey (0x001fe330): the fmt module
//   hashes with core's table.
// MA 0x00237da0 StaticInit_Object_5254b8 (slot 376): an empty vector,
//   MoePathGraph::FindNearestNode's (0x0021a170, 0x0021a2e0): E17's.

// MA 0x00237dc0 StaticInit_MTRandomB (slot 377): MTRandom::MTRandom (seed
// 4357) on 0x5254c8.
void initRandomB() {
    state().randomB = MTRandom();
}

// MA 0x00237de0 StaticInit_Object_525eb0 (slot 378): copies one byte of an
//   uninitialised local into 0x525eb0, an empty object of the statically
//   linked voice library (XVoice) that holds no state: nothing to port.

} // namespace

std::int64_t profileStartTicks() {
    return state().profileStart;
}
double secondsPerCycle() {
    return state().secondsPerCycle;
}
Stopwatch::TickSource stopwatchTicks() {
    return state().ticks();
}
std::array<Stopwatch, 7>& loadLevelStopwatches() {
    return state().loadLevel;
}
std::array<Stopwatch, 5>& soundStopwatches() {
    return state().sound;
}
Stopwatch& aiUpdateStopwatch() {
    return state().aiUpdate;
}
Stopwatch& corporalExecuteStopwatch() {
    return state().corporalExecute;
}
MTRandom& randomA() {
    return state().randomA;
}
MTRandom& randomB() {
    return state().randomB;
}

void addStaticInitialisers(Registry& registry) {
    registry.addStaticInitialiser(9, 0x00234210, "profiling start counter", &initProfileStart);
    registry.addStaticInitialiser(10, 0x00234240, "seconds per cycle", &initSecondsPerCycle);
    registry.addStaticInitialiser(11, 0x00234260, "App::LoadLevel timer 0",
                                  [] { initLoadLevelStopwatch(0); });
    registry.addStaticInitialiser(12, 0x00234280, "App::LoadLevel timer 1",
                                  [] { initLoadLevelStopwatch(1); });
    registry.addStaticInitialiser(13, 0x002342a0, "App::LoadLevel timer 2",
                                  [] { initLoadLevelStopwatch(2); });
    registry.addStaticInitialiser(14, 0x002342c0, "App::LoadLevel timer 3",
                                  [] { initLoadLevelStopwatch(3); });
    registry.addStaticInitialiser(15, 0x002342e0, "App::LoadLevel timer 4",
                                  [] { initLoadLevelStopwatch(4); });
    registry.addStaticInitialiser(16, 0x00234300, "App::LoadLevel timer 5",
                                  [] { initLoadLevelStopwatch(5); });
    registry.addStaticInitialiser(17, 0x00234320, "App::LoadLevel timer 6",
                                  [] { initLoadLevelStopwatch(6); });
    registry.addStaticInitialiser(28, 0x00234480, "sound timer 0", [] { initSoundStopwatch(0); });
    registry.addStaticInitialiser(29, 0x002344a0, "sound timer 1", [] { initSoundStopwatch(1); });
    registry.addStaticInitialiser(30, 0x002344c0, "sound timer 2", [] { initSoundStopwatch(2); });
    registry.addStaticInitialiser(31, 0x002344e0, "sound timer 3", [] { initSoundStopwatch(3); });
    registry.addStaticInitialiser(32, 0x00234500, "sound timer 4", [] { initSoundStopwatch(4); });
    registry.addStaticInitialiser(34, 0x00234540, "MT19937 A", &initRandomA);
    registry.addStaticInitialiser(296, 0x002365f0, "AI update timer", &initAiUpdateStopwatch);
    registry.addStaticInitialiser(297, 0x00236610, "corporal execute timer", &initCorporalExecuteStopwatch);
    registry.addStaticInitialiser(377, 0x00237dc0, "MT19937 B", &initRandomB);
}

} // namespace ma::engine::statics
