# Parity record: G12 (AI states, part 1)

## Scope

Unit G12 of the port plan: the 'Mech's AI states (Patrol, Defend, Follow,
Attack), the infantry's (Walking, Flee, Patrol, Defend, Follow, Attack,
BuildingAttack), and the steering every AI brain embeds (the desired
velocity towards a goal, the three-probe obstacle avoidance, the ground,
flying and jump-jet steering). The states derive from unit E17's
MoeAIState; their brains (MAAIBrain and its subclasses, the path database)
are unit G11's, the weapon groups and the AI's geometric helpers unit G43's,
the 'Mech unit G05's, the other units G10's, the weapons G08's, the shared
Patrol/Defend/Follow slot bodies G42's. The unit went through stubs into
them (`G12Pending.cpp`); at the wave-4 merge, with all of them in, the
states call them directly and read and write the brains' members.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/ai/states/AISteering.h/.cpp` | 120 / 542 | P | the steering (0x58 bytes, MAAIBrain +0x2c): 0x19e3c0-0x19fcf8 |
| `src/game/ai/states/MAMechStates.h/.cpp` | 108 / 197 | P | MAMechPatrolState, MAMechDefendState, MAMechFollowState, MAMechAttackState (but OnUpdate) |
| `src/game/ai/states/MAMechAttackState.cpp` | 546 | P | MAMechAttackState::OnUpdate |
| `src/game/ai/states/MAPersonStates.h/.cpp` | 130 / 535 | P | the seven person states |
| `src/game/ai/states/AIStateSupport.h/.cpp` | 66 / 146 | M | the Follow update both units share, the danger points; OpenMA glue (clock, class ids, casts) |
| `src/game/ai/states/RegisterG12.cpp`, `G12.regunit` | 11 / 1 | O | the registration (nothing to attach) |
| `src/game/entity/MACorporal.h` (`modelNode`) | | O | an accessor for MACorporal +0xac (unit G04) |
| `tests/game/ai/test_ai_states.cpp`, `test_ai_steering.cpp` | 202 / 332 | O | unit tests on G11's brains and real units (no retail data) |

Original address range: 0x19bf20-0x1a1399 (71 functions, none without a
Ghidra function). Maps: ai.md 2.1, 2.2, 2.5, 2.6; vtables.md 7.7;
numerics.md 3.

Classes and vtables (read from the executable, 10 slots each; slots 1-4 and
8 are MoeAIState's 0x21b9d0, 0x21b930, 0x21c1b0, 0x21be20, 0x21b910):

| Class | Vtable | 0 | 5 OnEnter | 6 OnUpdate | 7 OnExit | 9 CanRun | Priority |
| --- | --- | --- | --- | --- | --- | --- | --- |
| MAMechPatrolState "Mech Patrol" | 0x3127c4 | 0x19c0d0 | 0x19bf30 | 0x19bf70 | 0x19fdc0 | 0x1a1460 (G42) | 2 |
| MAMechDefendState "Mech Defend" | 0x3127ec | 0x19c0f0 | 0x1a61a0 (G42) | 0x19c000 | 0x19fdc0 | 0x1a6290 (G42) | 1 |
| MAMechFollowState "Mech Follow" | 0x312820 | 0x19c110 | 0x1a6310 (G42) | 0x19c300 | 0x1a15f0 (G42) | 0x1a63a0 (G42) | 1 |
| MAMechAttackState "Mech Attack" | 0x312854 | 0x19c150 | 0x19c170 | 0x19c7a0 | 0x19fdc0 | 0x19c1e0 | 0 |
| MAPersonWalkingState "Person Walking" | 0x3128b4 | 0x1a0010 | 0x19fd30 | 0x19fd50 | 0x19fdc0 | 0x1a0030 | 1 |
| MAPersonFleeState "Person Flee" | 0x3128ec | 0x1a0060 | 0x19fdb0 | 0x1a0080 | 0x19fdc0 | 0x1a0100 | 1 |
| MAPersonPatrolState "Person Patrol" | 0x312920 | 0x1a0270 | 0x19fe00 | 0x19fe30 | 0x19fdc0 | 0x1a1460 (G42) | 1 |
| MAPersonDefendState "Person Defend" | 0x312958 | 0x1a0290 | 0x1a61a0 (G42) | 0x19fea0 | 0x19fdc0 | 0x1a6290 (G42) | 1 |
| MAPersonFollowState "Person Follow" | 0x312990 | 0x1a02b0 | 0x1a6310 (G42) | 0x1a0f50 | 0x1a15f0 (G42) | 0x1a63a0 (G42) | 1 |
| MAPersonAttackState "Person Attack" | 0x3129c8 | 0x1a02f0 | 0x19ff40 | 0x1a0310 | 0x19fdc0 | 0x1a0930 | 0 |
| MAPersonBuildingAttackState "Person BuildingAttack" | 0x3129f0 | 0x1a0af0 | 0x1a0b10 | 0x1a0b50 | 0x19fdc0 | 0x19ff90 | 0 |

0x19fdb0 is a jump to MoeAIState::OnEnter (0x21b9f0) and 0x19fdc0 a jump to
the shared `ret 8` (0x11b40, MoeAIState::OnExit): the C++ classes inherit
E17's. The states are not registered classes (MAMechAIBrain 0x189220 and
MAPersonAIBrain 0x18c4e0/0x18c770 build them with MoeAIState's operator new).

Every function was read with REA: the assembly of every function that
touches a float or a field (all but the constructors, the destructors and
the two jumps, read in pseudocode), the vtables, the jump table of the
attack's modes (0x19e3a8: modes 0-5 at 0x19d421, 0x19d967, 0x19d73b,
0x19e0d3, 0x19d165, 0x19d3e0) and the float constants (0x2eba1c-0x2eba28,
0x3117dc, 0x2fc334-0x2fc338, 0x2ea0d0-0x2ea0dc, 0x312894-0x3128a8).

