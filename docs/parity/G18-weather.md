# Parity record: G18 (the weather: MAEnvironment and MAEnvState)

## Scope

Unit G18 of the port plan: the level's environment (MAEnvironment: the
ambient and directional light, the fog set on the renderer every game frame,
the shadow settings, the environment cube map and the lightmap, the
precipitation it spawns and the cameras carry, the lightning state machine,
the burning-building effects, the terrain zones' heat, damage, jump and speed
tables and the globals RainEffect, EnableMechDarken and the precipitation's
switch and intensity) with the handle it keeps of each effect it starts
(Class_2fb1c8), and the timed environment transition MAEnvState (in code, in
no shipped level).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/world/environment/MAEnvironment.h/.cpp` | 332 / 924 | P | MAEnvironment (0x2e0 bytes, 24 slots), its globals 0x00387d00, 0x00387d0c, 0x00387d0d, 0x00387d10, 0x0034c338; EffectWatcher (Class_2fb1c8, 8 bytes) |
| `src/game/world/environment/MAEnvState.h/.cpp` | 175 / 376 | P | MAEnvState (0x16c bytes, 24 slots) |
| `src/game/world/environment/RegisterG18.cpp`, `G18.regunit` | 18 / 1 | P | the two classes' factories |
| `src/game/world/environment/G18Pending.h/.cpp` | 39 / 29 | O | the stubs of G18's calls into MASky (unit G19) |
| `tests/game/environment/*` | 1021 | O | unit tests; `test_retail_environment.cpp` is gated on `OPENMA_GAME_DATA` |

Original address ranges: 0xd4490-0xd451d, 0xd4c90-0xd4ee6, 0xd4f40-0xd5011,
0xd58e0-0xd73c3, 0xd7f40-0xdce01, 0x133f40-0x133f87, 0x134260-0x134b3d,
0x135380-0x13786c and the static initialisers 0x235340, 0x235a30 (79
functions; 0x00133f70 is MAEntity's Validate forward, ported with MAEntity by
unit G04).

Classes: MAEnvironment (vtables 0x2fb220, 0x2fb210 at +0x24, 0x2fb218 at
+0x20; MoeClassInfo 0x0034bd60, class id global 0x00387d08), MAEnvState
(0x306218, 0x306204, 0x30620c; 0x0034cbe0, 0x00388e38), Class_2fb1c8 (vtable
0x2fb1c8: slot 0 0x000d4f90, slot 1 0x0018d840). Each class's slots were read
from its vtable with REA (read_bytes); the inherited slots are cited in the
headers. The editor slots 16-18 (0x000d4520, 0x000d73d0, 0x000d5020 and
0x00133f90, 0x00134b40, 0x00134fd0) are not ported and not in the unit.

How it was read: every function with REA, the pseudocode for the structure
and the assembly for the constructor, Activate, Deactivate, Update,
Start/EndLightningFlash, ApplyShadowSettings, SetAmbientColor,
SetDirectionalColor, SpawnPrecipitation, SpawnBuildingFire, the effect
handle's destructor, Validate, PreActivate, the camera helper 0x000d6280 and
its caller MACamera::OnViewBegin 0x00140530, the effect walk 0x000d5b70,
MAEnvState::Update, Activate, StepFog, Approach, ComputeAmbientRates and both
classes' Save/LoadProperties (the keys, the Variant types, the default of
each key, the ColorF the packed colours go into). The constants (255.0f
0x002e8518, 90.0f 0x002fb20c, 0.017453292f 0x002ea128, 1.0f 0x002e8dc0, the
colours 0x0034ffd0 and 0x0034ffe0, EnableMechDarken's 1 at 0x0034c338, "" at
0x002e8393) were read with read_bytes.

Corrections to local/re/maps/world.md 6: the lightning light's first
direction is (0, -1, 0.7) with up (0, 1, 0), not (0, 0, 1); the "no-spawn"
flag 0x00368630 is the entity library's editor mode; +0x144/+0x148/+0x14c
(0, 15, 20) is the precipitation's offset under the camera: MACamera
(unit G15) calls 0x000d6280 each view, which puts the MAPrecipitation's
model there as a child of the camera's node (answering open question 6);
SkyFlash is read by nothing in the unit (as the map says); the four tables
+0x20c, +0x230, +0x254, +0x278 (nine floats each, keys for zones 3-7) are the
terrain zones' cooling, damage, jump and speed (read by MAMech, unit G05).
Slot 21 (MAEntity's per-frame model sync) is RefreshLights: the directional
light's rotation, colour and switch and the ambient colour are applied every
game frame. Name corrections for `_merged.tsv`: 0x000d5bd0 is the PreActivate
slot (MAEnvironment::PreActivate; was maybe_ValidatePrecipTemplate),
0x000d6ac0 is MAEnvironment::SpawnEffect in spirit (MABuilding's glass,
fire and concrete-hit effects and MACorporal's building fire all use it; the
name SpawnBuildingFire is kept), 0x000d6280 MAEnvironment::AttachPrecipitationToCamera,
0x000d5b70 MAEnvironment::UpdateEffectsBelow, 0x000d5da0
MAEnvironment::UpdateExecutingCB, 0x000d4f40 EffectWatcher::EffectWatcher,
0x000d4fb0 EffectWatcher::~EffectWatcher, 0x000d6880 MAEnvironment::~MAEnvironment,
0x00133f50 MAEnvState::~MAEnvState.

Random numbers: the lightning draws from the game RNG (GameRandom, unit G02;
0x00384980, the MTRandom helpers RandRange 0x001f70b0 and RandFloatRange
0x001f7110) in the original's order: StartLightningFlash a duration, a 0/1
and, on the burst's last flash, two offsets (after the player's vehicle is
looked up); EndLightningFlash the wait and, after a burst, three direction
draws. No other function of the unit draws.

x87: the unit has no `x87_review` entries. The ftol callers (SetAmbientColor,
SetDirectionalColor, Update, ApplyShadowSettings, both classes' Save and
LoadProperties) pack colours as ftol(channel * 255.0f) with the product in
double (exact: a float times 255 needs 32 bits); the property code ors the
alpha shifted by 8 into the red where the others shift the alpha first, which
gives the same value. ApplyShadowSettings keeps ShadowAlpha in ST0 after the
FST into the colour and converts it for the fourth byte (the same float);
the angle (90 - MaxShadowAngle) * k is computed in double and rounded once
as the by-value argument. EndLightningFlash rounds b - 1 to a float on the
store. MAEnvState's rates round the difference to a float (Math::Abs's
by-value argument) and divide unrounded; Approach rounds the frame step to a
float first and keeps the moved value unrounded for the comparison with the
target, rounding on the store.

Frame rate (port plan 4.11): everything here runs in game frames (the Update
pass, activation, the camera's view hook). The lights, fog and precipitation
it sets are drawn by the scene (units E07/E08/E12), which blend drawn state
themselves; nothing here is drawn directly.

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAEnvironment::MAEnvironment` | `0x000d6e60 MAEnvironment::MAEnvironment` | deviation | assembly read: the rotation from direction (1, -1, 1) and up (0, 1, 0) (0x001f56e0); fog off, 30, 200, grey (0x0034ffe0); shadows on, type 2, 350, 500, colour (1, 10/255 x3), alpha 30/255, angle 30; rain and lightning off; maps and sound ""; lightning 4 flashes, 15000/3000 ms, 350/300 ms, SkyFlash and LightFlash on, colour bytes B, G, R 0xff and A 0; wind (1, 0, 0) at 2; AIRange 500; night off; the zone tables 0, 0, 100, 100; ambient and directional black (0x0034ffd0); DirectionalLightOn; no lights; flags \|= 0x28; the global 0x00387d00 cleared. OpenMA: +0x144-+0x14c, +0x180 (the sky's UID) and +0x18c, which the original leaves as the heap gave them, are 0 |
| `MAEnvironment::create` | `0x000d7160 MAEnvironment::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap (memory only); likewise MAEnvState::create |
| `MAEnvironment::~MAEnvironment` | `0x000d6880` (the body), `0x000d6aa0` (scalar deleting) | deviation | the deque's storage, the strings, MAEntity's. OpenMA: the effect handles (leaked by the original, still observing their nodes) stop observing and are freed, their nodes left in the scene; the global 0x00387d00 is cleared when it names this environment (the original leaves it dangling until the next constructor) |
| `MAEnvironment::classInfo` | `0x000d4490 MAEnvironment::GetClassInfo` | verified | |
| `MAEnvironment::typeName` | `0x000d4c90` | verified | "Game Environment" |
| `MAEnvironment::slot22` | `0x000d4ca0` | verified | the World's scene manager read and dropped |
| `MAEnvironment::validate` | `0x000d7210 MAEnvironment::Validate` | deviation | assembly read: MAEntity's (0x00103f50); no parent: "MAEnvironment needs a parent!"; a parent not kind of MARoot: "MAEnvironment parent must be root of database!"; a second child kind of MAEnvironment: "You can only have one environment per level database!"; outside the editor's mode a LightMapName needs the renderer's overlay material (slot 46, released with its slot 14; false without a message when there is none); in the editor's mode the lightmap file must exist ("Lightmap '%s' does not exist.  Will not be able to export lightmap info!"). OpenMA: no renderer counts as no overlay material |
| `MAEnvironment::update` | `0x000d6be0 MAEnvironment::Update` | deviation | assembly read: MAEntity's (with slot 21); EnableRain off with the precipitation active (outside the editor's mode) deletes the spawned entity when it is found (SetPendingDelete) and clears the flag; on and inactive spawns it; the fog every frame (switch, then colour packed with start and end); with LightFlash: out of a flash, next < gameTimeMs (unsigned, strict) starts one; in a flash, end < gameTimeMs ends it; then each effect handle whose node is gone or finished (0x0020e510) is deleted and erased (STLport's erase, 0x000d6920) and the count lowered. OpenMA: a World without a scene skips the fog; no library skips the despawn |
| `MAEnvironment::activate` | `0x000d5e70 MAEnvironment::Activate` | deviation | assembly read: MAEntity's; SetAmbientColor; the renderer (World +0x28): no EnvironmentMapName releases the cube map (slot 18), else it must load (slot 17); outside the editor's mode a LightMapName must become the overlay texture (slot 44); either failure answers false; the fog (colour by ColorF::ToPackedARGB 0x000d4ef0); ApplyShadowSettings; the intensity and its global 0; a directional light (rotation +0xc0, colour, DirectionalLightOn, added dynamic); the first child of the root kind of MASky gives +0x180; a second directional light with the direction (0, -1, 0.7), the lightning colour, off, added; MAGameState +0x04 = AIRange (setter added to unit G02's class); the global set; true. OpenMA: without a renderer the maps are skipped, without a scene the lights |
| `MAEnvironment::onRemove` | `0x000d44a0 MAEnvironment::Deactivate` | verified | assembly read: with a scene and the level's scene begun (World +0x40): fog off and both lights destroyed (slot 4) and cleared; the cube map released (renderer slot 18); MAEntity's (0x00070d20) |
| `MAEnvironment::preActivate` | `0x000d5bd0` (named maybe_MAEnvironment::ValidatePrecipTemplate; it is slot 11) | deviation | assembly read: no template, true; a copy spawned (scene nodes, loadouts, not activated) must be kind of MAPrecipitation, else false (and the copy is left); its tree pre-activated (0x0006be30), destroyed (0x0006c840), the pre-activation's answer returned. OpenMA: no library, false. Until MAPrecipitation (G19) lands the copy is a stand-in and the answer false (the activation pass ignores it) |
| `MAEnvironment::copyFrom` | `0x000d7f40 MAEnvironment::CopyFrom` | deviation | the colours, the rotation (the original copies 0x20 bytes when the transform is dirty and 0x60 otherwise: the same transform), the environment map's name, DirectionalLightOn, the fog, the shadow settings, EnableRain, EnableLightning, the template, the sound, the lightning settings and colour bytes, AIRange; with keepIdentity the four zone tables; then MAEntity's. Not copied: LightMapName, the wind, IsNightTime. OpenMA: only from an MAEnvironment (the original asks IsKindOf and ignores the answer); the same guard in MAEnvState::copyFrom |
| `MAEnvironment::syncModelToBody` | `0x000d62f0 MAEnvironment::RefreshLights` | verified | with a directional light: rotation (slot 13), SetDirectionalColor, switch (slot 48); then SetAmbientColor; true |
| `MAEnvironment::saveProperties` | `0x000d8350 MAEnvironment::SaveProperties` | verified | assembly read: LightAmbientColor (uint32 packed), DirectionalLightOn (uint32), DirectionalLightColor, DirectionalLightDirection (Vec3 from Transform::GetPosDir 0x001f57d0), EnvironmentMapName, LightMapName, FogColor, FogOn (int32), FogStart, FogEnd, EnableShadows, EnvironmentMaxShadowType (int32), BlinnDistance, NoShadowDistance, ShadowColor, ShadowAlpha, MaxShadowAngle, EnableMechDarken (the global), EnableRain, EnableLightning, PrecipEffectID (uint32), SoundResource, MaxFlashes, FlashTimeMax, FlashTimeMin, InstanceTimeMin, InstanceTimeMax (uint32), SkyFlash, LightFlash, LightningColorRed/Green/Blue (uint8), WindDirection (Vec3), WindSpeed, IsNightTime, RainEffect (the global), AIRange, then Cooling, Damage, Jump and Speed for Shallow, Deep, Waterway, Lava, DeepLava (zones 3-7); then MAEntity's. x87: the four colours ftol(channel * 255) |
| `MAEnvironment::loadProperties` | `0x000da690 MAEnvironment::LoadProperties` | verified | assembly read: the same keys and types in the order LightAmbientColor, DirectionalLightColor, DirectionalLightOn, DirectionalLightDirection (default (1, -1, 1), then the rotation rebuilt with up (0, 1, 0)), the two map names (default ""), FogStart, FogEnd, FogColor, FogOn, EnableShadows, EnvironmentMaxShadowType, BlinnDistance, NoShadowDistance, ShadowColor, ShadowAlpha, MaxShadowAngle, EnableMechDarken; EnableShadows with type 0 makes type 2; EnableRain, EnableLightning, PrecipEffectID, SoundResource, the five lightning numbers, SkyFlash, LightFlash, the colour bytes (red +0x1cc, green +0x1cb, blue +0x1ca), WindDirection, WindSpeed, IsNightTime, RainEffect, AIRange, the twenty zone keys; then MAEntity's. Defaults are the current values; colours ColorF::FromPackedRGBA (0x0008c8c0, unit G34); strings up to the first NUL. x87: the defaults' colours packed as in Save |
| `MAEnvironment::get` | `0x000d4ee0 MAEnvironment::Get` | verified | 0x00387d00 |
| `MAEnvironment::precipEffectId` | `0x000d4cb0 MAEnvironment::GetPrecipEffectID` | verified | |
| `MAEnvironment::setFog`, `getFog` | `0x000d4cc0 MAEnvironment::SetFog`, `0x000d4d10 MAEnvironment::GetFog` | verified | |
| `MAEnvironment::setSkyFog`, `getSkyFog` | `0x000d4d60 MAEnvironment::SetSkyFog`, `0x000d4db0 MAEnvironment::GetSkyFog` | verified | assembly read: the sky by UID (the UID map); MASky::SetFog 0x0012e2f0 / GetFog 0x0012dda0 (G19, pending); nothing without it (outputs untouched). OpenMA: no library, nothing |
| `MAEnvironment::ambientColor`, `directionalColor` | `0x000d4dd0 MAEnvironment::GetAmbientColor`, `0x000d4e00 MAEnvironment::GetDirectionalColor` | verified | the four floats |
| `MAEnvironment::setAmbientColor` | `0x000d5c40 MAEnvironment::SetAmbientColor` | deviation | assembly read: the colour kept, packed (alpha first; ColorF::ToPackedARGB's arithmetic inline) into the scene's global light (0x0004b750). x87: ftol per channel. OpenMA: no scene, no call |
| `MAEnvironment::setDirectionalColor` | `0x000d5cf0 MAEnvironment::SetDirectionalColor` | deviation | assembly read: kept, packed into the directional light's colour (slot 50). OpenMA: no light, no call (the original calls through it unchecked) |
| `MAEnvironment::setPrecipIntensity`, `precipIntensity` | `0x000d4e30 MAEnvironment::SetPrecipIntensity`, `0x000d4e50 MAEnvironment::GetPrecipIntensity` | verified | +0x174 and the global 0x00387d10 |
| `MAEnvironment::setPrecipEnabled` | `0x000d4e60 MAEnvironment::SetPrecipEnabled` | verified | EnableRain and the global 0x00387d0d |
| `MAEnvironment::setLightningEnabled`, `setLightningIntensity`, `lightningIntensity` | `0x000d4e80`, `0x000d4e90`, `0x000d4ea0` | verified | +0x13d, +0x17c (MAEnvState's; no other reader) |
| `MAEnvironment::getWind` | `0x000d4eb0 MAEnvironment::GetWind` | verified | |
| `MAEnvironment::applyShadowSettings` | `0x000d5a60 MAEnvironment::ApplyShadowSettings` | deviation | assembly read: the mode of EnvironmentMaxShadowType (0x00103350, unit G04's, now `shadowModeOf`); shadows for modes 2-3 unless GameOptions +0x84 (multiplayer), kept in EnableShadows; the scene's SetShadowsEnabled, SetShadowMode(mode, 0), SetShadowDistances(Blinn, NoShadow); ShadowColor's alpha = ShadowAlpha; SetShadowColor(bytes B, G, R from ShadowColor, A from ShadowAlpha); SetShadowAngle((90 - MaxShadowAngle) * 0.017453292). x87: ftol per byte, the angle rounded once. OpenMA: no scene, no scene calls (the alpha is stored all the same) |
| `MAEnvironment::spawnPrecipitation` | `0x000d5dc0 MAEnvironment::SpawnPrecipitation` | deviation | assembly read: not in the editor's mode; the template spawned (scene nodes, no loadouts, activated); an MAPrecipitation becomes this entity's last child (0x00070bc0), its UID kept, the offset (0, 15, 20), active, intensity 1 (and both globals: intensity 1, enabled); then every entity of its tree with flag 0x800 is updated with 0 (0x0006d920 with 0x000d5da0). OpenMA: no library, nothing |
| `MAEnvironment::updateExecutingCB` | `0x000d5da0` (unnamed) | verified | flag 0x800: slot 7 with the walk's argument; true |
| `MAEnvironment::attachPrecipitationToCamera` | `0x000d6280` (unnamed) | deviation | assembly read (with its caller MACamera::OnViewBegin 0x00140530, unit G15, which passes the camera whose +0xd0 names this environment): the precipitation's model (+0xa8) placed at the offset (slot 12), made a child of the camera's node (+0x9c, slot 1), the camera's transforms updated (slot 29 with 0); with more than one local player (0x000d2ec0) the effects below the camera's node stepped again. OpenMA: takes the camera's node (G15's class is not ported); an entity that is no MACorporal has no model |
| `MAEnvironment::updateEffectsBelow` | `0x000d5b70` (unnamed) | verified | assembly read: a node of type 9 with a sequencer (+0x16c) runs Sequencer::Update (0x0005ee60, no arguments); then its active children (mode 1) in order, recursively |
| `MAEnvironment::spawnBuildingFire` | `0x000d6ac0` (named maybe_MAEnvironment::SpawnBuildingFire) | deviation | assembly read: nothing without a node; more than 15 handles: the oldest's node (if any) gets emission 0 (0x0020e440), the handle is deleted (slot 0) and popped (0x00045f10), the count lowered; the effect from the ResourceCache (0x000fc680, World +0x58) is added under the node (slot 1), placed (slot 12), started (0x0020e340), a handle made (0x000d4f40) and pushed (0x00182400 when the last node is full), the count raised. OpenMA: an empty deque or no cache is checked |
| `MAEnvironment::startLightningFlash` | `0x000d58e0 MAEnvironment::StartLightningFlash` | deviation | assembly read: the game RNG; duration RandRange(200, 250) when MaxFlashes - 1 flashes are left, else RandRange(40, 80); end = gameTimeMs + duration; +0x1a0 = RandRange(0, 1); the lightning light on (slot 48); in flash; with the sky (by UID) its packed fog colour saved (0x0012e200) and the lightning colour's four bytes set (0x0012e290); with none left, the thunder "Env_Lightning" (ChatterBox::PlayEventAt, unit G30) at player 0's vehicle (PlayerUid 0x000d2740, FindByUID, MAPlayer::GetVehicle 0x000d2880, MACorporal::GetPosition 0x000e7700) + (second draw, 0, first draw) of RandFloatRange(-100, 100), each draw rounded to a float, each sum rounded on the store. OpenMA: no light, no switch; no vehicle (the original reads through null), the draws are made and the thunder skipped |
| `MAEnvironment::endLightningFlash` | `0x000d60c0 MAEnvironment::EndLightningFlash` | deviation | assembly read: the game RNG; the lightning light off; SetAmbientColor; the sky's saved fog colour back; none left: next = gameTimeMs + RandRange(FlashTimeMin, FlashTimeMax), MaxFlashes left, a rotation (SetIdentityEuler, then direction (c, b - 1, a), up (0, 1, 0) from the draws a = RandFloatRange(-1, 1), b = RandFloatRange(-0.1, 0.1), c = RandFloatRange(-1, 1) in that order) given to the light (slot 13); otherwise next = gameTimeMs + RandRange(InstanceTimeMax, InstanceTimeMin) when MaxFlashes are left, else RandRange(10, InstanceTimeMin), the light's colour (slot 50) the lightning colour, one fewer left; out of flash. Unsigned compares (none left is the JA test). OpenMA: no light, no light calls |
| `EffectWatcher::EffectWatcher` | `0x000d4f40` (unnamed) | verified | the node kept and observed (Subject slot 1) |
| `EffectWatcher::~EffectWatcher` | `0x000d4fb0` (the body), `0x000d4f90` (scalar deleting) | verified | assembly read: with a node, Subject slot 2 (detach observer), node slot 2 (detach), slot 4 (destroy tree; an effect node finishes its particles first) |
| `EffectWatcher::notify` | `0x0018d840` (unit G11's, an /OPT:ICF body shared with the decals and Class_31185c) | verified | event 2 forgets the node; true. Written here as the inline bodies of shared ICF slots are (port plan 4.6); G11 owns the address |
| `EffectWatcher::abandon` | | openma | stops observing without touching the node (~MAEnvironment) |
| `MAEnvironment::rainEffect`, `precipEnabledGlobal`, `precipIntensityGlobal`, `mechDarken` | the globals 0x00387d0c, 0x00387d0d, 0x00387d10, 0x0034c338 | openma | accessors for the readers (units G02, G05, G22, G30); EnableMechDarken starts at 1 (the executable's data) |
| `MAEnvironment::resetGlobals` | (none) | openma | the soft relaunch (G01's teardown): the four globals back to the executable's image (0, 0, 0.0, 1). LoadProperties keeps RainEffect and EnableMechDarken when an environment has no such key and nothing clears the precipitation's switch, so a mission's rain carried into the next one's process. |
| (std::deque) | `0x000d6350`, `0x000d6400`, `0x000d6460`, `0x000d64e0`, `0x000d66f0`, `0x000d6770`, `0x000d6852`, `0x000d6920` (STLport deque: copy backward, iterator copy, the copy wrappers, node allocation, map initialisation (8 nodes), its catch block, erase) | deviation | replaced by std::deque; the order of the handles (pushed at the back, retired from the front, erased in place) is kept |
| `MAEnvState::MAEnvState` | `0x00134390 MAEnvState::MAEnvState` | deviation | TimeToTransition and the start 0; active and first pass; ambient and directional black, fog and sky fog grey; fog off, -10, 50 (rates 10, 10); sky fog on, 50 s, -100, 250 (rates 5, 5); durations 10 (ambient, directional, fog, lightning) and 15 (precipitation); precipitation on, lightning off, both intensities and rates 0; flags \|= 0x28. OpenMA: the colour rates the constructor leaves unset are 0 (Activate computes them before use) |
| `MAEnvState::create` | `0x00135410 MAEnvState::Create` | deviation | allocator |
| `MAEnvState::~MAEnvState` | `0x00133f50` (the body), `0x00134520` (scalar deleting) | verified | |
| `MAEnvState::classInfo` | `0x00133f40 MAEnvState::GetClassInfo` | verified | |
| `MAEnvState::typeName` | `0x00134260` | verified | "Environment Transition" |
| (inherited) `MAEntity::validate` | `0x00133f70` (MAEntity's Validate forward, ported with unit G04 in `src/game/entity/MAEntity.cpp`) | verified | slot 2 of MAEnvState and 19 other classes |
| `MAEnvState::activate` | `0x001354c0 MAEnvState::Activate` | deviation | assembly read: MAEntity's; the parent exactly an MAEnvironment, else false; the rates of fog, sky fog, ambient, directional, precipitation, lightning; true. OpenMA: no parent, false |
| `MAEnvState::copyFrom` | `0x00134270 MAEnvState::CopyFrom` | deviation | the ambient colour, TimeToTransition, the fog and sky fog switches and ranges, the four durations, the precipitation's and lightning's switches, durations and intensities, whatever keepIdentity; then MAEntity's. The fog, sky fog and directional colours are not copied. Guard as MAEnvironment's |
| `MAEnvState::computeAmbientRates`, `computeDirectionalRates` | `0x00134540 MAEnvState::ComputeAmbientRates`, `0x00134640 MAEnvState::ComputeDirectionalRates` | verified | assembly read (ambient): for red, green, blue: 0 when SkyFogChangeDuration (+0x11c) is 0, else Math::Abs((float)(target - current)) / duration. The alpha has no rate |
| `MAEnvState::computeFogRates`, `computeSkyFogRates` | `0x00134740 MAEnvState::ComputeFogRates`, `0x001348e0 MAEnvState::ComputeSkyFogRates` | deviation | as above for the colour, start and end (GetFog / GetSkyFog). OpenMA: without a sky the values read are 0 (the original's locals are unset) |
| `MAEnvState::computePrecipRate`, `computeLightningRate` | `0x00134a80 MAEnvState::ComputePrecipRate`, `0x00134ae0 MAEnvState::ComputeLightningRate` | verified | the intensity read first; the same rule |
| `MAEnvState::approach` | `0x00135380 MAEnvState::Approach` | verified | assembly read: dt = (float)frameDt; equal: true; below: cur + dt * rate, the target when that passes it; above: cur - dt * rate likewise; false (unordered: nothing stored) |
| `MAEnvState::stepFog`, `stepSkyFog` | `0x00135510 MAEnvState::StepFog`, `0x00135640 MAEnvState::StepSkyFog` | deviation | assembly read (fog): Get, the switch replaced by the target's, red, green, blue, start, end approached, Set; all done. OpenMA (sky): without a sky the values start from 0 |
| `MAEnvState::stepAmbient`, `stepDirectional` | `0x00135770 MAEnvState::StepAmbient`, `0x00135810 MAEnvState::StepDirectional` | verified | the colour read, red, green, blue approached, written back with SetAmbientColor / SetDirectionalColor |
| `MAEnvState::stepPrecip`, `stepLightning` | `0x001358b0 MAEnvState::StepPrecip`, `0x00135910 MAEnvState::StepLightning` | verified | the switch set, the intensity approached and set |
| `MAEnvState::update` | `0x00135970 MAEnvState::Update` | deviation | assembly read: while active, a start of 0 becomes (float)(gameTime + TimeToTransition); gameTime > start (strict): on the first pass slots 10 and 9 on itself, then the six steps (fog, ambient, directional, precipitation, lightning, sky fog, all called), inactive when all are done; then MAEntity's. OpenMA: nothing steps under a parent that is no MAEnvironment (the original reads it as one) |
| `MAEnvState::saveProperties` | `0x00135a60 MAEnvState::SaveProperties` | verified | assembly read: TimeToTransition, AmbientColor (uint32), FogColor, FogOn (int32), FogStart, FogEnd, SkyFogColor, SkyFogOn, SkyFogStart, SkyFogEnd, the four change durations, PrecipEnable, LightningEnable (int32), PrecipChangeDuration, LightningChangeDuration, PrecipIntensity, LightningIntensity, DirectionalColor; then MAEntity's. x87: colours ftol(channel * 255) |
| `MAEnvState::loadProperties` | `0x001368d0 MAEnvState::LoadProperties` | verified | assembly read: TimeToTransition, AmbientColor, FogStart, FogEnd, FogColor, FogOn, SkyFogColor, SkyFogOn, SkyFogStart, SkyFogEnd, the four durations, PrecipEnable, LightningEnable, PrecipChangeDuration, LightningChangeDuration, PrecipIntensity, LightningIntensity, DirectionalColor; current values as defaults; then MAEntity's |
| `registerG18` | `0x00235340 StaticInit_Register_MAEnvironment`, `0x00235a30 StaticInit_Register_MAEnvState` | verified | the class registrations are the registry's slots 147 and 202 (B01); the unit attaches the two factories |

Calls into other units: MASky (G19) GetFog, SetFog, GetFogColorPacked,
SetFogColorPacked are pending (`G18Pending.cpp`); everything else is called
directly: the World, the game RNG, MAGameState (G02), MAEntity, MACorporal
and the shadow mode (G04), MAPlayer and the player list, GameOptions (G03),
the ResourceCache (G27), the ChatterBox (G30), ColorF (G34), the scene
manager, light nodes and effect nodes (E07, E10, E12), the entity library
(E15). The stubs other units kept for this unit's functions (G02's
HasShadowCasters and EffectsFlag, G04's Get and SpawnBuildingFire, G22's
weather globals, Get and GetDirectionalColor, G30's Get and ShadowAlpha) are
replaced by the real calls.

Readers in units not ported yet (from REA's references to 0x000d4ee0
MAEnvironment::Get, 0x000d4cb0 GetPrecipEffectID and the globals 0x00387d0c
and 0x0034c338), which call the functions above when they land: MAMech
(G05: UpdateHeat 0x000f0b70, UpdateTerrainZone 0x000f1290 with `zoneCooling`,
`zoneDamage`, `zoneJump`, `zoneSpeed` for zones 3-7, and EnableMechDarken at
0x000f3c71 through `mechDarken`); MACamera::OnViewBegin (G15, 0x00140530:
`attachPrecipitationToCamera` with the camera's +0x9c node); MABuilding (G20:
0x00117110, 0x00117150, 0x00117190 and Activate 0x00118070 through
`spawnBuildingFire`); RoadDef::ReadModelPath (G13's road definitions,
0x0011e890: the road's environment, by the UID at RoadDef +0x164, rains when
its PrecipEffectID is not 0 and RainEffect is set; that is the `rainy`
argument of `fmt::RoadFile::modelPath`, the "Rainy_" prefix);
MAModSubObjectAlphaFalloff::BindShaderToMeshes (G24, 0x00156830: Get).

`tests/game/environment/test_environment.cpp`: the constructor; the
factory; the keys, types and defaults (packed colours, the NUL rule, the
shadow type rule, the lightning bytes, the zone keys, the globals); CopyFrom
and keepIdentity; the fog and precipitation accessors and globals;
activation without a scene (the sky found, AIRange given to MAGameState,
the global set, the sky flash reaching the pending MASky calls); Validate's
four failures; the lightning state machine over eleven flashes against a
reference MTRandom with the same seed (durations, the 0/1, the thunder's two
draws, the waits, the new direction, the strict timers, bursts of five with
the second long); LightFlash off; the effect handle (observing, removal,
forgetting a destroyed node) and Update retiring it; the precipitation
template check; the shadow settings. `test_env_state.cpp`: MAEnvState's
constructor, factory, keys, copy, Approach (arrival, overshoot, rate 0,
NaN), the rates and the sky-fog duration slip, a whole transition under an
environment. `test_retail_environment.cpp` (gated): the MAEnvironment
record of every level of Common.mgf loaded and compared with the record,
saved again, its precipitation template an MAPrecipitation of
GlobalEntities.wdf; Mission02 loaded through the entity library with its
environment made by the factory.

Checked in the running game: Mission01's environment sets the renderer's
fog every game frame (on, linear, B, G, R 100, 74, 49, 300 to 650), the sky
node replaces it for its own draw and restores it, and the same
deterministic frame (OPENMA_DEBUG_FIXED_DT, OPENMA_DEBUG_SEED) drawn by
Vulkan and OpenGL differs in 307 of 307200 pixels by more than 8 (edges):
the far hills fade to the fog colour alike on both backends.

## Summary

59 rows (covering the unit's 79 functions; 0x00133f70 ported by G04):
verified 33, fixed 0, deviation 24, inferred 0, open 0, openma 2; not ported
0; missing 0.
