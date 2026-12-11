# Parity record: G20 (buildings and structure helpers)

## Scope

Unit G20 of the port plan: the buildings and what they become, the unit
factories and three marker groups of the level tree.

* `MABuilding` (MoeClassInfo 0x0034c72c, 0x268 bytes, vtables 0x302960 /
  0x302944 at +0x98 / 0x30294c at +0x24 / 0x302954 at +0x20): holes, effects,
  the lights' flicker, the collapse hand-over (local/re/maps/subobj.md 6.1-6.3).
* `MABuildingDestroyed` (0x0034ca28, 0x1b0 bytes, vtables 0x3045f0 / 0x3045d8 /
  0x3045e0 / 0x3045e8): the collapse: collision damage, camera shake and pad
  rumble, removal 20 s after (subobj.md 6.4).
* `MASpawner` (0x0034c754, 0x104 bytes, vtables 0x302cb0 / 0x302ca4 / 0x302c9c).
* `MAWindow` (0x0034c898, 0x90 bytes), `MANoIteration` (0x0034c6b4),
  `MAModifierHolder` (0x0034c6dc), `MASeldomIterate` (0x0034c704), 0x74 bytes.
* The building hole cutter: `BuildingHoleCutter` (statics 0x389454..0x38949c),
  the per-mesh cutter (0xb0 bytes, MA 0x001a3cb0), the subdivision
  (0x001a4450 and 0x001a8a30..0x001a97b0), the SSE basis 0x001a2e00.
* `TerrainDecalNode` (vtable 0x312e10, the Object3D TerrainDecal draws
  through) and `TargetRayFilter` (vtable 0x3120f8), filed here by address.