x87 (the unit's review list: 0x19c7a0, 0x19ebf0, 0x1a0b50, and every other
function that stores a float):

* 0x19ebf0 AvoidObstacles: the length is `float(sqrt(float((x*x+y*y)+z*z)))`;
  the look-ahead `float((frameDt + 0.3f) * len)` (frameDt the double
  0x364600), the probe length `float(look + arrive radius)` (0 when
  |look| <= 0.005f, NaN taking the other branch), the far limit
  `float((look10 + radius) + 5)`; the probes `float(dir * L)` each; the
  hit distance `sqrt(float((dx*dx + dz*dz) + dy*dy))` compared unrounded;
  the moving obstacle's test `(vx*vx + vz*vz) + vy*vy > 2`, its dot
  `(ov.x*w.x + w.z*ov.z) + w.y*ov.y` (FST: the comparison with -0.1f uses
  the unrounded value, the scale the stored float); the tangents' dots
  `(a.y*h.y + h.z*a.z) + h.x*a.x`; the 2-degree turn with Math::SinCos's
  floats, `x' = s*z + c*x`, `z' = c*z - s*x`, then Vector3::Normalize's
  rule inline and `float(len * c)`. SinCos is ulp-level.
* 0x19c7a0 Attack::OnUpdate: the fire speed `float(maxSpeed * (pct * 0.01f))`;
  the reaction time `float((r * 0.01f) * 1.5f + gameTime)`; the defense
  times `float(recharge + gameTime)` then `float(rand + that)`; the retreat
  distance `max(25, float(pr * 0.34f))` with 25 kept only when strictly
  greater; the firing angle `float(atan2(x, z) * 57.295776f)` (Atan2
  ulp-level); the strafe crosses `(dz*fx + dx*-fz) + dy*0` and
  `(-fz*sx + fx*sz) + sy*0` with sz unrounded; the strafe probe
  `(-dz*sign, 0*sign, sign*dx)`; the range clamp `x, y` unrounded products
  times 0.85f and z spilled first; the leash `sqrt(float((dx*dx + dz*dz) +
  dy*dy))`. RotateY's SinCos is ulp-level.
* 0x1a0b50 BuildingAttack::OnUpdate: `dy + 8` rounded once; the aim's y
  `float((ty + 8) + spread * 7)`; the scatter's unsigned product as a
  double; `float(atan2(dx, dz) * 57.295776f)` handed to 0x114070; the
  pitch `float(atan2(y, z))` in radians, then `float(pitch * 57.295776f)`.
  Atan2 is ulp-level.
