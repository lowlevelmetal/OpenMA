# Parity record: G26 (sub-object modifiers D: physics, blink, orient, rotate, sound)

## Scope

Unit G26 of the port plan: five sub-object modifiers of the .MTB trees on
G22's MAModSubObject. MAModSubObjectPhysics makes the collapse pieces of
buildings and the debris of wrecks fall with an embedded physics body and
removes them on the ground (the most common modifier of the shipped trees
after the effect modifier); MAModSubObjectBlink blinks a node;
MAModSubObjectOrient holds chosen Euler angles of a node; MAModSubObjectRotate
spins a node or swings it within arcs; MAModSubObjectSound is a 3-D voice at
a node that the original never creates.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/subobj/MAModSubObjectPhysics.h/.cpp` | 199 / 326 | P | MAModSubObjectPhysics (0x3b4 bytes; the body at +0xe0), and the message receiver 0x15f970 that 14 classes share |
| `src/game/subobj/MAModSubObjectBlink.h/.cpp` | 90 / 112 | P | MAModSubObjectBlink (0x100 bytes) |
| `src/game/subobj/MAModSubObjectOrient.h/.cpp` | 71 / 106 | P | MAModSubObjectOrient (0xf8 bytes) |
| `src/game/subobj/MAModSubObjectRotate.h/.cpp` | 84 / 131 | P | MAModSubObjectRotate (0x11c bytes) |
| `src/game/subobj/MAModSubObjectSound.h/.cpp` | 104 / 138 | P | MAModSubObjectSound (0x104 bytes) |
| `src/game/subobj/RegisterG26.cpp`, `G26.regunit` | 26 / 1 | P | the five classes' factories |
| `src/game/subobj/G26Pending.h/.cpp` | 36 / 18 | O | the stubs of G26's calls into code not ported yet |
| `tests/game/subobj/test_subobj_g26.cpp`, `test_retail_subobj_g26.cpp` | 713 / 235 | O | unit tests; the retail test is gated on `OPENMA_GAME_DATA` |

Original address ranges: 0x15f710-0x15f78d, 0x15f970-0x15fc66,
0x160040-0x161936, 0x161a00-0x161bd3, 0x161d80-0x162526,
0x162610-0x16270e, 0x1628e0-0x1630b6, 0x163250-0x1633be,
0x163810-0x1647c6, 0x1647f0-0x1647f6, 0x1648d0-0x164967,
0x164a30-0x164c9e, 0x164e60-0x1656f6, 0x235ef0-0x235f88 (76 functions; the
editor slots 16-18 of each class are outside the unit).

Classes: MAModSubObjectPhysics (vtables 0x30bd98, 0x30bd90 at +0x20,
0x30bd88 at +0x24, 0x30bd80 at +0xc4), MAModSubObjectBlink (0x30c118..),
MAModSubObjectOrient (0x30c3a0..), MAModSubObjectRotate (0x30c4f8..),
MAModSubObjectSound (0x30c9b0..). Each class's slots were read from its
vtable (local/re/index/vtables.tsv) and overridden on G22's MAModSubObject:
slot 23 (+0x5c, `isActiveNow`) is the per-class work (their Update). Slots
whose body is shared with the parent are inherited and cited in the headers:
slot 2 0x1647d0 (ResolveTemplate, the parent's answer), slot 3 0x120790
(true), Physics' slot 4 0x122450 ("MAModSubObject": the class does not name
itself), slot 9 0x143510 (ResetShared, the parent's Reset: Orient, Rotate,
Sound), slot 10 0x1440e0 (OnRemoveShared), +0x24 slot 0 0x120940 (the
message's type read: Blink, Orient, Rotate, Sound). The editor slots 16-18
are not declared.

How it was read: every function with REA (pseudocode for the structure,
fresh or from the export of the same analysis profile), and the assembly for
every function that stores or compares a float or where the pseudocode hides
an argument: 0x15fa90, 0x15fb90, 0x15f970, 0x160040, 0x1601e0, 0x160390,
0x160490, 0x1605d0, 0x1606d0, 0x161b60, 0x161d80, 0x1628e0, 0x1638c0,
0x1648e0, and the tails of 0x160fa0 and 0x1652b0 (the LoadProperties answer:
the parent's, AL untouched after the Delay block). Bytes with REA read_bytes:
the constants 0x30c060 (0.125f), 0x30c064 (8.0f), 0x34d2a8 (5.0f), 0x2e8678
(0.1f), 0x2ea128 (0.017453292f) and the keys 0x30c4ac..0x30c4bc ("SetZ",
"SetY", "SetX"). The class ids are the registry's (slots 240-244).

x87: the unit has no `x87_review` entries; the stores were checked in the
assembly all the same (notes on the rows): Reset stores 1 - r * 0.125 once;
Start's kick adds 5 * dir.x and 5 * dir.y unrounded but rounds 5 * dir.z to
float before its sum; StepRotation compares the float angles with the float
limits (the -max of roll spilled as a float, exact) and rounds each
degrees-to-radians product to float as an argument; the debris checks
compare the x87 terrain height (+ 0.1, + MinimumY) with the float y; the
fade computes alpha - frameDt (double) * rate in x87 and rounds it once as
SetAlpha's argument; Orient rounds each angle * 0.017453292f; Rotate rounds
each frameDt * speed + angle to float and compares the rounded value, and
compares |speed| unrounded with |arc speed| rounded to float.

Frame rate (port plan 4.11): the modifiers run in game frames only (the
Update pass); what they change (node positions, rotations, visibility and
render-state alpha) belongs to scene nodes, whose drawn matrices E07 blends.
The debris alpha and the blink visibility change once per game frame and are
drawn as they are (no drawn state of their own).

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAModSubObjectPhysics::MAModSubObjectPhysics` | `0x0015fa90 MAModSubObjectPhysics::MAModSubObjectPhysics` | deviation | percentages, limits, angular speed and accel, Delay 0; not started; UseGravity 1; MinimumY -10; coefficient 0; timer 0; fade rates 0.75, 2.0; +0x3a1 0. The saved position, the mode and Velocity are left uninitialised by the original (heap contents) and are 0 here (inferred harmless: Reset sets the mode before any use, the data gives Velocity or the loader keeps the 0) |
| `MAModSubObjectPhysics::create` | `0x001603e0 MAModSubObjectPhysics::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap (E01): memory only. Likewise every Create below |
| `MAModSubObjectPhysics::~MAModSubObjectPhysics` | `0x0015fb70` scalar deleting, `0x0015f720` (the destructor), `0x0015fa80` (the listener's slot 0) | verified | the body's destructor, then MAModSubObject's |
| `MAModSubObjectPhysics::activate` | `0x0015fb90 MAModSubObjectPhysics::Reset` | verified | the parent's (false stops); a bound node: not started; editor -> mode 0; target exactly MAEffect or MAMech -> 0; a node with its own volume and world radius < 8 (ordered) -> 1 with coefficient float(1 - r * 0.125); otherwise 2. OpenMA guards (openma): a null target (the original calls IsExactly on it) and a null volume |
| `MAModSubObjectPhysics::copyFrom` | `0x0015f9a0 MAModSubObjectPhysics::CopyFrom` | deviation | unless keepIdentity: Velocity, MaxHeading, MaxPitch, MaxRoll, the three percentages, AngularSpeed, AngularAccel, UseGravity, the started flag, MinimumY; then the parent's. OpenMA: only from a MAModSubObjectPhysics (the original ignores its IsKindOf answer) |
| `MAModSubObjectPhysics::classInfo` | `0x0015f710 MAModSubObjectPhysics::GetClassInfo` | verified | descriptor 0x34d280 |
| `MAModSubObjectPhysics::targetLabel` | `0x0015f990` (unnamed) | verified | "Physics - Node" |
| `MAModSubObjectPhysics::isActiveNow` | `0x001606d0 MAModSubObjectPhysics::Update` | verified | node first, then the time window (0x122590); first call: started, Start; later: SetGravityDisabled(UseGravity), Step(frameDtMs 0x3645f8), StepRotation, SetPosition(body position), then (not editor) mode 1 small, 2 large, anything else CheckKillHeight. True |
| `MAModSubObjectPhysics::saveProperties` | `0x00160790 MAModSubObjectPhysics::SaveProperties` | verified | key order and types as listed in the header; Delay from StartTime (+0x74), not +0x390 |
| `MAModSubObjectPhysics::loadProperties` | `0x00160fa0 MAModSubObjectPhysics::LoadProperties` | verified | UseGravity and IsRunning default to 0, the rest to the fields; the parent's; a non-zero Delay -> StartTime and flag 0x1; the parent's answer |
| `MAModSubObjectPhysics::handleMessage` | `0x0015f970` (unnamed; +0x24 slot 0 of Physics, Shield, UVAnimate, MoveFX, CamShake, LensFilter, Show, AlphaFalloff, TreeRustle, TerrainHit, Position, KillEntity, Blend, Scale) | verified | the parent's (0x131b00, the type read), then the type read again: nothing. The other 13 classes (units G23-G25) behave the same by inheriting MoeEntity's |
| `MAModSubObjectPhysics::start` | `0x00160040 MAModSubObjectPhysics::Start` | verified | the node's local position saved and given to the body; SetTerrainFollow(mode == 1); no steering, no drive; SetCollisionCoeff, SetMass(1), SetMaxRotationSpeed(AngularSpeed), SetMaxRotationAccel(AngularAccel), SetTurnPercent(Heading%, Pitch%, Roll%, clamp); an exact MABuildingDestroyed target: GameRandom::Get (answer dropped) and Velocity += 5 * impact direction (x87: z product rounded first); free velocity = Velocity; the body's angles from GetEuler of the node's own rotation (not a copy) |
| `MAModSubObjectPhysics::stepRotation` | `0x001601e0 MAModSubObjectPhysics::StepRotation` | verified | limits at +max when !(AngularAccel < 0), at -max otherwise; a 0 limit is none (a NaN limit is "not 0" and never clamps); stores roll, heading, pitch; SetEuler2(each * 0.017453292f rounded); SetRotation |
| `MAModSubObjectPhysics::checkKillHeight` | `0x00160390 MAModSubObjectPhysics::CheckKillHeight` | verified | kill when terrain(world) + MinimumY >= world y (ordered) |
| `MAModSubObjectPhysics::updateSmallDebris` | `0x00160490 MAModSubObjectPhysics::UpdateSmallDebris` | verified | timer 0: the body's land-impact flag set; g = terrain > 0.1 ? terrain (asked again) : 0.1; timer = now + 700 when g + 0.1 >= local y or >= world y; timer < now: kill; else fade at 0.75 |
| `MAModSubObjectPhysics::updateLargeDebris` | `0x001605d0 MAModSubObjectPhysics::UpdateLargeDebris` | verified | timer 0: timer = now + 1000 when terrain >= world y; timer < now: kill; else fade at 2.0 |
| `MAModSubObjectPhysics::kill` | (part of `0x00160390`, `0x00160490`, `0x001605d0`) | verified | the parent's SetPendingDelete(1), World::Get and its scene manager read (dropped), the node's slot 4 (destroy with its children). OpenMA guard (openma): no parent, nothing marked |
| `MAModSubObjectPhysics::fade` | (part of `0x00160490`, `0x001605d0`) | verified | a copy of the node's render state: bits (b & ~0x14 \| 8) & ~0x400, mask \| 0x102, SetAlpha(alpha - frameDt * rate), SetRenderState |
| `MAModSubObjectBlink::MAModSubObjectBlink` | `0x00161890 MAModSubObjectBlink::MAModSubObjectBlink` | verified | off, Off/On 2500, the rest 0 |
| `MAModSubObjectBlink::create` | `0x00161a90 MAModSubObjectBlink::Create` | deviation | the C++ allocator |
| `MAModSubObjectBlink::~MAModSubObjectBlink` | `0x00161b40` scalar deleting, `0x00161900`, `0x00161a80` (the listener's) | verified | |
| `MAModSubObjectBlink::typeName` | `0x00161930` (unnamed) | verified | "MAModSubObjectBlink" |
| `MAModSubObjectBlink::activate` | `0x00161b60 MAModSubObjectBlink::Reset` | verified | GameRandom::Get before the fields; wait = Offset + (RandOffset ? RandMod(RandOffset) : 0) on the game RNG; the node hidden with its children |
| `MAModSubObjectBlink::copyFrom` | `0x00161a10` (unnamed) | deviation | Off, On, Offset, RandOffset, BlinkOnWhenDisabled whatever keepIdentity says; OpenMA: only from a MAModSubObjectBlink |
| `MAModSubObjectBlink::classInfo` | `0x00161880 MAModSubObjectBlink::GetClassInfo` | verified | descriptor 0x34d2b4 |
| `MAModSubObjectBlink::targetLabel` | `0x00161a00` (unnamed) | verified | "Blink - Node" |
| `MAModSubObjectBlink::isActiveNow` | `0x00161d80 MAModSubObjectBlink::Update` | verified | no time window; first time recorded (a game time of 0 records nothing); unsigned elapsed < wait waits; toggle when on and since > On, or off and since > Off; SetVisible(state, 1) |
| `MAModSubObjectBlink::saveProperties` | `0x00161e10 MAModSubObjectBlink::SaveProperties` | verified | "Blink Off Time", "Blink On Time", "Blink Offset", "Blink Rand Offset" uint32, "BlinkOnWhenDisabled" int32 |
| `MAModSubObjectBlink::loadProperties` | `0x00162150 MAModSubObjectBlink::LoadProperties` | verified | the same keys, defaults the fields |
| `MAModSubObjectOrient::MAModSubObjectOrient` | `0x001626a0 MAModSubObjectOrient::MAModSubObjectOrient` | verified | all 0 |
| `MAModSubObjectOrient::create` | `0x001629f0 MAModSubObjectOrient::Create` | deviation | the C++ allocator |
| `MAModSubObjectOrient::~MAModSubObjectOrient` | `0x001626f0` scalar deleting, `0x001624f0`, `0x00162690` (the listener's) | verified | |
| `MAModSubObjectOrient::typeName` | `0x00162520` (unnamed) | verified | "SubObject Orientation" |
| `MAModSubObjectOrient::copyFrom` | `0x00162620` (unnamed) | deviation | the angles and flags whatever keepIdentity says; OpenMA: only from a MAModSubObjectOrient |
| `MAModSubObjectOrient::classInfo` | `0x001624e0 MAModSubObjectOrient::GetClassInfo` | verified | descriptor 0x34d2dc |
| `MAModSubObjectOrient::targetLabel` | `0x00162610` (unnamed) | verified | "Orient - Node" |
| `MAModSubObjectOrient::isActiveNow` | `0x001628e0 MAModSubObjectOrient::Update` | verified | time window first, then the node; GetEuler of a copy; SetX/Y/Z replace yaw/pitch/roll by float(deg * 0.017453292f); SetEuler (0x1f5580) on the copy; SetRotation |
| `MAModSubObjectOrient::saveProperties` | `0x00162aa0 MAModSubObjectOrient::SaveProperties` | verified | Orientation vec3, SetX, SetY, SetZ int32 |
| `MAModSubObjectOrient::loadProperties` | `0x00162d60 MAModSubObjectOrient::LoadProperties` | verified | |
| `MAModSubObjectRotate::MAModSubObjectRotate` | `0x00163330 MAModSubObjectRotate::MAModSubObjectRotate` | verified | speed 0, the three arcs cleared |
| `MAModSubObjectRotate::create` | `0x00163810 MAModSubObjectRotate::Create` | deviation | the C++ allocator |
| `MAModSubObjectRotate::~MAModSubObjectRotate` | `0x001633a0` scalar deleting, `0x00163070`, `0x00163320` (the listener's) | verified | |
| `MAModSubObjectRotate::typeName` | `0x001630b0` (unnamed) | verified | "SubObject Rotate" |
| `MAModSubObjectRotate::copyFrom` | `0x00163260` (unnamed) | deviation | unless keepIdentity: +0xe0..+0x118 (speed and the arcs with their current speeds); OpenMA: only from a MAModSubObjectRotate |
| `MAModSubObjectRotate::classInfo` | `0x00163060 MAModSubObjectRotate::GetClassInfo` | verified | descriptor 0x34d304 |
| `MAModSubObjectRotate::targetLabel` | `0x00163250` (unnamed) | verified | "Rotate Node" |
| `MAModSubObjectRotate::helpText` | `0x001630a0` (unnamed) | verified | "Rotates the sub object over time" |
| `MAModSubObjectRotate::isActiveNow` | `0x001638c0 MAModSubObjectRotate::Update` | verified | node first, then the time window; the copy's Euler angles (copy constructor 0x11d5f0); free axis: float(frameDt * speed + angle); arc axis: arc speed = speed when it is 0 or Math::Abs(speed) != float(Math::Abs(arc speed)) (NaN: set), angle = float(frameDt * arc speed + angle), > end: end and -speed, else < start: +speed and start; SetEuler on the copy; SetRotation |
| `MAModSubObjectRotate::saveProperties` | `0x00163a30 MAModSubObjectRotate::SaveProperties` | verified | "Rotation Speed" vec3; Arc?Start, Arc?End float, Arc?Enabled int32 for X, Y, Z |
| `MAModSubObjectRotate::loadProperties` | `0x00164080 MAModSubObjectRotate::LoadProperties` | verified | |
| `MAModSubObjectSound::MAModSubObjectSound` | `0x00164a90 MAModSubObjectSound::MAModSubObjectSound` | verified | no voice, empty resource, 1 and 1000, +0xf8 and Delay 0, override, loop and first-frame set, not played |
| `MAModSubObjectSound::create` | `0x00164bd0 MAModSubObjectSound::Create` | deviation | the C++ allocator |
| `MAModSubObjectSound::~MAModSubObjectSound` | `0x00164c80` scalar deleting, `0x00164b60`, `0x00164b50` (the listener's) | verified | |
| `MAModSubObjectSound::typeName` | `0x001647f0` (unnamed) | verified | "MAModSubObjectSound" |
| `MAModSubObjectSound::onRemove` | `0x001647a0` (unnamed) | verified | a voice released (0) and cleared, then MAModSubObject::OnRemove |
| `MAModSubObjectSound::copyFrom` | `0x00164e60` (unnamed) | deviation | unless keepIdentity: the resource name (not onto itself), distances, override and loop flags; OpenMA: only from a MAModSubObjectSound |
| `MAModSubObjectSound::classInfo` | `0x00164790 MAModSubObjectSound::GetClassInfo` | verified | descriptor 0x34d32c |
| `MAModSubObjectSound::targetLabel` | `0x001648d0` (unnamed) | verified | "Sound Node" |
| `MAModSubObjectSound::helpText` | `0x00164b40` (unnamed) | verified | "Plays a sound at the sub object's position" |
| `MAModSubObjectSound::isActiveNow` | `0x001648e0 MAModSubObjectSound::Update` | verified | node first, then the time window; first-frame flag cleared; a voice: SetPosition(world position), Play once. The voice is never created by the original, so in retail only the flag changes |
| `MAModSubObjectSound::shouldRun` | `0x00164a30` (named maybe_MAModSubObjectSound::ShouldRun) | verified | the name is right (slot 24). Disabled: false; a target with a warning level that IsKindOf MACorporal: slot 26 == level; else true. OpenMA: a stand-in corporal answers 0 |
| `MAModSubObjectSound::saveProperties` | `0x00164ef0 MAModSubObjectSound::SaveProperties` | verified | SoundResource, SoundMinDist, SoundMaxDist, SoundOverrideDist, SoundLoop, Delay (from StartTime) |
| `MAModSubObjectSound::loadProperties` | `0x001652b0 MAModSubObjectSound::LoadProperties` | verified | the name up to its first NUL; Delay -> StartTime and flag 0x1; the parent's answer |
| `registerG26` | `0x00235ef0`, `0x00235f10`, `0x00235f30`, `0x00235f50`, `0x00235f70` StaticInit_Register_MAModSubObject{Physics,Blink,Orient,Rotate,Sound} | verified | the registry holds the class table (slots 240-244); the unit attaches the factories |
| `pendingG26::MATerrain_getHeight` | `0x000de590 MATerrain::GetHeight` | open | unit G17: 0 while pending (a flat terrain at 0) |
| `pendingG26::MABuildingDestroyed_getImpactDir` | `0x00126f40 MABuildingDestroyed::GetImpactDir` | open | unit G20: (0, 0, 0) while pending (no kick) |

Called directly (ported elsewhere): E16's MoePhysicsBody (Step,
SetGravityDisabled, SetTerrainFollow, SetSteerToAngle, SetDriveEnabled,
SetCollisionCoeff, SetMass, SetMaxRotationSpeed, SetMaxRotationAccel,
SetTurnPercent), E07's SceneNode (GetPosition, GetTransform,
GetWorldPosition, GetRenderState, SetVisible, SetPosition, SetRotation,
SetRenderState, DestroyTree, the volume), E03's RenderState::SetAlpha,
E02's SoundVoice (Release, SetPosition, Play), E15's modifier bases and
SetPendingDelete, G02's World (scene manager) and GameRandom, G04's
MACorporal (slot 26), G22's MAModSubObject (Reset, IsActiveNow, GetNode,
CopyFrom, Save/LoadProperties, OnRemove), core's Transform, MTRandom::RandMod,
Math::Abs, moe's Variant and PropertyBag.

Not ported (editor): the attribute slots 16-18 of each class (0x15f790,
0x15fc70, 0x15fe90, 0x161940, 0x161be0, 0x161cc0, 0x162530, 0x162710,
0x162810, 0x1630c0, 0x1633c0, 0x163670, 0x164800, 0x164ca0, 0x164970),
outside the unit's list.

## Corrections to the maps

- subobj.md 5.1 says Delay (+0x390) is unused: LoadProperties copies a
  non-zero Delay into the StartTime with timing flag 0x1, and SaveProperties
  writes Delay from the StartTime.
- subobj.md 5.1 says the MinimumY name is inferred from the key hash: the
  loader and saver use the literal string "MinimumY".
- subobj.md 5.1 Reset: the radius read is the node's bounding volume's world
  sphere (volume +0x10), taken only when the node has a volume of its own.
- UseGravity and IsRunning default to 0 when a record lacks them (not to
  the constructor's values), so a record without UseGravity falls.
  subobj.md 5.1 says all shipped pieces have UseGravity = 0: 10 of
  Mission01's 532 physics records set it (those pieces hang where they
  are: the flag disables the body's gravity).
- MAModSubObjectSound: its voice is never created (no writer besides the
  constructor and OnRemove), so the modifier plays nothing in retail
  (subobj.md 5.7 lists it as a 3-D voice).

## Missing

| MA | What | Needs |
| --- | --- | --- |
| `0x000de590` | the terrain height under a piece (flat 0 while pending) | unit G17 |
| `0x00126f40` | the destroyed building's impact direction (no kick while pending) | unit G20 |
| the target's model | a target that stands in for a class not ported yet (MABuilding, MAMech, ...) has no model: the modifiers bind nothing on it | units G05, G10, G20, ... |
| `dumpState` (port plan 4.5) | field dumps in offset order | a `core::StateWriter` |

## Tests

`tests/game/subobj/test_subobj_g26.cpp`: the factories; the constructors'
defaults; the type names, labels and help texts (Physics as
"MAModSubObject"); Physics' properties (UseGravity and IsRunning default to
0, Delay into StartTime and back) and CopyFrom; Reset's modes (radius 3 and
8, no volume, editor); Start's body set-up; StepRotation's limits on both
sides; the plan's integration test: two collapse pieces (a small one in mode
1, a large one in mode 2) over 200 fixed 33 ms game frames: they only fall,
the heading stays within its limit, the timers start at 700 and 1000 ms, the
alpha falls by exactly float(alpha - 0.033 * rate) per frame, and each piece
is removed on the first frame past its timer (sub-object marked for
deletion, node destroyed, modifier disabled); CheckKillHeight at -9.5 and
-10; the message receiver; Blink's wait and toggles at the exact
milliseconds and its random offset; Orient's chosen axes; Rotate's free
spin and arc swing over 12 frames; Sound's gate, update and properties.
`test_retail_subobj_g26.cpp` (gated): Mission01.mgf's 158 .mtb trees, every
record of G26's classes made as its class with its fields (532 physics, 22
blink, 41 rotate; no orient, no sound), activated and run three game frames
against a target without a model (Mission01's physics records: 525 with a
Velocity, 240 with a Delay, 6 with angle limits, 10 with UseGravity).

`tests/game/subobj/test_retail_subobj.cpp` (G22's) now limits its activation
checks to G22's classes: with G26 registered, the trees' Rotate modifiers are
real sub-modifiers whose Reset (the parent's) does not bind. G22's
`test_subobj_modifiers.cpp` now gives its effect modifier a default mgFX
node instead of a plain scene node: MAModSubObjectEffect casts its effect
to an mgFX node, and the plain node was read past its end, which crashed
`test_game` whenever earlier tests had left the heap dirty (the suite run in
one process; ctest runs each test alone).

## Review

An independent review re-read these functions with REA, the assembly for
each: the Physics constructor 0x15fa90 (it stores nothing at +0x354..+0x36c
or +0x3a0: the saved position, the mode and Velocity are left unset, as the
deviation row says), Reset 0x15fb90, CopyFrom 0x15f9a0, Start 0x160040,
StepRotation 0x1601e0, CheckKillHeight 0x160390, UpdateSmallDebris 0x160490,
UpdateLargeDebris 0x1605d0, Update 0x1606d0, LoadProperties 0x160fa0 (its
tail leaves AL as the parent's answer), the message receiver 0x15f970,
Blink's constructor 0x161890, Reset 0x161b60, Update 0x161d80 and CopyFrom
0x161a10, Orient's Update 0x1628e0 and CopyFrom 0x162620, Rotate's
constructor 0x163330, Update 0x1638c0 and CopyFrom 0x163260, Sound's
constructor 0x164a90, OnRemove 0x1647a0, Update 0x1648e0, ShouldRun 0x164a30
and CopyFrom 0x164e60, and the shared slots 0x1440e0, 0x1647d0, 0x143510,
0x120790, 0x120940 and 0x1433e0 (each forwards to the parent's or answers
true); the pseudocode of SaveProperties 0x160790 and 0x164ef0 (Delay from
the StartTime +0x74) and of LoadProperties 0x162150, 0x162d60, 0x164080 and
0x1652b0 (keys, offsets, Variant types, defaults); the five vtables 0x30bd80,
0x30c100, 0x30c388, 0x30c4dc and 0x30c994 slot by slot, including the
interfaces at +0x20, +0x24 and +0xc4; the constants 0x30c060, 0x30c064,
0x34d2a8, 0x2e8678, 0x2ea128, 0x2e8dc0, 0x2e83ac and the keys 0x30c4ac..; the
class-id globals against the registry (0x38905c.., 0x388de8 MAEffect,
0x387e8c MAMech, 0x388da0 MABuildingDestroyed, 0x387df4 MACorporal). Every
branch polarity (the `test ah` idioms, NaN included), every float store and
the operation order matched the port; no defect was found.

Frame rate (port plan 4.11): the fade writes the node's render-state alpha
once per game frame, and nothing blends it between game frames, so at drawn
rates above 30 Hz the alpha steps once per game frame. The blend of render
states belongs to the scene nodes (E07), not to this unit; the game logic
does not read the drawn value.

## Summary

66 rows (covering the 76 functions of the unit, the five static
registrations in one row, and the two pending stubs): verified 53, fixed 0,
deviation 11, inferred 0, open 2, openma 0; not ported 15 (editor, outside
the unit); missing 4.
