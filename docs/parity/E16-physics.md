# Parity record: E16 (the Moe physics: bodies, motion states, impacts; MoeSubObject, MoeDamageRange)

## Scope

Unit E16 of the port plan: the engine's kinematic physics ("MoePhysics",
local/re/maps/mech.md 3): the body every moving entity steps once per Update
(MoePhysicsBody, vtable 0x2fd4b0, 8 slots, 0x274 bytes; MAPhysicsBody, unit
G07, derives from it), its six motion states (MoeMotionState, 0x44 bytes),
the impact record the collision code hands it (MoeImpactInfo, 0x50 bytes),
the rate and angle helpers, and two small Moe entity classes that live in the
same source range: MoeSubObject (the per-scene-node container of sub-object
modifiers) and MoeDamageRange (a damage window with no runtime consumer,
subobj.md 8).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/physics/MoeMotionState.h/.cpp` | 56 / 37 | P | MoeMotionState 0x0021b0b0-0x0021b1c7 |
| `src/engine/physics/MoeImpactInfo.h/.cpp` | 40 / 26 | P | MoeImpactInfo::InitFromBody 0x0021b030 |
| `src/engine/physics/MoePhysics.h/.cpp` | 73 / 143 | P | the helpers that read no body: 0x002170c0-0x002175c0, 0x00217d30, 0x00218080, 0x002180b0 |
| `src/engine/physics/MoePhysicsBody.h/.cpp` | 321 / 851 | P | MoePhysicsBody 0x000f10f0, 0x00216e70-0x00219dca |
| `src/engine/physics/MoeSubObject.h/.cpp` | 61 / 63 | P | MoeSubObject 0x002164f0-0x002169a9 |
| `src/engine/physics/MoeDamageRange.h/.cpp` | 58 / 58 | P | MoeDamageRange 0x002169b0-0x00216e5f |
| `src/engine/physics/RegisterE16.cpp`, `E16.regunit` | 19 / 1 | P | the two classes' factories |
| `tests/engine/physics/*` | 1018 | O | unit tests against values worked out from the listing; `test_physics_polarity.cpp` pins the branch polarities NaNs, ties and boundary values expose (a negative or NaN network correction time, opposite overrides cancelling, the 0.005 snap, airborne strictly above 0.05, blocked at a horizontal speed of exactly 1); `test_retail_physics.cpp` is gated on `OPENMA_GAME_DATA` |

Original address ranges: 0xf10f0-0xf110e, 0x2164f0-0x216506,
0x216570-0x216586, 0x2165d0-0x21676e, 0x2167d0-0x219dca,
0x21b030-0x21b1c7, 0x237d60-0x237d98.

Classes: `MoePhysicsBody` (vtable 0x2fd4b0, 8 slots; the slots as
vtables.md 7.6, slot 4 the /OPT:ICF body 0x00212420 that returns 0, slot 7
the shared `ret 8` no-op 0x00011b40), `MoeMotionState`, `MoeImpactInfo`,
`MoeSubObject` (MoeClassInfo 0x350ffc, 0x80 bytes, vtables 0x3204e0,
0x3204d4 at +0x20, 0x3204cc at +0x24), `MoeDamageRange` (MoeClassInfo
0x351024, 0x7c bytes, vtables 0x320558, 0x32054c at +0x20, 0x320544 at
+0x24). The editor slots 16-18 of the two Moe classes (0x00216510,
0x00216770, 0x00216590; 0x00116df0, 0x00070d60, 0x00070d70) are not in the
unit and not ported, as for every Moe class.

Numerics: every function that loads, stores or compares a float was read in
assembly (REA `procedure_assembly`), the pseudocode only for structure;
Ghidra's pseudocode reorders several sums (TurnRateLimit, HasRateOverride,
DecayImpulse, GetForwardSpeed) and loses operands in the x87-damaged
functions, the assembly wins everywhere. The ports keep x87 intermediates in
`X87` and round where the original stores a dword (members, spills,
by-value arguments, `FST`); comparisons keep the original's polarity so that
NaNs take the same branches. The step's milliseconds are read as unsigned
(FILD plus 2^32) and scaled by the float 0.001f (`MoePhysics::msToSeconds`);
most functions store the result as a float, Move (0x00218380) keeps it
unrounded. Every constant was read from the executable: 0.001f (0x2e9b94),
4294967296.0f (0x2e98bc), 0.005f (0x3205ec), 3.0f (0x2ecd40, 0x3205e8),
360.0f (0x306af4, 0x320658), 180.0f (0x2fd4dc), 0.05f (0x2e854c), 0.01f
(0x2f5c84), 0.017453292f (0x2ea128), 57.29578f (0x2f6cc0), 0.1f (0x2e8678),
2.0f (0x35104c), 0.5f (0x2e9e64), 0.0002f (0x2eba28), 1e-6f (0x2ea0d0),
0.95f (0x3205dc), 0.98f (0x3205e0), 5.0f (0x3205e4), 1000.0f (0x2ecebc),
12.0f (0x312b8c), 200.0f (0x2fd514), the gravity (0, -10, 0) (0x351050) and
the frame step in seconds (the double 0x364600, `gameTimer().frameDt()`).

x87 review list (all seven read store by store): 0x00217b60, 0x002183e0,
0x00218f60, 0x002191e0, 0x00219930, 0x00219ac0, 0x00219d60 (rows below).
The FastLength3 callers 0x00218d50 and 0x00219ac0 call core's
`math::fastLength3`; the one `_ftol` (0x00219ac0) is core's `ftolU32`.

## Functions

### Motion state and impact info

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MoeMotionState::clear` (and the member initialisers) | `0x0021b190 MoeMotionState::Clear` | verified | the state's constructor (the body's constructor runs it on each state): all 17 words 0 |
| `MoeMotionState::getSpeed` | `0x0021b0b0 MoeMotionState::GetSpeed` | verified | +0x24, left in ST0 |
| `MoeMotionState::setSpeed` | `0x0021b0c0 MoeMotionState::SetSpeed` | verified | also fills BinkMovie's slot 21 (/OPT:ICF) |
| `MoeMotionState::setAngularRates` | `0x0021b0d0 MoeMotionState::SetAngularRates` | verified | (yaw, pitch, roll) each below -360 to -360, else above 360 to 360 (NaN kept), stored +0x38 pitch, +0x3c yaw, +0x40 roll |
| `MoeImpactInfo::initFromBody` | `0x0021b030 MoeImpactInfo::InitFromBody` | verified | words 0-10 and 14-19 zeroed; from a body its mass (+0x13c), inverse inertia (+0x14c), velocity (+0x54) and restitution (+0x158). Words 11-13 are not written: the original leaves the stack's contents, OpenMA's are 0 (nothing in E16 reads them) |

### Helpers (MoePhysics)

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MoePhysics::approachRate` | `0x002170c0 MoePhysics::ApproachRate` | verified | x87: the difference and the step stored as floats, the tripled step rounded again, the result unrounded. Snap within 0.005; the step tripled when target and current lie on opposite sides of 0, or the difference points across 0 from the target (so slowing towards a target on the same side triples too); target when within the step |
| `MoePhysics::stepAngleTowardAtRate` | `0x002171f0` (unnamed; OpenMA: MoePhysics::StepAngleTowardAtRate) | verified | cdecl; angles wrapped with Math::FMod, the difference's sign tested unrounded (FST then FCOMP), the step float(dt * rate) compared with \|difference\|; the result wrapped once at 53 bits |
| `MoePhysics::angleDirection180` | `0x00217330` (unnamed; OpenMA: MoePhysics::AngleDirection180) | verified | from rounded, to kept unrounded for the difference (FST); 0 within 0.005, -1 when to < from, else 1 (NaN: 1) |
| `MoePhysics::stepAngleToward` | `0x00217470 MoePhysics::StepAngleToward`; `0x0021746c` is not code | verified | as above with the step float(dt * *rate) compared by magnitude (arrival zeroes *rate) and always added. 0x0021746c, listed as a function of 4 bytes, is the NOP padding after 0x00217390 |
| `MoePhysics::removeNormalComponent` | `0x002175c0 MoePhysics::RemoveNormalComponent` | verified | x and z zeroed on opposite strict signs, y only when moving up into a downward normal |
| `MoePhysics::cross` | `0x00217d30` (unnamed; OpenMA: MoePhysics::Cross) | verified | a x b with each component rounded once: core's `Vec3::cross` |
| `MoePhysics::dampedSpring` | `0x00218080` (unnamed; OpenMA: MoePhysics::DampedSpring) | verified | cdecl, MACorporal's (0x000e7e70, 0x000e80b0); v stored with FST and used unrounded for x; returns x unrounded |
| `MoePhysics::inverseInertia` | `0x002180b0` (unnamed; OpenMA: MoePhysics::InverseInertia) | verified | 12 / (mass * 200) on each axis, 0 for a zero mass (NaN computes) |
| `MoePhysics::msToSeconds` | (the idiom FILD, +2^32 when negative, FMUL 0.001f in every step function) | openma | the shared expression; callers round where the original stores |

### MoePhysicsBody

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MoePhysicsBody::MoePhysicsBody` | `0x00217d90 MoePhysicsBody::MoePhysicsBody` | verified | member initialisers: limits, mass, inertia 0; gravity -10 stored then the vector 0x351050 copied (the same); restitution 0.5; flags +0x25c, +0x25f, +0x263, +0x264 set; contacts, limits, locks 0; +0x234..+0x243 not written (not represented) |
| `MoePhysicsBody::~MoePhysicsBody` | `0x00216e70 MoePhysicsBody::~MoePhysicsBody`, `0x000f10f0` (scalar deleting) | verified | the six states' destructors are the no-op 0x000117e0 |
| `computeDriveVelocity` (slot 1) | `0x00219360 MoePhysicsBody::ComputeDriveVelocity` | verified | ApproachRate from the state's speed to the **target state's** speed (mech.md 3.3 says the previous state's: corrected below), times GetForward, each component rounded |
| `move` (slot 2) | `0x00218380 MoePhysicsBody::Move` | verified | dt unrounded; x adds the product unrounded, y and z round it first |
| `isAirborne` (slot 3) | `0x00217080 MoePhysicsBody::IsAirborne` | verified | (y - ground) unrounded > 0.05f, or vy > 0 |
| `groundHeight` (slot 4) | `0x00212420` (an /OPT:ICF body listed under unit E12 as mgFX::Controller::Evaluate) | verified | returns 0: the base body stands on y = 0 |
| `groundNormal` (slot 5) | `0x002181c0` (unnamed; OpenMA: GetGroundNormal) | verified | (0, 1, 0) |
| `resetKinematicOverrides` (slot 6) | `0x002181e0 MoePhysicsBody::ResetKinematicOverrides` | verified | kinematic: state and target velocity and speed 0; kinematic rotation: both states' rates 0; both flags cleared |
| `applyCorrectionSpeed` (slot 7) | `0x00011b40` (the shared `ret 8`) | verified | no-op; MAPhysicsBody's 0x001876f0 applies the mech's animation speed |
| `step` | `0x00219d60 MoePhysicsBody::Step` | verified | x87 (assembly): only the network time is compared (== 0, NaN blends). Order: state to previous, IntegrateRotation, then unless frozen: IntegrateLinear or NetCorrectionBlend, contacts cleared, DecayImpulse, DecayAngularOverride. The contacts and both decays are inside the not-frozen branch (mech.md 3.3 lists them after it) |
| `integrateRotation` | `0x00219410 MoePhysicsBody::IntegrateRotation` | verified | rates ApproachRate'd (per unlocked axis) towards the target rates, the yaw rate limited by TurnRateLimit (the negative limit computed limit * -1.0f), the overrides applied; steer-to-angle (no override): StepAngleToward per axis and the target rate cleared on arrival; otherwise angle += rate * dt. Rates, heading and pitch spilled as floats, the roll kept in ST0 until its store. A kinematic rotation calls ResetKinematicOverrides directly (not through slot 6) |
| `integrateLinear` | `0x00219930 MoePhysicsBody::IntegrateLinear` | verified | x87 (assembly, the decompile is damaged): velocity = (0 + drive) + free after ApplyGravity, ResolveContacts, Move (slot 2), the ground height (slot 4) probed at the new x, z and the **old** y, state velocity and the network target's velocity set, position set, speed = GetForwardSpeed, CheckLanding (terrain follow only), ClampToGround |
| `netCorrectionBlend` | `0x00219ac0 MoePhysicsBody::NetCorrectionBlend` | verified | x87 (assembly): false when the time is <= 0. While time > dt: v = (target - previous position) * float(1 / time) with x and y unrounded, z rounded first; time -= dt; speed = float(FastLength3(v)) into the state, and into the target from 1 up; slot 7; position = previous + float(v * dt); ground probed at the pre-step height; the network target keeps v, the state's velocity is cleared. Else: the target's position and speed, then IntegrateLinear(dt - ftol(time * 1000)) and time 0 |
| `decayImpulse` | `0x00218f60 MoePhysicsBody::DecayImpulse` | verified | x87 (assembly): \|impulse\| summed z, y, x. Ground: x term ix * -0.95 unrounded, y and z rounded; airborne: gravity. The x change rounded before it is added, y and z added unrounded. Below 5: impulse, free velocity and the state's velocity zeroed |
| `decayAngularOverride` | `0x00217b60 MoePhysicsBody::DecayAngularOverride` | verified | x87 (assembly): on the ground each override - 0.98 * override * dt (one rounding); below 3 each snaps to 0; written back through SetAngularRates; when all three snapped, the free state's, the impulse state's and **the state's** rates are zeroed too (the decompile misses the third) |
| `applyGravity` | `0x00218280 MoePhysicsBody::ApplyGravity` | verified | the free state clamped first; gravity only airborne and not disabled; x and y add the product unrounded, z rounds it first (register pressure) |
| `clampToGround` | `0x00218120 MoePhysicsBody::ClampToGround` | verified | off with +0x260 or without terrain follow; the airborne test is on the body's state, the clamp on the state passed (ApplyGravity passes the free state, so a downward free velocity is cleared on the ground) |
| `resolveContacts` | `0x00218d50 MoePhysicsBody::ResolveContacts` | verified | FastLength3 for the impulse and for "moving" (> 1e-6); each normal normalized in place (Vector3::Normalize inlined: core's `Vec3::normalize`), components below 0.0002 zeroed, RemoveNormalComponent; blocked when (z^2 + x^2) <= 1 (NaN too) while moving. The original also sums the normals into a local it never reads |
| `checkLanding` | `0x00219830 MoePhysicsBody::CheckLanding` | verified | airborne before, not now, landing pending: an impact with no mass, no lever arm and the ground normal (slot 5) through ApplyImpact |
| `turnRateLimit` | `0x00218580 MoePhysicsBody::TurnRateLimit` | verified | \|v\|^2 summed z, x, y; k = s * 0.1 (halved with +0x25e) compared unrounded with the radius; float(sqrt(s) / k * 57.29578 * 3); at most \|max rotation speed\| |
| `applyRateOverrides` | `0x00217b00 MoePhysicsBody::ApplyRateOverrides` | verified | a non-zero override (NaN too) replaces the rate |
| `hasRateOverride` | `0x00219150 MoePhysicsBody::HasRateOverride` | verified | (roll + yaw) + pitch != 0, else \|impulse\| != 0 |
| `applyImpact` | `0x00219710` (unnamed; OpenMA: MoePhysicsBody::ApplyImpact) | verified | needs +0x25f; idle (no impulse, no override, not contact-only): previous position and angles restored, linear then angular impulse into the impulse state; else the normal is added (at most 6) |
| `applyLinearImpulse` | `0x00218660` (unnamed; OpenMA: ApplyLinearImpulse) | verified | x87: e = mean restitution unrounded, clamped (NaN kept); j = ((-(e + 1) dv) . n / ((n . n)(1/m_other + 1/m))) / m; \|j n\| > 5: out velocity = v + j n, free velocity 0, landing pending when the new vy (unrounded) > 1; the other entity kept (+0x1e4) unless the denominator is 0 |
| `applyAngularImpulse` | `0x002188e0` (unnamed; OpenMA: ApplyAngularImpulse) | verified | x87: e rounded to float; both bodies' (I (r x n)) x r with the original's spills (some products rounded, some not, as listed in the source); the angular change I (r x j n) added to the state's rates in radians; set through SetAngularRates (degrees) when it exceeds 3 degrees per second |
| `setMaxSpeed` | `0x00216f10 MoePhysicsBody::SetMaxSpeed` | verified | +0x114 and the cap +0x118 |
| `setSpeedCap` | `0x00216f30 MoePhysicsBody::SetSpeedCap` | verified | below 0: 0; above the maximum: the maximum; NaN kept |
| `setMaxRotationSpeed` | `0x00216f90 MoePhysicsBody::SetMaxRotationSpeed` | verified | +0x120 and the clamp +0x124 |
| `setMaxAccel`, `setMaxRotationAccel`, `setCollisionCoeff`, `setSteerToAngle`, `setGravityDisabled`, `setTerrainFollow`, `setDriveEnabled` | `0x00216f80`, `0x00216fb0`, `0x00216fc0`, `0x00216fd0`, `0x00216fe0`, `0x00216ff0`, `0x00217000` | verified | one store each |
| `setMass` | `0x002191c0 MoePhysicsBody::SetMass` | verified | the mass and InverseInertia |
| `setThrottlePercent` | `0x00217690 MoePhysicsBody::SetThrottlePercent` | verified | pct (int) * max speed * 0.01f at 53 bits, stored; clamp: not below the cap -> the cap, not above -cap -> -cap; into the target state |
| `setTurnPercent` | `0x00217710 MoePhysicsBody::SetTurnPercent` | verified | three int percentages (the decompile shows the third as a float: FILD in the assembly) times the max rotation speed; clamp to +-the rotation clamp; the target state's SetAngularRates |
| `clampAngle` | `0x00217010` (unnamed; OpenMA: ClampAngle) | deviation | Wrap180 clamped to the limits at 53 bits. OpenMA: a negative axis is treated as unlimited (the original indexes before the arrays); the game passes 0-2 |
| `angleDirection` | `0x00217390` (unnamed; OpenMA: AngleDirection) | verified | limited axis: 0x00217330; free: both wrapped into [0, 360) at 53 bits, the difference in [-180, 180), (d > 0.005) - (d < -0.005) |
| `setTargetAngles` | `0x00217810` (unnamed; OpenMA: SetTargetAngles) | verified | limited axes: Wrap180 stored, compared unrounded with the minimum, then the stored float with the maximum; rates direction * rotation clamp * scale through the target state's SetAngularRates (the clamp +-360 applies) |
| `setTargetAngle` | `0x002179e0` (unnamed; OpenMA: SetTargetAngle) | verified | ClampAngle stored with FST; the rate stored directly (no +-360 clamp); other axes do nothing |
| `setTargetFromDirection` | `0x002183e0` (unnamed; OpenMA: SetTargetFromDirection) | verified | x87 (transcendentals: Math::Atan2, ulp-level): heading atan2(x, z), pitch atan2(-y, float(sqrt(float(z^2 + x^2)))), each times 57.29578f and stored, then as SetTargetAngle; roll targets 0 |
| `setAngleLimits` | `0x00217ff0` (unnamed; OpenMA: SetAngleLimits) | deviation | both limits through Math::WrapDegrees180, then the axis's current angle through ClampAngle. OpenMA: an axis outside 0-2 is ignored (the original writes past the arrays) |
| `getForward` | `0x002191e0 MoePhysicsBody::GetForward` | verified | x87 (transcendentals, ulp-level): Math::SinCos of heading * 0.017453292f, (0, 0, 1) turned with x = float(z s + x c), z = float(z c - s x); gravity disabled and +0x25e clear: Matrix4::FromYawPitchRoll (identity first) and TransformPointInPlace (core) |
| `getForwardSpeed` | `0x00219300 MoePhysicsBody::GetForwardSpeed` | verified | ((vy - fy) fwd.y + (vz - fz) fwd.z) + (vx - fx) fwd.x, the differences unrounded (the decompile shows another order) |
| the accessors (`state()`, `targetState()`, flags, limits) | (field reads and writes of the original's callers) | openma | members are protected; the other units read and write them through these |

### MoeSubObject and MoeDamageRange

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MoeSubObject::MoeSubObject` | `0x002165d0 MoeSubObject::MoeSubObject` | verified | MoeEntity's, the name "", flags \| 0x100 (already in MoeEntity's 0x1a0) |
| `MoeSubObject::create` | `0x002166a0 MoeSubObject::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap (as unit E15's classes) |
| `MoeSubObject::~MoeSubObject` | `0x00216640`, `0x00216750` (scalar deleting) | verified | the name, then MoeEntity's |
| `MoeSubObject::typeName` | `0x00216500` | verified | "Sub Object" |
| `MoeSubObject::copyFrom` | `0x002167d0` | deviation | the name taken only from a sub-object (the original asks IsKindOf, ignores the answer and reads src's +0x74 whatever src is; see E15's copyFrom rows); then MoeEntity's |
| `MoeSubObject::classInfo` | `0x002164f0 MoeSubObject::GetClassInfo` | verified | 0x350ffc |
| `MoeSubObject::saveProperties` | `0x00216820 MoeSubObject::SaveProperties` | verified | SubObjectName (string), then the base's true |
| `MoeSubObject::loadProperties` | `0x002168d0 MoeSubObject::LoadProperties` | verified | SubObjectName with the current name as the default |
| `MoeSubObject::handleMessage` | `0x00216570` | verified | MoeEntity's HandleMessage (0x0006d990), then the type read again (0x00071640) and dropped. The same body fills the +0x24 slot of MANoIteration, MAModifierHolder and MASeldomIterate (unit G20) |
| `MoeDamageRange::MoeDamageRange` | `0x002169c0 MoeDamageRange::MoeDamageRange` | verified | MoeEntity's, both ends 0 (mech.md 6.3's "2.0 / 0 / -10" is not what the constructor stores; subobj.md 8 agrees) |
| `MoeDamageRange::create` | `0x00216a60 MoeDamageRange::Create` | deviation | the C++ allocator (the constructor inlined in the original) |
| `MoeDamageRange::~MoeDamageRange` | `0x002169f0`, `0x00216b40` (scalar deleting) | verified | MoeEntity's |
| `MoeDamageRange::typeName` | `0x00216a10` | verified | "Damage Range" |
| `MoeDamageRange::copyFrom` | `0x00216a20 MoeDamageRange::CopyFrom` | deviation | both ends taken only from a damage range (see above) |
| `MoeDamageRange::classInfo` | `0x002169b0 MoeDamageRange::GetClassInfo` | verified | 0x351024 |
| `MoeDamageRange::saveProperties` | `0x00216b60 MoeDamageRange::SaveProperties` | verified | DamageMinRange, DamageMaxRange (int32) |
| `MoeDamageRange::loadProperties` | `0x00216ce0 MoeDamageRange::LoadProperties` | verified | the current values as defaults |
| `registerE16` | `0x00237d60 StaticInit_Register_MoeSubObject`, `0x00237d80 StaticInit_Register_MoeDamageRange` | verified | the registrations themselves are the registry's slots 374 and 375 (B01); E16 attaches the two factories |

## Not ported

| MA | Why |
| --- | --- |
| `0x0021746c FUN_0021746c` | not a function: the four NOP bytes of alignment between 0x00217390 (which ends with `ret 0xc` at 0x00217469) and 0x00217470; REA decompiles the next function from it |

## Calls into other units

None go through pending stubs. MoeImpactInfo's +0x48 and +0x4c, which E16
never reads, are named after unit G04's use since the merge (`contact`, the
collision record's other node, and `amount`), and MoeMotionState has two
OpenMA accessors for the three angles (`angles`, `setAngles`) that G04 reads
and writes together. MoeEntity's constructor, destructor,
CopyFrom, IsKindOf and HandleMessage (unit E15) are called directly; the
"Moe\MoeEntity" heap of the two Create functions (unit E01) is replaced by
the C++ allocator (deviation rows above). Core's `math::` functions (FMod,
Abs, WrapDegrees180, SqrtClamped, FastLength3, Atan2, SinCos),
`Vec3::normalize`, `Vec3::cross`, `Mat44::fromYawPitchRoll`,
`Mat44::transformPointInPlace` and `ftolU32` are the foundation's.

## Corrections to the maps

* mech.md 3.3: Step clears the contacts and runs both decays only when the
  body is not frozen. The drive velocity approaches the **target state's**
  speed (+0x8c + 0x24, what SetThrottlePercent writes), not the previous
  state's. IntegrateLinear adds no impulse: ResolveContacts replaces the
  velocity with a non-zero impulse. The ground probe takes the new x and z
  with the y of before the move.
* mech.md 3.2: the four states are +0x04 (previous), +0x48 (current), +0x8c
  (target: angles +0xb8.., rates +0xc4 pitch / +0xc8 yaw / +0xcc roll,
  speed +0xb0) and +0xd0 (network target, used by NetCorrectionBlend),
  then +0x15c (impulse: velocity +0x168, rate overrides +0x194..) and +0x1a0
  (free: velocity +0x1ac); the base object is 0x274 bytes (MAPhysicsBody's
  fields start at +0x274). +0x25e set keeps the forward vector level and
  halves the turn limit's speed term (it is not the "full Euler" flag: the
  full rotation is used when gravity is disabled and +0x25e is clear).
  +0x1e4 is the last impact's entity, +0x244/+0x250 the per-axis angle
  limits, +0x268 the limited flags, +0x25f collision response, +0x260 no
  ground clamp.
* mech.md 3.5: the angular override's decay is override - 0.98 * override
  * dt (on the ground only), and the final snap also zeroes the state's and
  the free state's rates.
* mech.md 6.3: MoeDamageRange's constructor stores 0 and 0.

## Summary

73 rows: verified 65, fixed 0, deviation 6, inferred 0, open 0, openma 2.
79 of the unit's 80 functions ported; 0x0021746c is padding, not a function.

Review: 40 of the ported functions were read again in REA's assembly
against the port (all seven of the x87 review list; Step, IntegrateRotation,
both impact halves and ApplyImpact, ResolveContacts, TurnRateLimit,
ApplyGravity, Move, ClampToGround, CheckLanding, ComputeDriveVelocity,
GetForwardSpeed, HasRateOverride, IsAirborne, ResetKinematicOverrides, the
constructor, ApproachRate, both angle steppers, both angle-direction
functions, ClampAngle, SetTargetAngle(s), SetAngleLimits, the throttle and
turn commands, Cross, DampedSpring, SetAngularRates, InitFromBody, and
MoeSubObject's CopyFrom, HandleMessage and LoadProperties), with the stack
slots traced for every float store and every FCOMP/TEST AH pair checked for
its NaN polarity; the vtables 0x2fd4b0, 0x3204e0, 0x320558 and their
secondaries and the 29 constants were read from the bytes. No difference
was found.
