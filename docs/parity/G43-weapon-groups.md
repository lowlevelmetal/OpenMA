# Parity record: G43 (weapon groups and target lists: MAWpnGrp, its aim and targeting helpers, MAWpnGrpRef, TargetList)

## Scope

Unit G43 of the port plan. `MAWpnGrp` (MoeClassInfo 0x0034c674, 0xcc bytes,
vtables 0x3022b8 / 0x3022ac at +0x20 / 0x3022a4 at +0x24) is one weapon of a
corporal's loadout: the barrel and projectile templates, the fire class,
the upgrade level and the weapon bay it fires from, and the projectile's
flight data read at activation. Its source file also holds the static aim
and targeting helpers the player's targeting, the loadout and the AI's
attack states call: the lead of a moving target, the shooter's sideways
correction, the line of fire with its filter (vtable 0x30251c), the range
and arc tests, the path-link choice and the obstacle probes the AI steers
around. `MAWpnGrpRef` (0x0034ca50, 0x84 bytes, vtables 0x304778 / 0x304770 /
0x304768) is the loadout template's reference to a group template.
`TargetList` (0x9c bytes, embedded in the HUD's PlayerTargeting at +0x3c and
in MAPlayer at +0xf8) keeps the current and previous target records and the
lock memory.

Address ranges (units.json): 0x113160-0x113196, 0x113240-0x1134d4,
0x1135b0-0x1167a7, 0x127a60-0x127a96, 0x127bf0-0x127bf5, 0x127c10-0x127cbe,
0x127e10-0x128661, the class registrations 0x2355b0 and 0x2358f0.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/weapons/MAWpnGrp.h` | 321 | P | MAWpnGrp's class, ObstacleHit, ClearDirectionRequest, LineOfFireFilter |
| `src/game/weapons/MAWpnGrp.cpp` | 251 | P | lifetime, validation, activation, properties, the bay node, firing |
| `src/game/weapons/MAWpnGrpAim.cpp` | 680 | P | the aim and targeting helpers |
| `src/game/weapons/MAWpnGrpRef.h/.cpp` | 77 / 108 | P | MAWpnGrpRef |
| `src/game/weapons/TargetList.h/.cpp` | 131 / 212 | P | TargetList and TargetRec |
| `src/game/weapons/WeaponClassIds.h` | 61 | O | the class ids the unit tests against; the class-by-name test |
| `src/game/weapons/RegisterG43.cpp`, `G43.regunit` | 17 / 1 | P | the factories |
| `src/game/weapons/G43Pending.h/.cpp` | 92 / 141 | O | the unit's `MA_PENDING` stubs |
| `src/core/Vector.h/.cpp` (`rotateY`) | | P | MA 0x00037d00 Vec3::RotateY (foundation-owned, missing; added here) |
| `tests/game/weapons/test_target_list.cpp` | 132 | O | TargetList (no data) |
| `tests/game/weapons/test_weapon_group.cpp` | 195 | O | MAWpnGrp and MAWpnGrpRef (no data) |
| `tests/game/weapons/test_weapon_aim.cpp` | 298 | O | the helpers on synthetic targets (no data) |
| `tests/game/weapons/test_retail_weapon_groups.cpp` | 126 | O | the global library's group and reference templates against their records |
| `tests/core/test_rotate_y.cpp` | 34 | O | Vec3::RotateY |

Class layout: members in the original's offset order with the offsets in
comments (PLAN.md 4.5). The fields of other units' classes the code reads
(MABarrel's class, class name and drop height; MAProjectile's seeker,
swarmer, type, swarm distance and speed; MAModSubObjectState's bay flags and
WeaponBayBit; MAMech's torso and second aimed part, slots 57 and 58;
MATank +0x8a5; MAEffect +0x1a8/+0x18c; MATerrain's height, its info and its
+0x9c) go through `G43Pending.h`, cited with the owner's constructor or
function. MABarrel::Fire (G08) is a stub too, so no weapon fires yet.

Callers updated: World::AttachWeaponLoadoutCB (G02, `WorldLoad.cpp`) now
reads the real MAWpnGrpRef and MAWpnGrp fields (its three stubs deleted);
MAPlayer (G03) embeds its TargetList (the two stubs deleted).

Numerics: every helper was read in assembly (REA `procedure_assembly`),
the six of the unit's x87 review list (0x00114100, 0x001143b0, 0x001144d0,
0x00114600, 0x00115300, 0x00115ac0) and also 0x00114070, 0x001140a0,
0x00114120, 0x00114160, 0x00114310, 0x00114730, 0x00114b40, 0x00114c40,
0x00114f90, 0x00115200, 0x00115270, 0x00116360, 0x00113390, 0x00037d00. The
pseudocode's sums and roundings were wrong in several places (sum orders z,
y, x; per-component FST spills; the time of flight a float in AimAtEntity
but not in AimAtPoint); the port follows the listing. Constants (the
original's floats): 0.0 (0x2e83ac), 1.0 (0x2e8dc0), 1e-6 (0x2ea0d0),
0.017453292 / -0.017453292 (0x2ea128 / 0x302524), 10 (0x2e8548), 20
(0x2e9aa8), -0.05 (0x2fc33c), 0.25 / -0.25 (0x2eba2c / 0x302520), 0.25
(0x34c550), 1.5 (0x2ebfac), 0.5 (0x2e9e64); pushed immediates 15, 2, 50. The
one `_ftol` caller (0x00114730) uses core's `ftol32`, the FastLength3 caller
(0x00114b40) `math::fastLength3`. Results through FSIN/FCOS/FSINCOS/FPATAN
(0x00114100, the three arc tests, 0x00115300's heading and side rays,
0x00115ac0's turns, Vec3::RotateY) are ulp-level until hardware reference
data exists. Random numbers: FindClearDirection draws from the MT19937
stream B (0x5254c8, `engine::statics::randomB`) as the original does.

## Functions

### MAWpnGrp

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAWpnGrp::MAWpnGrp` | `0x001132f0 MAWpnGrp::MAWpnGrp` | deviation | every field 0 and flag 0x8 set; the original leaves +0x9c (the barrel class name) as the allocation had it until Activate; OpenMA 0 |
| `MAWpnGrp::create` | `0x001136c0 MAWpnGrp::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap (as E15's Create rows) |
| `~MAWpnGrp` | `0x00113370` (scalar deleting), `0x00113170` | verified | MAEntity's destructor |
| `MAWpnGrp::validate` | `0x00113bd0` (OpenMA: Validate) | verified | MAEntity's, then the barrel and projectile templates (0 first, then the library's FindTemplate and the class by name) with the original's five texts. OpenMA: a template standing in for a class not ported yet is tested as that class |
| `MAWpnGrp::isValidParent` | `0x00113890` (OpenMA: IsValidParent) | verified | "MAGroup" by name (string 0x2f9ae0); the editor's |
| `MAWpnGrp::typeName` | `0x00113190` | verified | "Weapon Group" |
| `MAWpnGrp::activate` | `0x00113390 MAWpnGrp::Activate` | verified | projectile spawned activated without nodes: Seeker +0x1e4, Swarmer +0x25c, body max speed, Swarm Distance, Swarm Speed (== 0: the max speed; NaN kept), type 2: ballistic and Math::Abs(gravity y), else the max acceleration; destroyed. Barrel: +0x134, +0x138; destroyed. The ignored class tests are not made. x87: +0xc0 rounded from Abs's ST0 |
| `MAWpnGrp::preActivate` | `0x00113650` (OpenMA: PreActivate) | verified | spawned with nodes and loadouts, not activated; PreActivateTree's answer and'ed with MoeEntity's (0x00011690) |
| `MAWpnGrp::copyFrom` | `0x00113280` (OpenMA: CopyFrom) | deviation | templates always, bay/class/level without keepIdentity; OpenMA copies only from an MAWpnGrp (the original's IsKindOf answer is ignored) |
| `MAWpnGrp::classInfo` | `0x00113160 MAWpnGrp::GetClassInfo` | verified | |
| `MAWpnGrp::saveProperties` | `0x00113920 MAWpnGrp::SaveProperties` | verified | BarrelTemplate, ProjectileTemplate (uint32), WeaponFireClass, WpnUpgradeLevel (int32), MAEntity's |
| `MAWpnGrp::loadProperties` | `0x00113d90 MAWpnGrp::LoadProperties` | verified | the same keys, current values as defaults; MAEntity's (0x00103ff0) |
| `MAWpnGrp::findBayStateCallback` | `0x00113240 MAWpnGrp::FindBayStateCallback` | verified | an MAModSubObjectState whose +0xe0 meets WeaponBayBit(bay) (0x0015d870, cdecl); kept in the static 0x00388b90, the walk stops |
| `MAWpnGrp::findBayNode` | `0x001135b0` (named MAWpnGrp::GetBarrel; OpenMA: FindBayNode) | verified | up the parents (+0x08) to an MACorporal; its modifier tree (+0xc0) post-order; the state's slot 29 (MAModSubObject::GetNode, a tail jump). The result is a scene node, not a barrel: renamed |
| `MAWpnGrp::barrel` | `0x00113630` (OpenMA: GetBarrel) | verified | the first child (+0x10); the class test ignored |
| `MAWpnGrp::updateBayNode` | `0x00113770` (OpenMA: UpdateBayNode) | verified | +0xb4 = FindBayNode(this, +0xac) |
| `MAWpnGrp::fire` | `0x00113790 MAWpnGrp::Fire` | verified | the bay node (+0xb4); MABarrel::Fire(proj, node, overheated, trigger, rec, target, lead, value, locked, 0, 0, 0) (argument order from the listing) |
| `MAWpnGrp::fireEffectOnly` | `0x00113810 MAWpnGrp::FireEffectOnly` | verified | MABarrel::Fire(proj, node, overheated, trigger, 0, 0, 0, value, 1, 0, 0, 0) |

### The aim and targeting helpers

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAWpnGrp::angleDifference` | `0x00114070` (OpenMA: AngleDifference) | verified | x87: the first WrapDegrees180 and the difference are stored as floats (FSTP into the argument slots); the result unrounded |
| `MAWpnGrp::timeToReach` | `0x001140a0` (OpenMA: TimeToReach) | verified | x87: a <= 0 or d <= 0 gives 0 (NaN passes, `TEST AH,0x41/JNP`); v < 0 becomes 0 (`TEST AH,5/JP`); a*d*2 + v*v at 53 bits, rounded to the SqrtClamped argument; (root - v) / a unrounded |
| `MAWpnGrp::headingOf` | `0x00114100` (OpenMA: HeadingOf) | verified | Math::Atan2(x, z), unrounded; ulp-level (FPATAN) |
| `MAWpnGrp::withinRangeXZ` | `0x00114120` (OpenMA: WithinRangeXZ) | fixed | x87: all at 53 bits, no store (the pseudocode's float rounding is not in the listing); r*r >= dx*dx + dz*dz, ordered. Review: the port answered `!(r*r < sum)`, true on NaN; the listing's FCOMPP / `TEST AH,1` / JNZ takes the unordered result as out of range |
| `MAWpnGrp::pickNeighbour` | `0x00114160` (OpenMA: PickNeighbour) | verified | x87: the length test sums z, y, x; dx, dy stored, dz FST (its square is dz times the stored dz); 1/len or 0 at <= 1e-6; dot summed z, y, x; ">= best" (NaN fails), best stored as float; *outDot written only with links |
| `MAWpnGrp::inRange` | `0x00114310` (OpenMA: InRange) | fixed | x87: dx, dy unrounded, dz stored; (dx² + dz²) + dy²; r*r >= it, ordered; false without either body. Review: the port answered `!(r*r < s)`, true on NaN; the listing's `TEST AH,1` after FCOMPP is out of range when unordered (IsTargetCloaked's "not within 50" follows) |
| `MAWpnGrp::inArc` | `0x001143b0` (OpenMA: InArc) | verified | x87: the half arc stored (wrap180 * 0.017453292), the heading's argument stored; forward (c*0 + s, 0, c - s*0) stored and normalized; the offset stored per component and normalized; dot summed z, y, x and stored; cos(half) <= dot (`TEST AH,0x41/JP`). ulp-level (FSINCOS, FCOS). OpenMA: false without a body (the original would fault) |
| `MAWpnGrp::inTorsoArc` | `0x001144d0` (OpenMA: InTorsoArc) | verified | as InArc, heading + MAMech +0x2b0 when +0x4b0 is set (X87 sum); x87 as InArc |
| `MAWpnGrp::inTurretArc` | `0x00114600` (OpenMA: InTurretArc) | verified | the same with +0x624 / +0x424 (read on the AI's own vehicle by MAMechAttackState::OnUpdate 0x0019c7a0); x87 as InArc |
| `MAWpnGrp::probeTerrain` | `0x00114730` (named maybe_MAWpnGrp::EvaluateTarget; OpenMA: ProbeTerrain) | fixed | the name was wrong: it probes the ground along a direction. dir.y = 0; a tank's +0x8a5; a jump-jetting 'Mech (slot 57) finds nothing; an airborne body whose ground height differs from the terrain's checks a drop > 10 at 15 ahead (then the point 2 ahead blocks); zone mask and terrain info required; steps 1 - ftol(len * -0.05) points (2 ahead, every 20, the end) until a forbidden zone with a tank, or ground <= 0.25 above the terrain, or the point <= 0.25 below the ground. Out: no entity, the point, -dir normalized, flags 9, the distance. x87: terrain height and ground stored, the comparisons on "not above" (NaN stops), the distance's squares z, y, x. Review: the step point i*20 now converts i exactly as FILD does (it went through a float), and 1 - ftol(...) wraps in 32 bits as the SUB does (it was signed overflow in C++); neither is reachable with the game's probe lengths |
| `LineOfFireFilter::accept` | `0x00114ab0` (Class_30251c slot 0; OpenMA: LineOfFireFilter::Accept) | verified | |
| `MAWpnGrp::hasLineOfFire` | `0x00114b40 MAWpnGrp::HasLineOfFire` | verified | the passed-through entity (flag 0x20000, +0x144); segment stored per component; FastLength3 stored; InitRayFiltered, type = mode, exclude = the shooter's node, first hit. OpenMA: without a scene manager, clear |
| `MAWpnGrp::aimAtEntity` | `0x00114c40 MAWpnGrp::AimAtEntity` | verified | x87 from the listing: distance from the muzzle (ballistic: (target x, Drop Height, target z)), the differences FST'd and their squares unrounded (z, y, x); the sideways part uses the shooter's velocity (+0x54): k = (n.y vy + n.x vz) + (-n.z) vx, each component stored; the time a float (TimeToReach from the shooter's max speed +0x114; swarmers: the swarm leg plus the rest at the projectile's speed); out x = float(float((tv.x - L.x) t) s), y = float(((tv.y - L.y) t) s), z = float((float(tv.z - L.z) t) s). The target's network velocity (+0xdc) in multiplayer with entity flag 0x20000. OpenMA: zero without a body |
| `MAWpnGrp::aimAtPoint` | `0x00114f90 MAWpnGrp::AimAtPoint` | verified | as AimAtEntity without the target's velocity; the time unrounded; out x = float(float(-L.x t) s), y = float((-L.y t) s), z = float(float(-L.z t) s) |
| `MAWpnGrp::isTargetCloaked` | `0x00115200` (named maybe_MAWpnGrp::IsTargetCloaked) | verified | exactly MAMech, defence on (+0x188 bit 3), type 2, +0x1c4 <= 0.25 (`TEST AH,0x41/JP`: equal passes), not within 50 (InRange) |
| `MAWpnGrp::worldToLocalDirection` | `0x00115270` (OpenMA: WorldToLocalDirection) | verified | the node's world matrix (+0x110) inverted (0x001f6870), Vec3::RotateByMatrix3 |
| `MAWpnGrp::probeObstacles` | `0x00115300` (named maybe_MAWpnGrp::SelectTarget; OpenMA: ProbeObstacles) | verified | the name was wrong: the AI's obstacle probe. x87: lengths summed z, y, x and stored as the SqrtClamped argument; the heading stored; the rays lifted by float(notFlyer) * 1.5; the side origins stored per component; the gather radius half the length (three rays: sqrt(len²/2 + w²)); the hit point Ray::PointAt; the effect's short distance stored. The candidate vector is the function static 0x00388ba0 (atexit 0x002381a0). OpenMA: a terrain owner's +0x9c through MATerrain's stub; no candidates without a spatial database |
| `MAWpnGrp::findClearDirection` | `0x00115ac0` (named maybe_MAWpnGrp::ApplyInaccuracy; OpenMA: FindClearDirection) | fixed | the name was wrong: the AI's choice of a free direction (one caller, MAMechAttackState::OnUpdate 0x0019c7a0). Angle from randomB's RandFloatRange (lo +0x24, hi +0x28) when random; turns stored as floats (sign * angle * ±0.017453292); the turns are inline RotateY copies (x' = z s + x c, z' = z c - x s; the second SinCos swaps its output slots, the formula is the same); ten shuffles of the front three (and the back three) with Next() % 3; probes of probeLength * candidate (stored per component); "dist > best" and "best > minimum" (NaN fails). The original takes the caller's object and reads +0x68 per probe; the port takes the value (nothing in the probe writes it). Review: with every candidate blocked at distance 0 or less the best index stays -1 and, for a negative minimum, the original copies the stack slot before the first candidate, which is where each probe vector is built: the answer is the last probe (probeLength times the last candidate). The port found nothing there; it now answers that vector (was recorded as a deviation) |
| `rotateY` (core) | `0x00037d00 Vec3::RotateY` | verified | foundation-owned (F:core) and missing; x' = float(s z + c x), z' = float(c z - s x) from SinCos's floats; ulp-level |

### TargetList

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `TargetList::TargetList` | `0x00116640 TargetList::TargetList` | verified | both lists empty, current = A, previous = B, memory and +0x90 zero |
| `TargetList::~TargetList` | `0x001166d0 TargetList::~TargetList` | verified | the two vectors (0x00116410) |
| `TargetList::forgetRecent` | `0x00115f10 TargetList::ForgetRecent` | verified | every entry of the UID freed |
| `TargetList::findRecent` | `0x00115f40 TargetList::FindRecent` | verified | |
| `TargetList::getCurrent`, `getCurrentPtr`, `getPrevious` | `0x00115f90`, `0x00115ff0`, `0x001160e0` | verified | signed bounds |
| `TargetList::countLocked`, `getLocked` | `0x00116040`, `0x00116070` | verified | |
| `TargetList::setAimPoint`, `setOffset` | `0x00116140`, `0x001161b0` | verified | |
| `TargetList::copyOffsetFromPrevious` | `0x00116220 TargetList::CopyOffsetFromPrevious` | deviation | the original does not bound-check the index; OpenMA answers false out of range |
| `TargetList::currentContains`, `previousContains`, `setLockState` | `0x00116280`, `0x001162f0`, `0x001162b0` | verified | |
| `TargetList::hasTargets` | `0x00116320 TargetList::HasTargets` | verified | more than one record, or one with a UID |
| `TargetList::rememberRecent` | `0x00116360 TargetList::RememberRecent` | verified | first free entry, else the "oldest" below 0.0 (so entry 0); x87: the game time (double 0x00364610) stored as float |
| `TargetList::swapAndClear` | `0x001163d0 TargetList::SwapAndClear` | verified | the erase is 0x001a3270 (std::vector::clear) |
| `TargetList::add` | `0x00116720 TargetList::Add` | verified | "Error bad stuff!\n" (Debug::Printf 0x00027a40) above ten records; appended anyway |
| `TargetRec` | (the 0x30-byte record) | verified | +0x24 is the lead FireSalvo (0x000c6810) stores and reuses (camera.md 11 called it unused) |

### MAWpnGrpRef

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAWpnGrpRef::MAWpnGrpRef` | `0x00127c60` (OpenMA: MAWpnGrpRef::MAWpnGrpRef) | verified | four fields 0, flag 0x8 |
| `MAWpnGrpRef::create` | `0x00127e10 MAWpnGrpRef::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap |
| `~MAWpnGrpRef` | `0x00127ca0` (scalar deleting), `0x00127a70` | verified | MoeEntity's destructor |
| `MAWpnGrpRef::validate` | `0x00128230` (OpenMA: Validate) | verified | MoeEntity's; a template library (the global 0x00368628 fallback is never written); FindByUID(+0x74, map); MAWpnGrp by name; the original's texts ("Refeference" included) |
| `MAWpnGrpRef::isValidParent` | `0x00127f00` (OpenMA: IsValidParent) | verified | "MAWeaponLoadout" by name; the editor's |
| `MAWpnGrpRef::typeName` | `0x00127a90` | verified | "Weapon Group Reference" |
| `MAWpnGrpRef::copyFrom` | `0x00127c10` (OpenMA: CopyFrom) | deviation | all four fields always; OpenMA copies only from an MAWpnGrpRef |
| `MAWpnGrpRef::classInfo` | `0x00127a60 MAWpnGrpRef::GetClassInfo` | verified | |
| `MAWpnGrpRef::saveProperties`, `loadProperties` | `0x00127f90`, `0x001283a0` | verified | WeaponGroupRef, WeaponBay (uint32), WeaponFireClass, WeaponUpgradeLevel (int32); then MoeEntity's 0x00071750 (true) |

### Registration and elsewhere

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `registerG43` | `0x002355b0 StaticInit_Register_MAWpnGrp`, `0x002358f0 StaticInit_Register_MAWpnGrpRef` | verified | the registrations are the registry's slots 166 and 192 (B01); the unit attaches the factories |
| (E15) `MoeEntity::handleMessage` | `0x00127bf0` | verified | ported elsewhere: the thunk to MoeEntity's HandleMessage (MAWpnGrpRef's receiver slot 0) |
| (E01) `RuntimeObj` slot 1 | `0x001167a0` | verified | ported elsewhere (`src/engine/core/RuntimeObj.h`) |