* The steering: each steer's limit `float((maxSpeed * pct) * 0.01f)`; the
  force `x: float(float(dx*max - vx) + fx)`, `y: float((dy*max - vy) + fy)`,
  `z: float((float(dz*max) - vz) + fz)` (Seek, Arrive, FollowLine alike);
  Arrive's distance `sqrt(float(dz*dz + dx*dx))`, its speed
  `(dist / radius) * max` unrounded and `k = float(speed / dist)`;
  FollowLine's offset `((az*nz + ay*ny) + ax*nx)` rounded for Math::Abs;
  SteerGround's projection FST'd (the comparison with the limit
  unrounded) and `ftol((s / maxSpeed) * 100)`; SteerJump's `vz*float(vz)`;
  ProbeJump's lowered position `float(float(y - 5) + 5)` written back.

Random numbers: the reaction time, the defensive device, the dodge and
jump-over chances, and the infantry's spread and scatter draw from the
static MT19937 B (0x5254c8, `engine::statics::randomB()`), as every call
site loads ECX with it; RandFloatRange and RandMod as core's.

Not kept, because nothing reads them: the IsKindOf tests whose answers the
states drop (each OnUpdate and CanRun), the Math::Cos calls of the attack
whose results it drops, the target's forward in the strafe and the
Reposition mode's subtraction of the position from the move goal. Kept as
the listing has them although their results go unused: the attack's third
ToNodeFrame (MA 0x00115270, unit G43's WorldToLocalDirection) and the Reposition mode's forward (computed,
maybe negated, then overwritten).

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `AISteering::AISteering` | `0x0019e450` (unnamed) | verified | Idle (3), arrival radius 1, the rest 0; +0x50 not set (0 in C++) |
| `AISteering::setMode` | `0x0019e440` (unnamed) | verified | |
| `AISteering::setGoal` | `0x0019e3c0` (unnamed) | verified | |dx| + float(|dz|) > 1 at 53 bits; the old goal kept |
| `AISteering::attach` | `0x0019eb20` (unnamed) | verified | +0x38 the world box's third extent, +0x3c its first (the OBB's vtable +0, extents +0x34..+0x3c); flyer: helicopter or plane end the tests; else 'Mech or tank exactly |
| `AISteering::updateArriveRadius` | `0x0019e8a0` (unnamed) | verified | 5 for MAMech exactly; `speed^2 / (a*3 + a*3)` unrounded |
| `AISteering::seek` | `0x0019e4b0` (unnamed) | verified | |
| `AISteering::arrive` | `0x0019e560` (unnamed) | verified | horizontal; within 1: 0; radius 0: speed 0; a 'Mech inside the radius: 0; `!(speed < max)`: max |
| `AISteering::followLine` | `0x0019e6c0` (unnamed) | verified | the line's direction keeps the goal's y as its y and the position's copy the goal's y (both the listing's; the vertical term is 0); projection when !(|offset| > 0.2 r) |
| `AISteering::avoidObstacles` | `0x0019ebf0` (named AIState::ComputeInterceptCourse) | verified | x87 above (every store checked; SinCos ulp-level). The sweep is G43's (MA 0x00115300; nothing hit without a scene); a hit entity without a body reads velocity 0 (OpenMA) |
| `AISteering::steerGround` | `0x0019f560` (unnamed) | verified | reverse sign set before the tank test; tank clamp `float(maxSpeed * -0.5f)`; turn radius 5 |
| `AISteering::steerFlying` | `0x0019f760` (unnamed) | verified | forward projection when avoiding or the minimum below 0.0002, else turn radius 5; an airborne plane at least 30 |
| `AISteering::steerJump` | `0x0019f950` (unnamed) | verified | 'Mechs only; fuel refilled (+0x50c = +0x514), the brain's +0x1c8 at now + 5; StartJumpJet(v, 1000, 10, pct) when airborne or within 1 degree of the target heading; throttle 0 |
| `AISteering::probeJump` | `0x0019e910` (unnamed) | verified | |
| `AISteering::steer` | `0x0019fbf0` (unnamed) | verified | request +0 the minimum speed percent, +4 the percent, +8 reverse, +9 jump |
| `MAMechPatrolState::MAMechPatrolState` | `0x0019c0b0` | verified | |
| `MAMechPatrolState::~MAMechPatrolState` | `0x0019c0d0`, `0x0019bf20` | verified | |
| `MAMechPatrolState::onEnter` | `0x0019bf30` | verified | |
| `MAMechPatrolState::onUpdate` | `0x0019bf70` | verified | torso SetTargetAngles(0, 0, 0, 1, 1.0f) on MAMech +0x23c |
| `MAMechPatrolState::canRun` | `0x001a1460` (G42) | verified | the slot's body is unit G42's `MAPatrolStateCommon` |
| `MAMechDefendState::MAMechDefendState` | `0x0019bfd0` | verified | |
| `MAMechDefendState::~MAMechDefendState` | `0x0019c0f0`, `0x0019bff0` | verified | |
| `MAMechDefendState::onEnter` | `0x001a61a0` (G42) | verified | unit G42's shared body |
| `MAMechDefendState::onUpdate` | `0x0019c000` | verified | FindByUID through the owner's library (+0x68) |
| `MAMechDefendState::canRun` | `0x001a6290` (G42) | verified | unit G42's shared body |
| `MAMechFollowState::MAMechFollowState` | `0x0019c070` | verified | |
| `MAMechFollowState::~MAMechFollowState` | `0x0019c110`, `0x0019c090` | verified | |
| `MAMechFollowState::onEnter` | `0x001a6310` (G42) | verified | unit G42's shared body |
| `MAMechFollowState::onUpdate` | `0x0019c300` | verified | the torso, then `ai_state::updateFollow` |
| `MAMechFollowState::onExit` | `0x001a15f0` (G42) | verified | unit G42's shared body |
| `MAMechFollowState::canRun` | `0x001a63a0` (G42) | verified | unit G42's shared body |
| `MAMechAttackState::MAMechAttackState` | `0x0019c130` | verified | |
| `MAMechAttackState::~MAMechAttackState` | `0x0019c150`, `0x0019c0a0` | verified | |
| `MAMechAttackState::onEnter` | `0x0019c170` | verified | the owner read before SetMoveMode; +20 (`0x2e9aa8`), +2 (`0x2eaa64`) |
| `MAMechAttackState::canRun` | `0x0019c1e0` | fixed | slot 8 (MA 0x0018a000) selects the owner's first weapon group and returns the selected group (MAWeaponLoadout +0x98), null without a loadout: the test is that pointer against null. Review fix: the port took slot 8's answer for the weapon's range and tested a float's bits; slot 8 called before the scripted target is stored |
| `MAMechAttackState::onUpdate` | `0x0019c7a0` | deviation | ai.md 2.5; x87 above (every store checked; Atan2 and RotateY's SinCos ulp-level). The mode decision, the six modes and the leash as the listing (the decision order: no sight or way or a blocked muzzle 4; out of preferred range 0; slow to fire at no fire speed 3; infantry or unarmed 0; retreat 2; evade a 'Mech or a tank 1; else 3). Review fix: the Reposition mode's free-space search starts at 62 (the immediate at 0x0019d882), not 60. The leash's anchor when the defended entity has gone is a stack slot only the Strafe mode writes; elsewhere the original reads it uninitialised (OpenMA: zero) |
| `decideJump` (in MAMechAttackState.cpp) | `0x0019c7a0` (modes 0 and 1: the same code twice) | verified | the dodge's test on the double game time, its others on the FST'd float; draws only when the damage passes; retries 0.5 s and 1 s |
| `MAPersonWalkingState::MAPersonWalkingState` | `0x0019fd00` | verified | |
| `MAPersonWalkingState::~MAPersonWalkingState` | `0x001a0010`, `0x0019fd20` | verified | |
| `MAPersonWalkingState::onEnter` | `0x0019fd30` | verified | SetMoveMode(0, 2) |
| `MAPersonWalkingState::onUpdate` | `0x0019fd50` | verified | no body test |
| `MAPersonWalkingState::canRun` | `0x001a0030` | verified | +0x1a8 below 0x364608 (unsigned) |
| `MAPersonFleeState::MAPersonFleeState` | `0x0019fd80` | verified | |
| `MAPersonFleeState::~MAPersonFleeState` | `0x001a0060`, `0x0019fda0` | verified | |
| `MoeAIState::onEnter` (inherited) | `0x0019fdb0` (named MAAIStateCommon::OnEnter) | verified | a jump to 0x21b9f0 (Flee's slot 5, MATurretPatrolState's too) |
| `MoeAIState::onExit` (inherited) | `0x0019fdc0` (named MAAIStateCommon::OnExit) | verified | a jump to the shared `ret 8` (slot 7 of 18 states) |
| `MAPersonFleeState::onUpdate` | `0x001a0080` | verified | `float((flee - pos) * -1.0f)` for x and z, y 0; throttle 100; +0x14c cleared |
| `MAPersonFleeState::canRun` | `0x001a0100` | verified | the danger points through `ai_state::dangerPoints` (never set in retail) |
| `MAPersonPatrolState::MAPersonPatrolState` | `0x0019fdd0` | verified | |
| `MAPersonPatrolState::~MAPersonPatrolState` | `0x001a0270`, `0x0019fdf0` | verified | |
| `MAPersonPatrolState::onEnter` | `0x0019fe00` | verified | no leash reset (the 'Mech's has one) |
| `MAPersonPatrolState::onUpdate` | `0x0019fe30` | verified | flag 0x20000 of +0x9c |
| `MAPersonPatrolState::canRun` | `0x001a1460` (G42) | verified | unit G42's shared body |
| `MAPersonDefendState::MAPersonDefendState` | `0x0019fe70` | verified | |
| `MAPersonDefendState::~MAPersonDefendState` | `0x001a0290`, `0x0019fe90` | verified | |
| `MAPersonDefendState::onEnter` | `0x001a61a0` (G42) | verified | unit G42's shared body |
| `MAPersonDefendState::onUpdate` | `0x0019fea0` | verified | |
| `MAPersonDefendState::canRun` | `0x001a6290` (G42) | verified | unit G42's shared body |
| `MAPersonFollowState::MAPersonFollowState` | `0x0019ff00` | verified | |
| `MAPersonFollowState::~MAPersonFollowState` | `0x001a02b0`, `0x0019ff20` | verified | |
| `MAPersonFollowState::onEnter` | `0x001a6310` (G42) | verified | unit G42's shared body |
| `MAPersonFollowState::onUpdate` | `0x001a0f50` | verified | `ai_state::updateFollow` |
| `MAPersonFollowState::onExit` | `0x001a15f0` (G42) | verified | unit G42's shared body |
| `MAPersonFollowState::canRun` | `0x001a63a0` (G42) | verified | unit G42's shared body |
| `MAPersonAttackState::MAPersonAttackState` | `0x001a02d0` | verified | |
| `MAPersonAttackState::~MAPersonAttackState` | `0x001a02f0`, `0x0019ff30` | verified | |
| `MAPersonAttackState::onEnter` | `0x0019ff40` | verified | RandMod(4) on stream B before SetMoveMode |
| `MAPersonAttackState::onUpdate` | `0x001a0310` | verified | the scatter `(RandMod(3) - 1) * spread` unsigned (a draw of 0 with a spread adds about 2^32: the listing's); FireClass(aim, group +0xa8, 3, 0, 0, 1.0f, 1) without a model; the leash's fallback anchor is the stack slot the listing reuses (the node-frame direction, or own - target) |
| `MAPersonAttackState::canRun` | `0x001a0930` | verified | the road node (type 2, 100) searched while none; slot 8 (select the first weapon group) called and its answer unused |
| `MAPersonBuildingAttackState::MAPersonBuildingAttackState` | `0x001a0ad0` | verified | |
| `MAPersonBuildingAttackState::~MAPersonBuildingAttackState` | `0x001a0af0`, `0x0019ff80` | verified | |
| `MAPersonBuildingAttackState::onEnter` | `0x001a0b10` | verified | move mode 7 |
| `MAPersonBuildingAttackState::onUpdate` | `0x001a0b50` | verified | x87 above (every store checked; Atan2 ulp-level). Outside the arc the edge goes to SetTargetAngles' second (pitch) argument with heading 0 and no rates, as the listing pushes it |
| `MAPersonBuildingAttackState::canRun` | `0x0019ff90` | verified | |
| `ai_state::updateFollow` | `0x0019c300`, `0x001a0f50` (their common part) | verified | the two bodies are identical from FindByUID on; a missing followed entity ends the update (the original reads its body: OpenMA) |
| `ai_state::dangerPoints` | the globals `0x00387e90`, `0x00387e9c`, `0x00387ea8` | inferred | no writer in the executable (search_bytes and xrefs find only the two readers, 0x1a0100 and 0x1a81e0): static zeroes, the Flee's point branch dead in retail |
| `ai_state::gameTime`, `gameTimeMs`, class ids, `bodyOf`, `physicsOf`, `asMover`, `findByUid` | | openma | the globals 0x364610, 0x364608, 0x388b78, 0x388e60, 0x388d58; the casts guard stand-ins |
| `ma::rotateY` (core) | `0x00037d00 Vec3::RotateY` | verified | a core function in the plan; the unit's copy in engine/render/VectorOps gave way to core's `ma::rotateY` at the wave-4 merge (units G15 and G43 had added it to core) |
| `MACorporal::modelNode` | | openma | +0xac (unit G04's member) |
| `registerG12` | | openma | |

Names the port corrects or gives (for `local/re/names/_merged.tsv`):
`0x0019ebf0` is AISteering::AvoidObstacles (not AIState::ComputeInterceptCourse);
`0x0019e3c0` AISteering::SetGoal, `0x0019e440` SetMode, `0x0019e450`
AISteering::AISteering, `0x0019e4b0` Seek, `0x0019e560` Arrive, `0x0019e6c0`
FollowLine, `0x0019e8a0` UpdateArriveRadius, `0x0019e910` ProbeJump,
`0x0019eb20` Attach, `0x0019f560` SteerGround, `0x0019f760` SteerFlying,
`0x0019f950` SteerJump, `0x0019fbf0` Steer; `0x0019fdb0` and `0x0019fdc0`
are jumps to MoeAIState::OnEnter and the shared `ret 8`; the low-confidence
state slots (0x19fd30, 0x19fd50, 0x19fe00, 0x19fe30, 0x19fea0, 0x19ff40,
0x1a0080, 0x1a0100, 0x1a0310, 0x1a0b10, 0x1a0b50, 0x1a0f50) are confirmed
by the vtables. Outside the unit, as the calls show them: `0x0018a000` is
MAAIBrain slot 8, SelectFirstWeaponGroup: with a weapon loadout holding any
MAWpnGrp it makes the first one the selected group (0x000c5120 counts the
groups, 0x000c51d0 finds the first, 0x000c5150 sets +0x98) and returns the
selected group, null without a loadout (`0x00189fa0` Attach uses the
steering); `0x00114310` WithinRange(a, b, radius, flat); `0x00114070`
AngleDifference; `0x00114100` HeadingOf; `0x001144d0`/`0x00114600`
CanEvadeMech/CanEvadeTank; `0x00115270` ToNodeFrame; `0x00113630`
MAWpnGrp::GetBarrel; `0x00113770` MAWpnGrp::GetMuzzleNode; `0x0010a330`
MABarrel::CanFire; `0x00110cd0` MAPerson::AnimationProgress; `0x00115300`
(named MAWpnGrp::SelectTarget) is the three-ray sweep the steering probes
with; `0x00115ac0` (named MAWpnGrp::ApplyInaccuracy) is the attack's
free-space search.

## Not ported

None: every function of the unit is ported.

## Calls into other units

The unit's stubs (`G12Pending.cpp`) were replaced at the wave-4 merge by
the calls and members they stood for:

| Unit | Targets |
| --- | --- |
| G11 | MAAIBrain's members (+0x24 `m_body`, +0x88 `m_target`, +0x94 `m_lastSeen`, +0xa0-+0xbc `m_defending` .. `m_wasSlow`, +0xd0 `m_lastAttackTime`, +0xdc `m_hitTime`, +0xe0 `m_hitDamage`, +0xf4 `m_charging`, +0xf8 `m_reactionTime`, +0xfc `m_reactionDone`, +0x100 `m_moveMode`, +0x104 `m_moveTarget`, +0x110-+0x118 the follow order, +0x11c `m_pathDb`, +0x120 `m_path` with +0x13c `m_path.m_graph`, +0x14c `m_previousNode`, +0x150 `m_pathNode`, +0x158 `m_pathDone`, +0x174 `m_group`, +0x180 `m_scheduleMode`), MAMechAIBrain's (+0x1a9, +0x1b0, +0x1b4 `m_tactic`, +0x1c8 `m_jumpEnd`, +0x1dc-+0x1e8, +0x1ec `m_jumpTime`), MAPersonAIBrain's (+0x194-+0x1b4); setMoveMode 0x0018bab0, applyLocomotion 0x0018bba0, fireAtTarget 0x0018b610, scriptedAttackTarget 0x0018b990, selectWeaponGroup (slot 8) 0x0018a000, startJumpJet 0x001898c0, canJumpOver 0x00189b80, MAPathDB::graph 0x00132be0 |
| G13 | MAAIGroup::behavior (+0x9c) |
| G05 | MAMech torsoBody (+0x23c), torsoNode (+0x4b0), mechType (+0x4bc), fuel/jumpDuration (+0x50c/+0x514), setJumpLimiter (+0x524), the AI tunables +0x570-+0x580 and +0x790-+0x7a1 (accessors added at the merge), isThrusting/isJumping (slots 57, 58) |
| G10 | MAFlyer isHelicopter (+0x3ac), isPlane (+0x3cd); MAPerson engageArc (+0x3f8), pitchLimit (+0x3fc), stateAnimationProgress 0x00110cd0 |
| G17 | MATerrain::getHeight 0x000de590 |
| G08 | MAWeaponLoadout cursor (+0x98), fireClass 0x000c65a0; MABarrel range (+0xf8), canFire 0x0010a330 |
| G43 | MAWpnGrp barrel 0x00113630, updateBayNode 0x00113770, fireClass (+0xa8), and the static helpers angleDifference 0x00114070, headingOf 0x00114100, inRange 0x00114310, inTorsoArc 0x001144d0, inTurretArc 0x00114600, probeTerrain 0x00114730, hasLineOfFire 0x00114b40, isTargetCloaked 0x00115200, worldToLocalDirection 0x00115270, probeObstacles 0x00115300, findClearDirection 0x00115ac0 (the unit's `SweepHit` and `FreeSpaceProbe` became G43's `ObstacleHit` and `ClearDirectionRequest`) |
| G42 | MAPatrolStateCommon::canRun 0x001a1460, MADefendStateCommon::onEnter/canRun 0x001a61a0/0x001a6290, MAFollowStateCommon::onEnter/onExit/canRun 0x001a6310/0x001a15f0/0x001a63a0 |

Notes from the merge: the callers push a third argument to
IsTargetCloaked (MA 0x00115200), which takes two (it reads only the shooter
and the target): the port passes two. The person brain's +0x1b4 (the
building attack's starting heading) was not among unit G11's members (it
took the object as 0x1b4 bytes); it was added as `m_startHeading`, its place
at the object's end inferred. G43's names win for the helpers this record
named first (WithinRange, CanEvadeMech/CanEvadeTank, ToNodeFrame,
GetMuzzleNode).

## Missing

| MA | What | Needs |
| --- | --- | --- |
| the leash's uninitialised anchor in 0x0019c7a0 | the value of a stack slot the original never wrote | nothing to port: OpenMA uses zero |

## Tests

`tests/game/ai/test_ai_steering.cpp`: the constructor; SetGoal's threshold
(exactly 1 refused, y ignored); the arrival radius from the braking
distance; Seek's force with its roundings and its accumulation; Arrive
(proportional inside the radius, capped outside, stop within 1, a 'Mech
stops inside); FollowLine (the nearest point of the crossing line, the goal
when far off it); AvoidObstacles on a clear way (direction, length, the
probe's length from the frame time); SteerGround's throttle percent and
target heading, a tank backing up at half speed; SteerFlying (an airborne
plane kept at 30, the full desired speed with a minimum); SteerJump (none
but a 'Mech; the body lowered for the sweep and restored with the float
rounding; the throttle cut; ProbeJump's level direction); Vec3::RotateY.
`tests/game/ai/test_ai_states.cpp`: the names, priorities and keys; the
attacks refusing without a body; Walking's and Flee's timers and danger
points; a person's brain choosing Walking (the road, move mode 0); a 'Mech's
brain choosing Patrol and halting with neither waypoints nor roads; forcing
each 'Mech state by key through its slots (OnEnter and OnExit: the move
modes, the follow order dropped, the first shot's delay and the defensive
device's clock). SteerJump runs on a 'Mech's brain (the fuel refilled, the
jump jet started when airborne).

## Summary

verified 73, fixed 1, deviation 1, inferred 1, open 0, openma 3 (79 rows
covering the 71 functions of the unit and Vec3::RotateY); not ported 0;
missing 1.
