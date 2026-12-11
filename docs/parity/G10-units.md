# Parity record: G10 (the other units)

## Scope

Unit G10 of the port plan: the units other than the 'Mech, every one an
MAMover (unit G07) with an embedded AI brain (unit G11): MAPerson, the
infantry and civilians (the animation chosen from speed, turn and the
brain's shots, the 'Mech crush); MAFlyer, the helicopters, planes and drop
ships (the helicopter's hover and height hold, the plane's bank, the crash
that keeps the destroyed message until the flyer lands); MATurret and
MATank, with their two extra bodies (the turret's yaw and the barrel's
pitch) posed onto the model's nodes; MAVehicle, the soft vehicles a 'Mech
kicks over; MAElemental, the debug-driven walker.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/units/MAPerson.h/.cpp` | 146 / 311 | P | MAPerson (0x404 bytes, 47 slots) |
| `src/game/units/MAFlyer.h/.cpp` | 159 / 414 | P | MAFlyer (0x448 bytes, 48 slots) |
| `src/game/units/MAElemental.h/.cpp` | 93 / 139 | P | MAElemental (0x208 bytes, 47 slots) |
| `src/game/units/MATurret.h/.cpp` | 121 / 235 | P | MATurret (0x8ac bytes, 47 slots) |
| `src/game/units/MATank.h/.cpp` | 126 / 222 | P | MATank (0x8a8 bytes, 47 slots) |
| `src/game/units/MAVehicle.h/.cpp` | 104 / 256 | P | MAVehicle (0x3fc bytes, 47 slots) |
| `src/game/units/UnitHelpers.h/.cpp` | 53 / 63 | P | the slot bodies the unit vtables share (0x137910, 0x137f50, 0x137980), the turret and tank track-node callbacks |
| `src/game/units/RegisterG10.cpp`, `G10.regunit` | 28 / 1 | P | the factories |
| `src/game/units/G10Pending.h/.cpp` | 100 / 142 | O | the stubs of G10's calls into code not ported yet |
| `tests/game/units/*` | 1118 | O | unit tests and the retail Mission01 run (every unit record a real object with its record's values; 300 game frames with the AI off) |
| `tests/game/units/test_retail_person_animation.cpp` | 381 | O | Mission01 on a real renderer with its models: a person driven forward walks, then runs, with its animations (state, the animation by name, its progress on the game clock, the legs posed every game frame, the bones' drawn blend); the player's 'Mech walks with ApplyAnimSpeed's rate |

Original address ranges: 0x110310-0x110397, 0x110440-0x1108bd,
0x1109e0-0x1113f7, 0x111510-0x1117d9, 0x111a80-0x11315a, 0x137870-0x137926,
0x137970-0x137a6e, 0x137c20-0x137f88, 0x1380e0-0x13845c, 0x1387c0-0x1397fd,
0x139920-0x139bcb, 0x139eb0-0x13afa2, 0x13b010-0x13b15e, 0x13b1f0-0x13b9c9,
0x235570-0x2355a8, 0x235a50-0x235ac8 (113 functions).

Classes (vtables read from the executable's index): MAPerson (0x301df8,
0x301de0 at +0x98, 0x301de8 at +0x24, 0x301df0 at +0x20), MAFlyer
(0x301fa8, 0x301f8c, 0x301f94, 0x301f9c), MAElemental (0x3066a8, 0x306690,
0x306698, 0x3066a0), MATurret (0x306798, 0x306780, 0x306788, 0x306790),
MATank (0x306ba0, 0x306b84, 0x306b8c, 0x306b94), MAVehicle (0x306d10,
0x306cf4, 0x306cfc, 0x306d04).

The brains are unit G11's: each unit's constructor builds its brain in place
in the original (MAPerson at +0x238, the others at +0x1e4) and calls its
slots 5 (Attach) and 6 (Update); OpenMA holds a pointer the pending
constructors leave null, so the units run without thinking until G11 lands.
The brains' Attach stubs answer true so that the units still activate.

Every function was fetched fresh from REA (pseudocode) and read in the
assembly except the trivial ones marked "decomp" (field copies, getters, a
string); the stores of the float code and the comparison polarities are
noted per row. The x87 review function, MA 0x00111c10 (the helicopter's
flight: FastLength3, Cos), was read instruction by instruction: every
FSTP float (the yaw fraction, the bank and pitch arguments, the slowdown's
k, the free velocity's components, the bob's y and phase) is a float store
in the port and every other value stays X87; the Cos is ulp-level (FCOS)
until hardware reference data exists. The constants were read from the
executable (0x0034c5e8, 0x0034c640-0x0034c677, 0x0034cc30, 0x00302254,
0x00306cd8, the animation names at 0x002fd388 and 0x00301d90).

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAPerson::MAPerson` | `0x00110640 MAPerson::MAPerson` | verified | decomp: MAMover's; +0x1e4 = 0, thresholds 0.05, 0.3, 0.6; the brain (MA 0x0018c4e0, pending); flag 0x1000; +0x3f8 = +0x3fc = 45, +0x3f0 = 0, +0x3f4 = 100; +0xb4 = 2; eight speeds 1.0; MoeEntity flag 0x8; eight handles -1. +0x1f4 and +0x400 are not set (OpenMA: 0) |
| `MAPerson::create` | `0x00110d20 MAPerson::Create` | deviation | 0x404 bytes from the "Moe\MoeEntity" heap in the original; the C++ allocator here (memory only) |
| `MAPerson::~MAPerson` | `0x00110320`, `0x00110730` (scalar deleting), `0x00110630` (observer thunk) | verified | the brain's destructor (MA 0x0018c4d0, pending), MAMover's |
| `MAPerson::classInfo` | `0x00110310 MAPerson::GetClassInfo` | verified | 0x0034c5c0 |
| `MAPerson::isValidParent`, `unitIsValidParentOnCorporal` | `0x00137f50` (named MAEntityShared_IsValidParent_137f50) | verified | decomp: null false; kind of MACorporal true; else MAMover's (MA 0x00105740) |
| `MAPerson::typeName` | `0x00110510` | verified | "Civilian" |
| `MAPerson::update` | `0x001104d0 MAPerson::Update` | verified | the corporal's bit 0x4000 = IsSoldier (+0x3f0), brain slot 6 (MA 0x0018bc90, pending), MAMover::Update |
| `MAPerson::activate` | `0x00110750` (named maybe_MAPerson::Activate), `0x00110840` (its tail, a separate Ghidra function) | verified | assembly: MAMover::Activate; a parent kind of MACorporal: IgnoreCollisionsWith(parent), body SetSpeedCap(0); +0x1a0 == 0.0 (ordered; NaN keeps it) takes +0x3f4; brain slot 5 with the person (pending: true); with a node: the sphere's centre is the node's world sphere centre (+0xd8) less its position (MA 0x0004c200), each component a float store; radius float(r * 0.8f) (0x002fcba8); a new SphereVolume (MA 0x0004c750, 0x001fa7c0) set with SetBoundingVolume(vol, false), the node's flag 0x1000; the corporal's 0x40. OpenMA: a missing body skips the speed cap |
| `MAPerson::copyFrom` | `0x001105d0 MAPerson::CopyFrom` | verified | decomp: +0x3f0..+0x3fc, then MAMover's. OpenMA: a source that is no MAPerson gives nothing (the original reads it regardless) |
| `MAPerson::processCollisions` | `0x000117e0` (slot 25) | verified | the shared no-op |
| `MAPerson::updateAfterStep` | `0x00110a80` | verified | assembly, x87: the heading difference (MA 0x00114070, unit G43, pending: 0) stored as a float; speed and target speed: max == 0.0 gives 0 and 0 (NaN divides); else inv = 1/max unrounded, speed' = float(float(speed) * inv), target' = float(inv * target); the fired flag (brain +0x194, pending) gives Firing and clears it; a soldier with a target (brain +0x88, pending), \|speed'\| <= walk and \|angle\| < 50 (both ordered) FirePose; \|speed'\| > walk: Run if \|target'\| > run else Walk; else Walk when the yaw rate > 0 else Stand. Primary animation (MA 0x00052160) kept at +0x400 when not 0; a changed state with a node: handle (MA 0x00110590) to +0xb0, slot 3 PlayAnimationIdx(handle, 1.0, speed). OpenMA: a model that is no animation node stops after the state |
| `MAPerson::animationHandle` | `0x00110590` | verified | decomp: the name table 0x0034c5e8 ("", walk, walkfast, run, fire pose, firing; 6 and 7 none) through slot 1 FindAnimation, cached at +0x218. OpenMA: no name searches "" |
| `MAPerson::animationProgress` | `0x00110520` | verified | assembly: 0 unless +0x400 is the handle; slot 5 rounded to float; 1 when it is the primary one and exactly 0 |
| `MAPerson::stateAnimationProgress` | `0x00110cd0` | verified | decomp: the handle cached inline, then 0x00110520; called by the person attack states (MA 0x001a0310, 0x001a0b50, unit G12) |
| `MAPerson::preDamage` | `0x001109e0` | verified | assembly: a sender kind of MAMech: speed = ftol(SqrtClamped(float((x*x + y*y) + z*z))) of its body's velocity; above +0xdc (unsigned) with hit points: slot 23 TakeDamage(speed, sender); MAMover::PreDamage only for other senders. OpenMA: a null sender is no 'Mech (the original calls IsKindOf through null) |
| `MAPerson::postDamage` | `0x00110460` | verified | assembly: no sender entity: ApplyImpact(msg +0x18, false); not rubble nor power-up: ApplyImpact(.., true); then MAMover::PostDamage |
| `MAPerson::brain` | `0x00110390` (slot 42) | verified | +0x238 |
| `MAPerson::saveProperties` | `0x00110dd0 MAPerson::SaveProperties` | verified | decomp: PersonIsSoldier (int32), EngageRadius, EngageArc, PitchLimit (float), then MAMover's |
| `MAPerson::loadProperties` | `0x00111080 MAPerson::LoadProperties` | verified | decomp: PersonIsSoldier default 0; the floats default to the current values; then MAMover's (which reads EngageRadius again into +0x1a0) |
| (inherited) | `0x001378e0` (slot 2 of the six units and of MAEffectCluster, MAProjectile, MARubble, MAEffectShield ...) | verified | decomp: forwards to MA 0x0017ad30, MACorporal::Validate's copy: the units inherit MACorporal::validate |
| (inherited) | `0x00110440` (receiver slot 0 of MAPerson, MATurret, MATank) | verified | decomp: MACorporal::OnMessage, then the message's type read and dropped: inherited |
| `registerG10` | `0x00235570 StaticInit_Register_MAPerson` | verified | the class in the registry's slot 164 (B01's table); the factory attached here |
| `MAFlyer::MAFlyer` | `0x001115f0 MAFlyer::MAFlyer` | verified | decomp: MAMover's; the brain (MA 0x0018ca70, pending); +0x3a8 = 100, +0x3ac = 0, +0x3b0..+0x3bc = 0, +0x3c0 = 0, +0x3c4 = 30, +0x3c8 = 15, +0x3cc..+0x3ce = 0, +0x3d0 = 0, +0x3d4 = 0.01; MADestroyedMsg(0, 0) at +0x3d8; MoeEntity flag 0x8; +0x444, +0x446, +0x447 = 0; +0xb4 = 2. +0x445 is not set (OpenMA: false) |
| `MAFlyer::create` | `0x001122e0 MAFlyer::Create` | deviation | the C++ allocator (0x448 bytes from the "Moe\MoeEntity" heap in the original) |
| `MAFlyer::~MAFlyer` | `0x00111370`, `0x001116f0` (scalar deleting), `0x001115e0` (observer thunk) | verified | the message's destructor, the brain's (MA 0x0018ca60, pending), MAMover's |
| `MAFlyer::classInfo`, `typeName` | `0x00111360 MAFlyer::GetClassInfo`, `0x00111510` | verified | 0x0034c628; "Flyer" |
| `MAFlyer::isValidParent`, `unitIsValidParent` | `0x00137910` (slot 3 of MAFlyer, MAElemental, MATank, MAVehicle, MAMech) | verified | decomp: null false, else MAMover's |
| `MAFlyer::syncModelToBody`, `unitSyncModelToBody` | `0x00137980` (slot 21 of MAFlyer and MAElemental) | verified | decomp: MACorporal's, its answer dropped; true |
| `MAFlyer::activate` | `0x00111710 MAFlyer::Activate` | verified | assembly: MAMover::Activate; IsPlane sets +0x3cc (IsDropShip); helicopter or +0x3cc: body +0x25e = 1, and for +0x3cc SetTerrainFollow(1), IsHelicopter cleared; brain slot 5 (pending: true); SetGravityDisabled(1); SetMaxSpeed(float(max + 10.0f)); +0x1a0 == 0.0 (ordered) takes +0x3a8; the corporal's 0x8000000. OpenMA: a missing body skips the body's calls |
| `MAFlyer::update` | `0x00112110 MAFlyer::Update` | verified | decomp: MAMover::Update, brain slot 6 (pending), crashing and not airborne (body slot 3): MACorporal::OnMessage (MA 0x00130940) with the kept message; helicopter: 0x00111c10, else plane (+0x3cd): 0x00111f40 |
| `MAFlyer::updateHelicopter` | `0x00111c10` (named maybe_MAFlyer::UpdateFlight) | verified | x87 review, assembly: the speed read when the cap is not 0 (dropped); yaw fraction = float(yawRate / maxRot) unless maxRot == 0.0 (NaN divides); SetTargetAngle(1, 5 (75 crashing), 1, 0.1); \|yawRate\| > 5 (ordered, else 0): SetTargetAngle(2, float(fraction * -40.0f (0x00302254)), 1, 0.3); crashing: l = FastLength3(x, 0, z) of the free velocity, k = float(-(dt * 0.03f * l) + l) (dt the double 0x00364600), below 0 (ordered) 0, (x, 0, z) normalized (MA 0x00037c50), free = (float(nx k), y, float(nz k)); else a zero sum of squares (unrounded): first frame phase = 0x3fc90fdb, centre = position, bobbing; later y = float(centre.y + Cos(phase)) (MA 0x001f5a70, ulp-level), phase = float(dt + phase); else bobbing cleared and, for a helicopter steering to angles, the signs of y - h and prev.y - h ((x - h) < 0 ordered gives -1) differ: y = h, free = 0 (h = brain +0x1ac, pending: 0) |
| `MAFlyer::updatePlane` | `0x00111f40` | verified | assembly: the speed read (dropped); r = TurnRateLimit(velocity, 5); fraction = float(yawRate / r) when r != 0 (NaN divides), else by maxRot when that is not 0; crashing: SetTargetAngle(1, 75, 1, 0.1); airborne: \|yawRate\| > 5: float(-(70 * fraction)), else float(fraction * 0), at rate 0.3; crashing: the slowdown with 0.03 (0x0034c65c) |
| `MAFlyer::getTargetPoint` | `0x001115a0` (slot 36) | verified | decomp: the node's world position; false without a node |
| `MAFlyer::setTurn` | `0x00112190` (slot 44) | verified | assembly: body, not steering to an angle, airborne (slot 3): SetTurnPercent(ftol(fraction * 100.0f), 0, 0, 1) |
| `MAFlyer::setThrottle` | `0x00112200` (slot 45) | verified | assembly: the same conditions; SetThrottlePercent(ftol(fraction * 100.0f), 1) |
| `MAFlyer::setClimb` | `0x00112270` (slot 47) | verified | decomp: body, not steering to an angle: free velocity (0, float(value * 10), 0). Called by FlyerController::onTurn (MA 0x00184740, unit G03; its stub replaced) |
| `MAFlyer::handleMessage` | `0x00112560` (receiver slot 0) | verified | decomp: type 0x66 to 0x00112390, others MACorporal::OnMessage |
| `MAFlyer::startCrash` | `0x00112390` | verified | assembly: +0x88 = 0, UpdateHitPercent, +0x268 (brain +0x84) = 0 (pending), the message's +0x04..+0x18 and its 0x50-byte impact copied to +0x3d8, its sender set to the flyer (MA 0x00071670, MoeMsg::setSender added to E15's header), a unit sphere (0, 0, 0) volume on the node (SetBoundingVolume(vol, 0)), +0x444 = 1, gravity (0, -20 (0x0034c670), 0), +0x25e = 0, SetGravityDisabled(0), SetDriveEnabled(0), free velocity (vx, 0, vz). OpenMA: a missing node or body is skipped |
| `MAFlyer::postDamage` | `0x00111a80 MAFlyer::PostDamage` | verified | assembly: no sender entity: ApplyImpact(false); exactly MAProjectile: nothing; not crashing: ApplyImpact(true); crashing: exactly MABuilding gets MADamageMsg(building, flyer) with the impact copied, +0x20 = the flyer's position (MA 0x000e7700), +0x04/+0x08/+0x0c = 5, 20, 0, sent (MA 0x00188760); then the kept message to MACorporal::OnMessage. Always MAMover::PostDamage after |
| `MAFlyer::brain` | `0x001113f0` (slot 42 of MAFlyer, MATurret, MATank, MAVehicle) | verified | +0x1e4 |
| `MAFlyer::copyFrom` | `0x00111520 MAFlyer::CopyFrom` | verified | decomp: +0x3a8, +0x3ac, +0x3cc, +0x3cd, +0x3ce, +0x3d0, +0x3d4 (not the heights), then MAMover's. OpenMA: guarded as MAPerson's |
| `MAFlyer::saveProperties`, `loadProperties` | `0x00112590 MAFlyer::SaveProperties`, `0x00112b60 MAFlyer::LoadProperties` | verified | decomp: EngageRadius, MaxHeight, DefaultHeight (float, current value), IsHelicopter, IsDropShip, IsPlane, SlowToFire (int32, default 0), MaxFireSpeed, AtSpeedTime (float); then MAMover's |
| `MAFlyer::setDropShipOrders` | (fields +0x445..+0x447) | verified | MAActionDropShip::Execute (MA 0x00167580, unit G29) writes +0x447 take-off, +0x446 land, +0x445 crash; its stub replaced |
| `registerG10` | `0x00235590 StaticInit_Register_MAFlyer` | verified | slot 165 |
| `MAElemental::MAElemental` | `0x001379d0 MAElemental::MAElemental` | verified | decomp: MAMover's; MoeEntity flag 0x8; +0x1e4 = 0.05, +0x1e8 = 0.3, +0x1ec = 0.6, +0x1f4 = 0, +0x1f8..+0x204 = 1.0; +0xb4 = 2. +0x1f0 not set (OpenMA: 0) |
| `MAElemental::create` | `0x00137c50 MAElemental::Create` | deviation | the C++ allocator (0x208 bytes from the "Moe\MoeEntity" heap in the original) |
| `MAElemental::~MAElemental` | `0x00137880`, `0x00137a50` (scalar deleting), `0x001379c0` (observer thunk) | verified | MAMover's |
| `MAElemental::classInfo`, `typeName` | `0x00137870 MAElemental::GetClassInfo`, `0x00137900` | verified | 0x0034cc08; "Elemental" |
| `MAElemental::isValidParent` | `0x00137910` | verified | as MAFlyer's |
| `MAElemental::update` | `0x00137970` | verified | assembly: a jump to MAMover::Update (MA 0x00107410); no brain |
| `MAElemental::activate` | `0x001378b0` | verified | decomp: MAMover::Activate's answer |
| `MAElemental::copyFrom` | `0x00137990` | verified | decomp: IsKindOf(MAElemental) asked, the answer dropped; MAMover::CopyFrom |
| `MAElemental::syncModelToBody` | `0x00137980` | verified | as MAFlyer's |
| `MAElemental::updateAfterStep` | `0x00137d00` | verified | assembly: nothing in the editor; fraction = float(speed / max) (0 when max == 0.0; NaN divides); not above +0x1e4 (or NaN): slot 4 StopAnimation(+0xb0, 1) when +0xb0 is set, state 0; not above +0x1e8: 1; else 3 (+0x1f4). With a node, every frame: the name of the state (table 0x0034cc30: none, walk, walkfast, run; none as "") copied to a string; not empty: slot 1 FindAnimation to +0xb0, when not 0 slot 3 PlayAnimationIdx(handle, 1.0, +0x1f8[state]). OpenMA: a model that is no animation node plays nothing |
| `MAElemental::handleMessage` | `0x00137c20` (receiver slot 0) | verified | decomp: MACorporal::OnMessage, then type 0x67 to the debug drive (MA 0x00137a70, unit G03's `debugDriveUpdate`, which now reads +0x1e8 through `runThreshold`; its stub removed) |
| (inherited) | `0x001378c0`, `0x001378d0` (property slots) | verified | 5-byte jumps to MAMover::SaveProperties / LoadProperties (Ghidra shows the targets' bodies) |
| `registerG10` | `0x00235a50 StaticInit_Register_MAElemental` | verified | slot 203 |
| `MATurret::MATurret` | `0x001381b0 MATurret::MATurret` | verified | decomp: MAMover's; the brain (MA 0x00190650, pending); the turret body (+0x398, MA 0x00217d90); +0x60c = 0; the barrel body (+0x610); +0x89c = +0x8a0 = 1000; +0x884 = 0; +0x888 = 0; +0x88c = 270, +0x894 = 90, +0x898 = 10, +0x8a4 = 20, +0x8a8 = -20; MoeEntity flag 0x8; +0xb4 = 2; both bodies SetMaxRotationSpeed(120), SetMaxRotationAccel(1000). +0x890 is not set (OpenMA: 0; LoadProperties always sets it) |
| `MATurret::create` | `0x001389c0 MATurret::Create` | deviation | the C++ allocator (0x8ac bytes from the "Moe\MoeEntity" heap in the original) |
| `MATurret::~MATurret` | `0x00137ec0`, `0x001382e0` (scalar deleting), `0x001381a0` (observer thunk) | verified | the bodies', the brain's (MA 0x00190610, pending), MAMover's |
| `MATurret::classInfo`, `typeName` | `0x00137eb0 MATurret::GetClassInfo`, `0x00138130` | verified | 0x0034cc50; "Turret" |
| `MATurret::isValidParent` | `0x00137f50` | verified | as MAPerson's |
| `MATurret::update` | `0x001380e0 MATurret::Update` | verified | decomp: brain slot 6 (pending), the turret body's Step, the barrel body's when +0x884 is set, MAMover::Update |
| `MATurret::slot26` | `0x00138140` | verified | decomp: a jump to the brain's slot 10 (MA 0x00190620, pending: 0) |
| `MATurret::findTrackNodesCallback`, `unitFindTrackNodes` | `0x00138150 MATurret::FindTrackNodesCallback` | verified | decomp: kind of MAModSubObjectState (and not null): its +0xe0 (pending: 0) bit 0 gives slot 29's node to +0x60c, bit 1 to +0x884; true |
| `MATurret::activate` | `0x00138300` (named maybe_MATurret::Activate) | verified | assembly: MAMover::Activate; TraversePostOrderThis(0x00138150, this, null); turret body SetSteerToAngle(1), +0x5fe (frozen) = 1; barrel body SetSteerToAngle(0), +0x876 = 1; arc < 360.0f (ordered): +0x600 = 1 (limited), SetAngleLimits(0, float(arc * -0.5f), float(arc * 0.5f)) (0x002ea0dc, 0x002e9e64); a parent kind of MACorporal: IgnoreCollisionsWith; without the corporal's 0x400: MATerrain::GetHeight (MA 0x000de590, unit G17, pending: 0) of the body's position above its y (ordered): SetTerrainFollow(0); 0x2000 cleared; GameOptions +0x84: a client sets MoeEntity's 0x30000, the host NetTrackEntity(this, 0) (MA 0x000c7210); brain slot 5 (pending: true). OpenMA: the terrain test skipped without a body |
| `MATurret::syncModelToBody` | `0x001387c0` | verified | assembly: MACorporal's (false: false); a turret node equal to the barrel node: SetEuler(turret heading, barrel pitch, turret roll) each float(deg * 0.017453292f) (0x002ea128) through slot 13, true; else the turret body's three angles through slot 13; a barrel node with the barrel body steering to angles: its three angles through slot 31 (the checked SetRotation) |
| `MATurret::copyFrom` | `0x00138910 MATurret::CopyFrom` | verified | decomp: +0x88c, +0x898, +0x890, +0x894, +0x89c, +0x8a0, +0x888, +0x8a8, +0x8a4; the turret body's SetMaxRotationSpeed(source's +0x4b8); MAMover's. OpenMA: guarded |
| `MATurret::saveProperties`, `loadProperties` | `0x00138a70 MATurret::SaveProperties`, `0x001390c0 MATurret::LoadProperties` | verified | decomp: TurretArc (default 360), TurretSpeed (the turret body's max rotation speed, default 120), TurretRadius (100), AquireArc (120), MinPitch, MaxPitch, FiringArc (current), AquireTime (uint32, 1000), DisengageTime (uint32, 5000), SpotLightTurret (int32, current); then MAMover's. MAMover::Activate (unit G07) now reads TurretRadius directly (its stub removed) |
| `MATank::MATank` | `0x001399e0 MATank::MATank` | verified | assembly: MAMover's; the brain (MA 0x00190940, pending); +0x394 = 100, +0x398 = 15, +0x39c = 0, +0x3a0 = 0, +0x3a4 = 0.01, +0x3a8 = 70, +0x3ac = 0; the turret body (+0x3b0); +0x624 = 0, +0x628 = 270; the barrel body (+0x62c); MoeEntity flag 0x8; +0x8a0 = 0, +0x8a4 = +0x8a5 = 0; the corporal's 0x800; +0xb4 = 2; turret body 120 / 1000, barrel body 10 / 1000 |
| `MATank::create` | `0x0013a130 MATank::Create` | deviation | the C++ allocator (0x8a8 bytes from the "Moe\MoeEntity" heap in the original) |
| `MATank::~MATank` | `0x00139770`, `0x00139b30` (scalar deleting), `0x001399d0` (observer thunk) | verified | the bodies', the brain's (MA 0x001908d0, pending), MAMover's |
| `MATank::classInfo`, `typeName` | `0x00139760 MATank::GetClassInfo`, `0x00139970` | verified | 0x0034cc78; "Tank" (0x00306cd8) |
| `MATank::isValidParent` | `0x00137910` | verified | as MAFlyer's |
| `MATank::update` | `0x00139920 MATank::Update` | verified | decomp: MAMover::Update, brain slot 6 (pending), +0x8a4 = 0, the turret's then the barrel's Step |
| `MATank::findTrackNodesCallback` | `0x00139980 MATank::FindTrackNodesCallback` | verified | decomp: as MATurret's with +0x624 and +0x8a0 |
| `MATank::activate` | `0x00139b50 MATank::Activate` | verified | decomp: MAMover::Activate; the track nodes; both bodies SetSteerToAngle(1) and frozen (+0x616, +0x892); +0x1a0 == 0 takes +0x394; brain slot 5 (pending: true) |
| `MATank::syncModelToBody` | `0x00139fa0` | verified | assembly: MACorporal's (false: false); the turret node's Transform::GetEuler (MA 0x001f5750) outputs, its yaw replaced by float(turret heading * 0.017453292f), SetEuler through slot 13; the barrel node's, its pitch replaced by float(barrel pitch * k), slot 13 |
| `MATank::postDamage` | `0x00139eb0` | verified | assembly: no sender entity: ApplyImpact(false); exactly MAProjectile: unless +0x8a5 or +0x8a4, AlignToNormal(msg +0x28, the impact's +0x10) and +0x8a4 = 1; kind of MAPerson or MARubble or exactly MAPowerUp: nothing; else ApplyImpact(true); MAMover::PostDamage |
| `MATank::copyFrom` | `0x0013a080 MATank::CopyFrom` | verified | decomp: +0x628, +0x398, +0x3a8, +0x394, the turret body's max rotation speed (+0x4d0), +0x3ac, +0x8a5, +0x39c, +0x3a0, +0x3a4; MAMover's. OpenMA: guarded |
| `MATank::saveProperties`, `loadProperties` | `0x0013a1e0 MATank::SaveProperties`, `0x0013a840 MATank::LoadProperties` | verified | decomp: TurretArc (default 360), TurretSpeed (120, the turret body), EngageRadius, FiringArc (current), IsBoat (0), SlowToFire (0), MaxFireSpeed, AtSpeedTime, EvasionArc (current), EvasionShot (0); then MAMover's |
| `MATank::isBoat` | (field +0x8a5) | verified | MAPhysicsBody's zones and pushes (unit G07) and MACorporal::ApplyDamage's ram sound (unit G04) read it directly now (their stubs removed) |
| `registerG10` | `0x00235a70 StaticInit_Register_MATurret`, `0x00235a90 StaticInit_Register_MATank` | verified | slots 204, 205 |
| `MAVehicle::MAVehicle` | `0x0013b090 MAVehicle::MAVehicle` | verified | decomp: MAMover's; the brain (MA 0x00190e90, pending); MADestroyedMsg(0, 0) at +0x38c; the corporal's 0x1800; MoeEntity flag 0x8; +0x3f9 = 1; +0xb4 = 2. +0x3f8 is not set (OpenMA: false) |
| `MAVehicle::create` | `0x0013b420 MAVehicle::Create` | deviation | the C++ allocator (0x3fc bytes from the "Moe\MoeEntity" heap in the original) |
| `MAVehicle::~MAVehicle` | `0x0013aef0`, `0x0013b140` (scalar deleting), `0x0013b080` (observer thunk) | verified | the message's, the brain's (MA 0x00190e30, pending), MAMover's |
| `MAVehicle::classInfo`, `typeName` | `0x0013aee0 MAVehicle::GetClassInfo`, `0x0013b010` | verified | 0x0034cca0; "Vehicle" |
| `MAVehicle::isValidParent` | `0x00137910` | verified | as MAFlyer's |
| `MAVehicle::activate` | `0x0013af70` (named maybe_MAVehicle::Activate) | verified | decomp: MAMover::Activate; brain slot 5 (pending: true); the corporal's 0x8000040; true |
| `MAVehicle::update` | `0x0013b1f0 MAVehicle::Update` | verified | decomp: MAMover::Update, brain slot 6 (pending); +0x3f8 set, not airborne (body slot 3) and not dying (0x8): the kept message to MACorporal::OnMessage |
| `MAVehicle::preDamage` | `0x0013b020` | verified | decomp: the sender read and dropped, MAMover::PreDamage |
| `MAVehicle::postDamage` | `0x0013b250 MAVehicle::PostDamage` | verified | decomp: dying (0x8): nothing, not even MAMover's; no sender entity: ApplyImpact(false); kicked and exactly MAMech: nothing (no MAMover's); not exactly MAProjectile nor MAPowerUp: not kicked ApplyImpact(true), kicked: exactly MABuilding gets the damage message as MAFlyer's crash, then the kept message to MACorporal::OnMessage; MAMover::PostDamage |
| `MAVehicle::handleMessage` | `0x0013b7d0` (receiver slot 0) | verified | decomp: type 0x66 to 0x0013b4d0, others MACorporal::OnMessage |
| `MAVehicle::onDestroyedMessage` | `0x0013b4d0 MAVehicle::OnDestroyedMessage` | verified | assembly, x87: dying or +0x3f8: nothing; not kickable or the sender not exactly MAMech: MACorporal::OnDestroyedMessage; else +0x88 = 0, UpdateHitPercent, +0x268 (brain +0x84) = 0 (pending), the message copied to +0x38c (MA 0x000f0730, the message's copy assignment, filed with G05: C++'s defaulted operator= of G07's MADestroyedMsg), its sender the vehicle (MA 0x00071670), a unit sphere volume on the node, gravity (0, -100, 0), +0x25e = 0, SetGravityDisabled(0), SetDriveEnabled(0), SetSteerToAngle(0); v = the 'Mech's velocity; GameRandom (MA 0x000c74a0) RandFloatRange(-pi/4, pi/4) stored as a float; Vec3::RotateY (MA 0x00037d00, core's `ma::rotateY`, called directly since the wave-4 merge); lift = (mass * 0.03f) * speed unrounded; push = v * (mass * 0.04f), each component a float store; lift not above 3.0f (ordered): MACorporal::OnDestroyedMessage, +0x3f8 = 1; else free velocity (px, float(py + lift), pz), SetMaxRotationAccel(4000), SetMaxRotationSpeed(2000), SetTurnPercent(100, 100, 100, 1), the corporal's 0x800 cleared, body +0x26c = 1, +0x26d = 0, +0x26b = 1, +0x3f8 = 1. OpenMA: a missing node or body is skipped |
| `MAVehicle::copyFrom` | `0x0013b040 MAVehicle::CopyFrom` | verified | decomp: +0x3f9, MAMover's. OpenMA: guarded |
| `MAVehicle::saveProperties`, `loadProperties` | `0x0013b800 MAVehicle::SaveProperties`, `0x0013b8e0 MAVehicle::LoadProperties` | verified | decomp: MechKickable as a bool variant (type 0x10, AsBool), the current value as its default; then MAMover's |
| `registerG10` | `0x00235ab0 StaticInit_Register_MAVehicle` | verified | slot 206 |

## Calls into other units (pending stubs, `src/game/units/G10Pending.cpp`)

| MA | Owner | Called by | Neutral value |
| --- | --- | --- | --- |
| the brains' constructors `0x0018c4e0`, `0x0018ca70`, `0x00190650`, `0x00190940`, `0x00190e90` and destructors `0x0018c4d0`, `0x0018ca60`, `0x00190610`, `0x001908d0`, `0x00190e30`; Attach (slot 5) `0x0018c9f0`, `0x0018cd00`, `0x001907e0`, `0x001908e0`, `0x00190e40`; `0x0018bc90 MAAIBrain::Update` (slot 6); `0x00190620` (MATurretAIBrain slot 10); MAAIBrain +0x84/+0x88 (`0x0018a230`), MAPersonAIBrain +0x194, MAFlyerAIBrain +0x1ac | G11 | every unit | null brain, nothing, Attach true, 0, null, false, 0 |
| `0x000de590 MATerrain::GetHeight` | G17 | MATurret::activate | 0 |
| MAModSubObjectState +0xe0 (`0x0015d530`) | G25 | the track-node callbacks | 0 |
| `0x00114070` (the heading difference) | G43 | MAPerson::updateAfterStep | 0 |

Called directly: MAMover, the damage and destroyed messages (G07, with
MoeMsg::setSender added to E15's header for the folded setter MA
0x00071670), MACorporal and MAEntity (G04), the World's network hooks,
GameRandom (G02), GameOptions and the debug drive (G03), MAModSubObject's
GetNode (G22), MoePhysicsBody (E16), AnimNode's animation interface (E10),
SceneNode and the bounding volumes (E07, E18), the entity tree (E15).

Stubs of other units that targeted G10 and were replaced by real calls:
G03's MAFlyer slot 47 (`FlyerController::onTurn`) and MAElemental +0x1e8
(`debugDriveUpdate`), G07's MATurret +0x890 (`MAMover::activate`) and
MATank +0x8a5 (MAPhysicsBody's zones and pushes), G04's MATank +0x8a5
(`MACorporal::applyDamage`), G29's MAFlyer +0x445..+0x447
(`MAActionDropShip::perform`).

## The people's animations on the retail data

Reported as people that do not play their walk. In a running Mission01
(played back from a recording, with a temporary log of the persons' states
and animation nodes, and in the test above) every person that moves plays
its walk or run: UpdateAnimation (`0x00110a80`) picks the state from the
speed, the handle by name (`0x00110590`) starts the animation, its queued
start waits for the playing one's synch point (`walk` and `run` 0.9, `fire
pose` 0.8 in the infantry `.node` files), and the pose is sampled at the
game clock and put on the bones in every game frame the node is woken or
moved. Nothing in the chain was found to differ from the executable. What
the player sees far away is the model's LOD: the people's `.node` files
bind the skeleton's bones only in the near LOD (child 0 of a SWITCH with
`first_switch 100` and `last_switch` 200 or 250 in the four that have
one); the middle and far LODs are single meshes. Beyond 100 units from the
camera node (about 60 from the player's 'Mech, whose third-person camera
sits about 40 behind it) a person is drawn in one pose, sliding, as the
original draws it (E10's parity record, Frame rate). In the recording the
infantry run towards the player at LOD 2 and 1 and stop to fire about 125
units from the camera. The game is the same at every display rate: with
OPENMA_DEBUG_SEED and the same recording, the persons' positions, states,
LODs, animations and progress and the upper leg's world position and axis,
logged in every game frame for those within 160 units of the camera,
matched over 1666 game frames at 30, 144 and 500 frames a second
(OPENMA_DEBUG_FIXED_DT) and at 400 a second paced by the real clock.

## Missing

| MA | What porting it needs |
| --- | --- |
| `0x001103a0`, `0x001108c0`, `0x00110960`; `0x00111400`, `0x001117e0`, `0x00111940`; `0x00137930`, `0x00137950`, `0x00137960`; `0x00137f90`, `0x00138460`, `0x00138620`; `0x00139800`, `0x00139bd0`, `0x00139d60`; `0x0013afb0`, `0x0013b160`, `0x0013b1b0` | the editor's attribute slots (not ported) |

## Summary

Rows: 97. verified 91, deviation 6 (the six Create functions' allocator).
Missing: the editor's attribute slots only.
