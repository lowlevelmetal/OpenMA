# Parity record: G25 (sub-object modifiers C: tree rustle, terrain hit, position, kill entity, blend, state, scale)

## Scope

Unit G25 of the port plan: seven of the .MTB modifier classes, all
MAModSubObject subclasses (unit G22). Four of them carry the destruction
sequences (subobj.md 10.4): MAModSubObjectKillEntity removes a collapse
model, an effect entity or a wreck (or one branch of it) when its window
opens; MAModSubObjectScale and MAModSubObjectBlend grow, shrink and fade the
pieces; MAModSubObjectState is the passive tag other classes look up (the
aim point, the torso twist, turret nodes, the 'Mech armour locations, the
weapon bays). The other three: MAModSubObjectTerrainHit (footstep dust and
splashes when a node touches the terrain), MAModSubObjectPosition (a random
offset), MAModSubObjectTreeRustle (the wind sway vertex shader).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/subobj/MAModSubObjectTreeRustle.h/.cpp` | 92 / 162 | P | MAModSubObjectTreeRustle (0x108 bytes) |
| `src/game/subobj/MAModSubObjectTerrainHit.h/.cpp` | 110 / 199 | P | MAModSubObjectTerrainHit (0x124 bytes) |
| `src/game/subobj/MAModSubObjectPosition.h/.cpp` | 83 / 122 | P | MAModSubObjectPosition (0x11c bytes) |
| `src/game/subobj/MAModSubObjectKillEntity.h/.cpp` | 85 / 130 | P | MAModSubObjectKillEntity (0xec bytes) and its two editor helpers |
| `src/game/subobj/MAModSubObjectBlend.h/.cpp` | 102 / 173 | P | MAModSubObjectBlend (0x110 bytes) |
| `src/game/subobj/MAModSubObjectState.h/.cpp` | 83 / 87 | P | MAModSubObjectState (0xe4 bytes), WeaponBayBit |
| `src/game/subobj/MAModSubObjectScale.h/.cpp` | 100 / 162 | P | MAModSubObjectScale (0x144 bytes) |
| `src/game/subobj/RegisterG25.cpp`, `G25.regunit` | 30 / 1 | P | the seven classes' factories |
| `src/game/subobj/G25Pending.h/.cpp` | 56 / 62 | O | the stubs of G25's calls into code not ported yet |
| `tests/game/subobj/test_g25_modifiers.cpp`, `test_retail_g25.cpp` | 860 / 315 | O | unit tests; the retail one is gated on `OPENMA_GAME_DATA` |

Original address ranges: 0x158060-0x158181, 0x1582c0-0x158503,
0x158780-0x1593b6, 0x1594c0-0x1595f6, 0x1596a0-0x159a95, 0x159b80-0x15a189,
0x15a320-0x15a4ae, 0x15a7f0-0x15b478, 0x15b4e0-0x15b6be, 0x15b750-0x15bc43,
0x15bdb0-0x15bf6e, 0x15c250-0x15d5b6, 0x15d820-0x15d99e, 0x15dc30-0x15de68,
0x15e0a0-0x15e29e, 0x15e7a0-0x15f708, 0x235e10-0x235ee8 (98 functions; the
editor attribute slots 16-18 of each class, 0x158190, 0x158510, 0x158670,
0x1593c0, 0x159aa0, 0x159600, 0x15a190, 0x15a4b0, 0x15a6a0, 0x15b480,
0x15b6c0, 0x15b710, 0x15bc50, 0x15bf70, 0x15c120, 0x15d5c0, 0x15d9a0,
0x15db40, 0x15de70, 0x15e2a0, 0x15e550, are outside the unit and not
ported, as for every class).

Classes (vtables `primary, +0x20, +0x24, +0xc4`): MAModSubObjectTreeRustle
(0x30acb0, 0x30aca8, 0x30aca0, 0x30ac98), MAModSubObjectTerrainHit
(0x30b0b0, 0x30b0a8, 0x30b0a0, 0x30b098), MAModSubObjectPosition (0x30b178,
0x30b170, 0x30b168, 0x30b160), MAModSubObjectKillEntity (0x30b450,
0x30b448, 0x30b440, 0x30b438), MAModSubObjectBlend (0x30b540, 0x30b538,
0x30b530, 0x30b528), MAModSubObjectState (0x30b820, 0x30b818, 0x30b810,
0x30b808), MAModSubObjectScale (0x30bbf0, 0x30bbe8, 0x30bbe0, 0x30bbd8).
Each class's 30 slots were read from local/re/index/vtables.tsv and
overridden where the class has its own body. Shared bodies are inherited and
cited in the headers: slot 2 0x1647d0 (MAModSubObject::ResolveTemplate),
slot 3 0x120790 (true), slot 4 0x122450 ("MAModSubObject", the type name of
six of the seven classes), slot 10 0x1440e0 (OnRemoveShared), slot 22
0x69c50 (the default help text), +0x24 slot 0 0x15f970 (MAModSubObject's 0x131b00,
then the message's type read and dropped) / 0x120940 (a jump to 0x131b00). The State's slot 9 is 0x143510
(MAModSubObject::ResetShared, the parent's Reset); TerrainHit's slot 10 is
MASubObjRespondEffect's 0x142b20 and its slot 22 0x149680 is shared with
another class.

How it was read: every function with REA, pseudocode for the structure and
the assembly for every function that stores a float, compares one or where
the pseudocode hides an argument or a register: 0x158440, 0x158780,
0x1587f0, 0x1594d0, 0x1596a0, 0x159880, 0x159e80, 0x15a7f0, 0x15b460,
0x15b4f0, 0x15b750, 0x15b790, 0x15c250, 0x15c2b0, 0x15de50, 0x15e850,
0x15f970; the callees of 0x1599d0; bytes for the constants 0x2e83ac (0.0f),
0x2e8dc4 (-1.0f), the key 0x30b3f0 ("Loop") and the bay table 0x34d224
(13 dwords, ported as a 13-entry table). The class ids are the registry's
(slots 233-239).

x87: the unit has no `x87_review` entries; the float stores were read in the
assembly all the same (notes on the rows): Position rounds its x and y draws
to float and keeps the z draw on the x87 stack, sums offset + original
unrounded for x and y but rounds the z sum first; Scale stores the x and y
RandFloat draws as floats and adds the z draw unrounded; Blend adds the
RandFloat draw unrounded and rounds the alpha once (the by-value argument of
SetAlpha); the sign turns are float(sign * -1.0f); TerrainHit compares the
node's height with the terrain's height + TriggerHeight unrounded, ordered
(at or below is a contact, a NaN is not); Blend's Reset compares
AlphaLevelDelta > 0.0f ordered. StepClamp is G22's (verified there).

Frame rate (port plan 4.11): the modifiers run in game frames only (the
Update pass) and change scene nodes (position, scale, render-state alpha,
visibility) and effect nodes; E07 blends the drawn matrices. Blend's alpha
and the tree-rustle shader's constants are not blended between game frames
(the original's values per game frame; nothing feeds back).

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAModSubObjectTreeRustle::MAModSubObjectTreeRustle`, `~`, `create` | `0x00158070`, `0x00158110`, `0x00158420` (scalar deleting), `0x00158360` (listener slot 0), `0x00158370 Create` | verified | frequency 2.5, stiffness 40, sway (4, 0.1, 4), ramp distance 3, brightness 77..128 (the dwords 0x40200000, 0x42200000, 0x40800000, 0x3dcccccd, 0x40400000, 0x429a0000, 0x43000000), no shader, the meshes not bound; the destructor releases the shader (slot 3). Create: the C++ allocator instead of the "Moe\MoeEntity" heap (memory only), as for every Create below |
| `MAModSubObjectTreeRustle::activate` | `0x00158440 MAModSubObjectTreeRustle::Reset` | deviation | assembly read: the parent's; a new TreeRustleShader (0x194c80, from the "GraphRend\VertexShaders" heap; unit G23, pending: none yet), AddRef'd (slot 2). OpenMA: the reference to the shader of an earlier Reset is released (the original overwrites it; memory only, the meshes hold their own) |
| `MAModSubObjectTreeRustle::onRemove` | `0x00158780 MAModSubObjectTreeRustle::OnRemove` | verified | assembly read: with the meshes bound, a bound Object3D's meshes (Object3D::GetMesh 0x54310) get no shader (mesh slot 7) and the flag clears, then MAModSubObject's; a node missing or not an Object3D returns at once, **skipping the parent's** (the listener stays; OpenMA's MAModSubObject destructor detaches it later) |
| `MAModSubObjectTreeRustle::copyFrom` | `0x001582d0` (slot 14) | deviation | the frequency, stiffness, sway, ramp distance and brightness whatever keepIdentity says, then the parent's. OpenMA: taken from a MAModSubObjectTreeRustle only (the original asks IsKindOf, ignores the answer and reads src's fields); the same guard in every CopyFrom below, as in G22 |
| `MAModSubObjectTreeRustle::classInfo`, `targetLabel`, `helpText` | `0x00158060`, `0x001582c0`, `0x00158100` | verified | "Tree Rustle (VS) - Node", "Simulates tree rustling on the sub object" |
| `MAModSubObjectTreeRustle::isActiveNow` | `0x001587f0 MAModSubObjectTreeRustle::Update` (slot 23) | deviation | assembly read: no time window; with a bound node of type 3 (Object3D): the first time each mesh gets the shader (slot 7, +0x1c); then the shader's setters 0x194e90 (the node's world position), 0x194e30 (stiffness), 0x194e50 (frequency), 0x194e70 (sway x, y, z), 0x194ef0 (ramp distance), 0x194ed0 (minimum brightness), 0x194eb0 (maximum brightness), unit G23, pending. OpenMA: GetMesh's reference is released (the original keeps it: memory only); without a shader (G23 pending) the meshes keep theirs |
| `MAModSubObjectTreeRustle::saveProperties`, `loadProperties` | `0x00158910`, `0x00158e30` | verified | RustleFrequency, RustleStiffness, RustleScaleX/Y/Z, RampDistance, MinBrightness, MaxBrightness (float, stored from the x87 return), then the parent's |
| `MAModSubObjectTerrainHit::MAModSubObjectTerrainHit`, `~`, `create` | `0x001597d0`, `0x00159880`, `0x001599b0` (scalar deleting), `0x00159870` (listener slot 0), `0x00159900 Create` | verified | assembly read: no effect, no file, not in contact, TriggerHeight 0, EffectResetTime 300, not RainOnly, the dword vector +0x118 empty (destroyed by the destructor; no reader found); the contact time +0x108 is not set (0 here) |
| `MAModSubObjectTerrainHit::validate` | `0x001599d0` (slot 2) | verified | the parent's (0x170970), then a non-empty file must exist (File::Exists 0x24920, "Effect file '%s' does not exist"): G22's `effectFileExists` |
| `MAModSubObjectTerrainHit::activate` | `0x001594d0 MAModSubObjectTerrainHit::Reset` | deviation | assembly read: the parent's; not in contact; the World's +0x28 read and dropped; without an effect and with a file the World's ResourceCache instantiates it (false when it cannot) and names it after the file; the effect at (0, 0, 0) (slot 12) and a child of the bound node (slot 1; without one the target is read and dropped); in the editor the rain counts as started, otherwise the effect is marked stopped (0x20e500: removal deletes it at once) and a RainOnly one notes whether it rains (0x387d0d, 0x387d10 > 0.15f ordered; unit G18, pending: never); the effect starts (0x20e340) unless it waits for the rain. OpenMA: without an effect nothing is marked stopped (the original marks through the null pointer) |
| `MAModSubObjectTerrainHit::onRemove` | `0x00142b20` (MASubObjRespondEffect's OnRemove, the class's slot 10) | verified | MAModSubObject's first, then an enabled modifier's effect destroyed (slot 4); the World's scene manager read and dropped |
| `MAModSubObjectTerrainHit::preActivate` | `0x00149520 MAModSubObject::PrecacheEffect` | verified | G22's |
| `MAModSubObjectTerrainHit::copyFrom` | `0x00159b80 MAModSubObjectTerrainHit::CopyFrom` | deviation | the file (unless the same object), TriggerHeight, EffectResetTime, RainOnly whatever keepIdentity says; guard as above |
| `MAModSubObjectTerrainHit::classInfo`, `targetLabel`, `helpText` | `0x001593b0`, `0x001594c0`, `0x00149680` | verified | "Terrain Hit Effect - Node", "Plays an effect when the subobject collides with the terrain" |
| `MAModSubObjectTerrainHit::isActiveNow` | `0x001596a0 MAModSubObjectTerrainHit::Update` (slot 23) | deviation | x87: assembly read: no time window; GetNode first; without an effect true; a RainOnly effect not started yet: without rain event 201 and out of contact, else the rain counts as started; threshold = MATerrain::GetHeight(world position) (0xde590, unit G17, pending: 0, which is also its answer without a terrain) + TriggerHeight unrounded (the editor: TriggerHeight alone); y <= threshold (ordered): entering contact event 200 and the time noted (0x364608), staying in contact past contact time + EffectResetTime (unsigned <) event 201; above: event 201, out of contact. OpenMA: without a bound node nothing happens after the rain check (the original reads through the null node) |
| `MAModSubObjectTerrainHit::saveProperties` | `0x00159bf0` | verified | EffectFile (string), TriggerHeight (float), EffectResetTime (uint32), RainOnly (int32), then the parent's |
| `MAModSubObjectTerrainHit::loadProperties` | `0x00159e80 MAModSubObjectTerrainHit::LoadProperties` | verified | assembly read: the same keys, strings up to the first NUL; **TriggerHeight's default is a string value made from the effect file's characters** (0x2bb70, the original's copy slip), read with AsFloat (atoi as a float) when the key is missing; then the parent's |
| `MAModSubObjectPosition::MAModSubObjectPosition`, `~`, `create` | `0x0015a400`, `0x0015a140`, `0x0015a490` (scalar deleting), `0x0015a3f0` (listener slot 0), `0x0015a920 Create` | verified | offset, RandMax, RandMin 0; not Loop; the original position to capture; not played; Delay 0; +0x118 0; the original position itself is not set (0 here) |
| `MAModSubObjectPosition::activate` | `0x0015a170 MAModSubObjectPosition::Reset` | verified | the parent's, then not played |
| `MAModSubObjectPosition::copyFrom` | `0x0015a330` (slot 14) | deviation | offset, original position, RandMin, RandMax, Loop, Played whatever keepIdentity says; guard as above |
| `MAModSubObjectPosition::classInfo`, `targetLabel` | `0x0015a130`, `0x0015a320` | verified | "Position Offset - Node" |
| `MAModSubObjectPosition::isActiveNow` | `0x0015a7f0 MAModSubObjectPosition::Update` (slot 23) | verified | x87: assembly read: no time window; with a bound node: its local position (0x4c200) captured once; when not played or with Loop: played, and RandFloatRange(RandMax, RandMin) (0x1f7110, the game's MT19937; RandMax is the first bound) for x, y, z in that order; x = (offset + original) + float(rx), y likewise, z = float(offset + original) + rz unrounded; SetPosition (slot 12) |
| `MAModSubObjectPosition::saveProperties`, `loadProperties` | `0x0015a9d0`, `0x0015ae60` | verified | Position, OriginalPosition, RandMin, RandMax (vec3), Loop (key 0x30b3f0), Played (int32), Delay (uint32; saved from the schedule's StartTime, loaded into +0x114 and, when non-zero, moved into StartTime with TimingFlags \| 1) |
| `MAModSubObjectKillEntity::MAModSubObjectKillEntity`, `~`, `create` | `0x0015b3f0`, `0x0015b430`, `0x0015b6a0` (scalar deleting), `0x0015b5a0` (listener slot 0), `0x0015b5b0 Create` (the constructor inlined) | verified | Delay 0, not KillBranchOnly; the first-frame flag +0xe8 is not set (Reset sets it) |
| `MAModSubObjectKillEntity::activate` | `0x0015b460 MAModSubObjectKillEntity::Reset` | verified | assembly read: the parent's (false stops), then the first frame ahead; true |
| `MAModSubObjectKillEntity::copyFrom` | `0x0015b560 MAModSubObjectKillEntity::CopyFrom` | deviation | KillBranchOnly whatever keepIdentity says (not the delay); guard as above |
| `MAModSubObjectKillEntity::classInfo`, `targetLabel` | `0x0015b3e0`, `0x0015b4e0` | verified | "Kill - Entity" |
| `MAModSubObjectKillEntity::isActiveNow` | `0x0015b790 MAModSubObjectKillEntity::Update` (slot 23) | deviation | assembly read: inside the time window (0x122590) and with a bound node: the first frame clears the flag (in the editor it shows the whole model through FindRootNode and ShowTreeRecursive); in the editor a KillBranchOnly modifier hides the node; otherwise KillBranchOnly: the parent sub-object (MoeTreeNode +0x08) SetPendingDelete(1), the World's scene manager read and dropped, the node destroyed (slot 4, which disables the modifier through its listener); else the target SetPendingDelete(1). It runs every active frame (SetPendingDelete is idempotent). ShouldRun never culls the class by distance (G22). OpenMA: no parent or no target deletes nothing (the original calls through the null pointer) |
| `MAModSubObjectKillEntity::saveProperties`, `loadProperties` | `0x0015b850`, `0x0015b9d0` | verified | Delay (uint32; saved from StartTime, loaded into +0xe0 and moved into StartTime with TimingFlags \| 1 when non-zero: the shipped trees put their delays in StartTime itself), KillBranchOnly (int32) |
| `MAModSubObjectKillEntity::showTreeRecursive` | `0x0015b4f0 MAModSubObjectKillEntity::ShowTreeRecursive` | verified | assembly read (editor only): SetVisible(show, both) on the node, then each active child (ChildBegin/ChildNext, mode 1) recursively |
| `MAModSubObjectKillEntity::findRootNode` | `0x0015b750 MAModSubObjectKillEntity::FindRootNode` | verified | assembly read (editor only): the node and each ancestor (SceneNodeBase +0x04) hidden (both bits); the topmost returned |
| `MAModSubObjectBlend::MAModSubObjectBlend`, `~`, `create` | `0x0015bb90`, `0x0015bc20`, `0x0015bf50` (scalar deleting), `0x0015be90` (listener slot 0), `0x0015bea0 Create` | verified | MaxAlphaLevel 1, MinAlphaLevel 0, AlphaLevelDelta 0, level 1, sign 1, RandomModifier 0, OrigAlpha 1, GetOrigAlpha on, the flags off, +0x108 and StartDelay 0; +0xec is not set (no reader found) |
| `MAModSubObjectBlend::activate` | `0x0015c250 MAModSubObjectBlend::Reset` | verified | x87: assembly read: the parent's (false stops); a restart pending; sign 1.0; AlphaLevelDelta > 0.0f (ordered): OrigAlpha 0, GetOrigAlpha off, and GetNode with the render state read and dropped |
| `MAModSubObjectBlend::copyFrom` | `0x0015bdc0 MAModSubObjectBlend::CopyFrom` | deviation | only without keepIdentity: the three levels, the level, PingPong, Loop, sign, RandomModifier, UseRandomModifier, GetOrigAlpha, OrigAlpha, Additive; guard as above |
| `MAModSubObjectBlend::classInfo`, `targetLabel` | `0x0015bb80`, `0x0015bdb0` | verified | "AlphaBlend - Node" |
| `MAModSubObjectBlend::isActiveNow` | `0x0015c2b0 MAModSubObjectBlend::Update` (slot 23) | verified | x87: assembly read: inside the time window, with a bound node: a copy of its render state (0x4c290); GetOrigAlpha: OrigAlpha = the state's alpha when its blend ((bits << 27) >> 29 & 7) is 3 or 2, else 1.0; a pending restart sets the level to OrigAlpha; StepClamp(level, AlphaLevelDelta, sign, Min, Max) (0x15e750); at a bound PingPong turns the sign (float(sign * -1.0f), the constant 0x2e8dc4), else Loop restarts at OrigAlpha; mask \| 0x102; bits: Additive (bits & ~0x10) \| 0xc (blend 3), else (bits & ~0x14) \| 8 (blend 2); z write (0x400) off; alpha = level (+ RandFloat(RandomModifier) 0x1f70e0, unrounded, rounded once) through SetAlpha (0x3c330); SetRenderState (slot 15) |
| `MAModSubObjectBlend::saveProperties`, `loadProperties` | `0x0015c430`, `0x0015cc40` | verified | MaxAlphaLevel, MinAlphaLevel, AlphaLevelDelta (float), StartDelay (uint32; saved from StartTime, loaded into +0x10c and moved into StartTime with TimingFlags \| 1 when non-zero), CurAlphaLevel (float), PingPong, Loop (int32), CurSign, RandomModifier (float), UseRandomModifier, GetOrigAlpha (int32), OrigAlpha (float), Additive (int32); the loader reads OrigAlpha before the flags, as the original |
| `MAModSubObjectState::MAModSubObjectState`, `~`, `create` | `0x0015d530` (the constructor), `0x0015d580` (the destructor), `0x0015d980` (scalar deleting), `0x0015d890` (listener slot 0), `0x0015d8a0 Create` (the constructor inlined) | verified | no bits |
| `MAModSubObjectState::typeName`, `targetLabel`, `helpText`, `classInfo` | `0x0015d5b0`, `0x0015d820`, `0x0015d570`, `0x0015d520` | verified | "SubObject State", "State - Node", "Set game specifc values to a sub object" (sic) |
| `MAModSubObjectState::update`, `isActiveNow` | `0x00011b30` (slot 7), `0x00011690` (slot 23) | verified | nothing (no gate, no bind) and true: a passive tag |
| `MAModSubObjectState::copyFrom` | `0x0015d830 MAModSubObjectState::CopyFrom` | deviation | the bits whatever keepIdentity says; guard as above |
| `MAModSubObjectState::saveProperties`, `loadProperties` | `0x0015dc30`, `0x0015dd10` | verified | SubObjState (uint32) |
| `MAModSubObjectState::weaponBayBit` | `0x0015d870 MAModSubObjectState::WeaponBayBit` | verified | the table 0x34d224 for bays 0..12 (0x4..0x200, 0x10000..0x100000), 0 above (unsigned compare); its caller is MAWpnGrp's barrel callback 0x113240 (unit G43) |
| `MAModSubObjectScale::MAModSubObjectScale`, `~`, `create` | `0x0015e1b0`, `0x0015de10`, `0x0015e280` (scalar deleting), `0x0015e1a0` (listener slot 0), `0x0015e7a0 Create` | verified | scale, MaxScale, MinScale and signs (1, 1, 1); ScaleDelta and RandomModifier 0; capture pending; the flags off; Delay 0; the original scale +0x110 and +0x12c are not set (0 here) |
| `MAModSubObjectScale::activate` | `0x0015de50 MAModSubObjectScale::Reset` | verified | assembly read: the parent's (false stops), then a restart pending; true |
| `MAModSubObjectScale::copyFrom` | `0x0015e0b0 MAModSubObjectScale::CopyFrom` | deviation | only without keepIdentity: MinScale, MaxScale, ScaleDelta, PingPong, Loop, the signs, RandomModifier, UseRandomModifier; guard as above |
| `MAModSubObjectScale::classInfo`, `targetLabel`, `helpText` | `0x0015de00`, `0x0015e0a0`, `0x0015de40` | verified | "Scale - Node", "Scales the sub object over time" |
| `MAModSubObjectScale::isActiveNow` | `0x0015e850 MAModSubObjectScale::Update` (slot 23) | verified | x87: assembly read: inside the time window, with a bound node: the node's scale (0x4c240) captured once; a pending restart gives the node (slot 14) and the scale the original; the three StepClamps all run, **each with MinScale.x as its minimum** (the original's; MinScale.y and .z are loaded and saved but never read); all three at a bound: PingPong turns the three signs (float(s * -1.0f)), else Loop restarts at the original; UseRandomModifier: RandFloat per axis (x, y stored as floats, z unrounded) added to the scale and given to the node, else the scale (slot 14) |
| `MAModSubObjectScale::saveProperties`, `loadProperties` | `0x0015ea60`, `0x0015f020` | verified | MinScale, MaxScale, ScaleDelta (vec3), Delay (uint32; saved from StartTime, loaded into +0x128 and moved into StartTime with TimingFlags \| 1 when non-zero), PingPong, Loop (int32), CurSign, RandomModifier (vec3), UseRandomModifier (int32) |
| `registerG25` | `0x00235e10`, `0x00235e30`, `0x00235e50`, `0x00235e70`, `0x00235e90`, `0x00235eb0`, `0x00235ed0` StaticInit_Register_* | verified | the registry holds the classes in their slots (233-239); the unit attaches the factories |
| `pendingG25::*` | | openma | the stubs (below) |

## Calls into other units (pending stubs, `src/game/subobj/G25Pending.cpp`)

| MA | Owner | Called by | Neutral value |
| --- | --- | --- | --- |
| `0x00194c80 TreeRustleShader::Create`, its setters `0x00194e30`, `0x00194e50`, `0x00194e70`, `0x00194e90`, `0x00194eb0`, `0x00194ed0`, `0x00194ef0` | G23 | TreeRustle's Reset and Update | no shader; nothing |
| `0x000de590 MATerrain::GetHeight` | G17 | TerrainHit's Update | 0 (its answer without a terrain) |
| g_precipEnabled, g_precipIntensity (`0x000d4e60`, `0x000d4e30`) | G18 | TerrainHit's Reset and Update | false, 0 |

Called directly: G22's MAModSubObject (GetNode, the window, StepClamp,
PrecacheEffect, the effect-file check, the listener), E15's modifier bases,
G02's World and GameRandom (MT19937 RandFloat, RandFloatRange), G27's
ResourceCache::InstantiateEffect, E12's mgFX::SceneNode (Start,
TriggerEvent, MarkStopped), E08's Object3D::GetMesh and E04's mesh slot 7,
E07's SceneNode (positions, scale, render state, visibility, children,
world position, destruction), E05/E03's MaterialRenderState, the timer,
moe's Variant and PropertyBag.