### Replaced

| MA | Function | By |
| --- | --- | --- |
| `0x00116480`, `0x0011661c` | TargetRecVector::InsertOverflow and its unwind path | std::vector (STLport's reallocation) |

## Missing

| MA | Function | Needs |
| --- | --- | --- |
| `0x001131a0`, `0x001134e0`, `0x00113550`, `0x00127aa0`, `0x00127cc0`, `0x00127d80` | DeclareAttributes / SetAttribute / GetAttribute of both classes | not ported: the editor's (slots 16-18), outside the unit's list |

## Tests

`tests/game/weapons/test_target_list.cpp` (no data): the swap of the lists,
the lock fields, the points and offsets, the lock memory's slot choice
(first free, then entry 0) and its game time, Add past ten.

`tests/game/weapons/test_weapon_group.cpp` (no data): the constructors, the
factories through game::registerAll, the properties of both classes with a
round trip and defaults, CopyFrom with and without keepIdentity, Validate's
texts in order, a reference without a template library, firing without a
bay node, the editor's parent tests.

`tests/game/weapons/test_weapon_aim.cpp` (no data): TimeToReach and its
guards, AngleDifference, HeadingOf, WithinRangeXZ, PickNeighbour scoring a
synthetic set of links (best, excluded, only link), InRange and the arcs on
corporals with bodies, the leads of AimAtEntity and AimAtPoint on
hand-worked cases (sideways correction, locked seeker, swarmers), the
line-of-fire filter, ProbeObstacles and FindClearDirection on a synthetic
obstacle set in a list spatial database (the hit, its point 1.5 up, skipped
candidates, the farthest blocked candidate against the minimum).

`tests/game/weapons/test_retail_weapon_groups.cpp` (retail): the MAWpnGrp
and MAWpnGrpRef templates of GlobalEntities.wdf (the levels hold none: the
loadouts instantiate them), loaded as the game loads them, against their
records; with the library as its own template library each validates,
except the groups without a projectile template (jump jets) and the
references without a group (the 'Mech templates' empty bays), which fail
with the original's texts (data facts the original's Validate would report
the same way).

## Summary

63 rows: verified 53, fixed 4, deviation 6, inferred 0, open 0, openma 0
(many rows cover several functions; the 73 functions of the unit's list are
all cited: 69 ported here, 2 ported elsewhere, 2 replaced by std::vector);
replaced 1 row; missing 1 row (the editor's six attribute functions, outside
the unit's list).