Address ranges (units.json): 0x116c30-0x11ab7e, 0x123220-0x1238fc,
0x126e30-0x127a59, 0x18d940-0x18e2c0, 0x1a2e00-0x1a4fd3, 0x1a8850-0x1a9a38 and
the seven class registrations 0x2355f0-0x2358e8.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/structures/IterationLists.h/.cpp` | 83 / 81 | P | MANoIteration, MAModifierHolder, MASeldomIterate |
| `src/game/structures/MAWindow.h/.cpp` | 73 / 86 | P | MAWindow |
| `src/game/structures/MABuildingDestroyed.h/.cpp` | 113 / 256 | P | MABuildingDestroyed |
| `src/game/structures/MASpawner.h/.cpp` | 171 / 446 | P | MASpawner |
| `src/game/structures/MABuilding.h/.cpp` | 207 / 554 | P | MABuilding, its hole records, the window block |
| `src/game/structures/BuildingHoleCutter.h/.cpp` | 73 / 172 | P | Begin, Cut, End, mesh collection |
| `src/game/structures/BuildingMeshCut.h/.cpp` | 160 / 604 | P | the per-mesh cutter, its steps and the rim |
| `src/game/structures/BuildingDamage.h/.cpp` | 93 / 265 | P | the subdivision, EvalBasis3x4 |
| `src/game/structures/DecalNode.h/.cpp` | 60 / 52 | P | TerrainDecalNode, TargetRayFilter |
| `src/game/structures/RegisterG20.cpp`, `G20.regunit` | 28 / 1 | P | the factories |
| `src/game/structures/G20Pending.h/.cpp` | 109 / 123 | O | the unit's `MA_PENDING` stubs |
| `tests/game/structures/test_structures.cpp` | 436 | O | unit tests (no data) |
| `tests/game/structures/test_retail_structures.cpp` | 148 | O | the buildings, collapses and spawners of GlobalEntities.wdf, Mission01.wdf and Mission06a.wdf against their records |

Class layout: members in offset order with the offsets in comments (PLAN.md
4.5); the hole records are a `std::vector<BuildingHole>` (MA 0x001182d0
push_back, 0x00117b30 insert_overflow, 0x00117a30 uninitialized_copy and the
unwind 0x00117cca are STLport's), the smoke list a `std::vector`, the cutter's
lists `std::vector` (MA 0x0018dbd0, 0x0018dd60, 0x0018dd3f, 0x001a2e90,
0x001a2ec0, 0x001a3270, 0x001a32c0, 0x001a35e0, 0x001a3610, 0x001a3640,
0x001a3750, 0x001a37e0, 0x001a3900, 0x001a3a9c, 0x001a3ac0, 0x001a3b70 are its
STLport helpers: copy, fill, insert, resize, the unwind thunks).

Numerics: read in assembly (REA `procedure_assembly`): 0x1271d0, 0x126f10,
0x119fc0, 0x11a440, 0x1192c0, 0x119420, 0x119480, 0x1198e0, 0x118dc0,
0x117680, 0x117440, 0x117820, 0x118070, 0x118710, 0x118b20, 0x117300,
0x1175d0, 0x118420, 0x117380, 0x117110, 0x1a3e90, 0x1a3510, 0x1a3310,
0x1a2e00, 0x1a8900, 0x1a8990, 0x140b0, and in review 0x1a8a30, 0x1a3030,
0x1a8b00, 0x1a8c00, 0x1a8d70, 0x1a9570, 0x1a9270, 0x1a97b0, 0x1a8fe0,
0x1a4450, 0x1a4ae0, 0x1a4a20, 0x1a4950, 0x1a4310, 0x1a3130, 0x1a43a0,
0x118710, 0x37d00, 0x1a3200, 0x1a3cb0, 0x1a4ee0, 0x18d9a0, 0x18dda0,
0x18dfb0, 0x18e1c0, 0x117380, 0x1175d0, 0x118420, 0x118b20, 0x117820,
0x119fc0, 0x1192c0, 0x1271d0, 0x126f10, 0x1a8990. Constants: 0.25 (double 0x304738 compared,
float 0x2eba2c loaded), 0.1 (0x2e8678), 0.002 (0x304734), 300 (0x304730),
0.0033333334 (0x300020), 0.9 (0x2fc334), 180 (0x2fd4dc), 1000 (0x2ecebc), 25
(0x2fd4d8), 0.6 (0x302a58), 0.017453292 (0x2ea128), 57.295776 (0x2f6cc0),
4294967296 (0x2e98bc, the unsigned conversion), 0.5 (0x2e9e64), 1.0
(0x2e8dc0), 3.0 (0x2ecd40), 10.0 (0x2e8548), 12.0 (0x312b8c), 1.81 (0x312b68).
The cutter's subdivision and rim were first ported from the pseudocode; the
review read them in assembly and fixed what differed (rows marked fixed).

## Functions

### The iteration lists, the window

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MANoIteration::MANoIteration`, `create`, `~MANoIteration` | `0x00116c70`, `0x00116cc0 Create`, `0x00116ca0`, `0x00116c40` | verified | +0x35 cleared; the C++ allocator instead of the "Moe\MoeEntity" heap (as E15) |
| `MANoIteration::typeName`, `classInfo` | `0x00116c60`, `0x00116c30` | verified | "No Iteration List" |
| `MAModifierHolder` (constructor, create, destructor, typeName, classInfo) | `0x00116da0`, `0x00116e10`, `0x00116ee0`, `0x00116dc0`, `0x00116de0`, `0x00116d90` | verified | "MAModifierHolder" |
| `MASeldomIterate` (the same) | `0x00116f10`, `0x00116f60`, `0x00117030`, `0x00116f30`, `0x00116f50`, `0x00116f00` | verified | "Seldom Iterate List" |
| (the three receivers) | `0x00216570` (E16's body) | verified | MoeEntity's HandleMessage; the type read again and dropped |
| `MAWindow::MAWindow`, `create`, `~MAWindow` | `0x00123390`, `0x00123480`, `0x00123530`, `0x00123410` | verified | |
| `MAWindow::typeName`, `classInfo` | `0x00123260`, `0x00123220` | verified | "Window Definition" |
| `MAWindow::activate` | `0x001232f0` | verified | the mesh through the World's renderer (FindMesh), cleared on failure |
| `MAWindow::onRemove` | `0x00123230` | verified | |
| `MAWindow::copyFrom` | `0x001235f0` | deviation | the strings from an MAWindow only (the original reads them whatever src is) |
| `MAWindow::saveProperties`, `loadProperties` | `0x00123660`, `0x00123790` | verified | WindowDefine, MeshName, "" by default |

### MABuildingDestroyed

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MABuildingDestroyed::MABuildingDestroyed`, `create`, destructor | `0x00126fd0`, `0x00127690`, `0x00127050`, `0x00126e40`, `0x00126fc0` | verified | 5000 ms, 500.0, flag 0x4 cleared, not indestructible; +0x190 is not set by the original's constructor (0 here) |
| `typeName`, `classInfo` | `0x00126f00`, `0x00126e30` | verified | "Building (Destroyed)" |
| `update` | `0x001271d0 MABuildingDestroyed::Update` | verified | x87 read: the amplitude min(hp/1500 as int, 0.25)+0.1 stored float; z, y, x offsets drawn in that order and added unrounded; the fade float(dt*0.002) compared unrounded with 1; the distance SqrtClamped(float((dz²+dy²)+dx²)), compared unrounded with 300 (beyond: Update returns); the nearness 300-d clamped [1, 300]; the strength draw clamped on the unrounded draw for < 0 and the stored float for > 0.9; durations ftol(clamp(RandRange(100,500))*fade) and clamp(RandRange(150,1000)); the player loop inside the camera loop as in the original. The cameras (G15) and the profile's vibration (G03) are pending |
| `activate` | `0x00127070` | verified | |
| `onRemove` | `0x00126e70` | verified | +0x1ac (whose slot 4 the original calls) has no writer: always 0, the call is left out |
| `copyFrom` | `0x00126f70` | deviation | the two fields from an MABuildingDestroyed only |
| `handleMessage` | `0x00126f10` | verified | MACorporal's, then a damage message once more: the original applies it twice |
| `saveProperties`, `loadProperties` | `0x00127740`, `0x001278c0` | verified | DamageRate float, DamageDuration uint32 |
| `impactDir`, `setImpactDir` | `0x00126f40`, `0x00126f50` | verified | |

### MASpawner

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MASpawner::MASpawner`, `create`, destructor | `0x00119610`, `0x001197b0`, `0x00119860`, `0x001196e0` | verified | enabled; +0x35 cleared; group flag |
| `isValidParent` | `0x00118db0`, `0x00118dc0` (its tail) | verified | kind of MACorporal, then MoeEntity's (true) |
| `typeName`, `classInfo` | `0x00118f20`, `0x00118da0` | verified | "Spawner" |
| `update` | `0x00119fc0 MASpawner::Update` | verified | x87 read; the unit's skin (MAMech, G05) and the waypoint group's reset (G13) pending; the AI brain's enable (G11) pending; a spawned stand-in (no corporal) skips the corporal parts |
| `activate` | `0x001198e0` (named maybe_MASpawner::Activate) | verified | the spawn-point cursor starts at 0 (the original leaves it unset without a corporal parent) |
| `preActivate` | `0x0011a440` (named maybe_MASpawner::OnRemove) | fixed (name) | slot 11, PreActivate: each child's template spawned, pre-activated and destroyed |
| `copyFrom` | `0x00118f30` | deviation | from an MASpawner only |
| `handleMessage` | `0x001195a0` | verified | 0x66 and 0x6a |
| `saveProperties`, `loadProperties` | `0x00119a10`, `0x0011a580` | verified | |
| `setEnabled` | `0x00119280` | verified | replaces unit G29's stub |
| `placeSpawnedUnit` | `0x001192c0` | verified | x87 read: yaw * 57.295776 + SubObjHeading; the parent's heading + Heading. A spawn point that is not an MAModSubObjectSpawn falls back (the original dereferences null) |
| `openDoors`, `updateDoors` | `0x00119420`, `0x00119480` | verified | speed cap 0 / 1000 |
| `collectSpawnPointsCallback` | `0x00119880` | verified | |
| `setGameCritical`, `setOverrideEnable` (file-local) | `0x00118d60`, `0x00118d80` | verified | flag 0x100 of +0x9c, bit 1 of +0x188 |

### MABuilding

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MABuilding::MABuilding`, `create`, destructor | `0x00117e80`, `0x00118350`, `0x00118400`, `0x00117fe0`, `0x00117fd0`, `0x0018e2c0` | verified | 0.01 hole normal, +0x254 = 1.0, shadow caster 1, flags 0x4004 cleared and 0x10000 set |
| `WindowCutParams` | `0x0018e260` (named maybe_MABuilding::WindowCutParams::Init) | verified | no reader: the six containers' element types are unknown |
| `typeName`, `classInfo` | `0x001171d0`, `0x00117050` | verified | "Building" |
| `update` | `0x00117820` | verified | no MACorporal::Update; one hole a frame cut into the collapse; the lights flicker on real time (GetTickCount: the steady clock) |
| `activate` | `0x00118070` | verified | the "win" lights block depends on 0x388bec, which nothing writes (left out as constant false) |
| `onRemove` | `0x00117a60` | verified | |
| `preActivate` | `0x001174f0 MABuilding::Preload` | verified | |
| `copyFrom` | `0x001171e0` | deviation | from an MABuilding only |
| `handleMessage` | `0x00118b20` | verified | x87 read: ftol(uint damage * 0.6f) |
| `saveProperties`, `loadProperties` | `0x00118590`, `0x00118bc0` | verified | DestroyedBuilding, MinDamThres (+0xdc) |
| `onDamage` | `0x00118710` (named maybe_MASpawner::SpawnUnit once) | verified | x87 read. Corrections to subobj.md 6.2: the forward is the sender's body's; 21 holes at most (the test is > 20); a non-projectile's radius and damage are the impact's +0x04/+0x08 words (invInertia.x, ftol(invInertia.y)); the hole normal is the forward turned by heading+180 and normalized. The interior reveal MA 0x000e22c0 is filed under G15 (pending) |
| `onDestroyed` | `0x00117680` | verified | the collapse's model hidden and made two-sided (render state 0x20/0x200) |
| `cutHole` | `0x00117380` | verified | free memory below 0x1f4000: true |
| `copyTransformTo` | `0x00117440` | verified | |
| `isNearLastHole` | `0x001175d0` | verified | x87 read: float((dz²+dy²)+dx²) < 25, once (the original repeats it per hole) |
| `isNearHoleSmoke` | `0x00117300` | verified | x87 read: (dz²+dx²)+dy² unrounded < 1000 |
| `spawnHoleSmoke` | `0x00118420` | deviation | x87 read: the hit point + 2 * forward (not normalized: the original normalizes a copy it does not use). A fifth smoke is deleted (the original leaks it) |
| `spawnGlassShatter`, `spawnFire`, `spawnConcreteHit` | `0x00117110`, `0x00117150`, `0x00117190` | verified | caps 6, 4, 6 per hit; through MAEnvironment (G18, pending) |
| `ma::rotateY` (core, `core/Vector.h`) | `0x00037d00 Vec3::RotateY` | verified | x87 read in review: SinCos (0x001f5dc0) into s, c; x = s z + c x, z = c z - s x, each stored, y kept. Core-owned: the unit's local copy was replaced by core's at the wave-4 merge |

### The cutter

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `building_cutter::begin`, `end`, `cut` | `0x0018d9a0`, `0x0018d940`, `0x0018e1c0` | verified | 7 passes, at most 6 steps; the LIGHTS node to skip is not reset for a collapse model, as in the original |
| `building_cutter::collectMeshes`, `collect` | `0x0018dfb0`, `0x0018dda0` | verified | "_in" windows (tag 0x65 at +0x154) double the radius, "_out" (0x66) play glass, the rest concrete |
| `BuildingMeshCut::BuildingMeshCut`, destructor | `0x001a3cb0`, `0x001a3de0` | verified | |
| `step`, `runStep` | `0x001a4fb0`, `0x001a4ee0` | verified | |
| `computeLocalCentre`, `classify`, `classifyTriangles` | `0x001a2ee0`, `0x001a43a0`, `0x001a3e90` | verified | x87 read: radius² stored float, the scaled triangles, PointTriangleDistSq compared unrounded |
| `rebuildKept`, `buildFromTriangles` | `0x001a42a0`, `0x001a4120` | verified | |
| `subdivideCut` | `0x001a4450` | fixed | x87 read: 3 * radius capped at 10 (at or above 10 and NaN give 10), a cut triangle below 12 (ordered) emitted and anything else (NaN too) split; the new mesh with the source's material. Review: both comparisons had the wrong NaN polarity |
| `buildMesh`, `writeVertices` | `0x001a3510`, `0x001a2f40` | verified | |
| `addShards` | `0x001a4e90` | verified | |
| `buildShards`, `shardTriangle`, `instanceShard`, `appendShardIndices` | `0x001a4ae0`, `0x001a4a20`, `0x001a4950`, `0x001a4310` | fixed | read in assembly: the pieces' kept triangles plus a shard (the World's shard mesh, its vertices' first two floats taken as (s, t)) on each cut triangle larger than 1.81, less what lies within the radius. Each shard vertex is (v0 + s (v2 - v0)) + t (v1 - v0): 0x001a4a20 passes v1 - v0 third and v2 - v0 fourth and 0x001a2e00 scales its fourth by s (the first port paired s with v1 - v0). The rim's classification (0x001a3e90) puts its cut triangles in +0x60, leaving +0x6c (the first port overwrote +0x6c). The original does not check the shard mesh, the vertex data or the index list for null; OpenMA does |
| `playGlassHit`, `playConcreteHit`, `spawnFires` | `0x001a3310 Building::PlayGlassHit`, `0x001a33b0`, `0x001a3470 BuildingMeshCut::SpawnFires` | verified | every 30th, 60th, 50th new vertex |
| `isLargeTriangle` | `0x001a3030` | fixed | x87 read: the same body as 0x001a8a30 (`halfScaledCrossLength`, with the stores listed there), above 1.81 (ordered) |
| `unpackVertex` | `0x001a2d90` (filed under G42) | verified | only the cutter calls it |
| `vertexDifference` | `0x001a3130` | verified | x87 read: a - b, each part an FSUB stored as a float, from the source's packed layout (OpenMA unpacks first: the same values) |
| `xAxisScale` | `0x001a3200` | fixed | x87 read: (1, 0, 0) through the world matrix's 3x3, SqrtClamped(float((x x + y y) + z z)), stored by the constructor at +0x98. The first port summed z first |
| `building_damage::evalBasis3x4` | `0x001a2e00 BuildingDamage::EvalBasis3x4_SSE` | verified | assembly read: packed SSE, (base + s A) + t B rounded to float per operation; float arithmetic, not X87. Its caller (the shards) is open |
| `Subdivider::area`, `halfScaledCrossLength` | `0x001a8a30` | fixed | x87 read: (b - a).z, all of c - a, (b - a).x * scale.x, (c - a).y and .z times the scale and the three cross parts are stored as floats, the rest stays on the stack; FastLength3 * 0.5f. The first port rounded every scaled difference |
| `Subdivider::split` | `0x001a9570` | fixed | x87 read: an area below minArea (ordered) is emitted, NaN goes on; the scaled distance is stored as a float and a triangle beyond radius² (ordered) is emitted, NaN is shaped. The first port had both NaN polarities reversed. (A debug break below 0.01 when 0x00389810 is set; nothing sets it) |
| `Subdivider::shape` | `0x001a8d70` | fixed | x87 read: edge differences stored as floats; lengths SqrtClamped(float((x x + y y) + z z)); \|m.s\| summed z, y, x; 2 when m s 0.5 < \|m.s\|, 1 when m / s > 3 (ordered). The first port summed the length z first and the dot x first |
| `Subdivider::split4` | `0x001a9270` | fixed | x87 read: loops while the area is not below minArea (NaN loops on, as the original); the distance compared unrounded with radius²; area * 0.25 stored |
| `Subdivider::splitTwoMidpoints` | `0x001a97b0` | verified | x87 read: lerp(middle.b, middle.a, 0.5), lerp(longest.a, longest.b, 0.5); the three splits and their areas in the listing's vertex order for both cases |
| `Subdivider::splitSliver` | `0x001a8fe0` | fixed | x87 read: t1 = \|l.s\| / l² stored and clamped (below 0.25 ordered gives 0.25; at or above 1, and NaN, give 1); t = t1 / (t2 + t1) stored; lerp(other, shared, t). The first port turned a NaN t1 into 0.25 and summed the dot x first |
| `Subdivider::setLists`, `resizeVertices` | `0x001a8d50`, `0x001a43f0` | verified | |
| `midpoint` | `0x001a8b00` | fixed | x87 read: (a + b) * 0.5 per part, the position's and the normal's z sums stored as floats before halving |
| `lerp` | `0x001a8c00` | fixed | x87 read: the position is weighted by 1 - t as the stack keeps it, the rest by its stored float (FST); in the position and normal x adds both products unrounded, y the stored first product and the unrounded second, z both stored. The first port used the float 1 - t for all and rounded no product (test `LerpWeightsThePositionUnrounded`) |
| `TerrainDecalNode` (constructor, destructor, updateTransforms) | `0x001a8850`, `0x001a88d0`, `0x001a88b0`, `0x001a88c0`, `0x001a8900` | verified | the decal's update (G09) pending |
| `TargetRayFilter::accept` | `0x001a8990` | verified | |
| `registerG20` | `0x002355f0`, `0x00235610`, `0x00235630`, `0x00235650`, `0x00235670`, `0x00235790`, `0x002358d0` (StaticInit_Register_*) | verified | the registrations are the registry's; the unit attaches the factories |

## Other units' functions this unit touches

| Function | Owner | Use | While pending |
| --- | --- | --- | --- |
| `0x00011820` CameraManager::Get, MACamera +0xba/+0x9c (`0x001409f0`) | G15 | the collapse's camera shake | no cameras |
| `0x0038637d`, `0x00384b0d` the profiles' vibration | G03 | the collapse's rumble | off |
| `0x000ef5c0` MAMech::PlayerRumbleOn, `0x000f3cd0` +0x9ac, `0x000140b0` MAMech::SetSkin (named basic_string::assign) | G05 | rumble, the spawned mech's skin | on, "", nothing |
| `0x0018a230` MAAIBrain +0x84 | G11 | the spawned unit's AI | nothing |
| `0x00177200` MAWaypointGroup::ResetCursor | G13 | the spawned unit's waypoints | nothing |
| `0x0014a6e0` MAModSubObjectSpawn +0xe0 | G23 | the spawn point's heading | 0 |
| `0x00128ee0` MAProjectile +0x204, +0x218, +0x254 | G09 | holes, the AI's 60% | 0, false |
| `0x00197300` TerrainDecal slot 6 | G09 | the decal node | false |
| `0x000e22c0` (MABuilding::ShowInterior, filed under G15) | G15 | the interior shown by a hole | nothing |
| `0x000d4ee0`, `0x000d6ac0`, +0x208 (`0x000d6e60`) MAEnvironment | G18 | lights, the hole effects | none |

The stubs this unit's functions replaced: unit G29's `MASpawner_SetEnabled`
(0x00119280), units G04's and G07's `MABuildingDestroyed_damageRate`
(0x00126fd0 +0x194).

## Missing

| MA | What | Needs |
| --- | --- | --- |
| integration test | damage a Mission01 building until it collapses, dump the hole records | the renderer and the projectile (G09) in a headless world |

Rows: 81. Verified 64, fixed 12, deviation 5, inferred 0, open 0, openma 0. Missing 1.
