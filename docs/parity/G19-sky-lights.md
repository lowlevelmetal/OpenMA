# Parity record: G19 (the sky, the clouds, the precipitation and the placed lights)

## Scope

Unit G19 of the port plan: the sky's scene node (SkyNode, an Object3D that
holds the sky model outside the scene graph, follows the active camera with
it and draws it first, with its own fog and without Z test or Z write), the
two sky entities that make one (MASky, a plain entity used by Mission02 and
three multiplayer maps; MASky2, a corporal used by the other levels), the
clouds that drift with the level's wind near player 0's vehicle (MACloud),
the weather's particle-effect entity (MAPrecipitation) and the lights a level
places as entities (MAPointLight, MASpotLight, MADirectionalLight).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/world/sky/SkyNode.h/.cpp` | 167 / 282 | M | SkyNode (0x1e0 bytes, 49 slots), the shared sky rotation 0x003894a0; OpenMA: `setModelNode` (tests) |
| `src/game/world/sky/MASky.h/.cpp` | 135 / 240 | P | MASky (0x100 bytes, 24 slots) |
| `src/game/world/sky/MASky2.h/.cpp` | 133 / 192 | M | MASky2 (0x1d4 bytes, 42 slots); OpenMA: `skyNode()` |
| `src/game/world/sky/MACloud.h/.cpp` | 100 / 160 | M | MACloud (0x1a8 bytes, 42 slots); OpenMA: `setWind`, `setLayer` (tests) |
| `src/game/world/sky/MAPrecipitation.h/.cpp` | 50 / 52 | P | MAPrecipitation (0x188 bytes, 42 slots) |
| `src/game/world/sky/PlacedLights.h/.cpp` | 205 / 322 | P | MAPointLight, MASpotLight (0xb4 bytes, 26 slots), MADirectionalLight (0x110 bytes, 24 slots) |
| `src/game/world/sky/RegisterG19.cpp`, `G19.regunit` | 29 / 1 | P | the seven classes' factories |
| `src/game/world/sky/G19Pending.h/.cpp` | 30 / 22 | O | the stubs of G19's calls into code not ported yet |
| `tests/game/world/sky/*` | 1416 | O | unit tests; `test_retail_sky.cpp` is gated on `OPENMA_GAME_DATA` (and its drawing on a graphics backend) |

Original address ranges: 0x11ab80-0x11abc6, 0x11adb0-0x11b33b,
0x11b6e0-0x11c763, 0x11c7e0-0x11ca40, 0x11cb20-0x11d0e9, 0x126bd0-0x126ca5,
0x126cc0-0x126cc5, 0x126d00-0x126e2e, 0x12db00-0x12db06, 0x12db20-0x12db72,
0x12dd80-0x12dfc8, 0x12e200-0x12e71a, 0x12e950-0x12fa84, 0x131a30-0x131ae8,
0x131b00-0x131bae, 0x131c40-0x132205, 0x1322a0-0x13238e, 0x132440-0x132981,
0x1332d0-0x133403, 0x133500-0x13364e, 0x133960-0x133f31, 0x18e340-0x18ece6
and the static initialisers 0x235690-0x235a28 (119 functions, 4 of them
ported elsewhere).

Classes: MASky2 (vtables 0x302da0, 0x302d88 at +0x98, 0x302d90 at +0x24,
0x302d98 at +0x20), MACloud (0x303060, 0x303044, 0x30304c, 0x303054),
MAPrecipitation (0x304530, 0x304514, 0x30451c, 0x304524), MASky (0x305950,
0x305940, 0x305948), MAPointLight (0x305f10, 0x305efc, 0x305f04),
MASpotLight (0x305ff0, 0x305fdc, 0x305fe4), MADirectionalLight (0x306168,
0x306158, 0x306160), SkyNode (0x3118b8, render item 0x31188c at +0x160,
Subject 0x3118a8 at +0x14). Each class's slots were read from its vtable
(SkyNode's with REA `read_bytes`, the entities' from
local/re/index/vtables.tsv); slots whose body is a jump to, a copy of or a
forward to what the class inherits are inherited and cited in the headers.
The editor slots 16-18 are not ported.

Assembly was read (REA `procedure_assembly`) for every function that stores
a float or converts one: 0x0018e790 (UpdateTransform), 0x0018e560,
0x0018e670, 0x0018e3c0, 0x0011cb20 (MACloud::Update), 0x0011c990,
0x0011af90, 0x0011b030, 0x0012ddf0, 0x0012e200, 0x0012e290, 0x0012e2f0,
0x0012ea50, 0x0012f1c0, 0x0012e600 and 0x001333c0; the constants with
`read_bytes` (0.006283186 at 0x0031197c, 500/700/950 at 0x00303170-0x00303178,
255 at 0x002e8518, 1/255 at 0x002e97f4, the fog colour default at
0x0034ffe0, the type name at 0x0030593c). The four functions the plan tags
`ftol` (0x0012e200, 0x0012e2f0, 0x0012ea50, 0x0012f1c0) truncate through
`ftol32`, as ColorF::ToPackedARGB (G34) does.

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `SkyNode::SkyNode` | `0x0018ebd0 SkyNode::SkyNode` | verified | Object3D's with the renderer; motion speed 1, fog off, colour 0x50 in all four bytes, 200 to 500, wind (1, 0, 0) at 0.001 (0x3a83126f), step 0, no model; the name "Sky Node" assigned without its hash; SetCollidable(0, both); flags bit 8 cleared, bit 9 (outside the render queue) set; the scene kept at +0x1d0. The scale, offset and base scale are not set by the constructor (zero here) |
| `SkyNode::~SkyNode` | `0x0018e540 SkyNode::ScalarDeletingDtor`, `0x0018e340 SkyNode::~SkyNode`, the thunks `0x0018e520` (Subject) and `0x0018e530` (render item) | verified | the model's tree destroyed (slot 4), then Object3D's |
| `SkyNode::setPosition`, `setRotation` | slots 12, 13 `0x00011b30` | verified | no-ops: MACorporal's model sync cannot move the sky |
| `SkyNode::testFrustum`, `cullTest` | slots 19, 20 `0x00213580` | verified | always inside (2) |
| `SkyNode::find`, `findByHash`, `findAll` | `0x0018e4c0`, `0x0018e4e0`, `0x0018e500` (unnamed) | verified | jumps to the model's slots 21-23; none without a model |
| `SkyNode::updateTransforms` | `0x0018e790 SkyNode::UpdateTransform` | verified | assembly read: x87 stores at each `FSTP`: the camera position plus the offset and the effective scale stored as floats; the horizontal move's length from `float(dz*dz + dx*dx)`; the axis across a direction is (0,1,0) x d with its literal `* 0.0f` products, the first component negated from 53 bits; the 3D distance `float((z*z + y*y) + x*x)`; the angles `float(distance * speed * 2pi/1000)` and `float(FILD(dtMs) * wind * 2pi/1000)`; each rotation multiplies the shared matrix on the right (`Matrix4::operator*=`); the copy's rows normalised and columns scaled; the model's rotation, position, unit scale and update; the position stored at +0x30 without MarkDirty. The camera's own rotation is fetched and not used. OpenMA: without a renderer or camera (tests) nothing happens. Answers world.md 12 question 3 (M = M x R) |
| `SkyNode::render` | `0x0018e560 SkyNode::RenderWithSkyFog` | verified | assembly read: invisible (bit 0): false; no model: true; the fog switch saved, the sky's fog (or none) set, Z write (render mode 2) and Z test (2) off, DrawSubtree, both on again, the switch restored and, when the sky had fog, the saved colour, start and end. OpenMA: no renderer, true |
| `SkyNode::drawSubtree` | `0x0018e3c0 SkyNode::DrawSubtree` | verified | the render item (interface 1) drawn, then each active child's subtree; no culling, no visibility test |
| `SkyNode::setSkyScale`, `setOffset`, `setMotionSpeed`, `setWind`, `setFrameDtMs` | `0x0018e430`, `0x0018e450`, `0x0018e470`, `0x0018e480`, `0x0018e4b0` | verified | the fields; true |
| `SkyNode::setModel` (with `adoptModel`) | `0x0018e670 SkyNode::SetModel` | deviation | assembly read: the old tree destroyed; a non-empty path (read to its first NUL) instantiated by the World's ResourceCache (+0x58); the model's scale kept as the base scale, its render state with shading 1 (mask bit 0, bits 1:0 = 1). OpenMA: no resource cache, no model |
| `SkyNode::setModelNode` | none | openma | tests: SetModel with a tree the caller made |
| `SkyNode::setFog` | `0x0018e740 SkyNode::SetFog` | verified | the switch, the colour's four bytes in memory order (B, G, R, A), start and end |
| `SkyNode::unlitState` | the inline code of `0x0018e670` and `0x0011af90` | verified | MaterialRenderState constructed (MA 0x0003d530), then overwritten by the node's, mask bit 0 set, bits (bits & ~2) &#124; 1 |
| `SkyNode::skyRotation` | the function-local static `0x003894a0` (guard `0x003894e0`) | verified | identity on first use, shared by every sky node, never reset (OpenMA's tests reset it) |
| frame rate (PLAN 4.11) | none | openma | no code of its own. The scene's update calls UpdateTransform every game frame (the node is a root child) before SceneMgr::Update ends the frame, so the model's nodes keep their previous world matrices and drawn frames blend the sky with the camera it follows. MACamera::OnViewBegin (`0x00140530`, G15, the only caller of `0x0012dd90` and `0x0011ade0`) is drawing in OpenMA: called in a drawn frame with the renderer's camera for that frame, it puts the model exactly on the drawn camera, drawn as placed (SceneNode::drawWorld does not blend a matrix recomputed after the frame ended). The roll and the wind spin then advance per drawn frame, as the original advances them per view: dormant, every shipped sky has motion and wind speed 0 |
| `MASky::MASky` | `0x0012e3c0 MASky::MASky` | verified | no node, empty model path, scale 1, offset 0, fog colour (1, 0.5, 0.5, 0.5) from 0x0034ffe0 (alpha first), off, 200 to 500, motion 1, wind (1, 0, 0) at 0.001; flags 0xa8 set; +0x80 = 1; +0xc0-+0xcf never written |
| `MASky::create` | `0x0012e530 MASky::Create` | verified | 0x100 bytes from "Moe\MoeEntity" in the original |
| `MASky::~MASky` | `0x0012e5e0` (scalar deleting), `0x0012e4c0 MASky::~MASky` | verified | the string, then MAEntity's; the node is not destroyed here |
| `MASky::validate` | `0x0012e600 MASky::Validate` | deviation | assembly read: MAEntity's; the parent must be the library's root ("MASky parent must be the root node"), at most one of the class in the library ("Only one MASky can exist in the database"); each message replaces the error. OpenMA: no library, no root and a count of 0 |
| `MASky::typeName` | `0x0012dd80` | verified | "Sky" (0x0030593c) |
| `MASky::update` | `0x0012db60 MASky::Update` | verified | the step to the node only (a tail jump: not even MAEntity's update) |
| `MASky::activate` | `0x0012ddf0 MASky::Activate` | deviation | assembly read: MAEntity's; a node made (scene, renderer) when there is none and added to the scene (static); SetModel; when both worked the colour packed (ToPackedARGB, bytes in memory order), scale, offset, fog, the wind direction normalised in place, motion speed, wind; the AND of every step. OpenMA: no scene (tests): the add fails |
| `MASky::onRemove` | `0x0012db20 MASky::Deactivate` | verified | MAEntity's no-op (MA 0x00070d20), the node's tree destroyed and forgotten |
| `MASky::copyFrom` | `0x0012e950 MASky::CopyFrom` | deviation | every setting (keepIdentity not read), then MAEntity's. OpenMA: copied only from an MASky (the original ignores its IsKindOf answer) |
| `MASky::classInfo` | `0x0012db00 MASky::GetClassInfo` | verified | |
| `MASky::handleMessage` | receiver slot 0 `0x00011b30` | verified | no-op |
| `MASky::saveProperties` | `0x0012ea50 MASky::SaveProperties` | verified | assembly read: TerrainSky, TerrainSkyScale, TerrainSkyOffset, FogColorRed/Green/Blue as uint8 `ftol(c * 255)` of +0xd4, +0xd8, +0xdc, FogOn (int32), FogStart, FogEnd, MotionSpeed, WindDirection, WindSpeed; true, MAEntity's keys not saved |
| `MASky::loadProperties` | `0x0012f1c0 MASky::LoadProperties` | verified | assembly read: the same keys; the colour bytes default to `ftol(c * 255)` and become `float(FILD(byte) * 1/255)` (0x3b808081), the alpha kept, so a load without them turns 0.5 into 127/255; AsFloat results stored as floats; true, MAEntity's keys not read |
| `MASky::updateSkyTransform` | `0x0012dd90` (unnamed) | deviation | the node's slot 29 with false; MACamera::OnViewBegin (G15) calls it. OpenMA: no node, nothing |
| `MASky::getFog` | `0x0012dda0 MASky::GetFog` | verified | switch, four colour floats, start, end |
| `MASky::fogColorPacked` | `0x0012e200 MASky::GetFogColorPacked` | verified | assembly read: ToPackedARGB inline (255 from 0x002e8518, `_ftol` truncation), the bytes in memory order |
| `MASky::setFogColorPacked` | `0x0012e290 MASky::SetFogColorPacked` | deviation | assembly read: the colour from ColorF::FromPackedRGBA, the node's fog with the value's own bytes. OpenMA: the node's call needs a node (the original calls it unchecked) |
| `MASky::setFog` | `0x0012e2f0 MASky::SetFog` | deviation | assembly read: the arguments (switch, four floats, start, end) stored, the colour packed inline, the node's fog. OpenMA: as above |
| `MASky2::MASky2` | `0x0011ae10 MASky2::MASky2` | verified | MACorporal's; offset (0, -50, 0), +0x194 (1, 1, 1), scale (500, 400, 500), no wind, fog B, G, R 0x50 and A 0, off, 200 to 500, +0x1c8 = 1 (no reader found), wind speed 0, motion 1; indestructible, flag 0x8; MoeEntity's SetCollidable(false) called directly and the node's bits (no node yet), flag 0x8000 cleared and the node's shadow, flags 0x400 and 0x4000 cleared; terrain follow off with a body (none yet) |
| `MASky2::create` | `0x0011b6e0 MASky2::Create` | verified | 0x1d4 bytes |
| `MASky2::~MASky2` | `0x0011af70` (scalar deleting), `0x0011ab90`, the observer thunk `0x0011ae00` | verified | MACorporal's |
| `MASky2::validate` | `0x0011be80 MASky2::Validate` | deviation | MACorporal's, then at most one in the library ("Only one MASky2 can exist in the database"). OpenMA: no library, a count of 0 |
| `MASky2::typeName` | `0x0011abc0` | verified | "Sky Object" |
| `MASky2::update` | `0x0011adb0 MASky2::Update` | deviation | the step to the sky node, then MAEntity's update (slot 21: true). OpenMA: the step only when the scene node is still the sky node (MACorporal may replace it with its disabled marker; the original writes +0x1cc of whatever node it has) |
| `MASky2::activate` | `0x0011af90 MASky2::Activate` | verified | assembly read: MACorporal's; with a node its scale into +0x194 and its render state unlit |
| `MASky2::copyFrom` | `0x0011b250 MASky2::CopyFrom` | deviation | every sky setting (keepIdentity not read), then MACorporal::CopyFromTemplate. OpenMA: only from an MASky2 |
| `MASky2::classInfo` | `0x0011ab80 MASky2::GetClassInfo` | verified | |
| `MASky2::syncModelToBody` | slot 21 `0x00071750` | verified | true: the sky is not synced to a body |
| `MASky2::loadModel` | `0x0011b030 MASky2::CreateSkyNode` (slot 37) | deviation | assembly read: no path: true; a node already: false; a SkyNode added to the scene (static), SetModel (on failure the node's tree destroyed, false), scale, offset, fog (the bytes at +0x1b8), the wind direction normalised in place, motion, wind; the observer attached, owner, model node, flag 0x1000 set and 0x2000 cleared, the respond states' flag (CountRespond, E15), InitLights (G04); the AND of the steps. OpenMA: no scene, the add fails |
| `MASky2::saveProperties` | `0x0011b790 MASky2::SaveProperties` | verified | SkyTerrainSkyScale, SkyTerrainSkyOffset, SkyFogColorRed (+0x1ba), Green (+0x1b9), Blue (+0x1b8) as uint8, SkyFogOn (int32), SkyFogStart, SkyFogEnd, SkyMotionSpeed, SkyWindDirection, SkyWindSpeed; then MACorporal's |
| `MASky2::loadProperties` | `0x0011bf50 MASky2::LoadProperties` | verified | the same keys with the current values as defaults, then MACorporal's |
| `MASky2::updateSkyTransform` | `0x0011ade0` (unnamed) | deviation | the node's slot 29 with false (MACamera::OnViewBegin). OpenMA: no node, nothing |
| `MASky2::skyNode` | none | openma | the sky node while it is the scene node |
| `MACloud::MACloud` | `0x0011c870 MACloud::MACloud` | verified | MACorporal's; MaxY 50, MinY 45, +0x190 = 1, no wind, +0x1a4 = 500 (no reader found); flag 0x400 cleared; indestructible; not collidable; flags 0x8000, 0x4000 and 0x1000 cleared |
| `MACloud::create` | `0x0011cd20 MACloud::Create` | verified | 0x1a8 bytes |
| `MACloud::~MACloud` | `0x0011c970` (scalar deleting), `0x0011c740`, the observer thunk `0x0011c860` | verified | MACorporal's |
| `MACloud::typeName` | `0x0011c800` | verified | "Cloud" |
| `MACloud::update` | `0x0011cb20 MACloud::Update` | deviation | assembly read: flag 0x1000 cleared; player 0 (PlayerUid(0)), its vehicle (GetVehicleUID) through FindByUID; the offset to the vehicle stored per component as floats, else the raw +0xa0 of the entity the player's +0xac names (its camera, not made relative), else zero; `SqrtClamped(float((z*z + y*y) + x*x))`; not below 700 (or NaN): return before the model sync; not below 500: x and z less dir * 950; else x += (speed * dir.x) * dt and y += float(speed * dir.y) * dt from 53 bits, z += float(float(speed * dir.z) * dt), dt the frame time (the double 0x00364600) stored as a float; SetPosition; slot 21 (the model sync, not MACorporal's Update). OpenMA: no library or player, a zero offset (the original reads through a null player); the camera's position is MACamera's (G15, pending) |
| `MACloud::activate` | `0x0011c990 MACloud::Activate` | verified | assembly read: MACorporal's; y = float(GameRandom::Get().RandFloatRange(min, max)); SetPosition; each child of the library's root that is kind of MAEnvironment gives its wind (G18, pending), the last one winning. world.md 5 had "the sibling MAEnvironment" |
| `MACloud::copyFrom` | `0x0011c810 MACloud::CopyFrom` | deviation | the layer unless keepIdentity, then MACorporal's. OpenMA: only from an MACloud |
| `MACloud::classInfo` | `0x0011c730 MACloud::GetClassInfo` | verified | |
| (inherited) | receiver slot 0 `0x0011c7e0` (MACloud's and MAPrecipitation's) | verified | MACorporal::OnMessage, then a parent read that is dropped: MACorporal's handleMessage |
| `MACloud::saveProperties`, `loadProperties` | `0x0011cdd0 MACloud::SaveProperties`, `0x0011cf50 MACloud::LoadProperties` | verified | CloudLayerMinY, CloudLayerMaxY (floats), then MACorporal's |
| `MAPrecipitation::MAPrecipitation` | `0x00126be0` (the constructor, inlined in Create) | verified | MACorporal's |
| `MAPrecipitation::create` | `0x00126d30 MAPrecipitation::Create` | verified | 0x188 bytes |
| `MAPrecipitation::~MAPrecipitation` | `0x00126e10` (scalar deleting), `0x00126c10`, the observer thunk `0x00126d20` | verified | MACorporal's |
| `MAPrecipitation::typeName` | `0x00126d00` | verified | "Precipitation" |
| `MAPrecipitation::activate` | `0x00126c40 MAPrecipitation::Activate` | verified | MACorporal's; flag 0x400 cleared, indestructible, SetCollidable(false) (slot 5), flags 0x8000 and 0x4000 cleared and the node's shadow, flag 0x1000 set |
| `MAPrecipitation::classInfo` | `0x00126bd0 MAPrecipitation::GetClassInfo` | verified | |
| (inherited) | slot 7 `0x00126d10` | verified | a jump to MACorporal::Update (ArtTestEntity's slot too) |
| `MAPointLight::MAPointLight`, `MASpotLight::MASpotLight` | `0x00131b30`, `0x00132310` | verified | MADummyObj's; flag 0x8; radius 20, on, no node, colour B 0x96, G 0xaa, R 0xaf, A 0xff |
| `MAPointLight::create`, `MASpotLight::create` | `0x00131cc0`, `0x001324c0` | verified | 0xb4 bytes |
| `~MAPointLight`, `~MASpotLight` | `0x00131b90`, `0x00131a40`, `0x00132370`, `0x001321a0` | verified | MADummyObj's |
| `typeName` | `0x00131b20`, `0x00132300` | verified | "Point Light", "Spot Light" |
| `MAPointLight::activate` | `0x00131a60` (unnamed) | deviation | MAEntity's (0x00122280); SceneMgr::CreatePointLight; colour (slot 50), switch (48), radius (PointLightNode::SetRange 0x000571b0), position (12); AddToScene(dynamic); owner. OpenMA: no scene or no node, true without a node |
| `MASpotLight::activate` | `0x001321c0` (unnamed) | verified | MAEntity's alone: a spot light never makes its node |
| `MAPointLight::onRemove`, `MASpotLight::onRemove` | `0x001321d0` (unnamed, both vtables) | verified | MADummyObj's no-op (0x00124670), the node's tree destroyed |
| `MAPointLight::syncModelToBody`, `MASpotLight::syncModelToBody` | `0x001322a0` (unnamed, slot 21 of both) | verified | with a node: radius, colour, switch, position; true |
| `MAPointLight::copyFrom`, `MASpotLight::copyFrom` | `0x00131c40`, `0x00132440` (unnamed) | deviation | switch, colour, radius (keepIdentity not read), then MADummyObj's. OpenMA: only from the same class |
| `classInfo` | `0x00131a30`, `0x00132190` | verified | |
| `MAPointLight::saveProperties`, `loadProperties`; `MASpotLight::saveProperties`, `loadProperties` | `0x00131d70`, `0x00131f60`, `0x00132570`, `0x00132760` | verified | LightOn (uint32, `!= 0`), LightColor (Variant::MakeColour / AsColour, G34), LightRadius; then MADummyObj's |
| `MADirectionalLight::MADirectionalLight` | `0x00133560` | verified | MAEntity's; Transform::SetPosDir (the twin 0x001f56e0) with direction (1, -1, 1) and up (0, 1, 0); flag 0x8; on, no node, the colour as above |
| `MADirectionalLight::create`, `~MADirectionalLight` | `0x00133a00`, `0x00133630`, `0x001332e0` | verified | 0x110 bytes; MAEntity's destructor |
| `MADirectionalLight::isValidParent` | `0x001333c0` (unnamed) | verified | assembly read: none: false; an MATerrain or an MAGroup: MAEntity's (0x00070d30, true); else false |
| `MADirectionalLight::typeName` | `0x00133550` | verified | "Directional Light" |
| `MADirectionalLight::activate` | `0x00133300` (unnamed) | deviation | MAEntity's; SceneMgr::CreateDirectionalLight; rotation (slot 13) from the direction, colour, switch; AddToScene(dynamic); owner. OpenMA: as the point light |
| `MADirectionalLight::onRemove` | `0x00133380` (unnamed) | verified | MAEntity's no-op, the node's tree destroyed |
| `MADirectionalLight::copyFrom` | `0x00133960` (unnamed) | deviation | switch, colour, the direction (the Transform copy: the matrix only when the source's is current; it is rebuilt on use either way), then MAEntity's. OpenMA: only from an MADirectionalLight |
| `MADirectionalLight::classInfo` | `0x001332d0` | verified | |
| `MADirectionalLight::syncModelToBody` | `0x00133500` (unnamed) | verified | with a node: rotation, colour, switch; true |
| `MADirectionalLight::saveProperties`, `loadProperties` | `0x00133ab0`, `0x00133cc0` | verified | LightOn, LightColor, LightDirection (GetPosDir's direction; loaded with the default (1, -1, 1), not the current one, and set with up (0, 1, 0) by SetPosDir 0x001f55a0); then MAEntity's |
| `registerG19` | `0x00235690`, `0x002356b0`, `0x002358b0`, `0x00235930`, `0x002359b0`, `0x002359d0`, `0x00235a10` StaticInit_Register_* | verified | the factories; the registrations are the registry's slots 173, 174, 190, 194, 198, 199, 201 |
| `dumpState` (port plan 4.5) | field dumps in offset order | open | deferred by the plan; members are in offset order with offset comments |

Ported elsewhere and only cited here: `0x00126ca0` (MACorporal::OnRemove,
slot 10 of MASky2, MACloud and MAPrecipitation; G04's
`src/game/entity/MACorporal.cpp`), `0x00126cc0` (MACorporal::LoadProperties,
MAPrecipitation's property slot 1; G04), `0x00131b00` (MoeEntity's
HandleMessage, the lights' receiver slot 0; E15's
`src/engine/moe/MoeEntity.cpp`), `0x00131b10` (MAEntity's Update, the point
and spot lights' slot 7; G04's `src/game/entity/MAEntity.cpp`).

## Missing

None: every function of the unit is ported or ported elsewhere.

## Not ported

| MA | Reason |
| --- | --- |
| slots 16-18 of the seven entity classes | the editor's DeclareAttributes, SetAttribute, GetAttribute |
| SkyNode slot 48 `0x00011690` | an /OPT:ICF "return true" past Object3D's slots; no caller found |

## Calls into units not landed

The stubs of `G19Pending.h` (one per target, `MA_PENDING` with the target's
address):

| MA | Owner | Called by | Neutral value |
| --- | --- | --- | --- |
| `0x000d4eb0 MAEnvironment::GetWind` | G18 | MACloud::Activate | the cloud's wind unchanged (still: the clouds do not drift) |
| MACamera +0xa0 (`0x001409f0` MACamera::MACamera) | G15 | MACloud::Update without a vehicle | the origin |

Direct calls: G04 (MAEntity, MADummyObj, MACorporal: Activate, LoadModel's
helpers InitLights, the positions, the property keys), G03 (the player list,
MAPlayer's vehicle and camera UIDs), G02 (the World's renderer, scene and
resource cache; GameRandom), G27 (ResourceCache::InstantiateNode), G34
(ColorF, the colour Variants), E07/E08/E10 (SceneMgr's AddToScene and light
nodes, Object3D, the light nodes' setters), E03 (the renderer's fog, Z
modes, active camera), E15 (the library, CountRespond), core (Transform,
Mat44, Vector3::Normalize, SqrtClamped, MTRandom, ftol). No other unit had a
stub for a G19 function.

## Name corrections

| MA | Was | Is |
| --- | --- | --- |
| `0x0011ade0` | FUN_0011ade0 | MASky2::UpdateSkyTransform (MACamera::OnViewBegin's call) |
| `0x0012dd90` | FUN_0012dd90 | MASky::UpdateSkyTransform |
| `0x0012db20` | MASky::Deactivate | MASky::OnRemove (slot 10) |
| `0x0018e4c0`, `0x0018e4e0`, `0x0018e500` | FUN_* | SkyNode::Find, SkyNode::FindByHash, SkyNode::FindAll |
| `0x0011abc0`, `0x0011c800`, `0x00126d00`, `0x0012dd80`, `0x00131b20`, `0x00132300`, `0x00133550` | FUN_* | the classes' GetTypeName (slot 4) |
| `0x0011ab90`, `0x0011c740`, `0x00126c10`, `0x00131a40`, `0x001321a0`, `0x001332e0` | FUN_* | the destructors of MASky2, MACloud, MAPrecipitation, MAPointLight, MASpotLight, MADirectionalLight |
| `0x0011af70`, `0x0011c970`, `0x00126e10`, `0x0012e5e0`, `0x00131b90`, `0x00132370`, `0x00133630` | FUN_* | their scalar deleting destructors |
| `0x00126be0` | FUN_00126be0 | MAPrecipitation::MAPrecipitation |
| `0x0011c7e0` | FUN_0011c7e0 | MACloud::HandleMessage (also MAPrecipitation's) |
| `0x00131a60`, `0x001321c0`, `0x00133300` | FUN_* | MAPointLight::Activate, MASpotLight::Activate, MADirectionalLight::Activate |
| `0x001321d0`, `0x00133380` | FUN_* | MAPointLight::OnRemove (MASpotLight's too), MADirectionalLight::OnRemove |
| `0x001322a0`, `0x00133500` | FUN_* | MAPointLight::SyncLight (slot 21, MASpotLight's too), MADirectionalLight::SyncLight |
| `0x00131c40`, `0x00132440`, `0x00133960` | FUN_* | the three lights' CopyFrom |
| `0x001333c0` | FUN_001333c0 | MADirectionalLight::IsValidParent |

Corrections to local/re/maps/world.md: section 5 says CloudLayerMaxY is
never in the data, but all 42 shipped clouds (Mission03, Mission09 and the
templates) have it; MACloud::Activate asks the library root's children for
the wind, not the cloud's siblings; MACloud::Update ends with slot 21
(SyncModelToBody), not the corporal's Update. Section 4.1: MASky2's
constructor scale is (500, 400, 500), its fog alpha 0. Section 12 question 3:
the sky rotation is M = M x R.

## Tests

`tests/game/world/sky/test_sky.cpp`: SkyNode's constructor and no-op slots;
its setters; SetModel (an empty path, a path without a scene manager, a
model's base scale and unlit state, Find through the model, a replaced
model); UpdateTransform with a synthetic model and the headless renderer's
camera (the model at camera plus offset with the scale times the base
scale), the roll of a quarter turn after 250 units at speed 1 and its axis
(a second quarter turn about -x after a move along +z), the wind's quarter
turn after 250 ms at speed 1, the columns scaled; RenderWithSkyFog restoring
the renderer's fog. MASky's constructor, LoadProperties (the 127/255 quirk
of a load without colour keys, the string's first NUL, MAEntity's keys not
read), SaveProperties (12 keys), CopyFrom, Validate's two errors, Activate
without a scene (the node made once, the settings not handed over),
Update's step, OnRemove, the fog accessors (packing and unpacking). MASky2's
constructor, properties and CopyFrom, Validate, LoadModel without a model and
without a scene. `test_sky_entities.cpp`: MACloud's constructor, properties
and CopyFrom (keepIdentity); Activate's height from a seeded GameRandom and
the MAEnvironment query; Update's drift, jump, freeze at exactly 700 and
drift again, flag 0x1000; the camera and no-player references.
MAPrecipitation's Activate. The lights' constructors, properties (the
colour's byte order, LightOn's type), activation without a scene, the
directional light's direction default and its parents.
`test_retail_sky.cpp` (gated): every MASky2, MASky, MACloud, MAPrecipitation
and MADirectionalLight of Mission01-03, Mission09 and GlobalEntities loads
its record (3 MASky2, 10 MASky, 42 clouds, 5 precipitation templates, 1
directional light; every sky with motion and wind 0); Mission03's two storm
clouds over 600 game frames on the console cadence (1001/30000 s) with the
level's wind ((1, 0, 0) at 2) against a reference stepped from the listing's
rule; Mission01's sky activated in a scene on a real renderer (Vulkan, else
OpenGL, hidden window): its record's model and settings, a static root child
outside the queue, the model at the camera plus (0, -60, 0) with the
record's scale, the fog restored after the draw, and every pixel of a
320x240 frame drawn by the sky dome.

## Review

Read again against the assembly (REA `procedure_assembly`) in the unit's
review: 0x0018e790 (UpdateTransform: every store point, the axis across a
direction with its `* 0.0f` products, both `test ah,0x44` tests entered on
NaN, ScaleColumns 0x001f85a0 taking the scale first), 0x0018e560,
0x0018e3c0, 0x0018ebd0, 0x0018e670, 0x0011cb20 (MACloud::Update: the stores,
both `test ah,5` tests returning or jumping on NaN, the frame time 0x00364600
stored as a float, the jump leaving y), 0x0011c990 (GameRandom::Get,
RandFloatRange(min, max), GetWind(direction, speed)), 0x0011c870,
0x0011c810, 0x0011ae10, 0x0011adb0, 0x0011af90, 0x0011b030, 0x0012ddf0,
0x0012e200, 0x0012e290, 0x0012e2f0, 0x0012e600, 0x0012f1c0, 0x00126c40,
0x00131a60, 0x001322a0, 0x00131c40, 0x00133300, 0x00133500, 0x00133560 and
0x001333c0 (its class ids 0x00387d30 MATerrain, then 0x00388d10 MAGroup);
the export of 0x0012ea50 and 0x00133cc0 for the key order and defaults.
The vtables of SkyNode (0x003118b8, 49 slots), MACloud (0x00303060) and
MASky2 (0x00302da0) were read with `read_bytes`; the callers of 0x0012dd90
and 0x0011ade0 with `procedure_callers` (only 0x00140530). No difference
from the port was found; the frame-rate note (SkyNode.h and the row above)
was made precise about the view-begin call.

Checked in the running game (Mission01 with an input playback, Vulkan and
OpenGL, at the original's 30 Hz and at 144 Hz), after a report that the
background turned black once the player walked: in every drawn view the
node is reached by the cull pass (the SDS's root cell, test 2), placed by
MACamera::OnViewBegin at the drawn camera plus (0, -60, 0) with the scale
(440, 450, 440), drawn first with its own fog (off in Mission01) and Z test
and Z write off, and drawn as placed (no blend of the recomputed matrix).
The game frame's own UpdateTransform puts the model at the camera
App::RenderScene leaves active (the App's, near the origin), as the
original's does, and the view-begin call moves it back before any draw.
With the terrain node not drawn the dome covers every pixel the scene does
not. The black was the terrain in front of it: DETAIL_BLENDED had no pixel
shader because the application never gave the engine the game's executable
(E03's row of `setGameExecutable`), so its stages modulated the texture by
lighting the terrain node switches off on purpose.

## Summary

88 rows (covering the unit's 119 functions, 4 of them ported elsewhere):
verified 66, fixed 0, deviation 18, inferred 0, open 1, openma 3; not
ported: the editor slots and SkyNode's slot 48; missing none.
