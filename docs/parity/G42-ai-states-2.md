# Parity record: G42 (AI states part 2)

## Scope

Unit G42 of the port plan: the AI states of the flyers (patrol, defend,
follow, attack and the dropship's landing), the turrets (patrol, attack, the
spotlight's sweep and tracking), the tanks (patrol, defend, follow, attack)
and the civilian vehicles (driving, follow), and the slot bodies the states
of every unit share: MAPatrolStateCommon::CanRun, MADefendStateCommon's
OnEnter and CanRun, MAFollowStateCommon's OnEnter, OnExit and CanRun and
MAGroundVehicleStateCommon::OnEnter (the Mech and Person states of unit G12
use them too). Each state is a MoeAIState (unit E17) of 0x34 bytes with ten
slots; the brains of unit G11 build them.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/ai/states/MAStateCommon.h/.cpp` | 108 / 226 | P | the shared slot bodies, the Follow states' common update (`ai_state::followUpdate`), the danger points 0x387e90 |
| `src/game/ai/states/MAFlyerStates.h/.cpp` | 101 / 595 | P | `MAFlyerPatrolState` (vtable 0x312a40), `MAFlyerDefendState` (0x312a78), `MAFlyerFollowState` (0x312ab0), `MAFlyerAttackState` (0x312ae8), `MAFlyerDropshipLandingState` (0x312b10) |
| `src/game/ai/states/MATurretStates.h/.cpp` | 93 / 528 | P | `MATurretPatrolState` (0x312b90), `MATurretAttackState` (0x312bc8), `MATurretSpotlightState` (0x312bf0), `MATurretSpotlightPatrolState` (0x312c18) |
| `src/game/ai/states/MATankStates.h/.cpp` | 81 / 657 | P | `MATankPatrolState` (0x312c7c), `MATankDefendState` (0x312cb0), `MATankFollowState` (0x312ce4), `MATankAttackState` (0x312d18) |
| `src/game/ai/states/MAVehicleStates.h/.cpp` | 49 / 138 | P | `MAVehicleDrivingState` (0x312d70), `MAVehicleFollowState` (0x312da8) |
| `src/game/ai/states/RegisterG42.cpp`, `G42.regunit` | 11 / 1 | O | the registration (nothing to register) |
| `src/game/entity/MACorporal.h` (`respondActivating`, `respondRequested`) | | O | accessors of +0x178 and +0x17c for the turret's attack |
| `tests/game/ai/test_g42_states.cpp` | 337 | O | unit tests (on G11's brains and G10's units) |

Original address ranges: 0x1a13a0-0x1a2dfe, 0x1a4fe0-0x1a884f (86
functions, none without a Ghidra function). Maps: ai.md 2.1-2.6; vtables.md
7.7.

Every function was read with REA: the pseudocode of all, the assembly of
the four on the x87 review list (0x1a1750, 0x1a5330, 0x1a5b00, 0x1a64d0)
and of every function that stores a float or whose pseudocode hid a
register argument (the follow updates 0x1a29a0, 0x1a7c70, 0x1a8400, the
dropship's 0x1a2800, the flyer's and tank's CanRun 0x1a2660, the vehicle's
0x1a81e0 and 0x1a8120, the turret's 0x1a50a0, 0x1a5120, 0x1a5270, 0x1a52a0,
0x1a6030, 0x1a6110, 0x1a14b0, 0x1a1410, 0x1a2d90, and 0x37d00). The
pseudocode was wrong in places the assembly settled: the order of the
squared-distance sums (`(dz*dz + dy*dy) + dx*dx`), the tank's evasion side
test, which body several calls go to (the turret's 0x398/0x3b0 and the
barrel's 0x610/0x62c), the targets of the goals (the tank's evasion
bounds the goal around the target, not the tank), and the arguments the
compiler pushed early for a later call (the dropship's SetAltitude after a
slot-24 call, RotateY's input before MTRandom::Next). The vtables, the two
jump tables (0x1a2648, 0x1a7b3c) and the constants were read with
read_bytes (the radians-to-degrees factors were first written one ulp off;
see Review). The slots a class keeps (MA 0x0019fdb0, 0x0019fdc0, unit G12's
copies of MoeAIState's OnEnter and of its `ret 8`) are MoeAIState's in
OpenMA.

### The brain's fields

The states read and write some forty fields of MAAIBrain and its flyer,
turret, tank and vehicle subclasses (unit G11). The unit kept them in a
record of its own (`g42_pending::MAAIBrainFields`, zero to start); at the
wave-4 merge the states moved to the brains' members, named from both
units' readings: MAAIBrain +0x28 `m_refreshTimeMs`, +0x80 (the steering's
last hit, `m_steering.m_lastHit`), +0x94 `m_lastSeen`, +0xa0-+0xbc,
+0xd0 `m_lastAttackTime`, +0xdc `m_hitTime`, +0xf8 `m_reactionTime`, +0xfc
`m_reactionDone`, +0x100 `m_moveMode`, +0x104 `m_moveTarget`,
+0x110-+0x118 the follow order, +0x11c `m_pathDb`, +0x120 `m_path` (+0x13c
its `m_graph`), +0x140 `m_waypoint`, +0x158 `m_pathDone`, +0x170
`m_blocker`, +0x174 `m_group`; MAFlyerAIBrain +0x194 `m_passStart`, +0x1a0
`m_passTarget`, +0x1ac `m_height`, +0x1b4 `m_attackMode`, +0x1b8
`m_lowObstacle`, +0x1bc `m_modeTime`, +0x1c0 `m_circleLeft`, +0x1c2
`m_circleTurning`, +0x1c3 `m_thrustersOn`; MATurretAIBrain +0x194-+0x197
`m_aiming`, `m_locked`, `m_engaged`, `m_inRange`, +0x198 `m_lockedDir`,
+0x1a4 `m_lostAtMs`, +0x1a8 `m_acquiredAtMs`, +0x1ac `m_restPitchUnset`,
+0x1b0 `m_restPitch`; MATankAIBrain +0x194 `m_attackMode`, +0x1a8
`m_evadeTime`; MAVehicleAIBrain +0x194 `m_vehicle`, +0x198 `m_fleeFrom`,
+0x1a4 `m_fleeUntilMs`. The constructors' values are G11's: a new flyer
brain's attack mode is 3 (circling) and a new turret brain's rest pitch is
still to be read, where the record had zeroes.

### x87

The radians-to-degrees factor is the float at 0x2f6cc0, 0x42652ee0
(57.2957763671875, written `57.295776f`), and the tank's negative one at
0x312d6c is 0xc2652ee0; `57.29578f` would be 0x42652ee1, one ulp above.
Each file pins the bit pattern with a `static_assert`.


* 0x1a1750 MAFlyerAttackState::OnUpdate: the directions to the target are
  stored floats (FSTP m32 of each difference); the fire speed is
  `float((percent * 0.01f) * maxSpeed)`; the speed goes to Math::Abs as a
  float; the heading to the target is `float(atan2(x, z) * 57.295776f)`
  (Math::Atan2, by-value float to Math::Abs); the pass reach is
  `float(Length(v) + engage * 0.7f)` with Vector3::Length's unrounded root
  and the product on the stack, the pass vector each component a float
  product, the goal each component a float sum; the altitude band compares
  the unrounded `T.y - altitude` with 25 and 40; the dot products of the
  pass and the circle are `(z*z' + y*y') + x*x'` unrounded; the circle's
  scaled forward vector is stored before RotateY and its angle is
  `float(side * 1.5707964f)` (or -1.5707964f); the 6 s limit compares the
  double game time with `6.0f + modeTime` unrounded; the slow-to-fire test
  `minTime > gameTime - slowSince` on the stack; the leash's distance is
  `SqrtClamped(float((dz*dz + dy*dy) + dx*dx))` with the differences
  unrounded, its direction stored floats. Every comparison keeps its
  polarity (`TEST AH,41h`/`5h`/`44h` with JNZ, JZ, JP, JNP read one by
  one). Atan2 and SinCos (in RotateY) are ulp-level.
* 0x1a5330 MATurretAttackState::OnUpdate: the rest pitch
  `float(pitch * 57.295776f)` from Transform::GetEuler; the time tests are
  unsigned (JC, JA); the barrel's pitch is `atan2(-rise, across)` with
  `rise` and `across` stored floats, clamped on the stack against Max and
  Min Pitch and stored `float(clamped + restPitch)`; the heading checks
  round `headingOf * 57.295776f` to the float Math::Abs takes; the lock test
  is `!(targetingArc * 0.5f >= |a|)` (C0, so NaN unlocks); the first shot's
  delay `float(RandFloatRange(50, 100) * 0.01f * 1.5f + gameTime)`. Atan2
  is ulp-level.
* 0x1a5b00 MATurretSpotlightState::OnUpdate: as the attack, but the pitch
  is stored (FST) before the clamp: Max Pitch is compared with the
  unrounded value, Min Pitch with the stored float; no rest pitch is added;
  the lock check calls Math::Atan2 directly (`atan2(x, z)`). Atan2 is
  ulp-level.
* 0x1a64d0 MATankAttackState::OnUpdate: as the flyer for the fire speed,
  the slow flag and the leash; the barrel's pitch `atan2(rise, across) *
  -57.295776f` with `across = float(SqrtClamped(float(dz*dz + dx*dx)))`,
  stored (FST) then clamped to 30 on the unrounded value or -30 on the
  stored one; the close range `25 < preferred * 0.5` on the stack; the
  facing dot products `(fz*vz + fx*vx) + vy*fy` stored (FST) and compared
  unrounded with 0, their stored float compared with 0.8f, 0.95f (mode 0)
  or the double 0.95 (mode 1); the random turn's degrees are the product
  converted as unsigned (FILD, plus 2^32 when negative) times 0.017453292f;
  the evasion's side test `(tz*ax + tx*-az) + ty*0` or `(wz*tx + wx*-tz) +
  wy*0`; the probes `float(dir * 65)`; the bound `Math::FastLength3(goal -
  target) > preferred` and the pulled-in goal with x and y from the
  unrounded `dir * preferred` and z from its stored float (the original
  spills it). Atan2, SinCos and FastLength3 as core ports them.

Random numbers: the turret's and tank's first-shot delay, the tank's
defense delay (RandFloatRange 2-6), its random turns (RandMod(10), Next,
RandMod(5)) and the flyer's circling side (Next) draw from MT stream B
(`engine::statics::randomB()`, 0x5254c8), as the original's ECX shows.

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAPatrolStateCommon::canRun` | `0x001a1460 MAPatrolStateCommon::CanRun` | verified | MoeAIState's |
| `MADefendStateCommon::onEnter`, `takeOrders` | `0x001a61a0 MADefendStateCommon::OnEnter` | verified | move mode (2, 3) unconditionally; the behaviour's entity looked up through the owner's library |
| `MADefendStateCommon::canRun` | `0x001a6290 MADefendStateCommon::CanRun` | verified | +0xa0, group +0x9c exactly MADefend |
| `MAFollowStateCommon::onEnter`, `takeOrders` | `0x001a6310 MAFollowStateCommon::OnEnter` | verified | move mode (4, 3) |
| `MAFollowStateCommon::onExit` | `0x001a15f0 MAFollowStateCommon::OnExit` | verified | +0x110 cleared, then the shared no-op 0x11b40 |
| `MAFollowStateCommon::canRun` | `0x001a63a0 MAFollowStateCommon::CanRun` | verified | +0x110, exactly MAFollow |
| `MAGroundVehicleStateCommon::onEnter` | `0x001a60e0 MAGroundVehicleStateCommon::OnEnter` | verified | (2, 3), else (0, 1) |
| `ai_state::followUpdate` | `0x001a29a0 MAFlyerFollowState::OnUpdate`, `0x001a7c70 MATankFollowState::OnUpdate`, `0x001a8400 MAVehicleFollowState::OnUpdate` (their common body) | deviation | the three are one body (the Flyer's without EvaluateTarget and the zone test); 8 above both ends for the line of fire; the radius test `(dz²+dy²)+dx² - r²` stored; 0.6 r from the followed entity; the mech map's path (nodes within 30, 2 ms); the last seen point when more than 5 away; speed 100 beyond 10000 or blocked. Deviation: when the followed entity is gone the original clears +0x110 and goes on reading a null pointer's body (a crash); OpenMA stops after clearing it |
| `MAFlyerPatrolState::MAFlyerPatrolState`, `~` | `0x001a13a0`, `0x001a16b0`, `0x001a13c0` | verified | "Flyer Patrol" |
| `MAFlyerPatrolState::onEnter` | `0x001a13d0 MAFlyerPatrolState::OnEnter` | verified | modes 2, 0, 5 in turn |
| `MAFlyerPatrolState::onUpdate` | `0x001a1410 MAFlyerPatrolState::OnUpdate` | verified | SetAltitude(Default Height, 1, 1), ApplyLocomotion(0, 0, 0) |
| `MAFlyerPatrolState::canRun` | `0x001a1460` | verified | the common body |
| `MAFlyerDefendState::MAFlyerDefendState`, `~` | `0x001a1480`, `0x001a16d0`, `0x001a14a0` | verified | "Flyer Defend" |
| `MAFlyerDefendState::onEnter` | `0x001a14b0 MAFlyerDefendState::OnEnter` | verified | modes 2, else 5; the Defend orders |
| `MAFlyerDefendState::onUpdate` | `0x001a1550 MAFlyerDefendState::OnUpdate` | verified | the defended entity gone clears +0xa0 |
| `MAFlyerDefendState::canRun` | `0x001a6290` | verified | the common body |
| `MAFlyerFollowState::MAFlyerFollowState`, `~` | `0x001a15c0`, `0x001a16f0`, `0x001a15e0` | verified | "Flyer Follow" |
| `MAFlyerFollowState::onEnter`, `onExit`, `canRun` | `0x001a6310`, `0x001a15f0`, `0x001a63a0` | verified | the common bodies |
| `MAFlyerFollowState::onUpdate` | `0x001a29a0 MAFlyerFollowState::OnUpdate` | deviation | `followUpdate` (above) |
| `MAFlyerAttackState::MAFlyerAttackState`, `~` | `0x001a1710`, `0x001a1730`, `0x001a1610` | verified | "Flyer Attack", priority 0 |
| `MAFlyerAttackState::onEnter` | `0x001a1620 MAFlyerAttackState::OnEnter` | verified | mode (4, 3) |
| `MAFlyerAttackState::onUpdate` | `0x001a1750 MAFlyerAttackState::OnUpdate` | deviation | x87 above (fixed in review: the radians-to-degrees factor, 0x42652ee0); jump table 0x1a2648 (0 retreat 35, 1 pass, 2 retreat 75, 3 circle, 4 road path or 30 ahead, 5 hover); modes 0, 2 and 4 are not reached from here (the mode is 1, 3 or 5 at the switch). Deviation: the leash measures from the scratch vector [esp+0x10] when the defended entity is gone, as the original does; when nothing wrote it (no target) the original reads uninitialised stack, OpenMA zero |
| `MAFlyerAttackState::canRun` | `0x001a2660 MAFlyerAttackState::CanRun` | verified | scripted MAAttack target (slot 8 called, answer dropped); cloak; engage radius horizontally, disengage radius in full while attacking; slot 8 non-null |
| `MAFlyerDropshipLandingState::MAFlyerDropshipLandingState`, `~` | `0x001a1640`, `0x001a2780`, `0x001a1660` | verified | "Flyer Dropship Landing" |
| `MAFlyerDropshipLandingState::onEnter` | `0x001a27a0` | verified | modes 2, 0, else 4 with the goal at the body |
| `MAFlyerDropshipLandingState::onUpdate` | `0x001a2800` | verified | class 3 effects 0/1 in the air, 1 then 2 two seconds after touching down (`gameTime < landed + 2.0f` keeps 1); SetAltitude(500, 1, 0) for +0x447, (waypoint y, 1, 1), (-1500, 1, 0) for +0x445/+0x446 |
| `MAFlyerDropshipLandingState::canRun` | `0x001a1670` | verified | +0x3cc |
| `MATurretPatrolState::MATurretPatrolState`, `~` | `0x001a4fe0`, `0x001a52d0`, `0x001a5000` | verified | "Turret Patrol" |
| `MATurretPatrolState::onUpdate` | `0x001a5010` | verified | a `jmp` to MoeAIState's OnUpdate |
| `MATurretPatrolState::canRun` | `0x001a1460` | verified | the common body |
| `MATurretAttackState::MATurretAttackState`, `~` | `0x001a52f0`, `0x001a5310`, `0x001a5020` | verified | "Turret Attack", priority 0 |
| `MATurretAttackState::onEnter` | `0x001a5030` | verified | respond state 1; the tracking fields |
| `MATurretAttackState::onUpdate` | `0x001a5330 MATurretAttackState::OnUpdate` | fixed | x87 above (fixed in review: the radians-to-degrees factor was 0x42652ee1, the original's 0x2f6cc0 is 0x42652ee0); FireFrom from the muzzle (CanFire(1, 0), line of fire) or the body |
| `MATurretAttackState::onExit` | `0x001a50a0` | verified | respond state 2; turret (+0x398) to 0; the barrel (+0x610) unsteered when it has a node (+0x884) |
| `MATurretAttackState::canRun` | `0x001a5a20` | verified | cloak, Engagement Radius, else +0x196 |
| `MATurretSpotlightState::MATurretSpotlightState`, `~` | `0x001a5ac0`, `0x001a5ae0`, `0x001a5110` | verified | "Turret Spotlight", priority 0 |
| `MATurretSpotlightState::onEnter` | `0x001a5120` | verified | the barrel (+0x610) steered |
| `MATurretSpotlightState::onUpdate` | `0x001a5b00` | fixed | x87 above (fixed in review: the radians-to-degrees factor, as the attack's); FireEffectOnly(group, 0, 3, 1.0) instead of firing |
| `MATurretSpotlightState::onExit` | `0x001a5190` | verified | the turret to 0 |
| `MATurretSpotlightState::canRun` | `0x001a51d0` | verified | no cloak test, no body test |
| `MATurretSpotlightPatrolState::MATurretSpotlightPatrolState`, `~` | `0x001a5240`, `0x001a6010`, `0x001a5260` | verified | "Turret Spotlight Patrol" |
| `MATurretSpotlightPatrolState::onEnter` | `0x001a6030` | verified | the barrel's pitch (+0x688, its state's pitch) clamped to Max and Min Pitch; barrel steered, turret not |
| `MATurretSpotlightPatrolState::onUpdate` | `0x001a5270` | verified | SetTurnPercent(100, 0, 0, 1) on the turret |
| `MATurretSpotlightPatrolState::onExit` | `0x001a52a0` | verified | the turret steered, then the no-op |
| `MATurretSpotlightPatrolState::canRun` | `0x001a1460` | verified | the common body |
| `MATankPatrolState::MATankPatrolState`, `~` | `0x001a60b0`, `0x001a6430`, `0x001a60d0` | verified | "Tank Patrol" |
| `MATankPatrolState::onEnter`, `canRun` | `0x001a60e0`, `0x001a1460` | verified | the common bodies |
| `MATankPatrolState::onUpdate` | `0x001a6110` | verified | the turret (+0x3b0) to 0 |
| `MATankDefendState::MATankDefendState`, `~` | `0x001a6170`, `0x001a6450`, `0x001a6190` | verified | "Tank Defend" |
| `MATankDefendState::onEnter`, `canRun` | `0x001a61a0`, `0x001a6290` | verified | the common bodies |
| `MATankDefendState::onUpdate` | `0x001a6230` | verified | the defended entity gone clears +0xa0 |
| `MATankFollowState::MATankFollowState`, `~` | `0x001a62e0`, `0x001a6470`, `0x001a6300` | verified | "Tank Follow" |
| `MATankFollowState::onEnter`, `onExit`, `canRun` | `0x001a6310`, `0x001a15f0`, `0x001a63a0` | verified | the common bodies |
| `MATankFollowState::onUpdate` | `0x001a7c70` | deviation | `followUpdate` (above) |
| `MATankAttackState::MATankAttackState`, `~` | `0x001a6490`, `0x001a64b0`, `0x001a63f0` | verified | "Tank Attack", priority 0 |
| `MATankAttackState::onEnter` | `0x001a6400` | verified | mode (4, 3); the first-shot delay reset |
| `MATankAttackState::onUpdate` | `0x001a64d0 MATankAttackState::OnUpdate` | deviation | x87 above (fixed in review: both radians-to-degrees factors, 0x42652ee0 and 0xc2652ee0 at 0x312d6c); jump table 0x1a7b3c (0 close in, 1 back off, 2 hold, 3 path, 4 evade); the AMS fires FireClass(aim, 4, 0, target, 0, 1.0, 1), other devices slot 43 SetDefense(1, 0); the target's body forward the original computes and drops in mode 4 is not computed. Deviation: the leash's scratch vector as in the flyer |
| `MATankAttackState::canRun` | `0x001a7b50` | verified | as the flyer's with both radii in full |
| `MAVehicleDrivingState::MAVehicleDrivingState`, `~` | `0x001a80c0`, `0x001a81c0`, `0x001a80e0` | verified | "Vehicle Driving" |
| `MAVehicleDrivingState::onEnter` | `0x001a60e0` | verified | the common body |
| `MAVehicleDrivingState::onUpdate` | `0x001a81e0` | verified | only while steering to an angle (+0x25c); a vehicle target within 20 and 45 degrees stops it (throttle 0), within 20 elsewhere is fled; the danger points within 20 (`<=`) |
| `MAVehicleDrivingState::canRun` | `0x001a83b0` | verified | `+0x1a4 < gameTimeMs` (unsigned) |
| `MAVehicleFollowState::MAVehicleFollowState`, `~` | `0x001a80f0`, `0x001a83e0`, `0x001a8110` | verified | "Vehicle Follow" |
| `MAVehicleFollowState::onEnter` | `0x001a8120` | verified | the common OnEnter with the library of the vehicle (+0x194) |
| `MAVehicleFollowState::onUpdate` | `0x001a8400` | deviation | `followUpdate` with the vehicle (+0x194) for the unit |
| `MAVehicleFollowState::onExit`, `canRun` | `0x001a15f0`, `0x001a63a0` | verified | the common bodies |
| `ma::rotateY` (core) | `0x00037d00 Vec3::RotateY` | verified | core-owned: SinCos (thunk 0x1f5dc0), `(s*z + c*x, y, c*z - s*x)`, every read before the first write; the unit's copy in engine/render/VectorOps gave way to core's `ma::rotateY` at the wave-4 merge (units G15 and G43 had added it to core) |
| `registerG42` | (none) | openma | the states are made by the brains (G11); nothing to register |
| `MACorporal::respondActivating`, `respondRequested` | (fields +0x178, +0x17c) | openma | accessors |

OpenMA guards that only change cases where the original reads through a
null pointer (no owner, no body, no node, a non-corporal entity): every
function that reads the owner, a body or a node checks it first and stops
(or skips that call). They are marked `// OpenMA:` in the code.

## Calls into other units

The unit's stubs (`G42Pending.cpp`) were replaced at the wave-4 merge by
the calls and members they stood for: G11 (setMoveMode 0x18bab0,
applyLocomotion 0x18bba0, MAFlyerAIBrain::setHeight 0x18ce00 (the unit's
SetAltitude), selectWeaponGroup (slot 8) 0x18a000, scriptedAttackTarget
0x18b990, fireAtTarget 0x18b610, fireDirect 0x18b7f0 (the unit's
FireFrom), MAPathDB::graph 0x132be0, the brains' members above); G43
(MAWpnGrp's static helpers inRange 0x114310, inArc 0x1143b0, headingOf
0x114100, angleDifference 0x114070, worldToLocalDirection 0x115270,
inTorsoArc 0x1144d0, hasLineOfFire 0x114b40, isTargetCloaked 0x115200,
probeTerrain 0x114730, probeObstacles 0x115300, and barrel 0x113630,
updateBayNode 0x113770, fireClass +0xa8, ballistic +0xb9); G08
(MAWeaponLoadout setClassEffects 0xc66a0, fireClass 0xc65a0,
fireGroupEffect 0xc5060, cursor +0x98; MABarrel canFire 0x10a330, range
+0xf8); G10 (the MAFlyer, MATurret and MATank attributes and embedded
bodies through their accessors); G13 (MAAIGroup::behavior +0x9c,
MADefend/MAFollow +0x98, +0x9c); G05 (MAMech torsoNode +0x4b0 and its torso
body's heading +0x2b0).

Notes from the merge:

* The owners' names win: the unit's SetAltitude, FireFrom, IsWithinRange,
  IsWithinArc, IsWithinEvasionArc, AngleBetween, ToNodeFrame,
  EvaluateTarget and SelectTarget are G11's and G43's SetHeight,
  FireDirect, InRange, InArc, InTorsoArc, AngleDifference,
  WorldToLocalDirection, ProbeTerrain and ProbeObstacles. The turret's
  attributes the unit called Targeting Arc, Barrel Arc and Targeting Time
  (+0x894, +0x898, +0x89c) are G10's AquireArc, FiringArc and AquireTime,
  the names MATurret::GetAttribute uses; the MAFlyer attributes the unit
  inferred from the schema's order (+0x3c8 .. +0x3d4) match G10's members.
  The group's +0xb9, which the tank tests before firing from the body, is
  G43's `ballistic` (the projectile's type is 2).
* IsTargetCloaked (MA 0x115200) takes two arguments; the callers push a
  third, which it never reads: the port passes two.
* ProbeTerrain's and ProbeObstacles' result records are G43's
  `ObstacleHit`; the tank's free-space search reads its +0x20
  (`distance`), the other callers drop the record.
* OpenMA guard: the tank's evasion reads the target's +0x4b0 and +0x2b0
  whatever its class; the port adds the torso's heading only for an MAMech
  target with a torso.

## Tests

`tests/game/ai/test_g42_states.cpp`: the constructors' names and
priorities; the shared CanRun bodies; the follow update losing its entity;
the flyer's attack starting a pass after a pass (the goal 135 beyond the
target after one update, exact); the flyer's CanRun (no body, no target,
out of range, no weapon group, following); the dropship holding; the
turret's tracking giving up after MATurret's Disengage Time (1000 ms); the
spotlight's engagement; the tank closing in to 0.7 of the preferred range
(exact); the vehicle's wait. The tests run the real brains (G11) of real
units (G10) without a scene.

## Missing

None: every function of the unit is ported.

## Review

An adversarial review re-read 25 of the unit's functions with REA against
the port: the four on the x87 list in assembly (0x1a1750, 0x1a5330,
0x1a5b00, 0x1a64d0: every store, comparison polarity, jump table and
constant), the follow bodies (0x1a29a0, 0x1a7c70, 0x1a8400), the vehicle's
0x1a81e0, 0x1a8120 and 0x1a83b0, the dropship's 0x1a2800, the flyer
defence's 0x1a1550, the CanRun bodies 0x1a2660, 0x1a7b50 and 0x1a5a20, the
turret's 0x1a50a0, 0x1a5120, 0x1a5190, 0x1a5270 and 0x1a6030, the tank's
0x1a6400, the shared OnEnter bodies 0x1a61a0, 0x1a6310 and 0x1a14b0,
UnpackVertex 0x1a2d90, and 0x37d00 Vec3::RotateY; three vtables (0x312ae8,
0x312bc8, 0x312d18) were read to confirm the slots. Findings:

* Fixed: the radians-to-degrees factor (x87 above) in the flyer's, the
  turret's, the spotlight's and the tank's updates.
* Documented: 0x115300 takes (unit, probe by value, out record, 1.0f, 0) in
  that order; the stub's comment said otherwise.
* Not this unit's (left as found): `src/engine/physics/MoePhysicsBody.cpp`
  (`kRadToDegF`) and `src/game/mech/MAPhysicsBody.cpp` (`kRadToDeg`) also
  write the factor as `57.29578f` (0x42652ee1) while citing 0x2f6cc0.

## Summary

verified 59, fixed 2, deviation 6, inferred 0, open 0, openma 2 (69 rows;
several rows cover more than one function); missing 0. UnpackVertex
(0x001a2d90), which lies in this unit's range but only the building cutter
calls, is unit G20's `unpackVertex` (game/structures/BuildingMeshCut.h); this
unit's copy was dropped at the wave-4 merge. The danger points
0x00387e90..0x00387ea8 and the states' `findByUid` are unit G12's
(`ai_state::dangerPoints`, `findByUid` in game/ai/states/AIStateSupport.h);
this unit's copies were dropped at the wave-4 merge.