## Stubs of other units replaced by this unit

G04's and G07's `MAModSubObjectState_flags` (MA_PENDING 0x0015d530, the
state's +0xe0): MACorporal::FindTargetNodeCallback (0xe5960) and MechArmor's
FindLocationStateCallback (0x104c20) and FindStateForHitNodeCallback
(0x104ed0) read `MAModSubObjectState::subObjState` directly, so the aim
point and the 'Mech armour's limbs find their state modifiers.

## Missing

| MA | What | Needs |
| --- | --- | --- |
| the tree-rustle shader | the sway shader and its constants | unit G23 (TreeRustleShader) |
| the terrain under TerrainHit | heights 0: dust and splashes fire at y <= TriggerHeight | unit G17 (MATerrain) |
| `dumpState` (port plan 4.5) | field dumps in offset order | a `core::StateWriter` |

## Tests

`tests/game/subobj/test_g25_modifiers.cpp`: the factories; the constructors'
defaults; the type names, labels and help texts; every class's keys, the
delays moved into StartTime and saved back from it; TerrainHit's
TriggerHeight default taken from the file name ("7fx\dust.cfx" gives 7);
CopyFrom and keepIdentity (Blend and Scale only without it); WeaponBayBit's
table and the state's passive slots; MechArmor's limb share through a state
modifier's bits (the G07 rule that waited for this unit: six hits on a
reference MT19937 stream, each limb hit drawn); KillEntity's window from
Delay and the target's deletion, KillBranchOnly's branch deletion and node
destruction (the listener disables the modifier), the editor helpers;
Position's capture, the three draws against a reference stream (x/y rounded,
z unrounded), once per activation and every frame with Loop; Blend's
original alpha from an alpha-blended node, the steps, the render state's
bits and mask, PingPong at the minimum and Loop at the maximum of a fade in;
Scale's capture and restart, every axis bounded by MinScale.x (y stops at
0.5 where MinScale.y is 3), the turn only when all three are at a bound, the
random amounts; TerrainHit's Reset attaching and stopping the effect, the
contact at and below the threshold, the reset time, RainOnly without rain;
TreeRustle binding its shader to an Object3D's meshes (reference counts
balanced) and OnRemove's early return. `test_retail_g25.cpp` (gated): the
9620 .mtb files of the disc's 53 archives, the records of G25's seven
classes made as their classes with the fields their loaders read (1574
blend, 8463 kill entity, 3 position, 6750 scale, 11209 state, 2836 terrain
hit, 15 tree rustle modifiers, the census of units.json; Mission01: 45, 80,
0, 57, 58, 8, 1); Mission01's corporals with their trees attached, their 181
G25 sub-modifiers (171 state, 8 terrain hit, 2 tree rustle) activated and run
for three game frames without a node and without deleting anything. G22's
tests: the corporal test now runs only G22's own classes (the later units'
classes are sub-modifiers too), and the effect tests use an mgFX node
without a sequencer instead of a plain scene node (the effect calls are
E12's since wave 3; a plain node read past its end).

## Summary

51 rows (covering the 98 functions of the unit): verified 38, fixed 0,
deviation 12, inferred 0, open 0, openma 1; missing 3.
