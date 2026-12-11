# Parity record: G23 (sub-object modifiers A and the modifier vertex shaders)

## Scope

Unit G23 of the port plan: ten sub-object modifiers of the .MTB trees
(Shield, UVAnimate, DecalStamp, MoveFX, CamShake, Spawn, MoeEFX, RotSnap,
LensFilter, Show) on G22's MAModSubObject, and the four vertex shaders of the
modifiers (ShieldShader, UVAnimateShader, ModifierShaderA, the shader of
G24's heat sink and alpha falloff, and TreeRustleShader, G25's tree rustle)
on E03's VertexShaderRef.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/subobj/MAModSubObjectShow.h/.cpp` | 64 / 81 | P | MAModSubObjectShow (0xe4 bytes) |
| `src/game/subobj/MAModSubObjectSpawn.h/.cpp` | 60 / 66 | P | MAModSubObjectSpawn (0xe4 bytes) |
| `src/game/subobj/MAModSubObjectCamShake.h/.cpp` | 105 / 190 | P | MAModSubObjectCamShake (0x100 bytes) |
| `src/game/subobj/MAModSubObjRotSnap.h/.cpp` | 95 / 139 | P | MAModSubObjRotSnap (0x10c bytes) |
| `src/game/subobj/MAModSubObjectMoveFX.h/.cpp` | 99 / 163 | P | MAModSubObjectMoveFX (0x10c bytes, 31 slots) |
| `src/game/subobj/MAModSubObjectMoeEFX.h/.cpp` | 140 / 314 | P | MAModSubObjectMoeEFX (0x134 bytes) |
| `src/game/subobj/MAModSubObjectDecalStamp.h/.cpp` | 150 / 310 | P | MAModSubObjectDecalStamp (0x158 bytes) |
| `src/game/subobj/MAModSubObjectShield.h/.cpp` | 117 / 172 | P | MAModSubObjectShield (0x108 bytes) |
| `src/game/subobj/MAModSubObjectUVAnimate.h/.cpp` | 84 / 129 | P | MAModSubObjectUVAnimate (0xf8 bytes) |
| `src/game/subobj/MAModSubObjectLensFilter.h/.cpp` | 116 / 254 | P | MAModSubObjectLensFilter (0x130 bytes) |
| `src/game/subobj/ModifierShaders.h/.cpp` | 313 / 449 | M | ShieldShader (0x44), UVAnimateShader (0x2c), ModifierShaderA (0x3c), TreeRustleShader (0x80); OpenMA: the scroll offsets' game-frame advance and blending |
| `src/game/subobj/RegisterG23.cpp`, `G23.regunit` | 38 / 1 | P | the ten classes' factories |
| `src/game/subobj/G23Pending.h/.cpp` | 107 / 152 | O | the stubs of G23's calls into code not ported yet |
| `tests/game/subobj/test_subobj_modifiers_g23.cpp`, `test_retail_subobj_g23.cpp` | 411 / 196 | O | unit tests; the retail census test is gated on `OPENMA_GAME_DATA` |

Original address ranges: 0x145a20-0x145cb6, 0x145de0-0x145efd,
0x146100-0x146876, 0x146920-0x146a7d, 0x146bf0-0x147356, 0x147530-0x147675,
0x147880-0x14800e, 0x148290-0x149346, 0x1493b0-0x149519, 0x149570-0x149ab6,
0x149b20-0x149b77, 0x149c10-0x14a616, 0x14a680-0x14a7de, 0x14a870-0x14aac2,
0x14ad00-0x14b0d3, 0x14b4f0-0x14c346, 0x14c3f0-0x14c56e, 0x14c6d0-0x14cc66,
0x14cd40-0x14cd46, 0x14ce20-0x14d9f9, 0x14db10-0x14e4ee, 0x14e560-0x14e70e,
0x14e7f0-0x14eb0d, 0x193e20-0x1946dc, 0x1946f0-0x195105, 0x235bf0-0x235d28
(204 functions; 0x193e20 and 0x193e80 moved here from G03 after wave 3).

