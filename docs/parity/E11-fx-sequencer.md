# Parity record: E11 (the mgFX manager, the effect sequencer and its clock)

## Scope

Unit E11 of the port plan: the effects manager (`mgFX::Manager`), which
loads effect files (`.cfx`) into sequencers and updates the running ones
once per game frame; the sequencer (`mgFX::Sequencer`), which runs an
effect's script (the controllers and emitters it names, its parameter
lists, its tracks, its timed events, its string table and the models and
materials loaded from it); and the sequencer's millisecond clock
(`mgFX::Clock`). The controllers, emitters, modules, particles and the
effect scene node are unit E12's (wave 3 too) and are called through
pending stubs.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/fx/Clock.h/.cpp` | 58 / 53 | P | `mgFX::Clock` (vtable 0x2ecd1c, 0x14 bytes) |
| `src/engine/fx/Manager.h/.cpp` | 102 / 120 | P | `mgFX::Manager` (vtable 0x2ecd10, 0x410 bytes) |
| `src/engine/fx/Sequencer.h/.cpp` | 325 / 469 | P | `mgFX::Sequencer` (vtable 0x2ecd14, 0x270 bytes), its controller slots, timed events and type records |
| `src/engine/fx/SequencerInterfaces.h` | 60 | P | the parameter interface (vtable 0x31fa90) and the sequencer listener (vtable 0x31fba8), the two pure interfaces the sequencer calls |
| `src/engine/fx/E11Pending.h/.cpp` | 74 / 84 | O | the unit's `MA_PENDING` stubs (all unit E12's) |
| `tests/engine/fx/*` | 690 | O | unit tests on synthetic files; `test_retail_fx.cpp` is gated on `OPENMA_GAME_DATA` |

Original address range: 0x5ca30-0x5feff (the plan's 73 functions) and
three functions of the same range that no unit owned because the analysis
classified them as STLport code: `0x0005cce0 Manager::AddSequencer`,
`0x0005cd20 Manager::RelinkSequencer` and `0x0005df60
Sequencer::AddListener` (the sequencer's own list operations; ported here).
Maps: fx.md 1-4, census.md 4.9. The `.cfx` framing is fmt's
(`fmt/EffectFile.h`, docs/formats/cfx.md, the reading half of 0x5fd70 and
0x5f820, parity in fmt.md); the record semantics are here.

Classes: the analysis listed `mgFX::Clock` as the sequencer's base class (a
weak constructor-chain score). The sequencer's constructor builds the clock
as a member at +0x248 (its state at +0x24c, read by the manager), so it is a
member here. The sequencer's own fields are declared in offset order with
the offsets in comments; +0x04..+0x0c, +0x1d4..+0x1dc and +0x25c..+0x263 are
never written by its code.

The pure interfaces: the parameter interface (Class_31fa90, four pure slots:
QueryInterface, GetParameter, SetParameter, BindController) is embedded at
+0x04 of the emitters and the modules and is the controllers' primary base;
the listener (Class_31fba8, one pure slot) is at +0x164 of the effect scene
node. No unit's class list named them; E11 declares them because the
sequencer is what calls them (unit E12's classes derive from them when it
lands).

Every function was read with REA: the assembly of Update, GetMaxEmitterRadius,
UpdateControllers and ApplyParamList (the only functions that touch floats),
of LoadSequencer, RelinkSequencer, DestroySequencer and GetModel (whose
pseudocode lost registers), the pseudocode for the rest. The unit has no
`x87_review` list, no `_ftol`, no `rand()`, no FastLength3.

Numerics: `UpdateControllers` converts the elapsed u32 with FILD and the
+2^32 fix (exact in `X87`) and rounds it to the float argument; the
controller's value is stored as a float and passed by address.
`ApplyParamList` compares float(slot count) with the slot's value (`TEST AH,41h`:
set only when count > value, ordered, so a NaN slot is not set). `Update`
stores the largest emitter radius as a float, compares the owner's sphere
radius `<` it (`TEST AH,5`, ordered) and sets the radius
float(radius * 1.3f) (1.3f is the dword 0x3fa66666 at 0x2ecd18).
`GetMaxEmitterRadius` replaces the maximum when `!(r <= max)` (`TEST AH,41h /
JNP`: a NaN replaces it).

Frame rate (PLAN 4.11): the sequencer owns no drawn state. `Render` only
asks the emitters to draw; the particles are kept and drawn in world space
(fx.md 4.7: the effect node's renderable sets an identity world matrix
first) by unit E12, which keeps each particle's previous state for the
blend. The effect position and transform the sequencer keeps are game
state (emission reads them), so nothing here is blended; if a drawn emitter
ever needs the effect's placement, it takes the effect node's blended
matrix (E07), not these fields.

## Functions

### mgFX::Clock

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Clock::Clock` | `0x0005fee0 Clock::Clock` | verified | stopped; start, now and previous = gameTimeMs (0x364608) |
| `Clock::~Clock` | `0x0005fe00 Clock::~Clock`, `0x0005fe20 Clock::ScalarDtor` | verified | slot 0; only the vtable reset |
| `Clock::reset` | `0x0005fe40 Clock::Reset` | verified | |
| `Clock::start` | `0x0005fec0 Clock::Start` | verified | |
| `Clock::update` | `0x0005fe60 Clock::Update` | verified | t = now + frameDtMs (0x3645f8); 0: all three 0; 1: previous = now, now = t; 2: all three move by t - now; other states nothing; 32-bit wrapping |
| `Clock::elapsedMs` | `0x0005fe10 Clock::GetElapsedMs` | verified | now - start |

### mgFX::Manager

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Manager::Manager` | `0x0005cab0 Manager::Manager` | verified | two empty lists (+0x08 running, +0x0c idle), 256 empty module slots (+0x10) |
| `Manager::~Manager` | `0x0005cb20 Manager::~Manager`, `0x0005cbc0 Manager::ScalarDtor` | verified | slot 0; the lists emptied, the sequencers not deleted |
| `Manager::registerModule` | `0x0005ca30 Manager::RegisterModule` | verified | only a non-null module into an empty slot; returns 0 |
| `Manager::createController` | `0x0005ca50 Manager::CreateController` | deviation | the slot's module, its slot 8 (+0x20) with (owner, type, out); returns 0. OpenMA does nothing without a module in the slot (the original calls through null) |
| `Manager::createEmitter` | `0x0005ca80 Manager::CreateEmitter` | deviation | slot 9 (+0x24); the same guard |
| `Manager::loadSequencer` | `0x0005cd70 Manager::LoadSequencer` | verified | Path::Split, PushDir(folder), StreamIO::Open(name, 9); failing: PopDir, null. Else the "mgFX\Sequencer" heap (0x3683fc, flag 0x1000, through `Sequencer::operator new`), a sequencer, PopDir, SetDirectory(folder), Load, linked by its clock state (idle after a load), Close. OpenMA: the file manager is the manager's (`setFileManager`, the World's), none loads nothing |
| `Manager::addSequencer` | `0x0005cce0 Manager::AddSequencer` | verified | appended to the running list when the clock state is 1, else the idle list. Not in the plan's list (classified STL), ported here |
| `Manager::relinkSequencer` | `0x0005cd20 Manager::RelinkSequencer` | verified | assembly read: state 1 leaves the idle list (`list::remove`, every occurrence) and is appended to the running list; otherwise leaves the running list for the idle list. Not in the plan's list, ported here |
| `Manager::destroySequencer` | `0x0005cb80 Manager::DestroySequencer` | verified | assembly read: removed from the list its state names, then deleted (slot 0 with 1) |
| `Manager::update` | `0x0005cbe0 Manager::Update` | deviation | each running sequencer's Update in list order, the ones returning false collected (a temporary list); then each collected one's holder (Sequencer::GetHolderNode) destroyed through SceneNode slot 4. OpenMA skips a collected sequencer that an earlier holder's destruction removed (the original would read the freed one; a placeholder holds one effect, so the game never does) |

### mgFX::Sequencer

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Sequencer::Sequencer` | `0x0005e6b0 Sequencer::Sequencer` | verified | every vector and list empty, stats, drift and position 0, Transform::SetIdentityEuler (core), the clock constructed, the manager (+0x264), flags and directory cleared |
| `Sequencer::~Sequencer` | `0x0005e820 Sequencer::~Sequencer`, `0x0005f120 Sequencer::ScalarDtor` | verified | emitters' slot 2 (Destroy), controllers' slot 4 (Destroy), the lists' entries and the tracks' actions freed, cached models' SceneNode slot 4, cached materials' slot 14 (Release), table and slots freed |
| `Sequencer::operator new` | (inlined in `0x0005cd70` and `0x0020e1e0`) | verified | the "mgFX\Sequencer" heap with flag 0x1000, created on first use; the memory is the C++ allocator's, as for the other ported heaps |
| `Sequencer::load(StreamIO&)` | `0x0005fd70 Sequencer::Load` | verified | the rest of the stream read and handed to `load(bytes)` |
| `Sequencer::load(bytes)` | `0x0005fd70 Sequencer::Load` | deviation | Clock::Reset, the version (other than 0x101: nothing more), every chunk (LoadChunk) until the end or an unknown type, the slot array when the count is not 0, TriggerEvent(0). Deviations on malformed files only: a file fmt refuses (a track chunk under 4 bytes, an empty string table, which the original reads past) loads nothing and logs a warning; a chunk cut by the end of the file is dropped whole; the slots are zeros (uninitialised heap memory in the original) |
| `Sequencer::loadChunk` | `0x0005f820 Sequencer::LoadChunk` | verified | per chunk of fmt's list in file order: 1 and 2: per record CreateController/CreateEmitter(this, module as a byte, type) through the manager, the {module, type} record appended, the object appended (controllers through AddControllerSlot); 3: the record {eventId, timeMs} (reversed) and the event {timeMs, eventId, not fired}; 4: the list appended, the slot count raised to index + 1 for kind 2; 5: the track appended; 0x45: the names, then the model and material caches resized to the name count with nulls (0x00053790, 0x0005e010) |
| `Sequencer::cloneFrom` | `0x0005f1d0 Sequencer::CloneFrom` | verified | in the original's order: controllers (record, create, slot), emitters, timed events (none fired), parameter lists and tracks deep-copied, the names, models cloned (SceneNode slot 7), materials shared and add-ref'd (slot 13), holder, owner, directory, slots; the listeners told (0,0,0,0); the first track of event 0 run directly. The original copies only the last string table it read and reserves (blob size - 1) name pointers first, which asks for 0xffffffff of them when the prototype has no table; every one of the 223 retail files has exactly one table, so the std::vector copy is the same |
| `Sequencer::setDirectory` | `0x0005cef0 Sequencer::SetDirectory` | verified | a 256-byte strcpy target in the original, a std::string here |
| `Sequencer::start` | `0x0005cf20 Sequencer::Start` | verified | the state read first; Reset, Start; relinked (RelinkSequencer) when it was not running. The stop flag and fired flags stay |
| `Sequencer::stop` | `0x0005ee40 Sequencer::Stop` | verified | event 2 |
| `Sequencer::onTransformChanged` | `0x0005ee50 Sequencer::OnTransformChanged` | verified | event 1 |
| `Sequencer::triggerEvent` | `0x0005e3d0 Sequencer::TriggerEvent` | deviation | listeners (slot 0, (event,0,0,0)) in order; the first track of the event; event 2: every emitter's slot 7 (Stop), stop flag (+0x1bc). OpenMA gives up on events nested deeper than 256 (a track firing itself overflows the original's stack; no retail file does it) |
| `Sequencer::update` | `0x0005ee60 Sequencer::Update` | deviation | assembly read: true unless the clock runs; finished = stop flag (read before the clock update); Clock::Update, UpdateTimedEvents, UpdateControllers; each emitter's slot 10 (Update) with the elapsed ms, then, while stopping (read again), slot 4 (IsEmpty) false clears finished; +0x1bd = finished; with an owner: r = float(GetMaxEmitterRadius); when the owner volume's world radius < r: the volume's slot 3 called and its answer dropped, SceneNode::MarkDirty, Sphere::Set(0, float(r * 1.3f)) copied to the volume's +0x14 and +0x04 spheres; returns !finished. OpenMA writes the spheres only into a SphereVolume (both of its spheres, the same bytes) and skips an owner without a volume; the original writes those offsets whatever the volume |
| `Sequencer::updateTimedEvents` | `0x0005e450 Sequencer::UpdateTimedEvents` | verified | elapsed read once; in order, unfired events with time <= elapsed (unsigned) fire and are marked |
| `Sequencer::updateControllers` | `0x0005d040 Sequencer::UpdateControllers` | verified | assembly read: slots with bindings only; elapsed read per slot, FILD + 2^32 fix, rounded to the float argument; the controller's slot 5 (Evaluate) stored as a float; each binding's slot 2 (SetParameter) with its address |
| `Sequencer::render` | `0x0005d010 Sequencer::Render` | verified | while running, every emitter's slot 9 |
| `Sequencer::addListener` | `0x0005df60 Sequencer::AddListener` | verified | appended to the list at +0x68. Not in the plan's list (classified STL), ported here |
| `Sequencer::runTrack` | `0x0005e120 Sequencer::RunTrack` | deviation | action 0: QueryInterface(0x300) (slot 0) of emitter `index` or, second byte set, controller `index`; ApplyParamList when it answers; action 1: TriggerEvent(index); others nothing. OpenMA: an index out of range does nothing (the original reads past its vectors) |
| `Sequencer::applyParamList` | `0x0005e060 Sequencer::ApplyParamList` | verified | assembly read: list >= count (unsigned) nothing; kind 0 slot 2 with the entry's value; kind 1 BindController; kind 2 with slots: set from the slot's address when float(count) > slot value; other kinds nothing. (OpenMA also skips an index past the slots, which a file cannot give) |
| `Sequencer::bindController` | `0x0005df90 Sequencer::BindController` | verified | slot 3 true: {target, parameter} appended to the controller's bindings. (OpenMA skips a controller index out of range) |
| `Sequencer::addControllerSlot` | `0x0005f140 Sequencer::AddControllerSlot` | verified | {controller, +4 left as it was (0 here), no bindings} appended |
| `Sequencer::getModel` | `0x0005d0d0 Sequencer::GetModel` | verified | assembly read: (index, scene manager); not cached: PushDir(directory), SceneMgr::LoadNodeFile(name, out, 1) (E07, which clears out first), PopDir, cached (null too). OpenMA: null out of range or without a scene manager |
| `Sequencer::getMaterial` | `0x0005d130 Sequencer::GetMaterial` | verified | (index, renderer); not cached: PushDir, the renderer's slot 14 (FindMaterial; false gives null), PopDir, cached; the result add-ref'd (slot 13) on every call. OpenMA: null out of range or without a renderer |
| `Sequencer::getEmitter` | `0x0005cf90 Sequencer::GetEmitter` | deviation | OpenMA: null out of range (the original reads past the vector) |
| `Sequencer::getController` | `0x0005cfa0 Sequencer::GetController` | deviation | the slot's controller; null out of range |
| `Sequencer::emitterCount` | `0x0005d1b0 Sequencer::GetEmitterCount` | verified | |
| `Sequencer::maxEmitterRadius` | `0x0005cfb0 Sequencer::GetMaxEmitterRadius` | verified | assembly read: from 0.0f; `!(r <= max)` replaces it (stored as a float). The original calls the radius getter (slot 3, a plain field read) three times per emitter (an inlined max); once here |
| `Sequencer::isFinished` | `0x0005cf10 Sequencer::IsFinished` | verified | +0x1bd |
| `Sequencer::setOwnerNode` | `0x0005cf60 Sequencer::SetOwnerNode` | verified | +0x240 |
| `Sequencer::setHolderNode` | `0x0005cf70 Sequencer::SetHolderNode` | verified | +0x244 |
| `Sequencer::holderNode` | `0x0005cf80 Sequencer::GetHolderNode` | verified | +0x244 |
| field accessors (`drift`, `position`, `transform`, `slots`, `stats`, the lists) | | openma | what unit E12's emitters and effect node read and write directly in the original (+0x10..+0x28, +0x1c0..+0x200) |

### Replaced by std::vector and std::list

| MA | What | Replaced by |
| --- | --- | --- |
| `0x0005d660` (named Vec8_Reserve), `0x0005d400`, `0x0005d900` (Vec8_InsertOverflow), `0x0005da6f` (its unwind funclet) | the vectors of 8-byte records (the type records, the parameter lists, the bindings): reserve, allocate-and-copy, insert | `std::vector` |
| `0x0005d720` (Vec12_Reserve), `0x0005d350`, `0x0005d830`, `0x0005da90` (Vec12_InsertOverflow), `0x0005d3df`, `0x0005dc28` (unwind funclets) | the vectors of 12-byte records (timed events, tracks): reserve, allocate-and-copy, deallocate, insert | `std::vector` |
| `0x0005d2c0`, `0x0005d7b0`, `0x0005d48c` (unwind funclet) | a binding vector's allocation and copy constructor | `std::vector<ControllerSlot::Binding>` |
| `0x0005def0` (ControllerSlot::~ControllerSlot), `0x0005df00` (ControllerSlot::CopyConstruct), `0x0005e1d0`, `0x0005e200`, `0x0005e290`, `0x0005e320`, `0x0005e5b0`, `0x0005e620` (CtrlSlotVec_Reserve), `0x0005efc0` (CtrlSlotVec_InsertOverflow), `0x0005e260`, `0x0005e2f0`, `0x0005e3af`, `0x0005f0eb` (unwind funclets) | the vector of 20-byte controller slots: destroy, copy, fill, allocate-and-copy, free, reserve, insert | `std::vector<ControllerSlot>` (the copy keeps +4 and copies the bindings) |
| `0x0005e010` (ResizePtrVector) | a pointer vector's resize with a value | `std::vector::resize` |

Not code: `0x0005e3cc` (named FUN_0005e3cc) is the four NOPs padding
0x5e3cc-0x5e3cf after the unwind funclet 0x5e3af.

### Calls into other units

| MA | Owner | Through | Neutral value |
| --- | --- | --- | --- |
| module slots 8 and 9 (`0x0020df60` StdCtrlModule::CreateController, `0x0020d850` ParticleModule::CreateEmitter); emitter slots 0, 2, 3, 4, 7, 9, 10 (`0x0020eca0`, `0x0020ed00`, `0x0020ed10`, `0x00210010`, `0x0020ecf0`, `0x002114a0`, `0x0020ed40`); controller slots 0, 4, 5 (`0x002123c0`, `0x00212400`, `0x00212420`) | E12 | `E11Pending.h` | no object made; no interface; radius 0; empty (true); nothing |

When unit E12 replaces these stubs with virtual calls: the port's
controller and emitter lists hold a null entry for every record whose
module slot is empty (no manager, or a module not registered; the original
would have called through a null module). The destructor, Update, Render,
TriggerEvent(2), GetMaxEmitterRadius and RunTrack then need to skip null
entries the way the stubs do. Slot 0 of both takes the interface id by
address (`ParameterInterface::queryInterface(const std::int32_t*, void**)`).
| `0x0004b620 SceneMgr::LoadNodeFile`, `0x0004c540 SceneNode::MarkDirty`, SceneNode slots 4 and 7 | E07 | direct | |
| `0x001fac70 Sphere::Set`, the volume's slot 3 | E18 | direct | |
| the renderer's slot 14 (FindMaterial), the material's slots 13 and 14 | E03 | direct | |
| `0x00028f70 Path::PushDir`, `0x00028e00 Path::PopDir`, `0x000285f0 Path::Split`, StreamIO | vfs | direct | |
| `0x0001e220 Mem::CreateHeap` | E01 | direct (`mem::createHeapOnce`) | |
| `0x001f56a0 Transform::SetIdentityEuler` | core | direct | |

The stubs other units had for this unit's functions are gone: the World's
manager (G02: `0x0005cab0`, `0x0005ca30`, `0x0005cbe0`, the deleting
destructor) and the sub-object effect modifier's `0x0005cf90
GetEmitter` (G22) call it directly. Two G02 stubs remain for E12: the
modules as the `mgfx::Module` RegisterModule takes.

## Tests

- `tests/engine/fx/test_fx_sequencer.cpp` (synthetic): the clock's states;
  module registration; Load's records, caches, slots and event 0; another
  version loading nothing; the timed events on a fixed clock of 125 ms
  frames and the events a listener hears, the stop and finish frames, a
  restart keeping the fired flags; a stopped clock not updating; parameter
  lists (constants, bindings refused and accepted, the slot comparison with
  its NaN, an out-of-range list) and the time-driven controllers; the
  recursion guard; CloneFrom; the manager loading through its file manager
  (folder pushed and popped, lists, relink, destroy).
- `tests/engine/fx/test_retail_fx.cpp` (retail): every one of the 223
  distinct `.cfx` files loaded and compared with fmt's reading of it, then
  run for 60 frames of 33 ms: the listener hears exactly the timed events
  and the events their tracks fire, at the frame their time is reached, and
  the sequencer finishes the frame after its stop (no particles while E12 is
  pending); 124 files have timed events, all of them event 2. fx.md 2's
  example (`Expl_sparks_md.cfx`) loaded through the manager from its
  archive, cloned, stopping in the fourth frame (100 ms) and finishing in
  the fifth.

## Missing

Nothing of the unit. Until unit E12 lands no controller, emitter or module
exists, so effects load and run their scripts but draw nothing.

## Summary

48 rows: 38 verified, 0 fixed, 9 deviation, 0 inferred, 0 open, 1 openma.
