# Parity record: G11 (the AI brains and the path database)

## Scope

Unit G11 of the port plan: MAAIBrain, the brain every AI unit owns (the
wake rules, the target score, the accuracy and the fire cadence, the
locomotion modes over the road graph, the computed path and the waypoint
groups, the probe ahead), the six unit brains (mech, person, flyer, turret,
tank, vehicle) with their states' lists, their MoveTo, the mech's weapon
choice and jump jets, the flyer's height keeping and the tank's weapon
choice; MAPathDB, the level's path database that loads the mech map and the
road map into two MAPathGraph; the decals' base class (vtable 0x0031185c,
whose functions lie between the brains).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/ai/MAAIBrain.h/.cpp` | 257 / 1022 | P | MAAIBrain (0x194 bytes, 14 slots) |
| `src/game/ai/MAMechAIBrain.h/.cpp` | 82 / 362 | P | MAMechAIBrain (0x1f0 bytes) |
| `src/game/ai/MAPersonAIBrain.h/.cpp` | 50 / 89 | P | MAPersonAIBrain (0x1b4 bytes) |
| `src/game/ai/MAFlyerAIBrain.h/.cpp` | 65 / 310 | P | MAFlyerAIBrain (0x1c4 bytes, 15 slots) |
| `src/game/ai/MATurretAIBrain.h/.cpp` | 45 / 52 | P | MATurretAIBrain (0x1b4 bytes) |
| `src/game/ai/MATankAIBrain.h/.cpp` | 44 / 124 | P | MATankAIBrain (0x1b0 bytes) |
| `src/game/ai/MAVehicleAIBrain.h/.cpp` | 37 / 70 | P | MAVehicleAIBrain (0x1a8 bytes) |
| `src/game/ai/MAPathDB.h/.cpp` | 105 / 173 | P | MAPathDB (0xb8 bytes, 24 slots) |
| `src/game/ai/MAPathGraph.h/.cpp` | 36 / 11 | P | MAPathGraph (0x3c bytes; the build not ported) |
| `src/game/ai/AIStates.h`, `AIClassIds.h` | 24 / 38 | P | the brains' AddSubState helper, the class ids |
| `src/game/ai/RegisterG11.cpp`, `G11.regunit` | 16 / 1 | P | MAPathDB's factory |
| `tests/game/ai/*` | 743 | O | unit tests and the retail path database test |

Original address ranges: 0x132990-0x1329fc, 0x132a70-0x132b72,
0x132be0-0x132f78, 0x133020-0x1332c5, 0x189220-0x189ec9,
0x189f30-0x18d8c7, 0x18d920-0x18d937, 0x18f000-0x191139,
0x2359f0-0x235a08 (121 functions).

Classes and vtables (read from the executable): MAAIBrain 0x3117a0 (slots
0 0x18a400, 1-4 the machine's, 5 0x189fa0 Attach, 6 0x18bc90 Update, 7
0x18a420 Refresh, 8 0x18a000, 9 0x18b280, 10 0x105c20 (`return 0`), 11
0x18c1b0, 12 0x18a910, 13 0x18a8f0); MAMechAIBrain 0x31175c (0 0x1894c0, 5
0x1894e0, 7 0x190e80, 8 0x189560, 13 0x189cd0); MAPersonAIBrain 0x3117e0 (0
0x18c640, 5 0x18c9f0, 7 0x18c660, 13 0x18c6a0); MAFlyerAIBrain 0x311818 (0
0x18cce0, 5 0x18cd00, 7 0x190e80, 13 0x18d3c0, 14 0x18cdf0); MATurretAIBrain
0x3119b4 (0 0x1907c0, 5 0x1907e0, 7 0x190e80, 10 0x190620, 13 the base's);
MATankAIBrain 0x3119ec (0 0x190b80, 5 0x1908e0, 7 0x190920, 8 0x190c60, 13
0x190ba0); MAVehicleAIBrain 0x311a24 (0 0x190fe0, 5 0x190e40, 7 0x190e80, 13
0x191000); MAPathGraph 0x31198c (0 0x18f030, 1 0x190550, 2 0x21ae50, 3
0x219e70, 4 0x18f7a0, 5 0x18f050, 6 0x1903d0); MAPathDB 0x3060b8 (24 slots),
0x3060b0 (+0x20), 0x3060a8 (+0x24); the decals' base 0x31185c (0
_purecall, 1 0x18d840).

The brains' slot meanings (vtables.md 7.7 completed): 8 the weapon group
choice, 9 the probe ahead, 10 the turret's aim state, 11 the target choice,
12 the drive-clear step (Update calls it while the unit's corporal flags
0x20000 and 0x40000 are both set), 13 MoveTo(point, run, face, speed, jump)
answering arrival (the base's, named ClearMoveRequest before, only clears
the body's turn radius and answers true), flyer 14 the after-move probe.

The steering helper every brain embeds at +0x2c (0x58 bytes, constructor MA
0x0019e450) is unit G12's `AISteering`; the unit held a pointer to it
while G12 was pending, and at the wave-4 merge the brain embeds it as the
original does (`m_steering`). The fields the states read and write, which
the unit kept as unknowns, were named at the merge from units G12's and
G42's readings (see their records), and the person brain gained +0x1b4
(`m_startHeading`, the building attack's heading; the unit's 0x1b4 bytes
were taken as the object's size, so its place is inferred).

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAPathDB::MAPathDB` | `0x00132c10 MAPathDB::MAPathDB` | verified | MoeEntity flag 0x8 set; the static 0x00388e10 (written, never read) |
| `MAPathDB::create` | `0x00132de0 MAPathDB::Create` | verified | |
| `MAPathDB::~MAPathDB` | `0x00132e90` (scalar deleting), `0x00132cc0` (unnamed) | deviation | the names freed; OpenMA owns the graphs (the original leaks them without a removal) and forgets the database as the current one (the original leaves 0x00387ae8 dangling until the level unload clears it) |
| `MAPathDB::validate` | `0x00132eb0 maybe_MAPathDB::PostLoad` | verified | MAEntity's, then at most one MAPathDB in the root's tree ("Only one MAPathDB can exist in the database") |
| `MAPathDB::isValidParent` | `0x00132d40 MAPathDB::IsValidParent` | verified | refused while this entity's library (+0x68) counts one; then MoeEntity's (0x00070d30) |
| `MAPathDB::typeName` | `0x00132a70` (unnamed) | verified | "Pathfinding Data" |
| `MAPathDB::activate` | `0x00132a80 maybe_MAPathDB::Activate` | deviation | MAEntity's, two new graphs, each named map loaded (slot 2), a failed load fails the activation, then current (0x00387ae8). OpenMA reads the file through the World's file manager and hands the bytes to E17's `loadBytes` (the original's Load reads through IniFile::Load 0x001ff510, which E17 leaves pending); same load from the read on |
| `MAPathDB::onRemove` | `0x001329a0 maybe_MAPathDB::Deactivate` | verified | slot 10: MoeEntity's no-op, each graph cleared (0x0021a720) and deleted |
| `MAPathDB::graph` | `0x00132be0 MAPathDB::GetGraph` | verified | 0 the mech map, 1 the road map, null otherwise |
| `MAPathDB::classInfo` | `0x00132990 MAPathDB::GetClassInfo` | verified | |
| `MAPathDB::saveProperties` / `loadProperties` | `0x00133020`, `0x00133150` | verified | "Mech Map", "Road Map"; the load keeps the characters up to the first NUL; then MAEntity's |
| `registerG11` | `0x002359f0 StaticInit_Register_MAPathDB` | verified | the registration is the registry's (slot 200, class id 0x00388e0c); the factory attached here |
| `MAPathGraph::MAPathGraph` / `~MAPathGraph` | `0x0018f000`, `0x0018f030`, `0x0018f020` | verified | MoePathGraph's |
| `MAAIBrain::MAAIBrain` | `0x0018a230 MAAIBrain::MAAIBrain` | verified | every member as the constructor sets it (awake, interval 0.2, schedule mode 2, node type 3, route started); +0xd8, +0xdc and +0x158 are not set by the original (0 here) |
| `MAAIBrain::~MAAIBrain` | `0x0018a400` (scalar deleting), `0x00189f30` | verified | |
| `MAAIBrain::attach` | `0x00189fa0 MAAIBrain::Attach` | verified | IsKindOf(MAMover) asked and ignored; the body; the helper bound (0x0019eb20); the unit's first MAAIGroup child |
| `MAAIBrain::update` | `0x0018bc90 MAAIBrain::Update` | verified | the AI stopwatch (0x003893a0) started, left running on the early returns as in the original; a body not steering to an angle or a non-turret with entity flag 0x20000 does nothing; no hit points switch the brain off; corporal flags 0x20000+0x40000 run slot 12; a changed group behaviour is taken up; the throttle (MAGameState::ShouldUpdateAI), Refresh, IsAwake into +0x84, then the machine or a kinematic body. OpenMA: no unit or body does nothing |
| `MAAIBrain::refresh` / `refreshTarget` | `0x0018a420 maybe_MAAIBrain::Refresh`, `0x00190e80` (its copy, the mech, flyer, turret and vehicle brains' slot 7) | verified | the path database, ChooseTarget (slot 11), the game time in ms, the target's UID |
| `MAAIBrain::selectWeaponGroup` | `0x0018a000` (unnamed) | verified | the loadout's first group selected when it has groups; the selected group |
| `MAAIBrain::findWaypoint` | `0x0018a040 MAAIBrain::FindWaypoint` | fixed | the group searched under the AI group's active event (+0x98) when there is one, else under the unit (the pseudocode hides the receiver; read in assembly). ai.md swaps the class ids: 0x00389224 is MAWaypointGroup |
| `MAAIBrain::isFastWeapon` | `0x0018a130` (unnamed) | verified | the barrel's refire (+0x140, unsigned) under 500 ms |
| `MAAIBrain::chargeState` | `0x0018a150 maybe_MAAIBrain::GetWeaponChargeState` | verified | 0 starting, 1 charging (the charge below the threshold +0xf0, or +0xc8 * 0.8f above +0xcc), 2 ready, 3 no charge weapon |
| `MAAIBrain::startRoadPath` / `startRoadNode` | `0x0018a460`, `0x0018a570` (named PathToRoadNode50/100) | verified | the road map's nearest node of the wanted type within 50 / 100, the helper's mode 2 / 0 |
| `MAAIBrain::startWaypointRoute` | `0x0018a500 maybe_MAAIBrain::StartWaypointRoute` | verified | |
| `MAAIBrain::stopIfFlyer` | `0x0018a610 maybe_MAAIBrain::StopIfFlyer` | verified | exactly MAFlyer |
| `MAAIBrain::halt` | `0x0018a660 maybe_MAAIBrain::HaltFlyer` | verified | the throttle 0 for any unit, the free velocity cleared for a flyer |
| `MAAIBrain::advancePath` | `0x0018a6d0 MAAIBrain::AdvancePath` | verified | the next node along the velocity, not back to the previous (0x00114160, unit G43's PickNeighbour) |
| `MAAIBrain::moveTo` | `0x0018a8f0 maybe_MAAIBrain::ClearMoveRequest` | verified | slot 13 (renamed MoveTo): the body's turn radius 0, true |
| `MAAIBrain::driveClear` | `0x0018a910` (unnamed) | verified | slot 12: a ground unit at full throttle, a flyer with a speed cap rises at 10; the probe without the moving test |
| `MAAIBrain::computeAimPoint` | `0x0018a9a0 MAAIBrain::ComputeAimPoint` | verified | x87: the squared distance from the unrounded z difference times its stored float plus the stored y and x squares, compared unrounded with the override radius squared; the timeout sum and the accuracy at 53 bits, the accuracy stored and clamped to 100; the AI stream (0x005254c8) draws RandFloatRange(-4, 0), then RandRange(0, 100) before the hit test (`_ftol2` of the accuracy); the miss angles atan2(7, d) and atan2(Max Miss Radius, d) stored, the far one compared unrounded; the air miss turns (0, 0, RandFloatRange(7, radius)) by (RandFloatRange(-20, 20) + the target's heading) * 0.017453292f. Vec3::RotateY (0x00037d00) ported into engine's VectorOps. ulp-level (FPATAN, FSINCOS) |
| `MAAIBrain::notifyAttacker` | `0x0018ac50 MAAIBrain::NotifyAttacker` | verified | the damaged flag; a new game time shifts the attackers; on a multiplayer map the radii double while the engagement radius is below 1000 |
| `MAAIBrain::onProjectileHit` | `0x0018acf0 MAAIBrain::OnProjectileHit` | verified | within one game time only a stronger hit counts (and a weaker one skips the radii too); an unguided shot counts when it flew toward the unit |
| `MAAIBrain::isAwake` | `0x0018ae20 MAAIBrain::IsAwake` | fixed | the 60 test is against the game state's +0x9f0..+0x9f8, the point of the last loud impact (unit G09's projectiles write it, 0x0012ab70), not the player's position as ai.md 2.3 says; differences unrounded, the squares against 3600 |
| `MAAIBrain::resolveAttackEntity` | `0x0018af20 maybe_MAAIBrain::ResolveAttackEntity` | verified | the kept target, the behaviour's entity, or the set member nearest after a random +-150 (one draw per corporal member); an unresolved set is forgotten. OpenMA: a unit outside a library resolves nothing |
| `MAAIBrain::allowFire` | `0x0018b100 MAAIBrain::AllowFire` | verified | x87; inside the window (or unordered) only a fast weapon during its burst |
| `MAAIBrain::probeAhead` | `0x0018b280 maybe_MAAIBrain::ProbeAhead` | verified | the time to the next update plus the frame (the frame when negative); the speeds' choice with the original's sign rules; nothing at or under 0.005; the half length + 5; the moving test (1 degree, 0.0002); the hit stops the body (kinematic, no turn radius) and is the blocker |
| `MAAIBrain::startPathNodes` | `0x0018b4e0` (unnamed) | verified | |
| `MAAIBrain::fireAtTarget` | `0x0018b610 MAAIBrain::FireAtTarget` | verified | the lead 1 or (in a quarter) the roll * 0.01; a jamming target aimed at by its point; the charge state, the stopwatch stopped, the aim point, FireClass; a shot counted and timed |
| `MAAIBrain::fireDirect` | `0x0018b7f0` (unnamed) | verified | FireAtTarget for a direct group (+0xb8), else the shot at the point without the accuracy |
| `MAAIBrain::scriptedAttackTarget` | `0x0018b990 MAAIBrain::GetScriptedAttackTarget` | verified | Player Priority 1: the scripted target once the timeout has passed since the last hit; 2: while the current target lies outside the Engagement Radius (r² <= the offset's square) |
| `MAAIBrain::setMoveMode` | `0x0018bab0 maybe_MAAIBrain::SetMoveMode` | verified | a running waypoint route is kept against modes 4 and 1; a failed start halts (mode 7) |
| `MAAIBrain::applyLocomotion` | `0x0018bba0 maybe_MAAIBrain::ApplyLocomotion` | verified | its cases lie in four chunks (0x18a0d0, 0x18a100, 0x18a770, 0x18b550), read in assembly |
| `MAAIBrain::onGroupChanged` | `0x0018bc20 maybe_MAAIBrain::OnGroupChanged` | verified | the original clears the group's flag before testing the group (OpenMA tests first; Update only calls it with a group) |
| `MAAIBrain::gatherTargets` | `0x0018c0d0 MAAIBrain::GatherTargets` | verified | nation 5 takes the tracked movers (with a node, not destroyed mechs); the others ask the world |
| `MAAIBrain::gatherTargetsWorld` | `0x0018bf60 maybe_MAAIBrain::GatherTargetsWorld` | verified | the world's spatial database (unit G28's accessor) within the larger radius; movers of another nation (not 0) |
| (std::vector push_back) | `0x0018bf20 maybe_MAAIBrain::TargetList_PushBack` | verified | replaced by `std::vector` |
| `MAAIBrain::chooseTarget` | `0x0018c1b0 MAAIBrain::ChooseTarget` | verified | the score of ai.md 2.3 read in assembly: the target re-resolved per candidate, the attacker rules, the range from the selected group's barrel (+0xf8) against Vector3::Length; the tie draw from the AI stream only on equal scores; the flag 0x00389398 it tests is written only by MAGameState's constructor (set), so that test never fails |
| `MAMechAIBrain::MAMechAIBrain` | `0x00189220 MAMechAIBrain::MAMechAIBrain` | verified | the tactic 6; the states keyed MAPatrol, MADefend, MAFollow, 0 |
| `MAMechAIBrain::~MAMechAIBrain` | `0x001894c0`, `0x001891b0` | verified | 0x001891b0 is filed with unit G21 by the plan; it only runs MAAIBrain's destructor |
| `MAMechAIBrain::attach` | `0x001894e0 maybe_MAMechAIBrain::Attach` | verified | |
| `MAMechAIBrain::selectWeaponGroup` | `0x00189560 maybe_MAMechAIBrain::VSlot8` | deviation | the holds (Min Weapon Change Time, 100 / rate for a charge weapon, +0xc8 for a heat weapon, the burst), the places by class, the draw; OpenMA ignores a class outside 0-3 (the original writes past its four places) |
| `MAMechAIBrain::moveTo` | `0x00189cd0 maybe_MAMechAIBrain::VSlot13` | verified | ftol: the walk percentage truncated against the target speed's percent of the cap (unordered sets the run flag, as C0 does) |
| `MAMechAIBrain::startJumpJet` | `0x001898c0 MAMechAIBrain::StartJumpJet` | verified | the third argument unused |
| `MAMechAIBrain::stopJumpJet` | `0x001899f0` (unnamed) | verified | |
| `MAMechAIBrain::updateJumpJet` | `0x00189a60 MAMechAIBrain::UpdateJumpJet` | verified | x87: the turned vector's dot with the jet stored as the forward part; the 90-degree turn's components unrounded in the side part; ulp-level (FSINCOS) |
| `MAMechAIBrain::canJumpOver` | `0x00189b80 MAMechAIBrain::CanJumpOver` | verified | FastLength3 of the stored differences; the height and the flight unrounded |
| `MAMechAIBrain::setTorsoTurnRate` | `0x00189c70 maybe_MAMechAIBrain::SetTorsoTurnRate` | verified | |
| `MAPersonAIBrain::MAPersonAIBrain` / `~` | `0x0018c4e0`, `0x0018c640`, `0x0018c4d0` | verified | walking and flee (key 0) |
| `MAPersonAIBrain::attach` | `0x0018c9f0 MAPersonAIBrain::Attach` | verified | |
| `MAPersonAIBrain::refresh` | `0x0018c660` (unnamed) | verified | |
| `MAPersonAIBrain::moveTo` | `0x0018c6a0` (unnamed) | verified | the jump byte of the steering parameters is left unset by the original (false here) |
| `MAPersonAIBrain::addSoldierStates` | `0x0018c770 MAPersonAIBrain::AddSoldierStates` | verified | the building attack when the person's corporal flag 0x20000 is set |
| `MAFlyerAIBrain::MAFlyerAIBrain` / `~` | `0x0018ca70`, `0x0018cce0`, `0x0018ca60` | verified | height 15, throttle mode 3, climbing |
| `MAFlyerAIBrain::attach` | `0x0018cd00` (unnamed) | verified | the dropship's landing state (MoeAIState's allocator) |
| `MAFlyerAIBrain::afterMove` | `0x0018cdf0` (unnamed) | verified | slot 14 |
| `MAFlyerAIBrain::moveTo` | `0x0018d3c0` (unnamed) | verified | read in assembly; the steered-around obstacle is the helper's +0x54 (brain +0x80); the probe's hit point and distance from MAWpnGrp::SelectTarget's record; the flyer kinds' bytes +0x3ac, +0x3cc, +0x3cd, +0x445, +0x447 named by their use (inferred); the steering parameters' jump byte is left unset by the original (false here) |
| `MAFlyerAIBrain::setHeight` | `0x0018ce00` (unnamed) | verified | the target's ground height (body +0x70), the 25 and 10 minimums, the clear line at 100 and at half the drop when more than 15 |
| `MAFlyerAIBrain::climbHelicopter` / `climbDropship` / `climbPlane` | `0x0018d010`, `0x0018d130`, `0x0018d270` | verified | the tables 0x0034dab8-0x0034dacc (10, 0.5 each); the distance stored before the half. Renamed at the wave-4 merge: the unit had them as ClimbPlane/ClimbDropship/ClimbHelicopter, from bytes it took for IsPlane (+0x3ac) and IsHelicopter (+0x3cd); MAFlyer's properties (unit G10, MA 0x00112b60) load IsHelicopter into +0x3ac and IsPlane into +0x3cd |
| `MATurretAIBrain::MATurretAIBrain` / `~` | `0x00190650`, `0x001907c0`, `0x00190610` | verified | patrol and attack (key 0) |
| `MATurretAIBrain::attach` | `0x001907e0` (unnamed) | verified | schedule mode 1; the spotlight's states |
| `MATurretAIBrain::aimState` | `0x00190620` (unnamed) | verified | slot 10 |
| `MATankAIBrain::MATankAIBrain` / `~` | `0x00190940`, `0x00190b80`, `0x001908d0` | verified | |
| `MATankAIBrain::attach` | `0x001908e0` (unnamed) | verified | |
| `MATankAIBrain::refresh` | `0x00190920` (unnamed) | verified | |
| `MATankAIBrain::selectWeaponGroup` | `0x00190c60` (unnamed) | verified | the barrels' priority (+0x114) within range, else the longest range |
| `MATankAIBrain::moveTo` | `0x00190ba0` (unnamed) | verified | the steering parameters' jump byte is left unset by the original (false here) |
| `MAVehicleAIBrain::MAVehicleAIBrain` / `~` | `0x00190e90`, `0x00190fe0`, `0x00190e30` | verified | driving (0), follow (MAFollow) |
| `MAVehicleAIBrain::attach` | `0x00190e40` (unnamed) | verified | |
| `MAVehicleAIBrain::moveTo` | `0x00191000` (unnamed) | verified | ftol; 30 or 60, a third beyond 45 or 90 degrees (0x002fb20c, 0x00311a5c, 0x002eea64) |
| `ma::rotateY` (core) | `0x00037d00 Vec3::RotateY` | verified | foundation-owned (core); the unit's copy in engine/render/VectorOps gave way to core's `ma::rotateY` at the wave-4 merge (units G15 and G43 had added it to core) |

## Already ported elsewhere

| MA | Where |
| --- | --- |
| `0x0018d830` (ICF `return 0.0f`) | the controllers' getters, `src/game/player/PlayerController.h` |
| `0x0018d8c0` (SceneObserver's destructor body) | `src/engine/scene/Subject.h` |
| `0x0018d840`, `0x0018d860`, `0x0018d870`, `0x0018d890`, `0x0018d8b0` (the decals' base, vtable 0x0031185c) | unit G09's `Decal` (`src/game/fx/Decal.h`); unit G11 ported them too and its copy was dropped at the wave-4 merge |

## Not ported

| MA | Why |
| --- | --- |
| `0x0018d920` (unnamed) | STLport's placement copy of an 8-byte element (its callers are units G23 and G20's vectors): `std::vector` |
| `0x00190550` (MAPathGraph slot 1), `0x0018f7a0` (slot 4), `0x0018f050` (slot 5), `0x001903d0` (slot 6), `0x0018f160`, `0x0018f1a0`, `0x0018f560`, `0x0018f59b`, `0x0018f760`, `0x0018f9d0`, `0x0018fb30`, `0x0018fec0`, `0x0018ff90`, `0x00190130`, `0x00190180` | the tools' path graph build (a grid at the terrain height, the roads' nodes, links within 30, debug boxes named "PathNode" in the scene, pruning by line of sight and passability). Unreachable in retail: MoePathGraph::Reset (0x0021ab00) is called only by 0x00190550, MAPathGraph's vtable is referenced only by its constructor and destructor, no code calls a path graph's slot 1, and MAPathDB loads the graphs from the .map files. E17's `reset()` keeps no arguments (the original's slot takes five) |

## Calls into other units

The unit's stubs (`G11Pending.cpp`) were replaced at the wave-4 merge by
the calls and members they stood for (the neutral answers below are those
the stubs gave):

| Target | Unit | Used by | Neutral answer |
| --- | --- | --- | --- |
| MAMech +0x4bc, +0x50c, +0x520, +0x524, +0x568, +0x588, +0x35c, +0x7c8; `0x000eeef0`, `0x000f09f0`, `0x000f1110`, `0x000ef110`, `0x000eecd0` | G05 | the mech brain, GatherTargets | 0 / nothing |
| MAPerson +0x3f0; MAFlyer +0x3ac, +0x3cc, +0x3cd, +0x445, +0x447; MATurret +0x888 | G10 | the person, flyer, turret brains | false |
| MAWeaponLoadout +0x98, `0x000c5120`, `0x000c51d0`, `0x000c5200`, `0x000c5150`, `0x000c6440`, `0x000c5f40`, `0x000c65a0` FireClass; `0x0010a330` | G08 | the weapon choices, FireAtTarget | 0 / null / false |
| `0x00113630` (the barrel), `0x00113770`, MAWpnGrp +0xa8, +0xb8, +0xb9, MABarrel fields, `0x00114070`, `0x00114120`, `0x00114160`, `0x00114310`, `0x00114c40`, `0x00114f90`, `0x00114b40`, `0x00115300` | G43 | throughout | 0 / null / false |
| the steering helper (`0x0019e450`, `0x0019e440`, `0x0019eb20`, `0x0019e3c0`, `0x0019fbf0`, +0x38, +0x3c, +0x54); the 26 states' constructors | G12, G42 | the brains; the states are left out while pending | null (attach: true) |
| MAAIGroup +0x98, +0x9c, +0xa0; MAAttack +0x98, +0x9c, +0xa0, +0xa4; MAWaypointGroup +0xa0, +0xa4, `0x00177110`; MAWaypoint +0xb0, slot 24, +0xd8, +0xdc, +0xe0 | G13 | groups, scripted attacks, waypoints | null / 0 / false |
| MAProjectile +0x1e4, +0x218, +0x228 | G09 | OnProjectileHit | 0 |
| `0x000de970 MATerrain::GetHeightXZ` | G17 | the flyer | 0 |

## Stubs of other units replaced by this unit

| Stub | Unit | Now |
| --- | --- | --- |
| `MAPathDB_instance`, `MAPathDB_getGraph` | G04 | `MAPathDB::current()`, `MAPathDB::graph` in MACorporal::UpdatePathBlockers |
| `MAAIBrain_setEnabled`, `MAAIBrain_notifyAttacker`, `MAAIBrain_mode` | G07 | the brain's +0x84, `notifyAttacker`, +0x100 |
| `MAAIBrain_Radius` | G02 | the brain's +0x188 in MAGameState::IsNearActiveCamera |
| `AIBrain_IsAlerted` | G30 | the brain's +0x84 in the music controller |
| `MAAIBrain_AiEnabled`, `MAAIBrain_SetAiEnabled` | G29 | the brain's +0x84 in MAActionAI |
| `ShadowDecal_SetVisible`, `ShadowDecal_Draw` | G30 | unit G09's `Decal::setVisible`, `draw` (the blob shadow's decal is unit G09's) |

## Missing

| What | Needs |
| --- | --- |
| The integration test "Mission01 enemy mechs patrol for 600 frames" | MAMech (G05, which embeds the brain), the states (G12), the steering helper (G12), the waypoints (G13) |

## Tests

`tests/game/ai/test_ai_brains.cpp`: MAPathDB's constructor, properties,
factory, the one-per-library rules, the activation and the removal (and
a failed load); the brain's constructor and Attach; IsAwake's rules
(awake, may-not-wake, damage consumed, the 1 s hit, the loud impact, the
target at 60); NotifyAttacker's shifts and the multiplayer radii; the
aim point (the override radius, a sure hit replayed against a copy of
the AI stream, the misses' turned offsets within their angles, the air
misses' distances, the shot counter's timeout); AllowFire's window and
burst replayed against the stream; ChooseTarget on a scripted scene (the
last attacker over the current target over a plain corporal, the
filters, the single candidate, no state, no nation); SetMoveMode's starts
and halts; Update's asleep body and the dead unit; the mech's jump jets;
the turret's aim state and schedule mode; the vehicle's throttle; the
flyer's climbs and SetHeight; the person's and the tank's Attach; the
decals' base; Vec3::RotateY. `test_retail_path_db.cpp`: every mission's
MAPathDB (at most one per level) activates from its level's archive with
the node counts fmt reads from the same .map files (Mission01: 1354 mech
map nodes, 2453 road map nodes).

## Summary

80 rows (covering 100 functions: 103 of the unit, of which 97 ported here,
the target list's push_back replaced by `std::vector` and the decals' base's
five functions ported by unit G09, then Vec3::RotateY and the mech brain's
destructor body filed with G21): verified 75, fixed 2, deviation 3, inferred
0, open 0, openma 0; already ported elsewhere 7 (unit G11's copy of the
decals' base was dropped at the wave-4 merge in favour of unit G09's); not
ported 16 (the build's 15, the STLport helper); missing 1.
