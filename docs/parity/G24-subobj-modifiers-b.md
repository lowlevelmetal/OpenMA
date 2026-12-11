# Parity record: G24 (sub-object modifiers B: elevator, diffuse, recoil, snap, heat sink, alpha falloff)

## Scope

Unit G24 of the port plan: seven sub-object modifiers of the .MTB trees on
unit G22's MAModSubObject. The rotation recoil (the 'Mechs' arms and guns,
4233 records in the level archives' .mtb files), the heat sink glow (1620),
the alpha falloff of lamps, beams and windows (1366) and the elevator (11)
are used by the data; the diffuse animation (never finished in the
original), the position recoil and the position snap are not.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/subobj/MAModSubObjectElevator.h/.cpp` | 110 / 170 | P | MAModSubObjectElevator (0x118 bytes) |
| `src/game/subobj/MAModSubObjectDiffuse.h/.cpp` | 83 / 101 | P | MAModSubObjectDiffuse (0xf8 bytes) |
| `src/game/subobj/MAModSubObjRecoil.h/.cpp` | 51 / 97 | M | the shared helpers: SignCrossed, the barrel type names; OpenMA: the easing step three functions inline |
| `src/game/subobj/MAModSubObjPosRecoil.h/.cpp` | 113 / 193 | P | MAModSubObjPosRecoil (0x114 bytes) |
| `src/game/subobj/MAModSubObjRotRecoil.h/.cpp` | 138 / 208 | P | MAModSubObjRotRecoil (0x118 bytes); its Reset also serves MAModSubObjRotSnap (unit G23) |
| `src/game/subobj/MAModSubObjPosSnap.h/.cpp` | 85 / 113 | P | MAModSubObjPosSnap (0x10c bytes) |
| `src/game/subobj/MAModMechHeatSink.h/.cpp` | 137 / 259 | P | MAModMechHeatSink (0x118 bytes) |
| `src/game/subobj/MAModSubObjectAlphaFalloff.h/.cpp` | 163 / 313 | P | MAModSubObjectAlphaFalloff (0x128 bytes) |
| `src/game/subobj/RegisterG24.cpp`, `G24.regunit` | 32 / 1 | P | the seven classes' factories |
| `src/game/subobj/G24Pending.h/.cpp` | 77 / 87 | O | the stubs of G24's calls into code not ported yet |
| `tests/game/subobj/test_subobj_modifiers_b.cpp`, `test_retail_subobj_b.cpp` | 832 / 235 | O | unit tests; the retail test is gated on `OPENMA_GAME_DATA` |

Original address ranges: 0x14eb10-0x14eba6, 0x14ecc0-0x14ee2e,
0x14f000-0x14fe16, 0x14fec0-0x150060, 0x1501c0-0x150816,
0x150930-0x150afe, 0x150e80-0x151b26, 0x151cd0-0x151f4e,
0x152090-0x1525d0, 0x152920-0x153b26, 0x153bd0-0x153cce,
0x153e30-0x154576, 0x154670-0x154826, 0x154aa0-0x155fe6,
0x1561c0-0x156372, 0x156750-0x158056, 0x235d30-0x235e08 (119 functions;
the editor functions in the gaps are not part of the unit).

Classes (vtables `primary`, `+0x20`, `+0x24`, `+0xc4`):
MAModSubObjectElevator (0x3093e0, 0x3093d4, 0x3093cc, 0x3093c4),
MAModSubObjectDiffuse (0x3096d8, 0x3096cc, 0x3096c4, 0x3096bc),
MAModSubObjPosRecoil (0x309898, 0x309890, 0x309888, 0x309880),
MAModSubObjRotRecoil (0x309b88, 0x309b80, 0x309b78, 0x309b70),
MAModSubObjPosSnap (0x309eb8, 0x309eac, 0x309ea4, 0x309e9c),
MAModMechHeatSink (0x30a008, 0x30a000, 0x309ff8, 0x309ff0),
MAModSubObjectAlphaFalloff (0x30a6d0, 0x30a6c4, 0x30a6bc, 0x30a6b4). Every
vtable was read with REA (read_bytes) and each class declares the slots it
overrides in slot order. Inherited slots are cited in the headers: slot 2
0x1647d0 MAModSubObject::ResolveTemplate (the parent's Validate), slot 3
0x120790 (true), slot 7 0x120950 / 0x122570 (MAModSubObject's tick: the
elevator, diffuse and alpha falloff have the first, the heat sink the
second; same body), slot 10 0x1440e0 (OnRemoveShared), slot 11 0x1433e0 /
0x11690 (true), slot 22 0x69c50 (the default help text: the recoil and snap
classes), slot 24 0x122bf0 (ShouldRun: all but the recoil classes), +0x24
slot 0 0x120940 / 0x131b00 / 0x15f970 (the message's type read, nothing
done). The editor slots 16-18 (DeclareAttributes, SetAttribute,
GetAttribute) are not declared.

How it was read: every function with REA. Pseudocode for the structure; the
assembly for every function that computes or stores a float or where the
pseudocode is unclear: 0x14f000, 0x150e80, 0x150ec0, 0x1510c0, 0x151d60,
0x1529d0, 0x152b10, 0x152ca0, 0x153ae0, 0x153e30, 0x154760, 0x154b80,
0x154c50, 0x156830, 0x1562a0, 0x156a10, 0x152090, and 0x37c20 (E03's
Vector3::Length, to place its rounding) and 0x145f00 (G22's helper, to
compare it with 0x156830). Constants with read_bytes: 0x2e98bc (2^32 as a
float), 0x2e9b94 (0.001f), 0x2e83ac (0.0f), 0x2e8dc4 (-1.0f), 0x34d0b4 and
0x3090c8 (0.0872665f, 5 degrees), 0x2ea128 (0.0174532924f). The class ids
0x387df4 (MACorporal) and 0x387e8c (MAMech) from the static-initialiser
table. Callers with procedure_callers / xrefs: ParseBarrelType 0x152090 and
0x152370 are called only by the editor's SetAttribute and GetAttribute
(0x150b00, 0x1525d0, 0x150c50, 0x152790), as the port plan's note says.

x87: the unit's `x87_review` list is empty; the one `_ftol` caller
(0x154c50) and every float store were checked in the assembly (notes on the
rows). Three functions (0x152b10, 0x152ca0, 0x153e30) inline the same
easing step, whose x, y and z components round differently (the compiler's
scheduling); `MAModSubObjRecoil::easeToward` reproduces it and a test pins
inputs where each component differs from the exact form or from rounding
every operation. The position recoil keeps x's step unrounded and rounds y
and z (0x150ec0, 0x1510c0).

Frame rate (port plan 4.11): the modifiers run in game frames (the Update
pass). What the elevator, recoil and snap classes move are scene nodes,
whose drawn matrices E07 blends. The heat sink and alpha falloff set their
shader's constants in game frames; they are drawn as set (no blending of
the pulse or the scaling factor between game frames), which is what the
original 30 Hz shows; blending them belongs with the shader (unit G23).

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAModSubObjectElevator::MAModSubObjectElevator` | `0x0014ed70` | verified | MaxSpeed 10.0f, MinSpeed 0.05f (0x3d4ccccd), three floor stops, 1500 ms, state 2 (choose), axis 1 (Y); the rest 0 |
| `MAModSubObjectElevator::create` | `0x0014f220 MAModSubObjectElevator::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap (E01): memory only. Likewise every Create below |
| `MAModSubObjectElevator::~MAModSubObjectElevator` | `0x0014eb20` (destructor), `0x0014ee10` (scalar deleting), `0x0014ed60` (listener slot 0) | verified | |
| `MAModSubObjectElevator::typeName`, `targetLabel`, `helpText`, `classInfo` | `0x0014eba0`, `0x0014ecc0`, `0x0014eb50`, `0x0014eb10` | verified | "MAModSubObjectElevator", "Elevator Translate - Node", "Simulates a moving elevator effect" |
| `MAModSubObjectElevator::activate` | `0x0014eb60` (slot 9) | verified | the parent's Reset, then the rest = the node's position. OpenMA: without a node the rest stays (the original reads through null) |
| `MAModSubObjectElevator::copyFrom` | `0x0014ecd0` (slot 14) | deviation | offset, floor stops, both speeds, next stop, current offset, delay and axis whatever keepIdentity says. OpenMA: taken from an elevator only (the original asks IsKindOf, ignores the answer and reads src's fields); the same guard in every CopyFrom below, as G22's |
| `MAModSubObjectElevator::isActiveNow` | `0x0014f000 MAModSubObjectElevator::Update` (slot 23) | verified | x87: assembly read. Outside the window or without floor stops: true. Waiting: until (now - stop time) >= FloorDelay (unsigned). Choosing: RandMod(FloorStop) of the game RNG (FILD + 2^32 when the sign is set) times YOffset / FloorStop (FILD), rounded once. Arrived when Abs(float(cur - next)) <= MinSpeed (NaN moves on): waiting from now, cur = next. Moving: seconds = float(frameDtMs (unsigned) * 0.001f); speed = float(next - cur); less than MinSpeed away it would become +-MinSpeed (never happens: the distance is above MinSpeed there); clamped to [-Max, Max] with ordered compares (NaN passes); cur = float(speed * seconds + cur). The node at rest + cur on the axis (0, 1, 2; another axis: the rest). OpenMA: without a node nothing is placed (the original calls through null) |
| `MAModSubObjectElevator::saveProperties`, `loadProperties` | `0x0014f2d0`, `0x0014f7f0` | verified | ElevatorYOffset, ElevatorFloorStop (int32), ElevatorMaxSpeed, ElevatorMinSpeed, ElevatorNextStop, ElevatorCurOffset (float), ElevatorFloorDelay (uint32), ElevatorAxis (int32), then the parent's |
| `MAModSubObjectDiffuse::MAModSubObjectDiffuse`, `~`, `create` | `0x0014fd80`, `0x0014fde0`, `0x0014fff0`, `0x0014ff30` (listener slot 0), `0x0014ff40 Create` | verified | all fields 0; Create: allocator deviation |
| `MAModSubObjectDiffuse::typeName`, `targetLabel`, `helpText`, `classInfo` | `0x0014fe10`, `0x0014fec0`, `0x0014fdd0`, `0x0014fd70` | verified | "MAModSubObjectDiffuse", "Diffuse - Node", "Modifier not implemented (Yet)" |
| `MAModSubObjectDiffuse::activate` | `0x00150010 MAModSubObjectDiffuse::Reset` | verified | the parent's; reset time = now; GameRandom::Get (made on first use) before the offset is looked at; begin = StartTime (+0x74) plus RandMod(DiffuseRndOffset) when the offset is not 0 |
| `MAModSubObjectDiffuse::copyFrom` | `0x0014fed0` | deviation | the colours, offset and ping-pong whatever keepIdentity says; guard as above |
| `MAModSubObjectDiffuse::isActiveNow` | `0x001501c0 MAModSubObjectDiffuse::Update` | verified | with a node the window is asked (its answer and the colours are unused) |
| `MAModSubObjectDiffuse::saveProperties`, `loadProperties` | `0x001501e0`, `0x00150490` | verified | DiffuseStartColor, DiffuseEndColor, DiffuseRndOffset (uint32), DiffusePingPong (int32, non-zero) |
| `MAModSubObjRecoil::signCrossed` | `0x00151d60 MAModSubObjRecoil::SignCrossed` | verified | x87: assembly read: a*d, b*e, c*f in that order, each unrounded and compared below 0 (C0 only: 0 and NaN are not below) |
| `MAModSubObjRecoil::easeToward` | the step inlined in `0x00152b10`, `0x00152ca0`, `0x00153e30` | openma | x87: assembly read: x = float(float(float(dx * s) * dt) + cur), y = float(float(dy * s * dt) + cur), z = float(float(dz) * s * dt + cur), dt the double 0x364600; one helper for the three copies (rows below) |
| `MAModSubObjRecoil::setBarrelType` | `0x00152090 MAModSubObjRecoil::ParseBarrelType`, `0x00151cd0` (the bit set or cleared) | verified | assembly read: _stricmp against the 15 names in order ("AutoCannon Light" bit 1 .. "Laser Pulse" bit 15; "Gause Heavy" so spelled); the first four inline, the others through 0x151cd0 (EAX the bits, CL the bit, DL on). Only the editor calls it |
| `MAModSubObjRecoil::barrelType` | `0x00152370` (unnamed; OpenMA: GetBarrelType) | verified | the bit of the name; only the editor calls it |
| `MAModSubObjPosRecoil::MAModSubObjPosRecoil`, `~`, `create` | `0x00150a60`, `0x00150780`, `0x00150ae0`, `0x00150a50` (listener slot 0), `0x00151010 Create` | verified | SnapTo and the rest 0, both speeds 4.0f, SnapInstant2 set; the current position is not set by the constructor (0 here; Reset sets it); Create: allocator deviation |
| `MAModSubObjPosRecoil::typeName`, `targetLabel`, `classInfo` | `0x00150810`, `0x00150990`, `0x00150770` | verified | "SubObject Recoil Position", "Recoil Pos - Node" |
| `MAModSubObjPosRecoil::update` | `0x001510c0 MAModSubObjPosRecoil::Tick` (slot 7) | verified | x87: assembly read: the parent's tick 0x122570; triggered: SnapOut; else with ShouldRun false and recoiling: SnapInstant1 to the rest at once, else along -SnapTo normalized (0x37c50) by frameDt * SnapSpeed (x's step unrounded, y and z rounded), at the rest when 0x150e80(float(cur - rest), SnapTo) says so; the node takes the position when there is one |
| `MAModSubObjPosRecoil::activate` | `0x001507b0 MAModSubObjPosRecoil::Reset` | verified | with a node, the rest and current position are its position |
| `MAModSubObjPosRecoil::copyFrom` | `0x001509c0` | deviation | without keepIdentity: SnapTo, both speeds, both instants, BarrelBits; guard as above |
| `MAModSubObjPosRecoil::isActiveNow` | `0x001509a0 MAModSubObjPosRecoil::Update` | fixed | assembly read: in the window: triggered; true either way (AL is set to 1 before the branch). The first port returned the window's answer (unobservable: the callers drop it) |
| `MAModSubObjPosRecoil::shouldRun` | `0x00150930 MAModSubObjPosRecoil::ShouldRun` | verified | an MACorporal target (IsKindOf 0x387df4): +0x108 bit 1 (fired this frame) and BarrelBits & (1 << (+0x10c & 31)); any other target or none: MAModSubObject's gate. Reads G04's MACorporal (accessors added) |
| `MAModSubObjPosRecoil::saveProperties`, `loadProperties` | `0x00151250`, `0x00151630` | verified | SnapTo (vec3), SnapSpeed, SnapSpeed2 (float), SnapInstant1, SnapInstant2 (bool), BarrelBits (uint32) |
| `MAModSubObjPosRecoil::signCrossed` | `0x00150e80` (named MAModSubObjPosRecoil::SignCrossed) | verified | x87: assembly read: (f*c + e*b) + d*a unrounded, true when <= 0 (NaN: false) |
| `MAModSubObjPosRecoil::snapOut` | `0x00150ec0 MAModSubObjPosRecoil::SnapOut` | verified | x87: assembly read: target = float(rest + SnapTo) per axis; SnapInstant2 there at once; else along SnapTo normalized by frameDt * SnapSpeed2 (x unrounded, y, z rounded), there when (-z*dz + -y*dy) + -x*dx <= 0 with d = cur - target unrounded and -SnapTo = SnapTo * -1.0f; there: recoiling, not triggered; the node takes the position |
| `MAModSubObjRotRecoil::MAModSubObjRotRecoil`, `~`, `create` | `0x00151e90`, `0x00151a90`, `0x00151f30`, `0x00151e80` (listener slot 0), `0x00152920 Create` | verified | SnapTo and the rest 0, the three axes enabled, both speeds 4.0f, SnapInstant2 set; the current angles not set by the constructor (Reset sets them); Create: allocator deviation |
| `MAModSubObjRotRecoil::typeName`, `targetLabel`, `classInfo` | `0x00151b20`, `0x00151d50`, `0x00151a80` | verified | "SubObject Recoil Rotation", "Recoil Rot - Node" |
| `MAModSubObjRotRecoil::update` | `0x00152ca0 MAModSubObjRotRecoil::Tick` | verified | x87: assembly read: the parent's tick 0x122570; triggered: SnapOut; else with ShouldRun false and recoiling: SnapInstant1 to the rest, else easeToward(rest, SnapSpeed), at the rest when Vector3::Length (0x37c20) of float(rest - cur) is below 0.0872665f or 0x151d60(rest - cur, -SnapTo); then ApplyAngles |
| `MAModSubObjRotRecoil::activate`, `resetAngles` | `0x00151ac0 MAModSubObjRotRecoil::Reset` (also MAModSubObjRotSnap's slot 9, unit G23) | verified | the parent's; with a node, the rest angles are GetEuler of the node's own transform (radians) and the current angles copy them. `resetAngles` takes the fields so that G23's RotSnap can call the same function |
| `MAModSubObjRotRecoil::copyFrom` | `0x00151dd0 MAModSubObjRotRecoil::CopyFrom` | deviation | without keepIdentity: SnapTo, both speeds, both instants, BarrelBits and the axis switches; guard as above |
| `MAModSubObjRotRecoil::isActiveNow` | `0x00151db0 MAModSubObjRotRecoil::Update` | fixed | assembly read: in the window: triggered; true either way, as the position recoil's (the first port returned the window's answer) |
| `MAModSubObjRotRecoil::shouldRun` | `0x00151cf0 MAModSubObjRotRecoil::ShouldRun` | verified | as the position recoil's (BarrelBits at +0x114) |
| `MAModSubObjRotRecoil::saveProperties`, `loadProperties` | `0x00152ea0`, `0x00153450` | verified | saved SnapTo, SnapSpeed, SnapSpeed2, BarrelBits, SnapInstant1, SnapInstant2, EnableX, EnableY, EnableZ; loaded SnapTo, the speeds, the instants, the axes, BarrelBits |
| `MAModSubObjRotRecoil::applyAngles` | `0x001529d0 MAModSubObjRotRecoil::ApplyAngles` | verified | x87: assembly read: without a node false; GetEuler of a copy of the node's rotation; each enabled axis float(cur * 0.0174532924f); SetEuler2 on a fresh transform; slot 13. The rest angles are radians while SnapTo and the current angles are degrees: the original mixes the units (only a node at rest away from zero shows it) |
| `MAModSubObjRotRecoil::snapOut` | `0x00152b10 MAModSubObjRotRecoil::SnapOut` | verified | x87: assembly read: SnapInstant2: SnapTo at once; else easeToward(SnapTo, SnapSpeed2), then e = SnapTo - cur with x, y rounded and z's difference unrounded in one factor of its square, SqrtClamped(float((ez*ez' + ey²) + ex²)) < 0.0872665f or 0x151d60(e, SnapTo): there; there: recoiling, not triggered; ApplyAngles |
| `MAModSubObjPosSnap::MAModSubObjPosSnap`, `~`, `create` | `0x00153c50`, `0x00153ab0`, `0x00153cb0`, `0x00153c40` (listener slot 0), `0x00153fc0 Create` | verified | SnapTo and +0xec 0, SnapSpeed 4.0f; Create: allocator deviation |
| `MAModSubObjPosSnap::typeName`, `targetLabel`, `classInfo` | `0x00153b20`, `0x00153bd0`, `0x00153aa0` | verified | "SubObject Snap Position", "Snap Pos - Node" |
| `MAModSubObjPosSnap::update` | `0x00153e30` (slot 7) | verified | x87: assembly read: the parent's tick; with ShouldRun false and snapped: easeToward(+0xec, SnapSpeed), there when SqrtClamped(float((dz² + dy²) + dx²)) < 0.0872665f (0x3090c8; unrounded differences); the node takes the position |
| `MAModSubObjPosSnap::activate` | `0x00153ae0` (slot 9) | verified | assembly read: the node's position goes to the current position +0xf8, not to +0xec, which nothing but the constructor writes: the snap eases back to the parent's origin. Kept (no shipped tree uses the class) |
| `MAModSubObjPosSnap::copyFrom` | `0x00153be0` | deviation | without keepIdentity: SnapTo and SnapSpeed; guard as above |
| `MAModSubObjPosSnap::isActiveNow` | `0x00153f70` (slot 23) | verified | in the window: current = SnapTo; with a node it takes it and the modifier is snapped. True |
| `MAModSubObjPosSnap::saveProperties`, `loadProperties` | `0x00154070`, `0x00154200` | verified | SnapTo (vec3), SnapSpeed |
| `MAModMechHeatSink::MAModMechHeatSink`, `create` | `0x00154680`, `0x00154aa0 Create` | verified | HeatScalingDelta 0.25f, HeatScalingRate 0.5f, sign 1, Specular Power 1, MaxScalingFactor 1, Test Heat Percent 0.3f (0x3e99999a), minimum colour R 0xe0 G 0x70 B 0 A 0xff, maximum R 0xe0 G 0 B 0 A 0xff, no shader; the colour +0xf8 not set by the constructor; Create: allocator deviation |
| `MAModMechHeatSink::~MAModMechHeatSink` | `0x001543d0`, `0x00154740`, `0x00154670` (listener slot 0) | verified | the shader's reference released (slot 3) |
| `MAModMechHeatSink::typeName`, `targetLabel`, `helpText`, `classInfo` | `0x00154560`, `0x00154570`, `0x00154450`, `0x001543c0` | verified | "MAModMechHeatSink", "'Mech Heatsink (VS) - Node", "Provides alpha-blending falloff with based on heat level to make a 'heat glow' for 'Mech heat sinks." |
| `MAModMechHeatSink::activate` | `0x00154760 MAModMechHeatSink::Reset` | deviation | assembly read: the parent's; a new ModifierShaderA (0x3c bytes from "GraphRend\VertexShaders", unit G23: pending, none yet) with one reference (slot 2); reset pending; true. OpenMA: the shader held before is released (the original overwrites it and leaks a reference on every Reset after the first; ShouldRun calls Reset whenever a 'Mech leaves the damage window); the meshes keep their own references |
| `MAModMechHeatSink::onRemove` | `0x00154b50 MAModMechHeatSink::OnRemove` | verified | bound: slot 29 (the answer dropped), unbound; then MAModSubObject's |
| `MAModMechHeatSink::copyFrom` | `0x00154460` | deviation | without keepIdentity: MaxScalingFactor, sign, Test Heat Percent, pulse, delta, rate, scale, the colours' R, G, B (not alpha), Specular Power, and when this one has a shader the other's with one more reference. OpenMA: guard as above; the other's shader taken only when it has one (the original AddRefs it unchecked), the old one released (leaked in the original) |
| `MAModMechHeatSink::isActiveNow` | `0x00154c50 MAModMechHeatSink::Update` | verified | x87, ftol: assembly read. Outside the window: a bound modifier asks its node and unbinds; true. No node: false. Reset pending: rebind (with a shader), sign 1, pulse 0. Fraction: a target IsKindOf MAMech (0x387e8c): 0.0f (0x2e83ac) while its defense is on (MAMover +0x188 bit 3) of the null-signature type (+0x1bc == 2), else heat +0x598 / effective maximum +0x590 unrounded; any other target: Test Heat Percent. Scale = float(fraction * MaxScalingFactor). R, G, B = min + low byte of _ftol(FILD(max - min) * fraction) (0x1d0a50, byte addition). StepClamp(pulse, rate, sign, float(-delta), 0) flips the sign (times -1.0f) at an end. First time: bind, cone off (+0x38), falloffs (2, 1) and (2, 0.5). The shader takes float(pulse + scale), the specular power and the colour bytes. OpenMA: without a shader nothing is bound or set (the original always has one) |
| `MAModMechHeatSink::saveProperties`, `loadProperties` | `0x00154eb0`, `0x00155620` | verified | "Specular Power", MaxScalingFactor (float); Minimum/MaximumHeatColor Red, Green, Blue (uint8); HeatScalingDelta, HeatCurrentScaleDeltaSign, HeatScalingRate, "Test Heat Percent" (float) |
| `MAModMechHeatSink::bindShaderToMeshes` | `0x00154b80 MAModMechHeatSink::BindShaderToMeshes` | verified | assembly read: an Object3D's meshes (GetMesh) take the shader (slot 7, the vertex group released); the colour takes the material's diffuse (slot 9's answer, all four bytes); material and mesh released. OpenMA: null meshes, vertex groups and materials passed over |
| `MAModSubObjectAlphaFalloff::MAModSubObjectAlphaFalloff`, `create` | `0x001561d0`, `0x00156750 Create` | verified | scaling factors 1 (original, current, maximum), 0 (minimum, delta), sign 1, Specular Power 4, no ping-pong, loop, delay or cone, falloffs (2, 1) and (2, 0.5); the colour not set by the constructor; Create: allocator deviation |
| `MAModSubObjectAlphaFalloff::~MAModSubObjectAlphaFalloff` | `0x00155e40`, `0x00156280`, `0x001561c0` (listener slot 0) | verified | the shader's reference released |
| `MAModSubObjectAlphaFalloff::typeName`, `targetLabel`, `helpText`, `classInfo` | `0x00155fd0`, `0x00155fe0`, `0x00155ec0`, `0x00155e30` | verified | "MAModSubObjectAlphaFalloff", "AlphaFalloff (VS) - Node", "Drops alpha based on specular power formula" |
| `MAModSubObjectAlphaFalloff::activate` | `0x001562a0 MAModSubObjectAlphaFalloff::Reset` | deviation | assembly read: the parent's; a new ModifierShaderA with one reference; **OrigScalingFactor = MaxScalingFactor**; reset pending; true. OpenMA: the previous shader released, as the heat sink's |
| `MAModSubObjectAlphaFalloff::onRemove` | `0x00156800 MAModSubObjectAlphaFalloff::OnRemove` | verified | as the heat sink's |
| `MAModSubObjectAlphaFalloff::copyFrom` | `0x00155ed0` | deviation | without keepIdentity: the original, maximum, minimum and current factors, delta, sign, ping-pong, loop, Specular Power, the shader (as the heat sink's), the cone axis and the four falloff values; ChangeScalingStartTime is not copied. Guards as the heat sink's |
| `MAModSubObjectAlphaFalloff::isActiveNow` | `0x00156a10 MAModSubObjectAlphaFalloff::Update` | verified | assembly read: outside the window a bound modifier unbinds; no node: true. Not bound: bind (the shader as it is), bound. Reset pending: rebind (with a shader), current = original, change time = ChangeScalingStartTime + now. From the change time (unsigned <=): StepClamp(current, delta, sign, min, max); at an end ping-pong flips the sign (times -1.0f), else a loop restarts at the original. The shader takes the current factor, the specular power, the colour; ConeAxis 0: cone off; 1-3: cone on with the unit axis (0x1946f0); other values: nothing; then both falloffs. True. OpenMA: without a shader nothing is bound or set |
| `MAModSubObjectAlphaFalloff::saveProperties` | `0x00156c70` | verified | "Specular Power", OrigScalingFactor, CurrentScalingFactor, MaxScalingFactor, MinScalingFactor, ScalingDelta, CurrentScaleDeltaSign (float), ScalingPingPong, ScalingLoop (int32), ChangeScalingStartTime (uint32), ConeAxis (int32), PosDPPower, PosDPFactor, NegDPPower, NegDPFactor (float) |
| `MAModSubObjectAlphaFalloff::loadProperties` | `0x001575b0` | verified | the same keys, with ScalingFactor (an older key) loaded into the maximum before MaxScalingFactor, and CurrentScalingFactor defaulting to the **maximum** (the original's) |
| `MAModSubObjectAlphaFalloff::bindShaderToMeshes` | `0x00156830 MAModSubObjectAlphaFalloff::BindShaderToMeshes` | verified | assembly read: the global light colour (World's SceneMgr), the directional colour: white in the editor, the environment's packed (0xd4ef0), and **the global colour without an environment** (unlike G22's 0x145f00, which leaves it uninitialised); each mesh takes the shader; the colour's B, G, R = clamp(diffuse + global/2 + directional/2 - 128, 0, 255), alpha kept. OpenMA: without the World's scene manager the global colour is 0; null meshes, groups, materials passed over |
| `registerG24` | `0x00235d30`, `0x00235d50`, `0x00235d70`, `0x00235d90`, `0x00235db0`, `0x00235dd0`, `0x00235df0` (StaticInit_Register_*) | verified | the registry's class slots (B01) hold the registrations; the unit attaches the seven factories |
| `pendingG24::*` | (stubs) | openma | ModifierShaderA (G23: create 0x194750, setters 0x1946d0, 0x1946f0, 0x194710, 0x194730, the ICF setters 0x1946e0 and 0x213080 on it, +0x38), MAMech's heat (G05: +0x598, +0x590; neutral the constructor's 0 and 20), MAEnvironment (G18: Get, GetDirectionalColor) |

Not ported (editor only, no runtime caller): the editor slots 16-18 of the
seven classes (0x14ebb0, 0x14ee30, 0x14ef30, 0x14fe20, 0x150060, 0x150120,
0x150820, 0x150b00, 0x150c50, 0x151f50, 0x1525d0, 0x152790, 0x153b30,
0x153cd0, 0x153d90, 0x154580, 0x154830, 0x154980, 0x155ff0, 0x156380,
0x1565b0) and MAModSubObject::DeclareBarrelEnablers 0x151b30 (outside the
unit's list).

Foundation and other units' code the unit calls: G22's MAModSubObject
(Reset, IsActiveNow, ShouldRun, CopyFrom, OnRemove, Save/LoadProperties,
GetNode, StepClamp), E15's GetTarget and IsKindOf, G04's MACorporal
(+0x108, +0x10c: two accessors added to its header), G07's MAMover (+0x188,
+0x1bc), G02's World and GameRandom, E07's SceneNode accessors, E08's
Object3D::GetMesh, E04's mesh slots, E03's VertexShaderRef and
Vector3::Length (0x37c20), core's Vector3::Normalize (0x37c50), Transform,
Math::Abs / SqrtClamped, `_ftol`, StringUtil::iequals (_stricmp), G34's
ColorF packing, moe's Variant and PropertyBag.

## Missing

| MA | What | Needs |
| --- | --- | --- |
| `0x00194750` and its setters | the heat sink's and alpha falloff's ModifierShaderA: nothing is bound to the meshes and no constant set until it lands | unit G23 |
| MAMech `+0x590`, `+0x598` | the heat fraction of a 'Mech target (no MAMech is made by its factory yet, so the heat sinks glow at Test Heat Percent) | unit G05 |
| `0x000d4ee0`, `0x000d4e00` | the environment's directional colour in the alpha falloff's binding | unit G18 |
| `dumpState` (port plan 4.5) | field dumps in offset order | a `core::StateWriter` |

## Tests

`tests/game/subobj/test_subobj_modifiers_b.cpp`: the factories; the
constructors' defaults; the names, labels and help texts; every class's
keys and types (the alpha falloff's ScalingFactor and the current factor's
default); CopyFrom and keepIdentity; the elevator's step at frameDtMs 33
(float(33 * 0.001f), speed = the distance, MaxSpeed clamp), arrival, wait
and next random floor; the diffuse Reset; both SignCrossed; the barrel type
bits; the easing step's per-component rounding on inputs where x differs
from the exact and the all-rounded forms, y from the all-rounded and z from
the exact form; the recoil ShouldRun on an MACorporal (fired bit, barrel
index mod 32, BarrelBits 0x1f8c); the position recoil's snap out along
SnapTo normalized (first step and the arrival on frame 10) and return, and
the instant forms; the rotation recoil's Reset, trigger, snap, ApplyAngles
with an axis disabled, and the return; both recoils' Update answering
true in and out of the time window; the position snap and its return to
the origin; the heat sink at Test Heat Percent (colour R 0xe0, G 0x4f, B 0,
the pulse's clamp and sign flip, the unbinding outside the window); the
alpha falloff's delayed, ping-pong and looping factor; both
BindShaderToMeshes on an Object3D with a material. `test_retail_subobj_b.cpp`
(gated): the 9619 .mtb files of the 51 level archives load with every
record of G24's classes made as its class with its fields: 1620 heat sinks,
4233 rotation recoils, 1366 alpha falloffs, 11 elevators (the data census's
numbers), Mission01.mgf's 3, 5 and 22; no diffuse, position recoil or
position snap. G22's `Mission01CorporalsRunTheirModifierTrees` now runs the
heat sinks, rotation recoils and alpha falloffs of Mission01's trees too (the
heat sink and alpha falloff do not ask for their node in Reset, so its
binding check skips them).

## Summary

66 rows (covering the 119 functions): verified 52, fixed 2, deviation 10,
inferred 0, open 0, openma 2; not ported 21 (editor); missing 4.