Classes: MAModSubObjectShield (vtables 0x3081e8, 0x3081dc at +0x20, 0x3081d4
at +0x24, 0x3081cc at +0xc4), MAModSubObjectUVAnimate (0x308418..),
MAModSubObjectDecalStamp (0x308720..), MAModSubObjectMoveFX (0x308848..),
MAModSubObjectCamShake (0x3089c8..), MAModSubObjectSpawn (0x308a80..),
MAModSubObjectMoeEFX (0x308b80..), MAModSubObjRotSnap (0x308f68..),
MAModSubObjectLensFilter (0x309150..), MAModSubObjectShow (0x309260..);
ShieldShader 0x311d64, UVAnimateShader 0x311d88, ModifierShaderA 0x311da8,
TreeRustleShader 0x311df8. Each vtable was read from
local/re/index/vtables.tsv; the slots are declared on G22's MAModSubObject
(slot 23 `isActiveNow` is each class's Update, slot 9 `activate` its Reset)
and E03's VertexShaderRef. Shared stubs are inherited and cited in the
headers: slot 2 0x1647d0 (the parent's validate), slot 3 0x120790, slot 4
0x122450 ("MAModSubObject": Show, MoveFX, MoeEFX, LensFilter), slot 10
0x1440e0, slot 11 0x1433e0 / 0x11690 (true), slot 22 0x69c50, +0x24 slot 0
0x15f970 / 0x120940 (MoeEntity's HandleMessage, the message's type read).
MoveFX's slot 30 (IsMoving) is introduced by the class.

How it was read: every function with REA (batch_decompile and
procedure_pseudo_code), the assembly for every function that stores a float
or compares one (0x149c50, 0x14c6d0, 0x14c400, 0x149570, 0x149420,
0x14b4f0, 0x14b790, 0x14b600, 0x14bd80, 0x14b060, 0x14af20, 0x147580,
0x147940, 0x1478d0, 0x147540, 0x148b00, 0x146100, 0x145de0, 0x194050,
0x1944d0, 0x194970, 0x194f10, 0x14d820); bytes for the constants 0x3090c8
(0.08726647), 0x2ea128 (pi/180), 0x2e83ac (0), 0x2e8548 (10), 0x2e8dc0 (1),
0x2e8518 (255), 0x308704 (225), 0x2e97f4 (1/255), 0x34fff0 and 0x34ffd0
(the default colours), 0x311dc8 (the rustle shader's series), and the format
strings 0x308e84, 0x308ec0, 0x308f14.

x87: 0x194970 (`ModifierShaderA::apply`, the unit's x87_review entry) was
read in the assembly: the dot product is summed z, y, x, stored as a float
for Math::Pow and compared unrounded; the highlight is pow * scale, stored as
a float into c5; Math::Abs's result is rounded for Pow. Math::Pow's result
depends on FYL2X/F2XM1: ulp-level, render-side. The other float stores were
checked in the assembly too (notes on the rows): RotSnap's easing rounds the
x step twice, the y step once and the z difference first; MoveFX's and
RotSnap's lengths are summed in the listing's order and rounded for
Math::SqrtClamped; DecalStamp's StepToward compares the unrounded sum;
CamShake's three draws are added to z, y, x and rounded once each; MoeEFX's
spawn position adds the rotated offset per axis with the listing's operand
order.

Frame rate (port plan 4.11): the modifiers run in game frames only; what
they move (node positions, rotations, scales, visibility, camera nodes) are
scene nodes, whose drawn matrices E07 blends. The drawn state of the shaders
is OpenMA's concern: the Shield and UVAnimate shaders advance their UV
offsets once per game frame (at the first Apply of a game frame) and draw
them blended by the drawn frame's alpha; the tree-rustle shader takes the
blended game time. At alpha 1 (the Original 30 Hz mode) the values are the
original's.

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAModSubObjectShow::MAModSubObjectShow`, `create`, `~MAModSubObjectShow` | `0x0014e440` ctor, `0x0014e610` Create, `0x0014e6f0` scalar deleting, `0x0014e480` dtor, `0x0014e600` listener slot 0 | verified | Enable and EnableTree on. The C++ allocator instead of the "Moe\MoeEntity" heap (memory only; likewise every Create below) |
| `MAModSubObjectShow::activate` | `0x0014e4b0 MAModSubObjectShow::Reset` | verified | the parent's; the node shown when Enable is off, hidden when on (SetVisible, tree with EnableTree) |
| `MAModSubObjectShow::isActiveNow` | `0x0014e570 MAModSubObjectShow::Update` | verified | inside the window the node takes Enable; true |
| `MAModSubObjectShow::copyFrom` | `0x0014e5b0 MAModSubObjectShow::CopyFrom` | deviation | unless keepIdentity; OpenMA reads src's fields only when it is a Show (the original asks and ignores the answer; likewise every CopyFrom below) |
| `MAModSubObjectShow::classInfo`, `targetLabel` | `0x0014e430 GetClassInfo`, `0x0014e560` | verified | "Show/Hide" |
| `MAModSubObjectShow::save/loadProperties` | `0x0014e7f0`, `0x0014e970` | verified | Enable, EnableTree as int32 (non-zero) |
| `MAModSubObjectSpawn` ctor, `create`, dtor | `0x0014a590` ctor, `0x0014a6e0` Create, `0x0014a7c0` scalar deleting, `0x0014a5e0` dtor, `0x0014a6d0` listener | verified | heading 0 |
| `MAModSubObjectSpawn::typeName`, `targetLabel`, `helpText`, `classInfo` | `0x0014a610`, `0x0014a680`, `0x0014a5d0`, `0x0014a580` | verified | literal slots |
| `MAModSubObjectSpawn::isActiveNow` | slot 23 `0x00011690` | verified | the shared "true": no time window |
| `MAModSubObjectSpawn::copyFrom`, `save/loadProperties` | `0x0014a690`, `0x0014a870`, `0x0014a950` | verified | SubObjHeading (float) unless keepIdentity |
| `MAModSubObjectCamShake` ctor, `create`, dtor | `0x0014a0b0`, `0x0014a1e0`, `0x0014a290` scalar deleting, `0x0014a120` dtor, `0x0014a110` listener | verified | offset 1, not active, both lists empty; the second list (+0xec) has no user |
| `MAModSubObjectCamShake::typeName`, `targetLabel`, `helpText`, `classInfo` | `0x00149b20` (slots 4 and 21), `0x00149b30`, `0x00149ab0` | verified | "Camera Shake" |
| `MAModSubObjectCamShake::activate` | `0x0014a370 MAModSubObjectCamShake::Reset` | verified | the parent's; in the editor the scene's camera nodes are collected |
| `MAModSubObjectCamShake::isActiveNow` | `0x00149c50 MAModSubObjectCamShake::Update` | verified | assembly read: with a node; outside the window the flag cleared (the editor's restore); inside, every enabled camera's node moved by three RandFloatRange(-m, m) of the game RNG (z, y, x; each sum rounded) and, nested in the camera loop, each local player of the list with a port and vibration on gets Rumble::Start(port, 0, 0.5, 100, 500) and (port, 1, 0.8, 100, 1000). The camera manager, the camera's node and the profiles' vibration are pending (G15, G33): no camera is shaken |
| `MAModSubObjectCamShake::copyFrom` | `0x00149b40 MAModSubObjectCamShake::CopyFrom` | verified | the offset whatever keepIdentity says |
| `MAModSubObjectCamShake::restoreNodes`, `addNode`, `collectCameraNodes` | `0x00149c10 RestoreNodes`, `0x0014a1a0 AddNode` (with `0x00149f20` its vector growth and `0x0014a08f` its unwind handler), `0x0014a2b0` | deviation | the editor's camera list: positions kept by value (the original allocates a copy it never frees) |
| `MAModSubObjectCamShake::save/loadProperties` | `0x0014a3b0`, `0x0014a490` | verified | MaxPositionOffset (float) |
| `MAModSubObjRotSnap` ctor, `create`, dtor | `0x0014c4f0`, `0x0014c860`, `0x0014c550` scalar deleting, `0x0014c310` dtor, `0x0014c4e0` listener | verified | SnapTo and rest 0, speed 4, not snapped; current angles not set (0) |
| `MAModSubObjRotSnap::typeName`, `targetLabel`, `classInfo` | `0x0014c340`, `0x0014c3f0`, `0x0014c300` | verified | |
| `MAModSubObjRotSnap::activate` | `0x00151ac0 MAModSubObjRotRecoil::Reset` (unit G24's, the /OPT:ICF body both classes share) | verified | calls unit G24's `MAModSubObjRotRecoil::resetAngles` with RotSnap's fields (+0xec, +0xf8) since the wave-4 merge (the unit had its own copy): the rest and current angles from the node's own transform (GetEuler: radians, then used as degrees, the original's) |
| `MAModSubObjRotSnap::update` | `0x0014c6d0` (slot 7) | verified | assembly read: the parent's tick, then with the gate closed and snapped the easing (x: (float)((float)(d*s)*dt), y: (float)(d*s*dt), z: (float)d*s*dt) and the snap home below 0.08726647 (5 degrees; ordered compare) |
| `MAModSubObjRotSnap::isActiveNow`, `applyRotation` | `0x0014c820`, `0x0014c400` | verified | current = SnapTo; the rotation the Euler angles current * 0.017453292 (each rounded), slot 13 |
| `MAModSubObjRotSnap::copyFrom`, `save/loadProperties` | `0x0014c480`, `0x0014c910`, `0x0014caa0` | verified | SnapTo (vec3), SnapSpeed (float) |
| `MAModSubObjectMoveFX` ctor, `create`, dtor | `0x001495f0`, `0x00149720`, `0x001497d0` scalar deleting, `0x001496a0` dtor, `0x00149690` listener | verified | the list at +0x100 has no user |
| `MAModSubObjectMoveFX::validate` | `0x001497f0` | verified | the parent's, then the effect file must exist (G22's check) |
| `MAModSubObjectMoveFX::activate` | `0x00149420 MAModSubObjectMoveFX::Start` | deviation | assembly read: effect made from the file, placed at 0, attached, started, then marked stopped outside the editor. OpenMA: marking needs an effect (the original calls through a null one) |
| `MAModSubObjectMoveFX::onRemove` | `0x00142b20` (MASubObjRespondEffect::OnRemove's body, unit G22) | verified | the parent's, then an enabled modifier's effect destroyed |
| `MAModSubObjectMoveFX::preActivate` | `0x00149520 MAModSubObject::PrecacheEffect` (G22) | verified | |
| `MAModSubObjectMoveFX::copyFrom`, `classInfo`, `targetLabel`, `helpText` | `0x001498c0`, `0x00149340`, `0x001493b0`, `0x00149680` | verified | "Moving Effect"; the help text is TerrainHit's too (G25) |
| `MAModSubObjectMoveFX::isActiveNow` | `0x001493c0 MAModSubObjectMoveFX::Update` | verified | no time window: a moving node not playing sends 200, else a playing effect gets 201 (so 200/201 alternate while moving) |
| `MAModSubObjectMoveFX::isMoving` | `0x00149570` (slot 30) | verified | assembly read: (dz^2 + dx^2) + dy^2 rounded for SqrtClamped, > 0 ordered; true in the editor |
| `MAModSubObjectMoveFX::save/loadProperties` | `0x00149910`, `0x001499d0` | verified | EffectFile up to its NUL |
| `MAModSubObjectMoeEFX` ctor, `create`, dtor | `0x0014ae50`, `0x0014b6e0`, `0x0014af00` scalar deleting, `0x0014aa50` dtor, `0x0014ae40` listener | verified | scales 1, deltas 0, a spawn pending, capture on |
| `MAModSubObjectMoeEFX::validate` | `0x0014bd80` (named maybe_...ResolveTemplate) | verified | assembly read: with a template library, the template must be there: "%s effect template (%d) is missing" with the label (the UID printed signed, as %d does) |
| `MAModSubObjectMoeEFX::update` | `0x0014ad00 MAModSubObjectMoeEFX::Tick` | verified | the step kept for the editor's tick |
| `MAModSubObjectMoeEFX::activate`, `onRemove` | `0x0014aaa0 Reset`, `0x0014b060 OnRemove` | verified | assembly read: a spawned MARubble with a model gets SetFlag19(0) (G08, pending) and its model's owner cleared; then deleted |
| `MAModSubObjectMoeEFX::preActivate` | `0x0014b600 MAModSubObjectMoeEFX::Preload` | verified | assembly read: the two error texts (0x308e84, 0x308ec0) through World::ReportError, the UIDs printed signed (%d) |
| `MAModSubObjectMoeEFX::copyFrom`, `classInfo`, `targetLabel`, `helpText` | `0x0014ad50`, `0x0014aa40`, `0x0014ad20`, `0x0014aa80` | verified | CopyFrom copies the spawned UID and the current scale too |
| `MAModSubObjectMoeEFX::isActiveNow` | `0x0014b790 MAModSubObjectMoeEFX::Update`, `0x0014aa90` and `0x0014ad30 TickCallback` (the editor's traversal callbacks) | verified | assembly read: StepClamp with MinScale.x as every axis's minimum (subobj.md 10.4, kept); the spawn's body heading = Orientation each frame |
| `MAModSubObjectMoeEFX::spawnEffectEntity` | `0x0014b4f0 SpawnEffectEntity` | verified | assembly read: the offset turned by Vec3::RotateY (core's `ma::rotateY`, called directly since the wave-4 merge), Orientation += heading, position x = p.x + o.x, y = o.y + p.y, z = o.z + p.z, heading = the target's, pitch and roll the arguments (0), flag 0x1000 cleared. The terrain entity (G17) is pending: the spawn stays unattached |
| `MAModSubObjectMoeEFX::placeEffectEntity` | `0x0014af20 PlaceEffectEntity` | verified | the editor's; assembly read |
| `MAModSubObjectMoeEFX::save/loadProperties` | `0x0014b990`, `0x0014be40` | verified | MAEffectID (uint32), Min/Max/ScaleDelta/OffsetDelta (vec3), Orientation (float) |
| `MAModSubObjectDecalStamp` ctor, `create`, dtor | `0x00147d90`, `0x00147f40`, `0x00147ff0` scalar deleting, `0x00147ed0` dtor, `0x00147ec0` listener | deviation | defaults from the listing and 0x34fff0. OpenMA: the destructor releases a material or decal OnRemove did not |
| `MAModSubObjectDecalStamp::typeName`, `targetLabel`, `classInfo` | `0x00147350`, `0x00147530`, `0x00147300` | verified | |
| `MAModSubObjectDecalStamp::activate` | `0x00147580 MAModSubObjectDecalStamp::Reset` | deviation | assembly read: the ray down (0, -1, 0), the renderer's material found and cloned, the rates of r, g, b (`rate`). OpenMA: a material held already is released before the clone replaces it (the original drops the preload's reference) |
| `MAModSubObjectDecalStamp::onRemove`, `preActivate`, `copyFrom` | `0x00147310`, `0x00147880`, `0x00148290` | verified | CopyFrom whatever keepIdentity says |
| `MAModSubObjectDecalStamp::isActiveNow` | `0x00147940 MAModSubObjectDecalStamp::Update` | verified | assembly read (x87 ftol): the stamp ray from max(y + 10, terrain + 1) (the rounded lift compared with the unrounded height), RandFloatRange(0, 360), the material's alpha and the start colour at 255; later frames convert the stepped channels with 225 (0x308704, kept); each animation stops on arrival. The decal manager, the decals (G09) and the terrain height (G17) are pending: nothing is stamped |
| `MAModSubObjectDecalStamp::stepToward`, `rate` | `0x001478d0 StepToward`, `0x00147540` | verified | assembly read: the direction from start to end, the unrounded sum compared; 0 for a zero time, else \|(float)(b - a)\| / t |
| `MAModSubObjectDecalStamp::save/loadProperties` | `0x00148380`, `0x00148b00` | verified | assembly read (x87 ftol): the colours packed inline as ColorF::ToPackedARGB and read back by ColorF::FromPackedRGBA |
| `MAModSubObjectShield` ctor, `create`, dtor | `0x00145b60`, `0x00145e50`, `0x00145bd0` scalar deleting, `0x00145a30` dtor, `0x00145b50` listener | verified | the shader released by the destructor |
| `MAModSubObjectShield::typeName`, `targetLabel`, `helpText`, `classInfo` | `0x00145b30`, `0x00145b40`, `0x00145ab0`, `0x00145a20` | verified | the help text keeps the original's "geometery" |
| `MAModSubObjectShield::activate` | `0x00145bf0 MAModSubObjectShield::Start` | deviation | a new ShieldShader held, a rebind pending; OpenMA releases a shader held already; the answer after the parent's is true (the 1 the original also stores as the rebind flag; assembly read) |
| `MAModSubObjectShield::copyFrom` | `0x00145ac0` | deviation | the shader shared only when both have one (the original reads src's unchecked and drops its own) |
| `MAModSubObjectShield::isActiveNow` | `0x00146100 MAModSubObjectShield::Update` | verified | assembly read: the ripple fades by dt*10 (not below 0), the V speed is compared with the U base (the original's), the target's +0x238 strength (MAEffectShield, G21: pending, 0) |
| `MAModSubObjectShield::onHit`, `setRipple` | `0x00145de0` | verified | assembly read: the hit direction to the shader, speeds 2, the shield's strength less its hit cost (not below 0; G21 pending) |
| `MAModSubObjectShield::save/loadProperties` | `0x001462e0`, `0x00146500` | verified | Uspeed, Vspeed (float), Unlit (uint32 read with AsBool) |
| `MAModSubObjectUVAnimate` ctor, `create`, dtor | `0x00146930`, `0x00146bf0`, `0x00146990` scalar deleting, `0x00146750` dtor, `0x00146920` listener | verified | lit, type 0 |
| `MAModSubObjectUVAnimate::typeName`, `targetLabel`, `helpText`, `classInfo` | `0x00146860`, `0x00146870`, `0x001467d0`, `0x00146740` | verified | |
| `MAModSubObjectUVAnimate::activate`, `copyFrom` | `0x001469b0`, `0x001467e0` | deviation | as the Shield's |
| `MAModSubObjectUVAnimate::isActiveNow` | `0x00146ca0 MAModSubObjectUVAnimate::Update` | verified | binds the shader (G22's 0x145f00), the colour and speeds to it |
| `MAModSubObjectUVAnimate::save/loadProperties` | `0x00146d60`, `0x00147010` | verified | Uspeed, Vspeed, Unlit, ShaderType |
| `MAModSubObjectLensFilter` ctor, `create`, dtor | `0x0014d280`, `0x0014d410`, `0x0014d4c0` scalar deleting, `0x0014d380` dtor, `0x0014d370` listener | verified | the colour (1, 0, 0, 0) from 0x34ffd0 |
| `MAModSubObjectLensFilter::activate`, `onRemove` | `0x0014d9e0` (named maybe_...Start), `0x0014ce20 OnRemove` | verified | the overlays made; removed from their cameras by UID |
| `MAModSubObjectLensFilter::copyFrom`, `classInfo`, `targetLabel`, `helpText` | `0x0014db10`, `0x0014cc60`, `0x0014cd40`, `0x0014d360` | verified | |
| `MAModSubObjectLensFilter::isActiveNow` | `0x0014d820 MAModSubObjectLensFilter::Update` | verified | assembly read: per camera, in its frustum the alpha drops by dt*DeltaAlpha (no bound, EndAlpha unread) and the overlay shows. CameraManager and the cameras (G15) are pending: no overlay |
| `MAModSubObjectLensFilter::createOverlays`, `collectCameraNodes` | `0x0014d590 CreateOverlays` (with `0x0014d0f0` its vector growth, `0x0014d25f` its unwind handler), `0x0014d4e0` | verified | a CameraController per enabled camera, the texture from the renderer |
| `MAModSubObjectLensFilter::save/loadProperties` | `0x0014dbc0`, `0x0014dfc0` | verified | x87 ftol: the colour packed inline |
| `ShieldShader` ctor, dtor, `clone`, `copyFrom` | `0x00193ea0` (named maybe_ShieldShader::Create), `0x00193f50`, `0x00193e20` (moved from G03), `0x00193f70`, `0x00193e30` | verified | the program 0x34dad0 from the user's XBE |
| `ShieldShader::apply` | `0x00194050` | deviation | assembly read: c4 eye, c5 (1.1, 0.15), c16 colour/512 and strength, c18 offsets, c19 the hit, c20 (amplitude, frequency). OpenMA (frame rate): the offsets advance once per game frame (per tick of the timer, so that a game frame's own drawing and the drawn frames after it count as one; the original: on every Apply) and are drawn blended. Even at 30 Hz a shader bound to N drawn meshes of a node (MAModSubObject::BindVertexShaderToMeshes binds one shader to each) scrolled N steps per frame in the original and scrolls one in OpenMA; reproducing it needs a drawn-frame index from the frame driver (advance on every Apply of the first drawn frame of a game frame). The scroll also stops while no scene update runs (paused) |
| `ShieldShader::setColor`, `setRipple`, `setHitDirection` | `0x00194030`, `0x00193e80` (moved from G03), `0x00212e40` (the /OPT:ICF setter, E12's) | verified | |
| `UVAnimateShader` ctor, dtor, `clone`, `copyFrom`, `setColor` | `0x001942a0`, `0x00194360`, `0x00194290`, `0x00194380`, `0x00194450`, `0x001944b0` | verified | type 1 the unfogged program 0x34dd90, else 0x34dce8 |
| `UVAnimateShader::apply` | `0x001944d0` | deviation | assembly read: c4, c5 (s, s, s, 0), c16 (colour/512, 1), c17 (0.5), c18 offsets; the offsets as ShieldShader's |
| `ModifierShaderA` ctor, dtor, `clone`, `copyFrom`, setters | `0x00194750`, `0x00194810`, `0x001946c0`, `0x00194830`, `0x001948f0`, `0x001946f0`, `0x00194710`, `0x00194730`, `0x001946d0` | verified | program 0x34de28; used by G24 |
| `ModifierShaderA::apply` | `0x00194970` (named VertexShaderLight::ComputeFalloff) | verified | x87 review (see Scope): Math::Pow, ulp-level; c5 (c5x, c5y/2, highlight, 0), c16 (colour/512, 0.5), c17 |
| `TreeRustleShader` ctor, dtor, `clone`, `copyFrom` | `0x00194c80 TreeRustleShader::Create`, `0x00194d40`, `0x00194d60`, `0x00194d70`, `0x00194b90` | verified | program 0x34df50; used by G25 |
| `TreeRustleShader::apply` | `0x00194f10` | deviation | assembly read: not the base's Apply; c0-c2 the series (0x311dc8), c4-c7 world^T, c12-c15 view-projection^T, c20 from +0x10 and c25 from +0x44 as they overlap in the original. OpenMA (frame rate): the blended game time |
| `TreeRustleShader` setters | `0x00194e30`, `0x00194e50`, `0x00194e70`, `0x00194e90`, `0x00194eb0`, `0x00194ed0`, `0x00194ef0` | verified | 2^-11 / x, x/255, 1/x as the listing rounds them |
| `registerG23` | `0x00235bf0`-`0x00235d10` StaticInit_Register_* (ten) | verified | the registry's slots 216-225 |

## Missing

| Original | What porting it needs |
| --- | --- |
| The editor's attribute functions (DeclareAttributes, Set/GetAttribute of each class) | editor only; not in the unit's list |

## Pending stubs (G23Pending)

CameraManager::Get, its camera list, FindCameraByUID, MACamera +0xba / +0x9c
(G15); the profiles' vibration bytes 0x38637d / 0x384b0d (G33);
MACorporal::SetFlag19 (G08); MAEffectShield +0x238 / +0x23c (G21); the
terrain entity 0x387d34 and MATerrain::GetHeightXZ (G17); DecalMgr::Get,
StampConforming and the ConformingTerrainDecal slots (G09). (Vec3::RotateY
is core's since the wave-4 merge, called directly.)

## Summary

78 rows: verified 67, fixed 0, deviation 11, inferred 0, open 0, openma 0;
missing 1 row.
All 204 functions of the unit's list are cited at their port.
