# Parity record: B01 (bootstrap: modules, registration, static initialisers, game clock)

## Scope

Unit B01 of the port plan: the scaffolding of the modules that hold the
original's own code (`engine`, `nal`, `game`), the explicit form of the
original's C++ static initialisation (the 379-slot table at 0x33c850 that
`_cinit` 0x0001b6be runs before `main`: 246 class registrations, 42 network
message types, the process-lifetime objects), unit B01's own static
initialisers (51 stubs at 0x002341b0-0x00237de0 that construct objects no
class owns), the `MA_PENDING` stubs for calls into code not ported yet, and
OpenMA's game clock (game frames on the original's cadence, drawing at any
rate).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/bootstrap/StaticInitTable.h/.cpp` (generated) | 56 / 401 | F | the initialiser table 0x33c850-0x33ce3c: every slot's stub and kind; for the class registrations the class, its parent, the descriptor (RuntimeClass) or class info (MoeClassInfo) and the id global |
| `src/engine/bootstrap/Registry.h/.cpp` | 123 / 141 | M | the class registrations in slot order (0x0001d670, 0x0006d060 as the stubs call them), the class lists' order, the static initialisers in slot order (`_cinit`); factories and checks (O) |
| `src/engine/bootstrap/StaticObjects.h/.cpp` | 76 / 257 | P | B01's 51 stubs: the clock readings, the stopwatches and MT19937 streams it constructs, and where the others' objects live |
| `src/engine/bootstrap/RegisterB01.cpp`, `B01.regunit` | 13 / 1 | O | B01's registration function |
| `src/game/bootstrap/RegisterAll.h/.cpp` | 25 / 11 | P | `_cinit`: reset, every unit's registration, the static initialisers |
| `src/engine/core/GameClock.h/.cpp` | 133 / 79 | O | game frames on the NTSC cadence, catch-up, the late rule, alpha, the Original mode, pause, lockstep |
| `src/core/Pending.h/.cpp` | 42 / 45 | O | `MA_PENDING` |
| `cmake/PortModules.cmake`, `src/{engine,nal,game}/CMakeLists.txt` | 119 | O | globbed module sources, the `.regunit` generator |
| `tools/re/gen_static_init_table.py` | 146 | O | generates `StaticInitTable.cpp` from `local/re/maps/numerics.md` 9.4, checked against `src/moe/ClassTables.cpp` |
| `tests/engine/bootstrap/*`, `tests/engine/core/test_game_clock.cpp`, `tests/game/bootstrap/*`, `tests/core/test_pending.cpp`, `tests/cmake/*` | 1112 | O | unit tests; `test_retail_static_init.cpp` is gated on `OPENMA_GAME_DATA`; `cmake.RegunitGlob` configures and builds a small project twice |

Original address ranges (B01's functions): 0x2341b0-0x2341ce,
0x2341f0-0x234436, 0x234480-0x234518, 0x234540-0x234556, 0x235020-0x23503e,
0x235120-0x23513e, 0x235200-0x23523e, 0x235280-0x23529b, 0x2352c0-0x2352fe,
0x235320-0x23533e, 0x2353e0-0x2353fe, 0x235470-0x23548e, 0x236190-0x2361ae,
0x2363b0-0x2363ee, 0x236430-0x23644e, 0x236490-0x2364ae, 0x2365f0-0x236628,
0x236650-0x23666e, 0x236da0-0x236dac, 0x237630-0x23763c, 0x237760-0x237773,
0x237960-0x2379a3, 0x237ce0-0x237cf6, 0x237da0-0x237dec. No classes.

The retail test `RetailStaticInit` reads the user's executable and checks
all 379 slot entries against the table, and for each of the 246 class
registrations that its stub pushes the descriptor (or class info) and the
id global the table names and calls the registrar, and that the descriptor
holds the class's name, its parent's name and the factory address of the
moe class table. `RetailStaticInit.B01ObjectsMatch` checks each of the 18
initialisers `registerB01` adds against its stub: the timer or stream it
passes to `mgTimer::mgTimer(false)` or `MTRandom::MTRandom`, slot 10's
`1.0 / Cpu::MeasureCyclesPerSecond()` stored at 0x365388, slot 9's counter
stored at 0x33d8e0 and 0x33d900. No byte of the executable is kept.

Review (B01 reviewer): the 51 stubs were read with REA (assembly for every
stub that constructs one of B01's objects or stores data, pseudocode for the
others) and every claim about their objects' users checked with
cross-references; the users of the AI stopwatch (0x3893a0), the load-level
stopwatches and the sound stopwatches were corrected, and the stopwatch at
0x3893a0 is `aiUpdateStopwatch` (it times MAAIBrain::Update, not the weapon
fire, which it excludes).

x87: none of B01's functions is on the x87 review list. The one float
operation, `StaticInit_SecondsPerCycle`, divides the double 1.0 (0x2e9558)
by the measured rate with `FDIVR m64` and stores with `FSTP m64`: a double
division stored as a double, which the port does in `double`.

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `engine::staticInitTable` | the table 0x33c850-0x33ce3c, `0x0001b6be _cinit` | verified | 379 slots in order, slot 0 null; checked against the executable (retail test) |
| `engine::Registry::reset` (the class registrations) | the 101 RuntimeClass stubs, which pass the id global and the descriptor to `0x0001d670 RuntimeClass::Register`, and the 145 MoeClassInfo stubs, which pass the class info to `0x0006d060 EntityType::RegisterThunk` and copy its id to the id global, 0x00234130-0x00237d80 | verified | in slot order; ids, parent ids and sizes from the moe class table (foundation `moe`, which ports the registrars' hashing). The registries themselves (hash maps 0x1d570 / 0x36863c) are the foundation's lookups |
| `engine::Registry::classes`, `newestFirst`, `find` | the list heads 0x356640 (RuntimeClass) and 0x368620 (MoeClassInfo), walked by `0x00069440 GoGuiDispatch::EnumDispatchClasses` | verified | each registration pushes at the front: a walk sees the last registered first (slots 290-295 before 167) |
| `engine::classId` | `0x0001d110 HashName`, `0x0006f450 MoeHash::HashName` | verified | `crc32::hashName(name, false)`: 0 for "" (MoeHash's 0xFFFFFFFF for "" is the parent id of MoeEntity only, kept in the moe table) |
| `engine::Registry::setFactory`, `moeFactory`, `runtimeFactory` | the descriptors' create fields (RuntimeClass +0x08, MoeClassInfo +0x20) | openma | the units attach their classes' factories; null until a class is ported; a second, different factory for a class is refused |
| `engine::Registry::addStaticInitialiser` | | openma | a unit adds its objects' initialisers in their slots; the slot must be a constructor, data or atexit slot and the stub the table's |
| `engine::Registry::runStaticInitialisers` | `0x0001b6be _cinit` | verified | slot order; again on a relaunch (the original relaunches the executable) |
| `game::registerAll` | `0x0001b6be _cinit` | verified | classes, then the units' registrations, then the initialisers in slot order. The original interleaves class registrations and constructors in slot order; no constructor reads the registries, so the order of the two kinds does not matter |
| `game::registerUnits` (generated) | | openma | calls every unit's registration function named by the `.regunit` files, in unit id order |
| `statics::initProfileStart`, `profileStartTicks` | `0x00234210 StaticInit_ProfileStartTsc` | deviation | the steady clock's counter instead of RDTSC, stored once (the original stores it at 0x33d8e0 and 0x33d900). Only the exit-time report (0x00237e40, registered with atexit) reads it, and it never runs in retail |
| `statics::initSecondsPerCycle`, `secondsPerCycle` | `0x00234240 StaticInit_SecondsPerCycle` | deviation | 1.0 / the counter's rate, as the original; the rate is the steady clock's known one instead of `0x0002cff0 Cpu::MeasureCyclesPerSecond` (which times RDTSC against QueryPerformanceCounter, about 733 MHz on a retail Xbox). The stopwatches below count in it, as mgTimer reads 0x365388 |
| `statics::initLoadLevelStopwatch`, `loadLevelStopwatches` | `0x00234260`, `0x00234280`, `0x002342a0`, `0x002342c0`, `0x002342e0`, `0x00234300`, `0x00234320` StaticInit_Stopwatch_3663a8 .. _3664c8 | verified | `mgTimer::mgTimer(false)` (core `Stopwatch`, 0x000241c0 read: clears +0x08..+0x20 and the running flag, the lap mark only when started): stopped and zero. App::LoadLevel (0x00015190, G01) resets all seven and nothing starts them; its own reads are of a local timer and discarded |
| `statics::initSoundStopwatch`, `soundStopwatches` | `0x00234480`, `0x002344a0`, `0x002344c0`, `0x002344e0`, `0x00234500` StaticInit_Stopwatch_367510 .. _3675d8 | verified | the sound statistics' timers (E02): SoundMgr::Update (0x0002e2e0) times the first, SoundVoice::BindResource, Release, SetPosition and SetVelocity one each of the others, SoundMgr::EndFrameStats (0x0002d880) resets all five |
| `statics::initRandomA`, `randomA` | `0x00234540 StaticInit_MTRandomA` | verified | `MTRandom::MTRandom` (core, seed 4357) on 0x3679c8; used by the material code (E05 0x00042bc0, 0x00043050) |
| `statics::initAiUpdateStopwatch`, `aiUpdateStopwatch` | `0x002365f0 StaticInit_Stopwatch_3893a0` | verified | times MAAIBrain::Update (0x0018bc90, G11), stopped while MAAIBrain::FireAtTarget (0x0018b610) and 0x0018b7f0 fire a weapon; reset by MAGameState::MAGameState and BeginFrame (G02) |
| `statics::initCorporalExecuteStopwatch`, `corporalExecuteStopwatch` | `0x00236610 StaticInit_Stopwatch_3893d0` | verified | times MACorporal::Execute (0x000ea2c0, G04); reset by MAGameState::BeginFrame (G02). Like every stopwatch here it only profiles: the original starts, stops and resets them and never reads one back (every reference checked), so no game logic depends on the wall clock through them |
| `statics::initRandomB`, `randomB` | `0x00237dc0 StaticInit_MTRandomB` | verified | seed 4357 on 0x5254c8; the AI's and the weapons' aim (G11, G12, G42, G43 MAWpnGrp::FindClearDirection, MA 0x00115ac0, named ApplyInaccuracy before) |
| `statics::addStaticInitialisers`, `engine::registerB01` | | openma | B01's initialisers in slots 9, 10, 11-17, 28-32, 34, 296, 297, 377 |
| `engine::GameClock` | | openma | OpenMA's frame-rate split (architecture.md, "Frame rate"): the virtual clock that feeds `Timer::tick` (core, 0x0001f280) in game frames 1001/30000 s apart, at most four per drawn frame, one with all the real time when further behind; `alpha` for the drawing; Original mode (frames rounded, alpha 1); pause; lockstep while an input recording plays back (one game frame per drawn frame whatever real time passed, alpha 1, nothing accumulated: the original ran one recorded frame per presented picture, so a playback reaches the same game frame at the same drawn frame on every machine and backend; the game screen leaves it off under `OPENMA_DEBUG_DISPLAY_RATE`'s synthetic schedule, which is as repeatable); `resumeAt` after blocking work in a game frame (docs/framerate.md) |
| `pending::report`, `MA_PENDING` | | openma | one warning per call site of a stub for a function not ported yet |

## B01's static initialisers whose objects are ported by their owners

These stubs construct an object that belongs to a class or subsystem another
unit or module ports. There it is an ordinary C++ object (a member or static
of its owner, constructed empty), so B01 has no code for them; each is cited
at its slot in `StaticObjects.cpp`. Their destructors (registered with
atexit, 0x00237df0-0x00238450) never run in retail.

| MA | Object | Owner | Notes |
| --- | --- | --- | --- |
| `0x002341b0 StaticInit_Object_352468` | empty std::list 0x352468 | G01 (App::LoadLevel through 0x00013c20) | |
| `0x002341f0 StaticInit_Crc32TableA` | CRC-32 table 0x355770 (`Crc32Table::Init(0xEDB88320)` 0x0001c2d0) | core (`crc32`, a constant table) | the same 256 entries for every user: the file layer, sound, scene, Moe and game code |
| `0x00234340 StaticInit_Object_3664f8` | the content cache's map (100-bucket hash_map, 0x00026610) | vfs, not ported (files.md Missing: the content cache) | ContentCache::Clear and Add (0x00025d30, 0x00025e20) |
| `0x00234360 StaticInit_Object_366d34` | empty std::map | G01 (App::PreloadAllowableMechs through 0x00027510) | |
| `0x00234380 StaticInit_Object_366eec` | empty deque (0x00028e60) | vfs (`CurrentDirectory`, Path::PopDir 0x00028e00) | |
| `0x002343a0 StaticInit_Object_366f7c` | empty std::list, the FileCopy queue | vfs, replaced (files.md: the archives are read in place) | |
| `0x002343c0`, `0x002343e0`, `0x00234400` StaticInit_Stopwatch_366f80, _366fb0, _366fe0 | FileCopy's timers | vfs, replaced | |
| `0x00234420 StaticInit_Crc32TableB` | CRC-32 table 0x367010 (`Crc32Table::CrcTable` 0x0001c3c0, the same polynomial) | core | FileCopy::DecompressAndWrite's; the packed blocks' checksums use core's table |
| `0x00235020 StaticInit_Object_3845e0` | empty vector | G35 (MAComponentCycleMechs::Initialize) | |
| `0x00235120 StaticInit_Object_384930` | empty vector | G37 (MAComponentRadar::RefreshBlips) | |
| `0x00235200 StaticInit_Object_387af0` | empty std::string | G02 (Game::RestartLevel, RequestLevelChange) | |
| `0x00235220 StaticInit_Object_387bfc` | empty vector | none | nothing but its destructor refers to it |
| `0x00235280 StaticInit_Object_387c20` | vector of 512 zero dwords (0x000cd220) | G02 (0x000ce1a0, 0x000ce220) | size 512, not a reserve |
| `0x002352c0 StaticInit_Object_387c40` | empty vector, the power-ups | G21 (0x000cf000-0x000cfd10) | |
| `0x002352e0 StaticInit_Object_387c4c` | empty deque (0x000cfc10) | G21 (MAPowerUp::EnforceActiveLimit) | |
| `0x00235320 StaticInit_Object_387cf4` | empty vector, the players | G03 (MAPlayer 0x000d2700-0x000d3f60) | read by G01, G02, G08, G15, G20, G23, G27, G28, G32, G33, G40 |
| `0x002353e0 StaticInit_Object_387e0c` | empty vector | G02 (Game::RefreshTrackedNodeFlags) | |
| `0x00235470 StaticInit_Object_388ab0` | empty vector | G27 (0x000fda40; 0x000fd800 is ArtTestEntity's Activate, filed under STL by the index) | |
| `0x00236190 StaticInit_Object_389168` | empty vector | G29 (MAActionSound::StopInterruptibleSounds) | |
| `0x002363b0 StaticInit_Object_389238` | empty vector | G27 (MAObjectiveType, 0x00177d00) | |
| `0x002363d0 StaticInit_Object_38924c` | empty vector | G27 (MAResourceUpdate::Deactivate; also read by G04 0x000e7930) | |
| `0x00236430 StaticInit_Object_389270` | empty vector, the start points | G27 (MALevelStart::OnRemove; read by G02's spawn code and G41 0x001b28b0) | |
| `0x00236490 StaticInit_Object_389290` | empty deque | G21 (MACorporalDestroyed::EnforceWreckLimit) | |
| `0x00236650 StaticInit_Object_389494` | empty vector | G20 (BuildingHoleCutter::Cut, End) | |
| `0x00236da0 StaticInit_Object_238320`, `0x00237630 StaticInit_Object_2383e0` | atexit only (0x00238320, 0x002383e0) | none | a static with a trivial constructor; the destructor never runs |
| `0x00237760 StaticInit_Object_34ea10` | one message-map entry {0x001c9d00, 0} | N03 (0x001c8b80) | a constant table in the port |
| `0x00237960 StaticInit_Object_34ea78` | four message-map entries | not ported (Xbox Live, 0x001cc2b0) | |
| `0x00237ce0 StaticInit_Crc32TableC` | CRC-32 table 0x4f8008 | core | IniFile::HashKey (0x001fe330, fmt) |
| `0x00237da0 StaticInit_Object_5254b8` | empty vector | E17 (MoePathGraph::FindNearestNode 0x0021a170, 0x0021a2e0) | |
| `0x00237de0 StaticInit_Object_525eb0` | one byte of an uninitialised local into 0x525eb0 | none | an empty object of the statically linked voice library (XVoice), no state |

## Missing

| MA | What | Needs |
| --- | --- | --- |
| `0x0002cff0 Cpu::MeasureCyclesPerSecond` (foundation core) | the CPU's rate measured at boot | nothing in OpenMA: its counter's rate is known |
| the network message type registrations (slots 301-315, 329-341, 346, 350-359, 362-364) | ids 0-41 handed out in slot order | a fixed enum in G41, N02, N03 (numerics map 9.3) |
| the other units' static initialisers (App slot 3, NAL singletons 321-324, ...) | their objects' construction in slot order | each owning unit adds them with `addStaticInitialiser` |
| the game screen driven by `GameClock` | game frames and drawn frames in the main loop | G01 (GameSession::Frame split into the game frame and the drawn frame) |

## Summary

verified 12, fixed 0, deviation 2, inferred 0, open 0, openma 6 (rows; several
rows cover more than one function); 30 rows (33 stubs) whose objects their
owners port; missing 4.
