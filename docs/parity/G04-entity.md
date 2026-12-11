# Parity record: G04 (the gameplay entity base: MAEntity, MACorporal, MADummyObj, the nations)

## Scope

Unit G04 of the port plan: the base classes of the game's entities.
`MAEntity` (MoeClassInfo 0x0034c47c, 0x98 bytes, vtables 0x2ffb70 / 0x2ffb68
at +0x20 / 0x2ffb60 at +0x24) carries the hit points, the nation,
indestructibility and the shadow settings and the damage rule 65 classes
share (slot 23). `MACorporal` (0x0034be38, 0x188 bytes, vtables 0x2fcd40 /
0x2fcd28 at +0x98 / 0x2fcd30 at +0x24 / 0x2fcd38 at +0x20) is the
"corporeal" entity: a 3D model, a physics body, collisions and collision
damage, the damage and destroyed messages, destruction (toppling, burning,
the swap to a wreck), effects, the weapon groups and the respond states; it
is the base of MAMover (every unit and projectile), MABuilding, MAEffect,
MAPowerUp, the wrecks and the sky objects. `MADummyObj` (0x0034d954, 0xa4
bytes, vtables 0x3103d0 / 0x3103c8 / 0x3103c0) adds a position; it is the
base of MAPlayer, MAWaypoint, the placed lights and MACrateGenerator.

