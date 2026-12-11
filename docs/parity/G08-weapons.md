# Parity record: G08 (weapons)

## Scope

Unit G08 of the port plan: MABarrel, one gun (its trigger states, refire
time, charge and fuse, the fire, charge and fizzle effects, the fire sound,
the heat it gives its mech, the projectile it spawns with the arc walk and
the drop, the burst, the charge rumble, the per-player charge table the HUD
reads) and MAWeaponLoadout, a corporal's weapons (the current upgrade level
of each fire class, the questions the HUD and the AI ask of a class, the
upgrades and refills, firing a class, a salvo over a target list). The plan
calls the charge-rumble functions "MAWeapon": they are MABarrel's (renamed
here, see the hand-off). Also MACorporal::SetFlag19, which the compiler
emitted among the loadout's code, and Vec3::RotateY (MA 0x00037d00, in no
unit), which the shot's arc walk calls.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/weapons/MABarrel.h/.cpp` | 360 / 355 | P | MABarrel (0x1bc bytes, 24 slots): constructor, slots, properties |
| `src/game/weapons/MABarrelFire.cpp` | 1172 | P | MABarrel's firing, charge, effects, burst, rumble, heat, charge table |
| `src/game/weapons/MAWeaponLoadout.h/.cpp` | 217 / 623 | P | MAWeaponLoadout (0xb8 bytes, 24 slots) |
| `src/game/weapons/CorporalFlag19.cpp` | 14 | P | MACorporal::SetFlag19 (declared in G04's `MACorporal.h`) |
| `src/game/weapons/RegisterG08.cpp`, `G08.regunit` | 17 / 1 | P | the two factories |
| `src/game/weapons/G08Pending.h/.cpp` | 144 / 217 | O | the stubs of G08's calls into code not ported yet |
| `tests/game/weapons/*` | 764 | O | unit tests and retail tests |

Original address ranges: 0xc4f90-0xc4fc6, 0xc5030-0xc6cb0, 0x108b50-0x108b90,
0x1091f0-0x10955d, 0x109ab0-0x10c225, 0x10c8d0-0x1102d9, 0x2351e0-0x2351f8,
0x235550-0x235568 (104 functions), plus MA 0x00103ff0 MAEntity's
LoadProperties and MA 0x00126800 (a jump to MAEntity's SaveProperties),
already ported by unit G04.

Classes: MABarrel (vtables 0x3019a8, 0x301994 at +0x24, 0x30199c at +0x20,
read from the executable; slots 0-23) keeps MAEntity's slots 0, 5, 6, 8, 12,
13, 15, 19, 21-23 and slot 10 (MA 0x00124670, a no-op); MAWeaponLoadout
(0x2f9a60, 0x2f9a4c, 0x2f9a54) keeps 0, 2 (MA 0x00133f70 forwards to
MAEntity's Validate), 5, 6, 8, 9 (MA 0x00122280, MAEntity's Activate), 10,
12-15 (14 is MA 0x00103380 MAEntity::CopyFrom), 19, 21-23, and its property
slots MA 0x00126800/0x00126810 jump to MAEntity's. Both receivers' slot 0 is
MA 0x00126890 (MoeEntity's HandleMessage).

Fields are members in offset order with their offsets (`MABarrel.h`,
`MAWeaponLoadout.h`). The barrel's +0x184 is not set by the original
constructor (0 here); +0x100 and +0x1b8 have no reader.

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAWeaponLoadout::MAWeaponLoadout` | `0x000c50b0` (inlined in Create) | verified | MAEntity's; +0x98 = 0, +0xb4 = 0, the six levels 0, flags \|= 0x8 |
| `MAWeaponLoadout::create` | `0x000c61b0 MAWeaponLoadout::Create` | verified | the C++ allocator instead of the "Moe\MoeEntity" heap |
| `MAWeaponLoadout::~MAWeaponLoadout` | `0x000c4fa0`, `0x000c5100` (scalar deleting) | verified | MAEntity's |
| `MAWeaponLoadout::isValidParent` | `0x000c6c00` (slot 3) | verified | null: false; else the parent is kind of "MAGroup" (MA 0x0006ddb0, by name without case; the class id answers the same) |
| `MAWeaponLoadout::typeName` | `0x000c4fc0` (slot 4) | verified | "Weapon Loadout" |
| `MAWeaponLoadout::update` | `0x000c62a0` (slot 7) | verified | +0xb4 clear or the flag 0x384970 set: RefreshGroups, +0xb4 = 1; then MAEntity::Update |
| `MAWeaponLoadout::classInfo` | `0x000c4f90 MAWeaponLoadout::GetClassInfo` | verified | 0x34bcd0 |
| `MAWeaponLoadout::isMaxLevel`, `level` | `0x000c5030`, `0x000c5050` | verified | level == 2; the level (OpenMA: -1 for a class outside 0-5, which the original reads past the array) |
| `MAWeaponLoadout::fireGroupEffect` | `0x000c5060` | verified | assembly: the group (first stack argument) gets FireEffectOnly(a2, a3, a4); RET 0x10, the loadout unused |
| `MAWeaponLoadout::removeChargeEffectsCB` | `0x000c5080` | verified | exactly MABarrel: MA 0x00109ea0; true |
| `MAWeaponLoadout::groupCount` | `0x000c5120` | verified | children kind of MAWpnGrp |
| `MAWeaponLoadout::setCursor` | `0x000c5150` | verified | assembly: +0x98 = group; tail-jumps to IsKindOf(MAWpnGrp) on it; null answers 0 |
| `MAWeaponLoadout::findGroup` | `0x000c5180` | verified | first MAWpnGrp child with +0xa8 == class and +0xb0 == level[class] |
| `MAWeaponLoadout::firstGroup`, `nextGroup` | `0x000c51d0`, `0x000c5200` | verified | |
| `MAWeaponLoadout::targetsMultiple` | `0x000c5240` | verified | the first group's barrel's +0x108 (MAWpnGrp barrel = its first child, MA 0x00113630) |
| `MAWeaponLoadout::isGroupSeeker` | `0x000c52e0 MAWeaponLoadout::IsGroupSeeker` | verified | the first group's +0xb8 |
| `MAWeaponLoadout::isGroupMissileClass` | `0x000c5380 MAWeaponLoadout::IsGroupMissileClass` | verified | MABarrel::IsMissileClass |
| `MAWeaponLoadout::isGroupPPC` | `0x000c5420` (named maybe_IsGroupPPC) | verified | class name +0x138 == 6 |
| `MAWeaponLoadout::groupTimeToLock`, `groupLoseLockRate`, `groupFireRate` | `0x000c54d0`, `0x000c5570`, `0x000c5610` | verified | the first barrel's +0x10c, +0x110, +0x140; 0 without |
| `MAWeaponLoadout::groupRefireProgress`, `groupFuseProgress` | `0x000c56b0`, `0x000c5760` | verified | the first barrel's MA 0x00109d40, 0x00109270 (unrounded); 0 without |
| `MAWeaponLoadout::groupMaxRange` | `0x000c5810 MAWeaponLoadout::GetGroupMaxRange` | verified | assembly: (class, overheated, ignoreAmmo); `FCOM` with `TEST AH,0x41`: a range above the maximum (ordered) replaces it |
| `MAWeaponLoadout::countActiveBarrels` | `0x000c58f0` (named maybe_CountActiveBarrels) | verified | the matching groups whose barrel has ammunition (all with ignoreAmmo) |
| `MAWeaponLoadout::isGroupDisabled` | `0x000c59a0` | verified | false at the first matching undamaged barrel; true otherwise |
| `MAWeaponLoadout::groupEngageArc`, `groupEngageCylinder` | `0x000c5a50`, `0x000c5b10` | verified | the first matching barrel that can fire: +0xfc, +0x104 |
| `MAWeaponLoadout::setGroupMaxAmmo` | `0x000c5bd0` | verified | undamaged barrels: +0x124 = value below 1 ? 0 : value |
| `MAWeaponLoadout::groupCurrentAmmo`, `groupMaxAmmo` | `0x000c5c90`, `0x000c5d30` | verified | 32-bit sums of +0x128, +0x124 |
| `MAWeaponLoadout::groupMaxCharge`, `groupMaxFuseTime` | `0x000c5dd0`, `0x000c5e80` | verified | unsigned maximum of +0xa8; float maximum of +0xcc (strict, ordered) |
| `MAWeaponLoadout::releaseTriggers` | `0x000c5f40` | verified | every group's barrel MA 0x0010a710(arg) (no class filter), then the loadout's subtree post-order through MA 0x000c5080 |
| `MAWeaponLoadout::isOwnerOverheated` | `0x000c5fd0 MAWeaponLoadout::IsOwnerOverheated` | verified | parent kind of MAMech and its +0x59c > 99 |
| `MAWeaponLoadout::refreshGroups` | `0x000c6000` | verified | an 18-byte seen table by class and level (classes 0-5, levels 0-2); the first undamaged barrel: +0x1ac = 1 and the volume for CountActiveBarrels(class, 0, 0) (at the loadout's level, not the group's); the others +0x1ac = 0 |
| `MAWeaponLoadout::updateDamagedBarrels` | `0x000c6110` | verified | a group whose MA 0x00113770 gives no node: barrel damaged, ammunition 0; else undamaged; then RefreshGroups |
| `MAWeaponLoadout::isGroupFull`, `areAllGroupsFull` | `0x000c62e0`, `0x000c6320` | verified | the loop stops at the first class that is not |
| `MAWeaponLoadout::refillGroup` | `0x000c6370` | verified | +0x128 = min(max(+0x124, 0), +0x124) as the original computes it (the maximum) |
| `MAWeaponLoadout::nextGroupCursor` | `0x000c6440` | deviation | as the original; OpenMA ends the wrap-around when it comes back to its start without a weapon group (the original loops for ever; unreachable with a cursor that SetCursor set to a group) |
| `MAWeaponLoadout::triggerMode` | `0x000c64e0` | verified | the first undamaged matching barrel's MA 0x00109450; 1 without |
| `MAWeaponLoadout::fireClass` | `0x000c65a0 MAWeaponLoadout::FireClass` | verified | overheated = mech parent above 99; MAWpnGrp::Fire per matching group; any |
| `MAWeaponLoadout::setClassEffects` | `0x000c66a0 MAWeaponLoadout::SetClassEffects` | verified | overheated only asked while `pressed` is false (heat not below 100); FireEffectOnly per group |
| `MAWeaponLoadout::emptyGroup`, `upgradeGroup` | `0x000c6790`, `0x000c67b0` | verified | SetGroupMaxAmmo(c, 0) + RefillGroup; level < 3: up, refill, down again (and refill) when no barrel fires |
| `MAWeaponLoadout::fireSalvo` | `0x000c6810 MAWeaponLoadout::FireSalvo` | verified | assembly: no records: SetClassEffects(class, trigger, value != 0 (NaN counts), 1); else perTarget = active / count (IDIV), a new record (TargetList 0x115f90/0x115ff0, index min(i+1, count-1) clamped at 0, target by UID kind of MACorporal) each perTarget groups; aim from the barrel node's position through AimAtEntity or AimAtPoint (scale 1, the record's lock); stored in the record (+0x24) or read from it; MAWpnGrp::Fire(record, overheated, trigger, target, aim, value, locked). OpenMA: a null list counts as empty |
| `MAWeaponLoadout::downgradeSpentGroups` | `0x000c6b80` | verified | a levelled class ready (1.0 <= progress) with no active barrel, or with a maximum and no ammunition: down a level and refill; any |
| `MAWeaponLoadout::refreshAll`, `setRefreshAll` | the flag `0x00384970` | openma | the flag's reader and writer (App::EndSessionFlags clears it; nothing sets it) |
| `MAWeaponLoadout::setLevel`, `asWeaponLoadout` | — | openma | a test hook; the class cast |
| `MACorporal::setFlag19` | `0x000c6c90 MACorporal::SetFlag19` | verified | bit 19 of +0x9c from the argument's low bit |
| `MABarrel::MABarrel` | `0x0010bde0 MABarrel::MABarrel` | verified | decomp: every constructor value (`MABarrel.h`), flags \|= 0x8, then MA 0x00109bb0 |
| `MABarrel::create` | `0x0010c0a0 MABarrel::Create` | verified | the C++ allocator |
| `MABarrel::~MABarrel` | `0x0010c010`, `0x0010c150` (scalar deleting) | verified | the string, MAEntity's |
| `MABarrel::validate` | `0x0010c170` (slot 2) | verified | MAEntity's; then a fire sound that the ChatterBox HAS fails with "Sound event not available '<name>'" — the original's test is inverted (as in MAActionSound's); no retail caller of slot 2 |
| `MABarrel::isValidParent` | `0x00108b70` (slot 3, MAProjectile's too) | verified | a parent kind of MAGroup |
| `MABarrel::typeName` | `0x00108b60` | verified | "Weapon Barrel" |
| `MABarrel::update` | `0x0010c080` | verified | MAEntity::Update, then MA 0x0010bc70 |
| `MABarrel::activate` | `0x00109500` | verified | MAEntity::Activate; the first MACorporal at or above: +0x98 = its UID, +0x9c = exactly MAMech |
| `MABarrel::preActivate` | `0x0010a1e0` | verified | the fire, charge, partial fire, fizzle effects and the partial projectile spawned (scene nodes, loadouts, not activated), PreActivateTree'd and destroyed; a missing one fails; AND MoeEntity's (true) |
| `MABarrel::copyFrom` | `0x0010c8d0 MABarrel::CopyFromTemplate` | verified | the original's field list (the burst block's 14 dwords included), then MAEntity's; OpenMA copies only from an MABarrel (the original casts unchecked) |
| `MABarrel::classInfo` | `0x00108b50 MABarrel::GetClassInfo` | verified | 0x34c578 |
| `MABarrel::saveProperties` | `0x0010cb50 MABarrel::SaveProperties` | verified | 43 keys in order (flags as int32 0/1, BarrelFireSound a string, AMS = "AMS" at 0x3005c4), then MAEntity's |
| `MABarrel::loadProperties` | `0x0010e500 MABarrel::LoadProperties` | verified | 44 keys in order with the current values as defaults; BarrelEngagesMultipleTargets and AMS read with AsBool; the multi-target arc and cylinder keys only when set; BarrelClass sets BarrelClassName's default (1→5, 2-3→0, 4-6→4, 7-9→2, 10-12→6, 13→1, 14→3, 15→7); the sound up to its NUL; then MAEntity's (MA 0x00103ff0, G04) |
| `MABarrel::fire` | `0x0010b510 MABarrel::Fire` | verified | assembly read whole (12 arguments, RET 0x30). Remote copy (flag 0x10000 in a network game): speed = +0x1b4, remote, charge latched. During a burst only the trigger is remembered; a burst's end replays a trigger change. Owner by UID; trigger up: a charge/fuse release clears the latch and stops; held charge/fuse without a latch counts as a press. HasAmmo; press: held, release: up. No ammunition: stops on a press, a release after hold, or a plain gun's hold. Charge/fuse: the refire latch on a press (`now - last > rate`, unsigned), stops unless remote. Weapon bits (1,1,class) / (0,1,class). A mech's group class (3 without a group) other than 3 sets the mech's flag slot. A mech's AMS with +0x9a8 stops. Plain: scale 1 on a press or release after hold; only pressed, held-while-held or release after hold go on; `elapsed > ftol(rate * scale)` (FILD with the 2^32 fix, `_ftol2`) or stop (a press is "too fast"; a remote copy fires anyway). Charge/fuse: MA 0x0010a760 true stops; rumble off, charge effect off; a charge whose ftol(charge * 0.01 * damage) (at least the minimum) is 0 stops. Fire effect; a charge below 50 returns false, below 75 the partial projectile; a local fused shot below the minimum fuse returns false (FCOMP `TEST AH,5` JNP). Bits (2,2,class); the sound (sounding barrel, a sound, not a burst follow-up) at its volume; a network game's shots statistic (0x10) for the owner's player; last = now; heat -1; ammunition - 1 floored at 0; the node's world transform and position; SpawnProjectile. The "too fast" sound (Energy, Ballistic, Missile, Defensive by the group's class 0, 1, 2, 4, jump table 0x10bc58) on the way out |
| `MABarrel::spawnProjectile` | `0x0010ab00 MABarrel::SpawnProjectile` | open | assembly read whole (9 arguments, RET 0x24; x87 stores checked: the drop's x and y products unrounded and z rounded, the scatter's FST/FSTP pairs, the arc walk's x/y deltas unrounded and z rounded, the dot product's order). See the notes below the table. Open: with no aim point and a projectile type other than 2 the original leaves the destination it hands to the burst uninitialised; OpenMA uses (0, 0, 0) |
| `MABarrel::updateChargeOrFuse` | `0x0010a760 MABarrel::UpdateChargeOrFuse` | verified | x87: elapsed = (now - start) (FILD, 2^32 fix) * 0.001f unrounded; fuse = elapsed * rate, above the maximum (ordered) the maximum, stored; charge = elapsed * rate (FILD, fix), above 100 (`TEST AH,5` JP) 100, `_ftol2` to +0xa8, and the player's slot; then the rumble, heat at the frame's seconds as a float, the charge effect (0x388b71 never set) |
| `MABarrel::updateBurst` | `0x0010bc70` | verified | no burst: a waiting release runs. Undamaged, ammunition (or no maximum), parent exactly MAWpnGrp with a barrel node: trigger 3 after a hold, else held; a charge/fuse alternates press / release at the burst rate; target by UID kind of MACorporal; aim from MA 0x0010a910; Fire(burst template, node, 0, trigger, aim, target, +0x168, 1, locked, burst, +0x184, 0). Otherwise the burst ends |
| `MABarrel::release` | `0x0010a710` | verified | during a burst: +0x188 = 1, +0x189 = arg; else ResetCharge, arg clears the trigger, ClearBurst, +0x188 = 0 |
| `MABarrel::triggerMode` | `0x00109450` | verified | assembly: `TEST AH,0x44` JNP/JP: a NaN value counts as non-zero |
| `MABarrel::canFire` | `0x0010a330` | verified | assembly: FCOMPP of max with heat, `TEST AH,0x41` JP: heat >= maximum (ordered) answers false; a plain gun past its rate |
| `MABarrel::hasAmmo` | `0x00109e40` (named maybe_HasAmmo) | verified | owner by UID (none: false); neither the barrel nor the owner remote (flag 0x10000): overheated mech, damaged, or a maximum with ammunition below 1 answer false |
| `MABarrel::isMissileClass` | `0x00109430 MABarrel::IsMissileClass` | verified | class name 1 or 3 |
| `MABarrel::refireProgress` | `0x00109d40` | verified | in a burst 0; with a rate and `elapsed <= rate` (unsigned) elapsed / rate (FILD with the fix, unrounded); else 1 |
| `MABarrel::fuseProgress` | `0x00109270` | verified | fused and 0 < max: fuse / max unrounded; else 0 |
| `MABarrel::setSoundVolume` | `0x001092b0` | verified | 5 or more as 4; below 1: none and +0x1ac = 0; 1-4: 0.66, 0.77, 0.88, 1.0 (MA 0x0034c5a8-0x0034c5b4) |
| `MABarrel::resetCharge` | `0x00109b60` (named maybe_MAWeapon::ResetCharge) | verified | charge 0, the parent's player slot, latch, fuse time 0, the rumble modified to 0 and freed |
| `MABarrel::clearBurst` | `0x00109bb0` | verified | +0x150-+0x180 cleared (+0x184 kept) |
| `MABarrel::stopChargeRumble` | `0x00109240` (named MAWeapon::StopChargeRumble) | verified | Rumble::Modify(slot, 0, 0, 0, 0), slot -1 |
| `MABarrel::startChargeRumble` | `0x0010a490` (named MAWeapon::StartChargeRumble) | verified | assembly: a mech's sounding barrel, a port above -1, a local player, no slot, a parent, MAMech::IsVibrationEnabled called WITH THE PARENT (the weapon group) as `this`; 5, fuse/max * 0.5, charge * 0.01 * 0.5, 0 → 0.01; class 3 of a mech 0.35 on the left motor; Rumble::Start(port, motor, s, 10, 5000, 1) |
| `MABarrel::updateChargeRumble` | `0x0010a5e0` (named MAWeapon::UpdateChargeRumble) | verified | the same with a slot, without the 0.01 floor; Rumble::Modify(slot, motor, s, 10, 5000) (the fifth argument is the duration) |
| `MABarrel::applyHeat` | `0x001093a0` (named maybe_ApplyHeat) | verified | assembly: a mech owner; scale == -1 (`TEST AH,0x44` JP): SetHeat(heat + units); else SetHeat(((rate (FILD, fix) * units) * 0.01f) * scale + heat) |
| `MABarrel::randomizeInaccuracyArc` | `0x00109da0 MABarrel::RandomizeInaccuracyArc` | verified | assembly: arc = float(((max - min) * heat + min) * 0.017453292f); r = RandFloatRange(-arc, arc) from the game RNG; low = float(prev - 1.0f * max), raised = r > low ? r : low; high = float(prev + max); !(raised < high): high; else r > low ? r : low (unrounded r returned) |
| `MABarrel::playChargeEffect` | `0x00109ee0` (named maybe_MABarrel::PlayFizzle) | verified | it plays the CHARGE effect (+0x198): off deletes the first charge-effect child; on spawns one (scene nodes, loadouts, activated) unless there is one: node not collidable (both), added to the barrel node (slot 1), the effect under the barrel, its corporal flag 0x1000 cleared, kind 1 |
| `MABarrel::playFireEffect` | `0x00109fd0` (named maybe_PlayFireEffect) | verified | without a fire effect true; fire-effect children deleted when +0x194, else one present answers false; MA 0x00109330's template spawned as above, kind 2 |
| `MABarrel::fireEffectTemplate` | `0x00109330` | verified | fused: the fuse (burst's while a burst is active) below the minimum: the fizzle; charge below 50 with a fizzle, below 75 with a partial fire; else the fire effect |
| `MABarrel::removeChargeEffects` | `0x00109ea0` | verified | |
| `MABarrel::placeProjectile` | `0x0010a0c0` | verified | assembly: cdecl (out, position, transform, projectile): GetEuler, the body state's position, angles * 57.295776f; returns the position |
| `MABarrel::aimProjectile` | `0x0010a150` | verified | assembly: a Transform set from the direction with up (0, 1, 0) (MA 0x001f56e0), GetEuler, the angles in degrees |
| `MABarrel::ownerInverseMatrix` | `0x0010a890` | verified | a mech's torso node (+0x4b0), else the corporal's node (+0xa8): its inverse world matrix; else identity (OpenMA: no owner gives the identity) |
| `MABarrel::burstAimPoint` | `0x0010a910` | verified | assembly: a local player's HUD primary target (slot 16), else the target's slot 36, else the stored aim through the transposed owner matrix plus the node's position |
| `MABarrel::localAimOffset` | `0x0010aa50` | verified | assembly: with a node: (point - node position) rounded, rotated by the owner's inverse matrix |
| `MABarrel::storeCharge` | `0x00109ab0` | deviation | the first MAPlayer at or above: slot = its index; OpenMA ignores an index outside the 12 slots (an unactivated player has 12: the original writes over the heap pointer 0x388b68) |
| `MABarrel::playerCharge`, `clearPlayerCharge` | `0x00109b00`, `0x00109b30` | verified | bounded by the player list's size |
| `MABarrel::setPlayerChargeEffects` | `0x0010a3e0` | verified | a listed player's vehicle's loadout: each group not of class 3 with a chargeable barrel: the charge effect on (node and `on`) or off |
| `MABarrel::ownerPlayerIsLocal`, `ownerPlayer`, `ownerPlayerPort` | `0x00109c30`, `0x00109c90`, `0x00109ce0` | verified | a mech owner whose parent is an executing MAPlayer: +0xc2, the player, its port; else true, null, -1 |
| `MABarrel::fireClassToHeatSlot` | `0x001091f0` (named maybe_FireClassToHeatSlot) | verified | 0-3 → 3-6, else 0 |
| `MABarrel::resetPlayerCharges`, `findOwner`, `asBarrel` | — | openma | the table emptied; FindByUID(+0x98) on the library; the class cast |
| `ma::rotateY` (core) | `0x00037d00 Vec3::RotateY` | verified | Math::SinCos (rounded), (c*x + s*z, y, c*z - s*x); in place safe. In no unit (between E03's ranges); its other 15 callers are cameras, MAWpnGrp, AI and effects; the unit's copy in engine/render/VectorOps gave way to core's `ma::rotateY` at the wave-4 merge (units G15 and G43 had added it to core) |
| `registerG08` | `0x002351e0`, `0x00235550` (StaticInit_Register_*) | verified | the factories; the registrations are the registry's (slots 136, 163) |
| (MAEntity's) | `0x00103ff0`, `0x00126800` | verified | ported by G04 (`src/game/entity/MAEntity.cpp`): LoadProperties, and the jump to SaveProperties |

SpawnProjectile in words: the projectile template is spawned (scene nodes
per the byte 0x34c5a0 = 1, no loadouts, activated); a mech owner's +0x1c4
becomes 0.7 (0x34c560). A type-2 projectile (dropped from above): the
target is the aim point, or the first player's vehicle position plus the
inaccuracy radius along its forward; scattered by RandFloatRange(-r, r) in
x then z (the game RNG); it starts at that x and z and at the terrain
height there (MATerrain::GetHeightXZ) plus the drop height plus the
muzzle's height, placed with the muzzle's orientation and turned to the
zero direction. Any other type: placed at the muzzle; the target's UID set;
a seeker homes only when locked (else cleared), and a missile class fired
at a mech with +0x9a8 set goes for that entity (its position the aim); the
offset from the target's body is stored; with an aim point the destination
is the aim plus the offset, stored; the arc walk turns the direction by the
yaw then the pitch arc (MA 0x00109da0 with the mech's heat fraction, the
angles kept in +0xf0/+0xf4) and adds the turn's displacement to the aim and
the destination, and the projectile faces the destination; a swarmer gets
the destination, or the point at the barrel's range straight out of the
muzzle. Then for all: an AMS barrel's InitAntiMissile; the damage (a charge
scales damage `(damage * charge) / 100` unsigned, at least the minimum, the
splash radius by charge * 0.01 (not below 0) and the hole likewise); a hole
of a barrel whose hole size is at least 2 is not below 2; the shooter's
UID, the projectile prepended under the terrain entity, MA 0x00129ea0, the
origin, damage, splash, hole, the fuse (fused, game time + fuse time as a
float, direct damage); the projectile's state speed = the SHOOTER body's
Max Speed (+0x114; the mech map's "projectile's own" is wrong); a player's
index; the free velocity = the shooter's velocity (or `speed` along its
forward) projected on the shot direction turned a quarter about Y. A burst
weapon's first shot arms the burst (template, aim relative to the owner,
target, offset, fuse, lock, charge, the trigger state, speed); the burst
counts down and ResetCharge runs when it reaches 0.

## Not ported

The editor's slots: MABarrel's MA 0x00108b90 DeclareAttributes, 0x0010c230
SetAttribute, 0x00109560 GetAttribute; MAWeaponLoadout's MA 0x000c4fd0
DeclareAttributes, 0x00126870, 0x00126880 (the plan's NP:editor, not in the
unit).

## Calls into other units (pending stubs, `src/game/weapons/G08Pending.cpp`)

| MA | Owner | Called by | Neutral value |
| --- | --- | --- | --- |
| MAMech +0x59c/+0x598/+0x590/+0x1c4/+0x9a8/+0x4b0 (`0x000f3cd0`), `0x000ef050 SetHeat`, `0x000ef030 SetResourceZoneFlag`, `0x000f0a10 IsVibrationEnabled` | G05 | heat, overheating, the AMS hold, the missile retarget, the owner matrix, the rumble | 0, nothing, null, false |
| MAWpnGrp +0xa8/+0xb0/+0xb8 (`0x001132f0`), `0x00113630` (its barrel), `0x00113770` (its barrel node), `0x00113790 Fire`, `0x00113810 FireEffectOnly`, `0x00114c40 AimAtEntity`, `0x00114f90 AimAtPoint`; TargetList +0x94's size (`0x00116640`), `0x00115f90 GetCurrent`, `0x00115ff0 GetCurrentPtr` | G43 | every loadout question, the barrels' group class, the burst | 0, null, false, (0, 0, 0); no records |
| MAProjectile +0x1e8/+0x1e4/+0x25c/+0x234/+0x238/+0x244/+0x228/+0x21c/+0x218/+0x1ec/+0x1f0/+0x204/+0x254/+0x258 (`0x00128ee0`), `0x00129f00`, `0x00128bc0`, `0x00129ea0`, `0x00128ea0 SetFuse` | G09 | SpawnProjectile | 0, false, nothing |
| MAEffect +0x188 (`0x001309f0`) | G21 | the effects | 0, nothing |
| the terrain entity 0x387d34, `0x000de970 MATerrain::GetHeightXZ` | G17 | SpawnProjectile | none (not attached), 0 |
| `0x001850a0 MAPlayerHUD::GetPrimaryTarget` (slot 16) | G14 | the burst's aim | false |

While MAWpnGrp (G43) is pending, a weapon group is a stand-in that is not
kind of MAWpnGrp, so a loadout sees no groups: no weapon fires and every
question answers its neutral value.

Called directly: MAEntity and MACorporal (G04: Update, Activate, Validate,
CopyFrom, the properties, the weapon bits, the body, the node, the target
point), the World (G02: SpawnTemplate, the input layer), GameRandom (G02),
GameOptions, the player list and MAPlayer's members (G03), ChatterBox
(G30), E15's library and tree, E16's body and motion state, E07's scene
nodes, the input module's Rumble, core's Transform, Mat44, Ray, Vec3,
`_ftol2` and SinCos, E03's Vector3::RotateX.

## Stubs of other units replaced by this unit

G04's loadout stubs (MA 0x000c5810, 0x000c5760, 0x000c58f0, 0x000c56b0,
0x000c5f40, 0x000c6370, 0x000c6790, 0x000c5240, 0x000c5050, 0x000c67b0,
0x000c6b80, 0x000c59a0, 0x000c64e0, 0x000c5dd0, 0x000c5e80, 0x000c6810,
0x000c66a0; G04's `PlayerTargeting_getTargetList` stub now answers a
`TargetList*`); G07's 0x000c6110 (MechArmor's lost limb); G34's 0x000c5c90
and 0x000c5d30 (the HUD's ammunition bars); G01's flag 0x384970 (App::
EndSessionFlags); G02's 0x000c6c90 (SetFlag19) and 0x00109b30 (the
player's charge slot cleared before a vehicle swap).

## Missing

| MA | What | Needs |
| --- | --- | --- |
| the weapon groups | a loadout sees no group; nothing fires | unit G43 |
| the projectiles | a shot's projectile is a stand-in with none of the barrel's values | unit G09 |
| `dumpState` (port plan 4.5) | field dumps in offset order | a `core::StateWriter` |

## Tests

`tests/game/weapons/test_weapons.cpp`: the barrel's constructor values,
both factories and their parents, LoadProperties (the multi-target keys,
the class name's default) and a Save/Load round trip, the trigger states
(TriggerMode's table), the heat slots, the missile class and the sound
volumes, Activate's owner, Fire's refire rule for a plain gun (press, held
at the rate, the trigger's scale, release, held while up, too early), the
ammunition (the floor at 0, an unlimited barrel), the charge (rate,
truncation, the cap at 100, a fizzle below 50, a shot at 100), the refire
and fuse progress, the arc walk against a copy of the game RNG,
Vec3::RotateY, the charge table's bounds, the loadout's constructor and
levels without groups (the upgrade that steps back, the salvo without a
list, the first update's refresh), SetFlag19.
`tests/game/weapons/test_retail_weapons.cpp` (retail): every MABarrel
template of GlobalEntities holds its record's values (the constructor's for
missing keys), every MAWeaponLoadout template is one; one barrel of each
class name fires press, held and release at 33 ms frames and shoots as its
data says (a plain gun when the time since its last shot is above its fire
rate and it has ammunition; a charge weapon at 50 percent or more; a fused
one at its minimum fuse).

## Review

An independent review re-read these functions with REA, the assembly for
each: MA 0x0010b510 Fire whole (with its jump table 0x10bc58 and the four
"too fast" event names), 0x0010ab00 SpawnProjectile whole (every float store
of the drop, the scatter, the arc walk, the damage scaling and the free
velocity), 0x0010a760, 0x00109da0, 0x001093a0, 0x00109450, 0x0010a330,
0x00109d40, 0x00109330, 0x0010bc70, 0x0010a910, 0x0010aa50, 0x0010a890,
0x0010a490, 0x001092b0 (and the floats and byte at 0x0034c560 and
0x0034c5a0-0x0034c5bb), 0x0010a0c0, 0x00037d00, 0x000c6c90, 0x000c5810,
0x000c6810, 0x000c67b0, 0x000c6320; the pseudocode of 0x0010bde0 (every
constructor value), 0x0010c8d0 (the copied fields in order), 0x0010a1e0,
0x0010c170, 0x00109fd0, 0x00109ee0, 0x00109e40, 0x0010a710, 0x00109ab0,
0x0010a3e0, 0x0010a5e0, 0x000c5a50, 0x000c58f0, 0x000c6000, 0x000c6b80,
0x000c6440, 0x000c66a0, 0x000c64e0, and of 0x0010e500/0x0010cb50 (keys, order, Variant types of the
defaults, the AsInt32/AsBool/AsUInt32/AsFloat reads, the multi-target
block, the class-name switch); both vtables slot by slot (with 0x00122280,
0x00133f70, 0x00124670); and the xrefs of 0x0034c5b8 and 0x00388b71 (read
only). Every constant, store point, `_ftol2`, NaN polarity, loop bound and
slot agreed with the port; no behaviour changed. Two hygiene fixes: the
pending stubs' log lines named three callees by Ghidra's auto-names (now
ours), and SetFlag19 was written as the compiler's bit-insert sequence (now
a plain set or clear of bit 19).

## Summary

93 rows (covering the unit's 104 functions, MAEntity's two and
Vec3::RotateY): verified 87, fixed 0, deviation 2, inferred 0, open 1,
openma 3; not ported 0 (the editor's slots are outside the unit); missing 3.
