# Parity record: E12 (the mgFX library: controllers, modules, particle pool, emitters, particle shaders, the effect scene node)

## Scope

Unit E12 of the port plan: the effect library's objects below the
sequencer (local/re/maps/fx.md 3, 5-8, 12): the parameter interface every
mgFX object gives, the three controllers of the "Standard Controller
Module" and that module, the "ParticleFX Module" with its shared pool of
10,000 particles, the emitter base and its three types (point sprites or
camera-facing meshes, a scene node per particle, oriented meshes), the two
particle vertex shaders, and the effect's scene node (mgFX::SceneNode, type
9) that owns a sequencer. The manager, the sequencer and its clock (the
`.cfx` loader, events, tracks, time-driven controllers) are unit E11's; the
meshes and vertex groups unit E04's; the materials unit E05's.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/fx/ParameterInterface.h` | 47 | P | the parameter interface (vtable 0x31fa90) and the interface ids |
| `src/engine/fx/Controller.h/.cpp` | 165 / 242 | P | Controller, SineWaveController, LinearFadeController, ExpFadeController 0x002123b0-0x00212970 |
| `src/engine/fx/Module.h/.cpp` | 86 / 19 | P | the module interface (the shared slots 0x0020df30, 0x0020e130, 0x00212410, 0x00105c20, 0x00011b30, 0x00011b40, 0x002134c0) |
| `src/engine/fx/StdCtrlModule.h/.cpp` | 44 / 81 | P | StdCtrlModule 0x0020dee0-0x0020e1c0 |
| `src/engine/fx/ParticleModule.h/.cpp` | 88 / 124 | P | ParticleModule 0x0020d7c0-0x0020ded0 and its pool |
| `src/engine/fx/Particle.h/.cpp` | 57 / 45 | M | the 0x60-byte particle record; its previous drawn state (OpenMA, frame rate) |
| `src/engine/fx/Emitter.h/.cpp` | 209 / 721 | P | Emitter 0x0020eca0-0x00210730, 0x00035c70 |
| `src/engine/fx/ParticleEmitter.h/.cpp` | 96 / 345 | P | ParticleEmitter 0x002108b0-0x002114a0 |
| `src/engine/fx/NodeParticleEmitter.h/.cpp` | 80 / 138 | P | NodeParticleEmitter 0x00211500-0x00211ce0 |
| `src/engine/fx/OrientedMeshEmitter.h/.cpp` | 68 / 160 | P | OrientedMeshEmitter 0x00211dd0-0x00212360 |
| `src/engine/fx/ParticleShaders.h/.cpp` | 135 / 257 | P | BillboardParticleShader 0x00212990-0x00212c30, OrientedParticleShader 0x00212e10-0x002130c0 |
| `src/engine/fx/FxSceneNode.h/.cpp` | 174 / 265 | P | mgFX::SceneNode 0x0020e1e0-0x0020ec10 |
| `tests/engine/fx/*` | 1213 | O | unit tests against values worked out from the listing; `test_retail_fx.cpp` is gated on `OPENMA_GAME_DATA` |

Original address ranges: 0x35c70-0x35c75, 0x20d7c0-0x213481 (the plan's),
plus 0x20dd80 (ParticleModule::InitPool, in no unit's list).

Classes (namespace `ma::engine::mgfx`): `ParameterInterface` (0x31fa90),
`Controller` (0x31fdfc, 7 slots), `SineWaveController` (0x31fe18, 0x1c
bytes), `LinearFadeController` (0x31fe38, 0x1c), `ExpFadeController`
(0x31fe54, 0x1c), `Module`, `StdCtrlModule` (0x31fb68, +4 0x31fb58),
`ParticleModule` (0x31fab0, +4 0x31faa0, 0xea620 bytes), `Emitter` (0x31fcb0,
17 slots, +4 0x31fca0), `ParticleEmitter` (0x31fd08, +4 0x31fcf4, 0x178),
`NodeParticleEmitter` (0x31fd60, +4 0x31fd50, 0x188), `OrientedMeshEmitter`
(0x31fdb8, +4 0x31fda4, 0x178), `BillboardParticleShader` (0x31fe78, 0x80),
`OrientedParticleShader` (0x31fe9c, 0x64), `SceneNode` (0x31fbe0, 47 slots,
0x1a0; the Subject at +0x14 0x31fbcc, the render item at +0x160 0x31fbb0,
the sequencer listener at +0x164 0x31fbac) and `SequencerListener`
(0x31fba8).

Numerics: every function that stores or compares a float was read in REA's
assembly, the pseudocode only for structure: the twelve of the x87 review
list (rows below) and the controllers' SetParam/Evaluate, InitSpawnPosition,
the effect node's Load, CopyFrom and OnRemove, SyncParticleNode and
OrientedMeshEmitter::RenderMeshes. The ports keep x87 intermediates in
`X87`, round where the original stores a dword, keep non-popping `FST`
values unrounded, and keep every comparison's polarity for NaNs. The
library's conversions are inline `FISTP qword` (`fistpNearest`, round half
to even, the low dword or byte kept), not `_ftol`. Its random numbers are the
C runtime's `rand()` (`crtRand()`), the stream the AI shares (PLAN 4.3): 3
per particle in InitSpawnPosition and 9 in Emit, 1 per sine evaluation, 2
per exponential fade constructed, 1 per exponential jitter. The constants
were read from the executable: 0.001f (0x2e9b94), 9.765625e-07f
(0x31fc9c), 0.7f (0x2eba1c), 0.3f (0x2eba20), 3.0518509e-05f (0x2e97f0),
0.5f (0x2e9e64), 1.0f (0x2e8dc0), 0.0f (0x2e83ac), 5.0f (0x2e9de8), 1.5f
(0x2ebfac), 4.18f (0x31fd4c), 2^32 (0x2e98bc), 1/512 (0x311d84),
0.0019569471f (0x31fe98), 1/255 (0x2e97f4), the doubles 0.0 and 1.0
(0x2e8db8, 0x2e9558), 6.28318f (0x31fe34), -7.0f (0x31fe74), 2.3056f
(0x31fe70), 10.0f (0x2e8548), 0.1f (0x2e8678), 1e-6f (0x2ea0d0), and the
immediates 1e38f (0x7e967699), 5.0f (0x40a00000), 8100, 33, 0x200000d.

Frame rate (PLAN 4.11): the emitters' updates run in game frames, untouched.
Each particle keeps its drawn state of the previous game frame (captured as
UpdateParticles reaches it, reset at birth, with the game frame it was born
in) and the renderers draw `Emitter::drawnParticle`, worked out once per
drawing by `Emitter::drawnFrame(RenderItem::drawAlpha())`: the last game
frame's state exactly at alpha 1 (the Original mode), otherwise
`Particle::drawState(alpha, SceneNode::gameFrame())` (as it is when the
particle was not updated in the last game frame, a paused game; else
positions, sizes and rotations lerped and the colour bytes lerped and
rounded), and for an attached emitter (parameter 0x2a, whose particles
UpdateParticle moves with the effect) on the effect's node (the sequencer's
owner) drawn at alpha: a particle born in the last game frame, which has no
state of the game frame before, is drawn where it is relative to the node
(it moves with what emitted it over that game frame instead of showing up a
game frame's move ahead of it and sliding back: the Cougar's
MD_Coolant_Glow sprites, docs/framerate.md 3.11), and an older one at its
place relative to the node blended, so that it stays with the node when the
node is drawn otherwise than its game frames' positions blended (a jump, a
node drawn on its parent). The particles of an emitter that is not
attached, newborn ones included, stay where the game frames put them in the
world (carried with the node over their first game frame, they would be
left behind at the next). The frame driver ends the game frame after the
whole game frame (App::gameFrame), so a particle updated in the last game
frame carries the
`SceneNode::gameFrame()` before the drawing's. The type-1 emitter's nodes are
scene nodes, blended by the scene: they follow their particles in the
effects' update, after the scene's update, which counts as the same game
frame (docs/framerate.md 3.10). Nothing in a game frame reads the blend.

## Functions

### Parameter interface, controllers, modules

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `ParameterInterface` | vtable 0x31fa90 | verified | four pure slots: QueryInterface(id, out), GetParameter, SetParameter, BindController; every one returns 0 but the binding's bool |
| `Controller::Controller`, `~Controller` | `0x00212450`, `0x00212430` (scalar deleting), `0x002123b0` | verified | the vtable only |
| `Controller::operator new` | the heap creation inlined in `0x0020df60` | verified | "mgFX\Controller" (0x525458), flag 0x1000; OpenMA: the memory is the C++ allocator's, the heap an accounting category |
| `Controller::queryInterface` | `0x002123c0 mgFX::Controller::QueryInterface` | verified | ids 0, 0x200, 0x300 give the controller, others null; returns 0 |
| `Controller::getParameter`, `setParameter` | `0x00212410` (an /OPT:ICF `return 0`) | verified | slots 1 and 2 of the base |
| `Controller::destroy` | `0x00212400 mgFX::Controller::Destroy` | verified | deletes through slot 6 |
| `Controller::evaluate` | `0x00212420 mgFX::Controller::Evaluate` | verified | 0.0 (also MoePhysicsBody's slot 4, /OPT:ICF) |
| `SineWaveController` (constructor, destructor) | `0x00212580`, `0x002125b0`, `0x00212460` | verified | amplitude 1, frequency 1, phase 0, noise 0 |
| `SineWaveController::getParameter`, `setParameter` | `0x00212470`, `0x002124d0` | verified | ids 0-3 |
| `SineWaveController::bindController` (and the other two) | `0x002134c0 mgFX::ReturnTrue` | verified | /OPT:ICF `return true` |
| `SineWaveController::evaluate` | `0x00212530 mgFX::SineWaveController::Evaluate` | verified | x87: rand() first (always), n = float(r * k * noise) stored; the angle float(t * frequency * 6.28318f + phase) passed to Math::Sin; sin * amplitude + n unrounded. FSIN: ulp-level (core.md) |
| `LinearFadeController` (constructor, destructor) | `0x002125d0`, `0x00212730`, `0x00212600` | verified | t0 0, t1 1, 1/(t1-t0) 1, v0 0, v1 0 |
| `LinearFadeController::getParameter` | `0x00212610` | verified | 0 v0, 1 v1, 2 t0, 3 t1 |
| `LinearFadeController::setParameter` | `0x00212670` | verified | x87: t0/t1 stored with FST, the reciprocal float(1 / (t1 - t0)) of the unrounded difference |
| `LinearFadeController::evaluate` | `0x002126f0 mgFX::LinearFadeController::Evaluate` | verified | x87: v1 when t > t1 or t < t0 (a NaN goes through), else ((t - t0) * inv) * (v1 - v0) + v0 unrounded |
| `ExpFadeController::ExpFadeController`, destructor | `0x002128e0`, `0x00212970`, `0x00212750` | verified | x87: v0 = v1 = 1, duration 0, 1/duration 1e38; two rand() multiplied by 0.0f and added (no half-width term), each end stored with FST and the scale (v1 - v0) * 0.1f from the unrounded end |
| `ExpFadeController::getParameter` | `0x00212760` | verified | 0 v0, 1 v1, 2 the duration |
| `ExpFadeController::setParameter` | `0x002127a0 mgFX::ExpFadeController::SetParam` | verified | x87: 0/1 an end (FST) and the scale from the unrounded value; 2 the duration, 1e38 below 1e-6f (a NaN takes 1/NaN); 3/4 one rand() each, end + (r k w - w 0.5) |
| `ExpFadeController::evaluate` | `0x00212890 mgFX::ExpFadeController::Evaluate` | deviation | x87: v1 when t > duration; else (10 - FastExpSSE(float(t * inv * -7 + 2.3056f))) * scale + v0. FastExpSSE's RCPSS is core's emulation (core.md: deviation, about 1e-4 relative, visual only) |
| `Module` (slots 0, 1, 4, 5, 7, 8, 9, 10 and the +4 interface) | `0x00212410`, `0x00105c20`, `0x0020df30 mgFX::Module::ReturnZeroTypeCount`, `0x00011b40`, `0x0020e130 mgFX::Module::CreateNull`, `0x00011b30`, `0x0020dd70` (the +4 thunk), `0x002134c0` | verified | the shared bodies: 0, no types, no object (*out null), nothing, true for the binding |
| `StdCtrlModule::StdCtrlModule`, `~StdCtrlModule` | `0x0020e1c0`, `0x0020e190` | verified | |
| `StdCtrlModule::operator new`, `operator delete` | `0x0020e140 mgFX::StdCtrlModule::operator_new`, `0x0020e180` | verified | "mgFX\StdCtrl" (0x5253ec), no pool flag |
| `StdCtrlModule::name`, `nameLength` | `0x0020dee0`, `0x0020df00` | verified | "Standard Controller Module" (0x31fae0) |
| `StdCtrlModule::controllerTypeCount`, `controllerTypeInfo` | `0x0020df20`, `0x0020df40` | deviation | 2; the table 0x31fafc {Sine 0, Linear 1, Exponential 2}. An index past the table gives nothing (the original reads on) |
| `StdCtrlModule::createController` | `0x0020df60 mgFX::StdCtrlModule::CreateController` | verified | types 0-2, else null; the owner unused |
| `ParticleModule::ParticleModule`, `~ParticleModule` | `0x0020de40`, `0x0020deb0` (scalar deleting), `0x0020dd50` | verified | renderer +0x08, scene +0x0c, then InitPool |
| `ParticleModule::initPool` | `0x0020dd80 mgFX::ParticleModule::InitPool` | verified | 10,000 zeroed records, the free list in address order, count 10,000. Its vector growth (`0x0020db00`, `0x0020dbc0`, `0x0020da50`, `0x0020dadc`, `0x0020dd2b`) is STLport's, replaced by std::vector |
| `ParticleModule::operator new` | the allocation inlined in `0x000c7510 World::InitFX` | verified | "mgFX\ParticleModule", flag 0x1000 |
| `ParticleModule::name`, `nameLength` | `0x0020d7c0`, `0x0020d7e0` | verified | "ParticleFX Module" (0x31fa30) |
| `ParticleModule::emitterTypeCount`, `controllerTypeInfo`, `emitterTypeInfo` | `0x0020d800`, `0x0020d810`, `0x0020d830` | deviation | 1; the tables 0x31fa44 {Sine Wave Controller 0} and 0x31fa4c {Particle Emitter 0}; past the table nothing (the original reads on) |
| `ParticleModule::createEmitter` | `0x0020d850 mgFX::ParticleModule::CreateEmitter` | verified | types 0-2 (the module reports one), each with (owner, renderer, scene, module), else null |
| `ParticleModule::allocParticle` | `0x0020da30 mgFX::ParticleModule::AllocParticle` | verified | the free list's back (LIFO), null when empty, count down |
| `ParticleModule::freeParticle` | `0x0020de00 mgFX::ParticleModule::FreeParticle` | verified | pushed (a null too), count up |
| (operator delete) | `0x0020ded0` | verified | the shared delete wrapper (148 callers): C++ delete |

### Emitter base

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Emitter::Emitter` | `0x00210730 mgFX::Emitter::Emitter` | verified | every default of fx.md 7.4: -1 for 0x1b, 0x1f, 0x27; 33 for 0x18; 8100 for 0x32; alpha override -1; enabled. The deque starts empty (`0x002103a0`, `0x00210320`, `0x00210482`: STLport's map set-up, replaced by std::deque) |
| `Emitter::~Emitter` | `0x00210650` (scalar deleting), `0x002104b0 mgFX::Emitter::~Emitter` | verified | the material released (slot 14); every deque slot back to the pool, the holes as nulls (no null test: assembly read); the deque's teardown (`0x0006f040`, `0x002102d0`, `0x00035c70`) replaced by std::deque |
| `Emitter::operator new` | the heap creation inlined in `0x0020d850` | verified | "mgFX\Emitter" (0x525448), flag 0x1000 |
| `Emitter::queryInterface` | `0x0020eca0`, its thunk `0x002105c0` | verified | 0x300 the parameter interface, 0x500 the emitter, else null; returns 0 |
| `Emitter::unknownSlot1` | `0x00105c20` | verified | /OPT:ICF `return 0` |
| `Emitter::destroy` | `0x0020ed00 mgFX::Emitter::Destroy` | verified | deletes through slot 11 |
| `Emitter::boundingRadius`, `isEmpty`, `isEnabled`, `setEnabled`, `stop`, `setAlphaOverride` | `0x0020ed10`, `0x00210010`, `0x0020ed20`, `0x0020ed30`, `0x0020ecf0`, `0x002105b0` | verified | +0x134; the deque empty (holes count as particles); +0xda; rate 0; +0x148 |
| `Emitter::update` | `0x0020ed40 mgFX::Emitter::Update` | verified | slot 16 then slot 12 |
| `Emitter::bindController` | `0x0020ed60 mgFX::Emitter::BindController` | deviation | below 0x10 true; else the sequencer's controller `index` as the curve, false. An id past 0x17 writes past the curves in the original (over +0xd8 on); OpenMA ignores it (the retail data binds 0x10-0x17 only: retail test) |
| `Emitter::getParameter` | `0x0020ed90 mgFX::Emitter::GetParameter` | verified | the table of fx.md 7.4 (the +4 interface's offsets read four lower); 0x18 and 0x32 as unsigned (FILD + 2^32), the flags as 0/1, the indices as signed; ids 1-3 and unknown ones leave *out |
| `Emitter::setParameter` | `0x0020f190 mgFX::Emitter::SetParameter` | verified | x87: the floats copied as bits; 0x18, 0x27, 0x32 inline FISTP (ties to even, low dword); the flags `!= 0` (FCOMP/TEST AH,0x44/JP: a NaN sets them); 1-3, 0x1b, 0x1f nothing. Assembly read case by case |
| `Emitter::updateParticle` | `0x0020f640 mgFX::Emitter::UpdateParticle` | verified | x87, store by store: age stored then compared (1 <= age dies, a NaN lives); size curve at the stored age; the rotation steps each stored; X/Z deceleration toward 0 from the side of the initial velocity (> 0 subtracts and clamps below 0, otherwise adds and clamps above 0; deceleration not > 0 skips); Y's first difference stored with FST and the gravity taken from the unrounded value; the moves dt v (z product stored first); attached: the effect's move (z stored first) else the drift ramp min(5 age^2, 1) with y and z products stored and the z move stored; the colour curves by FISTP qword, the low byte (wrap) |
| `Emitter::emit` | `0x0020f920 mgFX::Emitter::Emit` | verified | x87, store by store: elapsed float((int)(t - last) * 0.001f); free memory below 0x96000 skips with last = t, below 0x190000 scales by float((m - 0x96000) * 9.765625e-07f * 0.7f + 0.3f) (signed compares); the transform updated when dirty, GetEuler, base velocity, angular velocity and deceleration rotated by its 3x3 when oriented; count = FISTP(scale * rate * elapsed); inv = float(1/count) (infinite for 0); steps float(dx inv), float(dy inv), float(dz_f inv); per particle AllocParticle (3 rand) then the 9 jitters in the order z, y, x velocity, z, y, x angular, roll, yaw, pitch, the colours by FISTP of the curve at 0 or the parameter, the size, velocity, deceleration, rotation (the effect's pitch, yaw, roll when oriented) plus jitters, initial velocity, angular velocity plus jitters; the point advances also without a particle; the effect's position added at the end (sic); last = t when count != 0 or rate == 0 (a NaN rate does not); the last position the effect's. The orientation reads null-guarded without a sequencer (tests; OpenMA) |
| `Emitter::freeParticle` | `0x0020ff50 mgFX::Emitter::FreeParticle` | verified | the slot back to the pool, the count down, the slot null (by deque index) |
| `Emitter::initSpawnPosition` | `0x0020ff80 mgFX::Emitter::InitSpawnPosition` | verified | x87: three rand(), float((r k - 0.5f) * box) each stored, then the emission point added |
| `Emitter::updateParticles` | `0x00210050 mgFX::Emitter::UpdateParticles`; `0x00210020` (the deque iterator's advance) | verified | x87 (the review's "simd" is a PREFETCHT0 of the next live particle: no effect): dt = float(frameDt); the emission point float(pos + offset) per axis; on the first update the last position becomes it; each live slot updated, freed through slot 14 when dead, and measured anyway: float((dz dz + dy dy) + dx dx) against the effect, the largest kept (a NaN keeps the radius); the radius float(SqrtClamped); slot 15. OpenMA: the particle's drawn state kept first (frame rate) |
| `Emitter::popDeadFront` | `0x002105d0 mgFX::Emitter::PopDeadFront` | verified | the null slots at the front popped |
| `Emitter::allocParticle` | `0x00210670 mgFX::Emitter::AllocParticle` | verified | the pool's record; with none and a non-empty deque: slot 15, then the oldest particle taken (popped, count unchanged); otherwise the count up (also when null comes back); pushed and placed (InitSpawnPosition) |

### Emitter types

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `ParticleEmitter::ParticleEmitter`, `~ParticleEmitter` | `0x002108b0`, `0x002109e0` (scalar deleting), `0x00210930` | verified | mode 0, no buffers, batch, model or shader; the destructor releases the batch (slot 29), buffer 0 unchecked and buffer 1, then the shader (slot 3) |
| `ParticleEmitter::update` | `0x002109c0 mgFX::ParticleEmitter::Update` | verified | the sequencer's +0x14 and +0x10 cleared, then Emitter's |
| `ParticleEmitter::render` | `0x002114a0 mgFX::ParticleEmitter::Render` | verified | +0x14, +0x10 cleared; enabled and not empty: mode 1 sprites, 2 meshes; the frame counter up either way |
| `ParticleEmitter::ensureVertexBuffers` | `0x00210a00 mgFX::ParticleEmitter::EnsureVertexBuffers` | deviation | x87: need = FISTP(lifetime * rate) (low dword), the unsigned maxima with the capacity and the live count; when above the capacity: FISTP((u32 need) * 1.5f), at least 32; the old batch and buffers released; two vertex groups (FVF 0x200000d), the frame 0, the batch mesh of kind 4 (renderer slot 8, whose first parameter unit E03 declares as a name: OpenMA passes the kind through it); capacity stored |
| `ParticleEmitter::findFirstMeshNode` | `0x00210b30 mgFX::ParticleEmitter::FindFirstMeshNode` | verified | types 3 and 4: Object3D::GetMesh(0) (add-referenced); otherwise the active children in order, recursively |
| `ParticleEmitter::setParameter` | `0x00210ba0 mgFX::ParticleEmitter::SetParameter` | verified | x87: FISTP indices. 0x1b: the old material released, the sequencer's material for (index, renderer), given to the batch, mode 1; 0x1f: the sequencer's model for (index, scene), its shadow off, mode 2, and for its first mesh a BillboardParticleShader of the mesh's vertex format (add-referenced; the vertex group and the mesh released); -1 mode 0. Null-guarded without a sequencer (tests; OpenMA) |
| `ParticleEmitter::renderSprites` | `0x002112f0 mgFX::ParticleEmitter::RenderSprites` | deviation | needs a material; buffers (re)built when not built or the capacity is below the live count (rate and lifetime kept); buffer frame & 1 given to the batch and locked (flags 2); up to the capacity, in deque order, {x, y, z, size, B G R A}, the statistic +0x10 per sprite; unlocked; range (0, min(n, capacity)); renderer slot 32. A hole (a null slot, which the original reads through) is written as an empty vertex; OpenMA draws the blended state (frame rate) |
| `ParticleEmitter::renderMeshes` | `0x00210d60 mgFX::ParticleEmitter::RenderMeshes` | deviation | x87, store by store: the camera's transform, its direction negated and up into Matrix4::FromDirectionUp, the shader's basis; the mesh's material (slot 9 read and unused); the blend from 0x27 (1 additive 3, 2 alpha 2, else 1) set only when it differs, with the scene root's render-state bits 5-6 (3: |= 0x60, else &~0x40 |= 0x20) and mask |= 4; EnsureVertexBuffers; the camera position; per particle: d = float(p - eye) per axis; for a 4-vertex mesh with a sprite distance, d2 = (dx dx + dy dy) + dz dz unrounded against the u32 distance (FILD + 2^32): at or beyond it (or NaN) a sprite of the colour halved by FISTP(c * 0.5f) and size float(float(sqrt(2) 4.18f) * size) (+0x10 up), otherwise the shader (position, size, roll, colour with alpha FISTP(override) when the override is > 0) and the mesh drawn (slot 32 the first time, 33 after; +0x14 up); the sprites drawn after (material set, range, slot 32, material cleared); the shader unbound, material and mesh released. OpenMA: holes skipped (the original reads through them), sprite writes bounded by the capacity (the original writes past the buffer), null material or camera guarded while units E04, E05 are pending; the blended state drawn (frame rate) |
| `NodeParticleEmitter::NodeParticleEmitter`, `~NodeParticleEmitter` | `0x00211c10`, `0x00211cc0` (scalar deleting), `0x00211940` | verified | the node deque (`0x00211830`, `0x002117b0`, `0x00211912`: STLport's, replaced by std::deque); the destructor destroys every node (slot 4) unless the teardown byte 0x5253e0 is set |
| `NodeParticleEmitter::setTeardown`, `teardown` | the byte `0x005253e0` | verified | set by Game::UnloadLevel (G02) around the level scene's end; OpenMA's ~World (G02) sets it the same way when it ends a level scene that is still up (quitting or relaunching during a session) |
| `NodeParticleEmitter::render` | `0x000117e0` | verified | /OPT:ICF `ret` |
| `NodeParticleEmitter::setParameter` | `0x00211500 mgFX::NodeParticleEmitter::SetParameter` | verified | x87: 0x1f FISTP into +0x5c, the sequencer's model (no -1 test), its shadow off; the rest Emitter's. Assembly read |
| `NodeParticleEmitter::emit` | `0x00211690 mgFX::NodeParticleEmitter::Emit` | verified | Emitter::emit, then the blend (0 or other 1, 1 3, 2 2) and every particle synchronised with the node at its deque index |
| `NodeParticleEmitter::allocParticle` | `0x00211ce0 mgFX::NodeParticleEmitter::AllocParticle` | deviation | Emitter's, then a clone of the model (slot 7) at the particle (slot 30), its render state mask |= 0x142, bits &~0x410 |= 0xc, alpha 0 (slot 33), added to the scene, pushed, +0x1c up. Without a model the original faults on the null node; OpenMA keeps a null node (the retail data gives every type-1 emitter a model) |
| `NodeParticleEmitter::freeParticle` | `0x00211a30 mgFX::NodeParticleEmitter::FreeParticle` | verified | the node at the particle's deque index destroyed (slot 4) and its slot null, Emitter's, +0x1c down. Taking the oldest particle pops only the particle deque, so the two deques then pair shifted, as in the original |
| `NodeParticleEmitter::popDeadFront` | `0x00211b10 mgFX::NodeParticleEmitter::PopDeadFront` | verified | both fronts popped together |
| `NodeParticleEmitter::syncParticleNode` | `0x00211570 mgFX::NodeParticleEmitter::SyncParticleNode` | verified | x87: position (slot 30); SetEuler(yaw P4, pitch P3, roll P5) (slot 31); uniform scale (slot 32); the node's render state with the blend and, when A * 1/255 (unrounded) is not < 0.0 and not > 1.0, that alpha (A = 255 gives a little more than 1 and keeps the node's); slot 33; UpdateTransforms(false) |
| `OrientedMeshEmitter::OrientedMeshEmitter`, `~OrientedMeshEmitter` | `0x00211dd0`, `0x00211f00` (scalar deleting), `0x00211e50` | verified | as the type-0 emitter's |
| `OrientedMeshEmitter::update`, `render` | `0x00211ee0`, `0x00212360` | verified | the sequencer's +0x18 cleared; meshes when enabled, not empty and mode 2; the frame counter up |
| `OrientedMeshEmitter::setParameter` | `0x00211f90 mgFX::OrientedMeshEmitter::SetParameter` | verified | as the type-0 emitter's with an OrientedParticleShader (add-referenced) when the model has a mesh; that mesh is not released (sic); no mesh leaves mode 2. Assembly read |
| `OrientedMeshEmitter::findFirstMeshNode` | `0x00211f20` | verified | the same code as 0x00210b30 (called) |
| `OrientedMeshEmitter::renderMeshes` | `0x00212120 mgFX::OrientedMeshEmitter::RenderMeshes` | deviation | the shader bound, the material's blend (0 or other 1, 1 3, 2 2) set every time with the root's bits 5-6, the camera position read and unused; per particle +0x18 up, position, size, Euler and the colour dword to the shader, slot 32 then 33; unbound and released. OpenMA: holes skipped, null material guarded while pending, the blended state drawn |

### Particle shaders

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `BillboardParticleShader::BillboardParticleShader` | `0x00212ab0` | verified | roll 0, size (0, 0, 0, 1), identity basis, white; the renderer's program (slot 59) for the FVF and 0x350d68 held, its creation reference dropped |
| `~BillboardParticleShader` | `0x002129c0` (scalar deleting), `0x00212990` | verified | |
| `BillboardParticleShader::clone` | `0x00212b60 mgFX::BillboardParticleShader::Clone` | verified | 0x80 bytes of the vertex-shader heap, copy (slot 5), released and null when it fails; true |
| `BillboardParticleShader::copyFrom` | `0x002129e0 mgFX::BillboardParticleShader::CopyFrom` | verified | VertexShaderRef's copy, then roll, size, basis, colour |
| `BillboardParticleShader::slot6`, `OrientedParticleShader::slot6` | `0x00011690` | verified | /OPT:ICF `return true` |
| `BillboardParticleShader::apply` | `0x00212c30 mgFX::BillboardParticleShader::Apply` | verified | c80 the size; c0-c3 transpose((RotationZ(roll) x basis) x view-projection); the fog read and unused; c16 (R, G, B as float(c / 512), A float(c * 0.0019569471f)); c17 (0.5, 0, 0, 0) |
| `BillboardParticleShader::setBasis`, `setSize`, `setPosition`, `setColor`, `setRoll` | `0x002129a0`, `0x00212a50`, `0x00212a70`, `0x00212a90`, `0x00071690` | verified | the basis's 16 floats; (s, s, s, 1); the basis's row 3; the four bytes; +0x10 (an /OPT:ICF setter) |
| `OrientedParticleShader::OrientedParticleShader` | `0x00212e60` | verified | no light direction, powers 16 and 4, scales 1 and 0.3f, grey 0x80, c5 (1, 4), unlit; FVF 0x1003 and program 0x350e10 |
| `~OrientedParticleShader` | `0x00212f20` (scalar deleting), `0x00212e10` | verified | |
| `OrientedParticleShader::clone` | `0x00212f40` (named maybe_...Clone) | verified | 100 bytes; as the billboard's |
| `OrientedParticleShader::copyFrom` | `0x00213000 mgFX::OrientedParticleShader::CopyFrom` | verified | VertexShaderRef's copy, then the lighting, colour, c5 and the lit flag |
| `OrientedParticleShader::setPosition`, `setEuler`, `setColor`, `setSize` | `0x00212e20`, `0x00212e40`, `0x00213080`, `0x002130a0` | verified | the colour from a dword (blue low); true |
| `OrientedParticleShader::apply` | `0x002130c0` (named maybe_...Apply) | verified | x87, store by store: the camera's position; the world matrix read and then overwritten (sic) by RotationX, RotationY and RotationZ in turn (each makes a new matrix), so RotationZ(roll) is inverted for the eye vector float(eye - p) rotated by it; the camera-facing basis likewise overwritten by the three rotations (sic), the particle's position as row 3, times view-projection, transposed into c0-c3; c4 the eye vector before normalisation; lit: Vector3::Normalize, dot = (z lz + y ly) + x lx stored as a float and compared unrounded: not below 0 (or NaN) pow(dot, front) * front scale, else pow(float(|dot|), back) * back scale; c5 (+0x30, float(+0x34 * 0.5f), float(highlight), 0); c16 (R, G, B / 512, A / 255); c17 (0.5, 0, 0, 0); c80 the size. FPATAN/F2XM1 in Math::Pow: ulp-level |

### The effect scene node

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `SceneNode::SceneNode(renderer, scene, manager)`, `init` | `0x0020ea10 mgFX::SceneNode::SceneNode`, `0x0020e530` (named Init) | verified | type 9, not stopped, SetCollidable(false, 1), SphereVolume(origin, 5) as the volume; with a sequencer its owner and holder |
| `SceneNode::SceneNode()` | `0x0020eab0` (named SceneNodeDefault) | verified | Init(0, 0, 0) |
| `SceneNode::~SceneNode` | `0x0020e9f0` (scalar deleting), `0x0020e790`, `0x0020e7a0` (the +0x14 and +0x160 thunks), `0x0020e700` | verified | the sequencer destroyed by the manager (+0x170) |
| `SceneNode::operator new` | the heap creation inlined in `0x0020eb60` | verified | "mgFX\SceneNode" (0x5253f4), flag 0x1000 |
| `SceneNode::loadEffect` | `0x0020e660 mgFX::SceneNode::Load` | verified | the manager's LoadSequencer (false on failure), the slots, the listener (+0x164), the owner, the holder (the parent), Start when asked, the drift zeroed |
| `SceneNode::copyFrom` | `0x0020e1e0 mgFX::SceneNode::CopyFrom` | verified | SceneNode's copy (result ignored), +0x17c..+0x188 and the renderer, scene, manager; a new sequencer (0x270 bytes, "mgFX\Sequencer") cloned from the other's, owned, added to the manager; the slots; true. No listener (fx.md 14.9) |
| `SceneNode::clone` | `0x0020eb60` (named CreateInstance) | verified | the default constructor, then slot 9 |
| `SceneNode::getInterface` | `0x0020e410` (an /OPT:ICF body) | verified | id 1: the render item (+0x160) |
| `SceneNode::destroyTree` | `0x0020e7b0` (named OnRemove) | deviation | stopped: SceneNode::DestroyTree. Otherwise event 2 (Stop), stopped, a plain SceneNode (0x160) at the parent's world position (or this node's) after this node detaches, added to the scene (1, 1), this node its child, the sequencer's holder it and its owner null. OpenMA: no scene, no AddToScene (the original reads it unchecked) |
| `SceneNode::computeWorldMatrix` | `0x0020e910` (named UpdateWorldTransform) | deviation | the base's; the world position into the slots 0-2 (when there are slots) and the sequencer's +0x1c8; Transform::SetMatrix of the world matrix copied into +0x1e0; event 1; the base's result. OpenMA: nothing for a null sequencer (the original writes through it) |
| (slot 36) | `0x0020e520` | verified | a jump to SceneNode::UpdateBounds: the base's slot is kept |
| `SceneNode::render` | `0x0020ec10` (named Render) | deviation | unless the renderer's camera (slot 37) is orthographic (camera slot 12): the world matrix the static identity (0x525400) and the sequencer drawn; true. OpenMA: nothing without a renderer |
| `SceneNode::prepare`, `renderShadowVolume`, `renderProjectedShadow`, `renderLightmapPass`, `isTransparent` | `0x002134c0`, `0x00203230`, `0x00071750`, `0x00011690`, `0x00011690` | verified | /OPT:ICF `return true` bodies |
| `SceneNode::onSequencerEvent` | `0x0020e320 mgFX::SceneNode::OnSequencerEvent` | verified | event 2: stopped (`ret 0x10`: four arguments) |
| `SceneNode::start`, `triggerEvent` | `0x0020e340`, `0x0020e330` | verified | Start only with a sequencer; TriggerEvent unchecked |
| `SceneNode::setEmitterVelocity`, `getEmitterVelocity` | `0x0020e350`, `0x0020e3a0` | verified | emitter `index`'s +4 slots 2 / 1 with 0x11-0x13 |
| `SceneNode::setDriftVelocity` | `0x0020e3f0` | verified | the sequencer's +0x20 (unchecked) |
| `SceneNode::setEmissionRate`, `emissionRate` | `0x0020e440`, `0x0020e4a0` | verified | parameter 0 of every emitter (the count read again each time); the last emitter's rate, 0.0f without one |
| `SceneNode::markStopped`, `isFinished` | `0x0020e500`, `0x0020e510` | verified | +0x18c; the sequencer's +0x1bd |
| `SceneNode::setRainIntensity` | the field +0x190 | verified | written by MAModSubObjectEffect (G22); not copied |
| `SequencerListener` | vtable 0x31fba8 | verified | one pure slot (event, 0, 0, 0) |

### OpenMA

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Particle::keepPrevious`, `resetPrevious`, `drawState`, `bornFrame`; `Emitter::drawnFrame`, `drawnParticle` | none | openma | the frame-rate blend of the drawn state, an attached emitter's particles (newborn ones included) drawn with the effect's drawn node (see above) |
| `SceneNode::from` | none | openma | the cast the game's effect callers make |
| `Emitter::addStat`, `setStat`, the null-sequencer guards | none | openma | an emitter or effect node made without a sequencer or manager (the unit tests) reads zeros and counts into nothing; the original always has one |

## Pending (calls into units not ported yet)

None: the sequencer's fields and functions and the manager's (unit E11),
and the meshes and vertex groups (unit E04), are called directly since the
wave 3 merge, which deleted `E12Pending.h/.cpp`. The parameter interface's
QueryInterface takes the id by address (`const std::uint32_t*`), as unit
E11's review read in RunTrack. The render statistics are
`Sequencer::Stat`.

Called directly: E07's SceneNode and SceneMgr (AddToScene, the root, the
transform slots, CloneTree, DestroyTree, SetCastShadow, the render state),
E08's Object3D::GetMesh, E18's Sphere and SphereVolume, E03's renderer
(Renderer::Get, the camera, the vertex groups, mesh creation and drawing,
SetWorldMatrix, GetWorldMatrix, the vertex-shader constants, GetFog), its
VertexShaderRef and the material base (unit E05's materials through it),
E01's heaps and free-memory sample, the game timer, core's Transform and
Matrix4 (FromDirectionUp, RotationX/Y/Z, Invert, the 3x3 rotation, the
products) and Math (Sin, Pow, Abs, SqrtClamped, FastExpSSE), and the CRT
rand stream.

Replaced here, the stubs gone: G02's ParticleModule and StdCtrlModule
constructors and destructors and the teardown byte (World::InitFX, the World's
destructor, Game::UnloadLevel), and G22's effect-node calls (the effect
modifiers: SetEmissionRate, GetEmissionRate, SetDriftVelocity, MarkStopped,
IsFinished, Start, TriggerEvent, the sequencer at +0x16c, the rain intensity
at +0x190, Emitter::SetAlphaOverride).

## The laser hits' discs (original behaviour)

A pulse laser hit on the ground or on water draws, for its first five or
six game frames, a hard-edged disc of one colour (pure green in the first
frame, then white), cut flat where the ground hides its lower half, and
then breaks up into green sparks. The visual audit of the second rendering
round took these for a texture or decode fault. They are the original's
own sums, traced on 2026-12-11 (`OPENMA_DEBUG_XGFX_TRACE` with every point
of a point list, `OPENMA_DEBUG_XGFX_SKIP=Shared_Spark` to leave the sparks
out: the discs go away on both backends and nothing else does):

* `PulseLaser_Hit_L1.mtb` (the hit's entity) runs
  `PulseLaser_Hit_L1_Sparks.cfx`: one type-0 emitter in sprite mode
  (`Shared_Spark.tif`, R5G6B5 64x64, additive) at 600 particles a second,
  lifetime 0.5 s, **no spawn box**, velocity (0, 3, 0) jittered by +-3,
  gravity 17, size an exponential fade 2 -> 0.2, colour fades 255 -> 0
  (red, blue) and 255 -> 254 (green), alpha 255, stopped by event 2 at
  100 ms. So 20 particles a game frame for three frames, each frame's 20
  born on one point with one size and colour (Emit `0x0020f920`: the spawn
  box is 0; new particles are drawn before they are first updated). The
  exponential fade starts 0.3 % past its first value (fx.md 6), so red and
  blue are 255.77 at birth, which the inline `FISTP` rounds to 256 and the
  byte keeps as 0: the newborns are pure green.
* RenderSprites (`0x002112f0`) copies the colour bytes as they are (the mesh
  path's point-sprite fallback halves them, `0x00210d60`); the particle
  program (`0x00345cb0`) moves `v2` to `oD0` unchanged (the c80 = (0.5, 1,
  0, 0) that PointSpriteMesh's bind sets is not read by it); the material's
  stage (BaseMaterial `0x0003fd90`, on stage 3 for point sprites) is
  MODULATE2X of texture and diffuse; the back buffer is X8R8G8B8
  (`0x000336b0` depth mode 0, `0x000370b0`). A spark therefore adds
  `min(2 x colour x texel, 1)` to the target.
* `Shared_Spark.tif` (all six copies have the same texels) is a soft glow
  whose black surround is dithered: texels of 1/63 green and 1/31 red and
  blue reach out to about 90 % of its radius. One sprite leaves them
  invisible; 20 to 60 sprites on the same few pixels add them up past 1, so
  the whole round area saturates and its rim is a hard edge. The sparks stay
  within their own width of the hit for the first 0.2 s, then fall apart.

`test_retail_fx.cpp` (PulseLaserHitSparksStartOnOnePoint) keeps these facts:
20 new particles a frame for three frames, on the hit, pure green, 2.005
wide, white a frame later, and never farther from the hit than the widest
sprite for 0.2 s. Not ported, so not a difference here: the console's free
memory, which the port does not emulate (E01, `mem::availablePhysicalMemory`)
and which below 1.6 MB would lower the 20 a frame; and the NV2A's point size
limit of 64 back-buffer pixels, which only hits closer than about 15 m.

## Missing

| MA | What | Needs |
| --- | --- | --- |
| the effects on screen | the vertex buffer pool (the vertex groups have no memory until it is ported) and the game's ResourceCache that makes the effect nodes | the pool (unassigned between E04 and E05), G27 |
| `dumpState` (port plan 4.5) | field dumps in offset order | a `core::StateWriter` |

## Tests

* `test_fx_controllers.cpp`: the three curves (values from the listing's
  order and stores, the rand() each draws, the NaN and boundary cases), the
  StdCtrl module.
* `test_fx_emitter.cpp`: the pool (LIFO, nulls handed out again), the
  parameter table (fx.md 7.4: copies, FISTP ties to even, flags, ignored
  ids), UpdateParticle step by step with hand-worked values (both
  deceleration clamps, Y's unrounded first difference, death at exactly 1,
  NaN ages, attachment, colour wrap), Emit (count, 12 draws per particle, the
  walked emission point, the initial state, world-axis jitters, the low-rate
  wait, the memory throttle), UpdateParticles (ageing, radius, freeing),
  taking the oldest particle, the destructor's holes, the node emitter, the
  frame-rate blend.
* `test_fx_scenenode.cpp`: the effect node (type, volume, interface,
  removal under a placeholder at the parent's position, stopping, clone) and
  the two shaders' state and copies (in a child process: Renderer::Get marks
  the renderer singleton used for the process).
* `test_retail_fx.cpp` (game data): all 223 distinct `.cfx` files build
  their controllers and emitters through the modules (2 rand() per
  exponential fade) and take their track-0 parameters, every controller
  binding being a per-particle curve (0x10-0x17); BD_DustBurst_MD (Mission01)
  for 60 game frames: 9 particles, 12 rand() each, the alpha and size curves
  against their linear fades frame by frame, all back in the pool;
  PulseLaser_Hit_L1_Sparks (Mission01): the stacked, wrapped newborn sparks
  of "The laser hits' discs".

## Corrections to the maps and names

* fx.md 7.2-7.6 confirmed by the assembly; additions: an emitter's
  destructor gives its holes back to the pool as nulls (the free list can
  hand out null; the count counts them); the sine's noise term is stored as a
  float before the sine; the exponential fade's constructor jitter has no
  half-width term; SyncParticleNode's alpha test makes A = 255 keep the
  node's alpha; the oriented shader's Apply throws its world matrix and its
  facing basis away (only RotationZ(roll) survives); the type-2 SetParameter
  leaks the mesh it tests.
* `_merged.tsv`: 0x0020e520 is a jump to SceneNode::UpdateBounds (slot 36);
  0x0020d810 is the module's GetControllerTypeInfo (the name fits); 0x002102d0
  and 0x00035c70 (named FreeVertexBufferList) are STLport's deque teardown;
  0x00071690 (named MoeTreeNode::SetChild) is an /OPT:ICF store at +0x10
  (here the billboard shader's roll); 0x0020dd80 ParticleModule::InitPool
  belongs to this unit.

## Summary

111 rows: verified 96, fixed 0, deviation 12, inferred 0, open 0, openma 3.
All 153 functions of the unit ported or replaced (the STLport deque and
vector helpers by std::deque and std::vector), plus 0x0020dd80.