Address ranges (units.json): 0xe5880-0xea5af, 0xeab80-0xeec26 (MACorporal),
0x103270-0x103fe1, 0x104cb0, 0x11d320 (MAEntity, the nations), 0x17c120-0x17c678
(MADummyObj), 0x126cd0, 0x130940 (copies of two MACorporal slots), the
three class registrations 0x235400, 0x2354f0, 0x2364f0.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/entity/MAEntity.h/.cpp` | 141 / 170 | P | MAEntity |
| `src/game/entity/MADummyObj.h/.cpp` | 61 / 57 | P | MADummyObj |
| `src/game/entity/MACorporal.h` | 452 | P | MACorporal's class, flags, physics info |
| `src/game/entity/MACorporal.cpp` | 886 | P | lifetime, properties, templates, validation, the body, activation, the model, lights, removal, the disabled marker |
| `src/game/entity/MACorporalFrame.cpp` | 1276 | P | update and execute, collisions, damage and destroyed messages, effects and the wreck, terrain, toppling, burning, the weapon groups, the respond states |
| `src/game/entity/Nation.h/.cpp` | 39 / 51 | P | the team table and the nations' names |
| `src/game/entity/RegisterG04.cpp`, `G04.regunit` | 20 / 1 | P | the factories |
| `src/game/entity/G04Types.h` | 54 | O | forward declarations and the data stand-ins of other units' records |
| `tests/game/entity/test_entity.cpp` | 327 | O | unit tests (no data) |
| `tests/game/entity/test_retail_corporal.cpp` | 167 | O | Mission01's corporals against their records |

Class layout: members in the original's offset order with the offsets in
comments (PLAN.md 4.5). The scene-node observer at +0x98 is the
`engine::SceneObserver` base (E07); the property interface and the message
receiver are MoeEntity's. Pointers to objects of units not ported yet (the
physics body, the sound voice, the loadout, the modifier tree) were kept as
pointers and reached through the unit's stub list, `G04Pending.h`, as were
the fields of other classes the code reads (the projectile's damage at
+0x218 and so on); since wave 4 landed every one is called directly and the
stub list is gone. The
damage and destroyed messages are unit G07's MADamageMsg and MADestroyedMsg
(read and posted directly since G07 landed) and the impact info E16's.

Numerics: every function that loads, stores or compares a float was read in
assembly (REA `procedure_assembly`): 0x000e5e40, 0x000e6be0, 0x000e6ee0,
0x000e7290, 0x000e7310, 0x000e7930, 0x000e7ab0, 0x000e7e70, 0x000e80b0,
0x000e82f0, 0x000e83e0, 0x000e8680, 0x000e8920, 0x000e8b90, 0x000e8c80,
0x000e8de0/0x000e8f10, 0x000e92b0, 0x000e9430, 0x000e9c20, 0x000e9b20,
0x000e9ee0, 0x000ea000, 0x000ea350, 0x000eab80, 0x00103960, 0x0011d320. The
ports keep x87 intermediates in `X87` and round where the original stores
(`FSTP`/`FST` dword, the by-value float arguments of Transform::SetEuler and
the Approach helper); comparisons keep the original's polarity (the `TEST AH,
0x41 / 0x05 / 0x44` idioms), noted per function. The one `_ftol` caller
(0x000e6ee0) uses core's `ftolU32`; the FastLength3 caller (0x000e7930) core's
`math::fastLength3`. Constants are the original's floats: 0.017453292
(0x2ea128), 57.295776 (0x2f6cc0), 90 (0x2fb20c), 20 / 5 (0x34be60/64), 100 / 2
(0x34be68/6c), 70 / -70 / 0.3 (0x2fca20, 0x2fca1c, 0x2eba20), -100
(0x2fca24), 0.8 (0x2fcba8), 0.34906587 / 2.864789 (0x2fca78/74), 0.075
(0x2eceb8), 0.5 (0x2e9e64), 40 (0x2fc344). The collision query's word at
0x34be34 is the int 1 (collect every contact), not a float.

## Functions

### MAEntity

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAEntity::MAEntity` | `0x00103400 MAEntity::MAEntity` | verified | 0 / 0 / 1.0 / 0 / 0 / 1 / 1 / 100 / 0 / false at +0x74..+0x94; flag 0x400 cleared |
| `~MAEntity` | `0x00103470 MAEntity::scalar deleting dtor`, `0x00103280` | verified | |
| `MAEntity::create` | `0x00103a30 MAEntity::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap (as E15's Create rows) |
| `MAEntity::classInfo` | `0x00103270 MAEntity::GetClassInfo` | verified | |
| `MAEntity::validate` | `0x00103f50` (OpenMA: Validate) | verified | template check, then max < 0 fails (0 passes) with "... " glue |
| `MAEntity::update` | `0x00103310 MAEntity::Update` | verified | MoeEntity's no-op, then slot 21 |
| `MAEntity::activate` | `0x00103500 MAEntity::Activate` | verified | set members, then the percentage |
| `MAEntity::copyFrom` | `0x00103380` (OpenMA: CopyFrom) | verified | the nation only without keepIdentity. OpenMA copies the fields only from an MAEntity (the original's IsKindOf answer is ignored; a stand-in is not one) |
| `MAEntity::syncModelToBody`, `slot22` | `0x00071750`, `0x00011b30` (ICF) | verified | slot 21 true, slot 22 no-op (only MAEnvironment 0x000d4ca0 overrides it) |
| `MAEntity::takeDamage` | `0x00103960 MAEntity::TakeDamage` | verified | flag 0x100 (set by MoeEntity, cleared by MACorporal and MADummyObj) blocks; indestructible; network authority (0x000c7260) and report (0x000c7350) pending |
| `hitPercentOf`, `MAEntity::updateHitPercent` | `0x00103330` and its inline copies | deviation | value * 100 / max in 32-bit integers; a maximum of 0 (a division trap in the original) gives 0 |
| `MAEntity::saveProperties` | `0x00103ae0 MAEntity::SaveProperties` | verified | key order of the original |
| `MAEntity::loadProperties` | `0x00103ff0` (named MAWeaponLoadout::LoadProperties) | verified | MAEntity's slot (vtable 0x2ffb68 slot 1; MAWeaponLoadout's own is 0x00126810, a copy); Indestructible defaults to 0, the rest to the current values. The plan gives the address to G08: ported here, see the hand-off |
| `MAEntity::activateCB` | `0x00104cb0 MAEntity::ActivateCB` | verified | |
| `MAEntity::findEnvironmentUid` | `0x0011d320 MAEntity::FindEnvironmentUID` | verified | the library root's first MAEnvironment child |
| (inherited) | `0x00070d30`, `0x00070d20`, `0x00127bf0` | verified | MAEntity's slots 3 and 10 and its receiver's slot 0 are copies of MoeEntity's ("true", no-op, HandleMessage); the last is unit G43's address |

### The nations

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `nation::kTeamNations`, `fromTeamIndex` | `0x0034c4a4`, `0x001032e0` | verified | {1, 2, 3, 4, 7, 8, 9, 10}; OpenMA answers 0 outside 0..7 (the original reads past the table) |
| `nation::toTeamIndex` | `0x001032f0 Nation::ToTeamIndex` | verified | |
| `nation::teamName` | `0x001032a0` | verified | text 0x7d1f + i, 0x7db4 + i from 8, "" below 0 (World::GetText, a copy of the string) |
| `nation::name` | `0x00103490` | verified | team text, 0 / 5 / 6 -> 0x7d8c / 0x7d8d / 0x7d8e, else "" |

### MADummyObj

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MADummyObj::MADummyObj` | `0x0017c240 MADummyObj::MADummyObj` | verified | position 0, flag 0x100 cleared and 0x400 set, +0x80 = 1 |
| `~MADummyObj` | `0x0017c290`, `0x0017c130` | verified | 0x0017c130 (the destructor body, the vtables reset) is unit G27's address |
| `MADummyObj::create` | `0x0017c3f0 MADummyObj::Create` | deviation | C++ allocator |
| `MADummyObj::typeName`, `classInfo` | `0x0017c1e0`, `0x0017c120` | verified | "Dummy Object" |
| `MADummyObj::copyFrom` | `0x0017c1f0 MADummyObj::CopyFrom` | verified | position unless keepIdentity (OpenMA: only from an MADummyObj) |
| `MADummyObj::position`, `setPosition` | `0x000d3cb0`, `0x000d3cc0` (slots 24, 25) | verified | introduced here; the plan gives the addresses to unit G03 (ICF bodies shared by the subclasses) |
| `MADummyObj::saveProperties`, `loadProperties` | `0x0017c4a0`, `0x0017c580` | verified | ObjPosition through slot 25 |
| (inherited) | `0x00133f70` (G18), `0x0012db10` (E15), `0x00124720` (G13), `0x00122280` (G27), `0x00124670` (G13), `0x00126890` (G13) | verified | slots 2, 3, 7, 9, 10 and the receiver's 0 are forwards to or copies of what MADummyObj inherits |

### MACorporal: lifetime, properties, templates, validation

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MACorporal::MACorporal` | `0x000eb280 MACorporal::MACorporal` | fixed | flags 0x8008c424, threshold 0, attacker -1, +0x114 0.1, +0x11c 1, respond state 2, decal "/tmpDev/crack/Env_cementcrack.mat", +0x80 = 1, entity flag 0x100 cleared, 0x400 and 0x8 set (OR 0x408; the first port missed 0x8, found in review); +0xcc, +0x150..+0x15c not set (the port zeroes them) |
| (in the constructor) | `0x000e5880 MACorporal::AllocPhysicsInfo` | deviation | the 0x2c-byte record from the "Moe\PhysicsInfo" MemPool becomes a C++ allocation: memory only |
| `~MACorporal` | `0x000eb670`, `0x000eb4c0`, `0x000eb4b0` (the observer's thunk) | verified | body deleted (pending), info freed |
| `MACorporal::create` | `0x000eb5c0 MACorporal::Create` | deviation | C++ allocator |
| `MACorporal::classInfo`, `typeName` | `0x000e5950`, `0x000e5fb0` | verified | "Generic 3D Object" |
| `MACorporal::setCollidable`, `isCollidable` | `0x000cec20` (G02's address), `0x000cfb70` (G21's) | verified | slots 5 and 6 of the corporal family, written here |
| `MACorporal::saveProperties` | `0x000eb690 MACorporal::SaveProperties` | verified | 33 keys in the original's order; physics from the info or, once it exists, the body |
| `MACorporal::loadProperties` | `0x000ecee0 MACorporal::LoadProperties` | verified | defaults: the current value, except CorporalForceLandHeight and CorporalGameCritical (0), the strings Corporal3DObj and CorporalMTB (""), the physics values (0, gravity -10); MechTopples, IsCombustible and DontExecuteOrPoseExecute read with AsBool; CorporalShadowType 0 clears CorporalCastShadows; +0x16e and +0x170 from the result |
| `MACorporal::copyFrom` | `0x000eab80 MACorporal::CopyFromTemplate` | verified | position and heading without keepIdentity; flag 0x400 in the editor, else for all but MAPerson; strings when the objects differ; physics between info and body in the four combinations. OpenMA copies only MAEntity's part from a non-corporal (a stand-in) |
| `MACorporal::validate` | `0x000ea350 MACorporal::Validate` | verified | parent required and of the five classes (exactly); the three templates in the template library; a model without a node fails unless the parent is a spawner and the file exists (File::Exists on the World's default file manager, see below) |
| `MACorporal::isValidParent` | `0x000e6750`, `0x00126cd0` (an identical copy in nine subclasses' slot 3) | verified | |
| `MACorporal::createPhysicsBody`, `physicsBody` | `0x000e6350 MACorporal::CreatePhysicsBody`, `0x000e5e30 MACorporal::GetPhysicsBody` | verified | an MAPhysicsBody (G07: constructor with no owner, then SetOwner) takes the physics info, which is then freed; gravity (0, g, 0); the getter answers +0xa0 |
| `setPosition`, `position`, `heading`, `setHeading` | `0x000e76b0`, `0x000e7700 GetPosition`, `0x000e7760 GetHeading`, `0x000e7790` | verified | the info until the body exists |
| `MACorporal::activate` | `0x000eeb20 MACorporal::Activate` | verified | body; the loadout child; a spawner's child stops; a player's takes its nation; flag 0x800 -> body +0x26c; LoadModel; FindTargetNode; LoadRoadNodes |
| `MACorporal::preActivate` | `0x000e9c20 MACorporal::Preload` | deviation | as the original; the walk over a precached template (0x0006be30, E15's PreActivateTree) is made with `traversePreOrder` because E15's port drops the answer the original ANDs in |
| `MACorporal::loadMtb` | `0x000e9b20 MACorporal::LoadMTB` | verified | the error text "Failed to init and attach mtb resource '%s'" |
| `MACorporal::loadModel` | `0x000e8680 MACorporal::LoadModel` | verified | flag 0x1000 for a corporal that is not an MAMover (outside the editor), else 0x2000; added to the scene with the third argument 1 (the second, "not a mover", is unused); x87: the Euler angles rounded per argument; the box's top (extent.y + centre.y) - y and max(extent.x, extent.z) * 0.5 (ties take z) stored as floats |
| `MACorporal::applyShadowType` | `0x000e5dc0`, `0x00103350` | verified | |
| `MACorporal::loadRoadNodes` | `0x000ee980 MACorporal::LoadRoadNodes` | verified | the tools-build branch (0x005254b4, false in retail) kept behind a constant |
| `MACorporal::findTargetNode`, `findTargetNodeCallback` | `0x000e6520`, `0x000e5960` | verified | static 0x00387df8 |
| `MACorporal::setVisible` | `0x000e7680` | verified | |
| `initLights`, `setLightsOn`, `setLightsDisabled` | `0x000e65e0`, `0x000e6300`, `0x000e7de0` | verified | |
| `MACorporal::onRemove` | `0x000e5990` | verified | the blob shadow's decal at +0x184 (stamped by unit G30's BlobShadowHandler; a decal of unit G09, none until G09 lands) is cleared |
| `MACorporal::notify` | `0x000e7e40` | verified | event 2 (Destroyed) |
| `isOwned`, `remove` | `0x000e77c0`, `0x000e78e0` | verified | |
| `buildDisabledMarker`, `setExecuteEnabled` | `0x000e6680`, `0x000e8920` | verified | the cone (0.5, 40, 4) and sphere (10) of colour 0xfffe6be8; 40 above; OpenMA stops when the Object3D cannot be made (the original goes on with a null node) |

### MACorporal: the frame

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MACorporal::update` | `0x000e9530 MACorporal::Update` | verified | order: weapon groups, toppling (returns), dying swap (gameTime > +0xcc as double), burning, the ambient sound once, body step, slot 30, respond state, MAEntity::Update, weapon bits |
| `MACorporal::execute` | `0x000ea2c0 MACorporal::Execute` | verified | stopwatch 0x3893d0 (B01's); the 0x20000 branch returns with it running, as the original |
| `MACorporal::syncModelToBody` | `0x000e8ac0 MACorporal::SyncModelToBody` | verified | |
| `MACorporal::shouldCollideWith` | `0x000e7cc0` (slot 33) | verified | MAEffectShield asked twice |
| `MACorporal::processCollisions` | `0x000ea000 MACorporal::ProcessCollisions` | fixed | query {type +0xb4, node, neighbour, 1, the int 1 from 0x34be34: every contact}; x87: dot ((z z') + (x x')) + (y y') unrounded against 0.8f; OpenMA skips the neighbour query without a spatial database (the world is pending). The first port passed the query's +0x10 as the float 2.0 (found in review) |
| `MACorporal::highestCorner` | `0x000e83e0` | verified | -100 start; "not greater" replaces, so NaN does |
| `MACorporal::sendCollisionDamage` | `0x000e6be0 MACorporal::SendCollisionDamage` | verified | x87: top - y < 1.0f; the reversed normal exact (FCHS) |
| `MACorporal::flashCollision` | `0x000e9e50` | verified | the debug option 0x387e08 is never set |
| `ignoreCollisionsWith`, `updateIgnoredCollision` | `0x000e7c90`, `0x000e9ee0` | verified | speed cap 1000 |
| `MACorporal::handleMessage` | `0x000e8c40 MACorporal::OnMessage`, `0x00130940` (a copy) | verified | |
| `MACorporal::onDamageMessage` | `0x000e5e40 MACorporal::OnDamageMessage` | verified | ApplyDamage(msg, alive before, alive after) |
| `MACorporal::preDamage` | `0x000e6ee0 MACorporal::PreDamage` | verified | x87: ftol(rate * frameDt) (float times double) for the wrecks, which skip the threshold; ftol(msg +0x64) for a mech; OpenMA applies nothing for a null sender (a crash in the original) |
| `MACorporal::applyDamage` | `0x000e7080 MACorporal::ApplyDamage` | fixed | "Bld-Metal Hits" at most every 500 ms (0x387e34 ramming, 0x387e30 shots); the rammed tank's byte is MATank +0x8a5 (the first port read +0x881, found in review) |
| `MACorporal::forgetHitSoundTimes` | (none) | openma | the soft relaunch (G01's teardown): the two game-ms times (0x387e30, 0x387e34) back to 0 as a new process finds them. The relaunched session's game time starts at 0 again, and a time kept from the last session held its first "Bld-Metal Hits" back (one rand() draw fewer in EventInstance::StartChildren, so the AI and the effects drew differently from then on). |
| `MACorporal::onDestroyedMessage` | `0x000e7310 MACorporal::OnDestroyedMessage` | verified | x87: the topple direction's components rounded, then Vector3::Normalize; the swap when the delay is not > 0 (NaN swaps) |
| `MACorporal::spawnEffect` | `0x000e77f0 MACorporal::SpawnEffect` | fixed | the attach's flag is the low byte of the last argument; the player index (+0x22c) is copied from this corporal when IT is an MAEffect, or its last attacker (+0x110) when it is an MAMech (the first port tested the spawned entity's class; fixed with unit G21). OpenMA attaches and writes the index only on a spawned MAEffect (the original writes +0x22c of any class; every effect template of the data is one) |
| `MACorporal::spawnDestructionEffect` | `0x000e7290` (slot 32) | verified | |
| `MACorporal::spawnHitEffect` | `0x000e8c80 MACorporal::SpawnHitEffect` | verified | inverse of the node's world matrix (core) |
| `copyNodePoses`, `copyModifierPoseCB` | `0x000e6060` (slot 24), `0x000e5fc0` | verified | |
| `MACorporal::handOverTo` | `0x000e8fb0` (slot 27) | verified | |
| `MACorporal::swapToDestroyed` | `0x000e8de0` (slot 28), `0x000e8f10` (its tail) | verified | toppling: rotation 100 / 500, steer and drive off. OpenMA stops when the spawned wreck is not an MACorporal (a stand-in), and registers it (MA 0x0017b300, unit G21) only when it is an MACorporalDestroyed (the original writes the fields of any class) |
| `spawnPowerups`, `clonePowerupDrops` | `0x000e84c0`, `0x000e8570` | verified | |
| `MACorporal::updatePathBlockers` | `0x000e85c0 MACorporal::UpdatePathBlockers` | verified | E17's `setTypeOfOwnedNodes` |
| `MACorporal::updateResourceZone` | `0x000e7930` | verified | x87: the offset rounded per component, FastLength3 < radius |
| `MACorporal::playAmbientEvent` | `0x000e83c0` | verified | |
| `updateRespondState`, `requestRespondState` | `0x000e6220`, `0x000e7d30` | verified | E15's respond helpers |
| `MACorporal::alignToTerrain` | `0x000e7e70 MACorporal::AlignToTerrain` | verified | x87 (review list): the four heading terms each rounded (cos - sin 0, cos 0 + sin, cos 0 - sin, sin 0 + cos); A and B summed (n.z r + r' n.x) + n.y 0 and rounded; targets atan2 * 57.295776 rounded (roll - 90 before rounding); deltas wrap180 - target rounded; Approach(20, 5) on +0x80 / +0x88; sums rounded on store. FSINCOS/FPATAN: ulp-level |
| `MACorporal::alignToNormal` | `0x000e80b0` | verified | x87 (review list): as above with the given normal, normalized (Vector3::Normalize); both Atan2 results are dropped; targets z * 70 * 0.3 and x * -70, each rounded; Approach(100, 2). ulp-level (FSINCOS) |
| `MACorporal::snapToTerrain` | `0x000e8b90` | verified | not MASky2 |
| `MACorporal::updateToppling` | `0x000e92b0` | verified | x87: up.y < 0.34906587f; alpha = up.y * 2.864789f kept when in [0, 1] (NaN kept); removed below 0 |
| `MACorporal::updateBurning` | `0x000e9430` | verified | x87: scale - frameDt (double) * 0.075f; alpha - float(frameDt) * 0.5f; the original's branch polarities |
| `freezeSteer`, `toggleSteer`, `getTargetPoint` | `0x000e7c60`, `0x000e61e0`, `0x000e6580` (slots 34-36) | verified | |
| `accumulateBounds`, `modelBounds` | `0x000e82f0`, `0x000e9290` | verified | haveOne passed down by value |
| `setWeaponBits` | `0x000e5920` | verified | |
| `groupInRange`, `selectedGroupValue`, `countSelectedBarrels`, `groupC56b0`, `releaseTriggers`, `resetWeapons`, `resetWeaponGroups`, `selectedGroupC56b0` | `0x000e6110`, `0x000e6150`, `0x000e6180`, `0x000e61a0`, `0x000e61c0`, `0x000e62a0`, `0x000e62d0`, `0x000e7a90` | verified | the loadout's (G08, called directly since it landed); countSelectedBarrels answers the count (0 without a loadout), which MAComponentSpriteStat reads (corrected by unit G36: the first port returned nothing) |
| `notifyWeaponGroupSelected`, `selectWeaponGroup`, `cycleWeaponGroup`, `selectWeaponGroupFor`, `refillWeaponGroups` | `0x000e7d80`, `0x000e90b0`, `0x000e9120`, `0x000e9260`, `0x000e96d0` | verified | the named "MAEntity::" functions read MACorporal's +0xbc and +0x104: they are MACorporal's |
| `triggerDefensive`, `triggerSelected`, `setWeaponTrigger` | `0x000e9200`, `0x000e9220`, `0x000e7ab0` | fixed | the aim object is the player's HUD (MAPlayerHUD, unit G14; local/re/maps/camera.md 10.4): slots 10-12 are Begin/End/IsStickyLock (0x001852b0, 0x001852c0, 0x001852d0), slot 13 GetTargetList (0x00199320, no arguments). The four values pushed before slot 13 are FireSalvo's (0x000c6810: targets, group, mode, the inverted value, 1) and the three before the second call the network report's (0x000c7370, RET 0x14: this, targets, group, mode, value). The first port read them as slot 13's arguments and inferred a fourth for the report (found in review). x87: 1 / value rounded when value != 0 (NaN divides) |
| `MACorporal::slot26`, `updateAfterStep`, `slot40`, `postDamage` | `0x00105c20`, `0x00011b30`, `0x000e5fa0`, `0x00011b30` (ICF) | verified | |

### Registration

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `registerG04` | `0x002354f0`, `0x00235400`, `0x002364f0` StaticInit_Register_* | verified | the classes are the registry's (slots 160, 153, 288); the unit attaches the three factories |

### Replaced

| MA | What | Replaced by |
| --- | --- | --- |
| `0x000e8630`, `0x000e97e0`, `0x000e98e0`, `0x000e9900`, `0x000e9ae0`, `0x000e9e00`, `0x000ea320`, `0x000eb130`, `0x000eb230` | STLport vector helpers (copy, deallocate, clear, element copy and destruction) of the contact lists and the road nodes | `std::vector` |

## Calls into other units

The units merged with or before G04 are called directly: G02 (the World, its
network object's wrappers, MAGameState), E16 (the body's fields and setters,
MoeImpactInfo::InitFromBody, MoePhysics::DampedSpring 0x00218080), E02 (the
voice's Release), E08 (Object3D::AddMesh, SceneMgr::CollisionQueryB as
`collisionPair` with E08's request and hit records) and G22 (MAModSubObject's
slot 29 GetNode) and G07 (MAPhysicsBody, the damage and destroyed
messages); MATank's IsBoat (+0x8a5, unit G10) since G10 landed, and G21's
effects' and wrecks' fields, MAEffect::AttachTo, the wreck registration and
the power-up drops since G21 landed. OpenMA: before its activation a corporal has no body and keeps
its physics info, which answers its position and heading; the code that
reads or moves the body skips it (or reads the corporal's own position and
heading, `bodyPosition`/`bodyAngles`), and a modifier that
stands in for a class not ported yet has no node. Since wave 4 landed no
call goes through a stub any more: G03 (GameOptions, MAPlayer), G05, G08,
G09, G10, G11, G13, G14, G17, G18, G20, G21 and G25 are called directly, and
the marker shapes are E06's (their meshes E04's). The OBB corner
points (0x001f71e0) are core's `Obb::corners`, called directly. MAModSubObjectState's flags (+0xe0) are unit G25's
`MAModSubObjectState::subObjState`, read directly since G25 landed. File::Exists (0x00024920, vfs's
`FileManager::exists`) asks the game's file manager, the World's default
one (`World::defaultFileManager`, which the application sets, as G27's
MARoot does), since the stub sweep after wave 3; nothing exists without
one.
The aim object SetWeaponTrigger is handed is unit G14's `PlayerTargeting`
(the player's MAPlayerHUD), whose slots 10-13 are called directly since G14
landed (the parameter was a `void*` before). The terrain entity and the
terrain (MA 0x00387d34, 0x00387d38) and MATerrain::GetHeight are G17's,
called directly since G17 landed.

The network game's slots 4-6 (MA 0x000c7370, 0x000c7350, 0x000c7330, through
the World's wrappers) take the argument lists G04's callers push (the
shooter and the fire report; the source, the target and its hit points; the
destroyed entity and its five words); unit G02's NetGameHook was corrected
to them at the merge.

## Missing

| MA | Function | Needs |
| --- | --- | --- |
| `0x000e5a20`, `0x000ea5b0`, `0x000e6800`, `0x00103530`, `0x00103720`, `0x00103870`, `0x0017c150`, `0x0017c2b0`, `0x0017c370` | DeclareAttributes / SetAttribute / GetAttribute of the three classes | not ported: the editor's (slots 16-18) |

## Tests

`tests/game/entity/test_entity.cpp` (no data): the constructors' values of
the three classes (MA 0x00103400, 0x0017c240, 0x000eb280); TakeDamage's
flag 0x100, clamping, percentage and indestructibility (0x00103960); the
properties of each class with their defaults and a save/load round trip
(0x00103ff0, 0x00103ae0, 0x0017c580, 0x0017c4a0, 0x000ecee0, 0x000eb690);
Validate's messages (0x00103f50, 0x000ea350); CopyFrom with and without
keepIdentity (0x00103380, 0x000eab80); IsValidParent (0x000e6750); the
respond states (0x000e7d30, 0x000e6220); the weapon groups without a
loadout; HighestCorner; the team table (0x001032e0, 0x001032f0); the
factories through game::registerAll.

`tests/game/entity/test_retail_corporal.cpp` (retail): loads
GlobalEntities.wdf and Mission01.wdf through MoeSystem::LoadRoot with every
unit registered, and checks each of the mission's MACorporal records (all
of them real MACorporals) field by field against its record and the
constructor: hit points, nation, strings, templates, shadow type, the
physics info and the flag word built key by key over 0x8008c424.

## Summary

92 rows: verified 81, fixed 5, deviation 6, inferred 0, open 0, openma 0
(many rows cover several functions; the 135 functions of the unit's list
are all cited); replaced 1 row (nine STL helpers); missing 1 row (the
editor's nine attribute functions, outside the unit's list).
