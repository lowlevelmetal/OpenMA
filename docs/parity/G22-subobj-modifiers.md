# Parity record: G22 (the sub-object modifier base and the respond modifiers)

## Scope

Unit G22 of the port plan: the base class of the sub-object modifiers of the
.MTB trees (MAModSubObject: binding to a node of the target's model, the
node's destruction listener, the gate by the target's state), the effect
modifier (MAModSubObjectEffect, the most common modifier of the shipped
trees), the four scripted respond modifiers (MASubObjRespondEffect, Sound,
Rotate, Translate), the model replacement (MAModModelReplace, editor data)
and the helpers the base offers its subclasses (StepClamp, PrecacheEffect,
the shader binding of the Shield and UVAnimate modifiers).

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/subobj/MAModSubObject.h/.cpp` | 205 / 382 | M | MAModSubObject (0xe0 bytes, 30 slots, the node listener at +0xc4), StepClamp, PrecacheEffect, BindVertexShaderToMeshes; OpenMA: the shared bodies of the respond labels and the effect-file check, the listener's detach in the destructor |
| `src/game/subobj/MAModSubObjectEffect.h/.cpp` | 155 / 273 | P | MAModSubObjectEffect (0x130 bytes) |
| `src/game/subobj/MASubObjRespondEffect.h/.cpp` | 84 / 150 | P | MASubObjRespondEffect (0xf4 bytes) |
| `src/game/subobj/MASubObjRespondSound.h/.cpp` | 99 / 138 | P | MASubObjRespondSound (0x100 bytes) |
| `src/game/subobj/MASubObjRespondRotate.h/.cpp` | 96 / 178 | P | MASubObjRespondRotate (0x108 bytes) |
| `src/game/subobj/MASubObjRespondTranslate.h/.cpp` | 92 / 160 | P | MASubObjRespondTranslate (0x108 bytes) |
| `src/game/subobj/MAModModelReplace.h/.cpp` | 59 / 77 | P | MAModModelReplace (0xa0 bytes, 25 slots) |
| `src/game/subobj/RegisterG22.cpp`, `G22.regunit` | 32 / 1 | P | the seven classes' factories |
| `src/game/subobj/G22Pending.h/.cpp` | 194 / 354 | O | the stubs of G22's calls into code not ported yet |
| `tests/game/subobj/*` | 1137 | O | unit tests; `test_retail_subobj.cpp` is gated on `OPENMA_GAME_DATA` |

Original address ranges: 0x120700-0x120795, 0x120940-0x120be0,
0x120d40-0x12101b, 0x121030-0x121235, 0x121470-0x122242, 0x122430-0x122456,
0x122580-0x1226e4, 0x122840-0x123215, 0x142b10-0x142c60, 0x142ca0-0x143005,
0x143070-0x1433d6, 0x1434a0-0x14351b, 0x1435c0-0x14382e, 0x143980-0x1440f6,
0x1441c0-0x14438e, 0x144580-0x144e26, 0x144ef0-0x14502e, 0x1451d0-0x145a20,
0x145f00-0x1460fa, 0x149520-0x149566, 0x151b30-0x151ccf, 0x15e750-0x15e799,
0x1647d0-0x1647e7, 0x165700-0x165706, 0x1657b0-0x1659aa, 0x165a10-0x165cba,
0x235730-0x235748, 0x235770-0x235788, 0x235b70-0x235be8, 0x235f90-0x235fa8
(136 functions).

Classes: MAModSubObject (vtables 0x303a08, 0x3039fc at +0x20, 0x3039f4 at
+0x24, 0x3039ec at +0xc4), MAModSubObjectEffect (0x3036e0..),
MASubObjRespondEffect (0x307ae8..), MASubObjRespondSound (0x307cc8..),
MASubObjRespondRotate (0x307df0..), MASubObjRespondTranslate (0x307fe0..),
MAModModelReplace (0x30cae0, 0x30cad8, 0x30cad0). Each class's slots were
read from its vtable (local/re/index/vtables.tsv) and declared in slot order
on E15's MoeEntityModifier / MoeEntitySubModifier: slot 23 (+0x5c,
`isActiveNow`) is the per-class work of the subclasses (their Update), slot
29 (+0x74, `node`) is introduced by MAModSubObject. The editor slots 16-18
are not declared. Slots whose body is a shared stub the base already has
(slot 3 0x120790 and 0x131af0 "true", +0x24 slot 0 0x120940 / 0x131b00 /
0x126890 "read the message's type", slot 11 0x1433e0 "true", ModelReplace's
slot 7 0x104630 "nothing") are inherited and cited in the headers.

How it was read: every function with REA, pseudocode for the structure and
the assembly for every function that stores a float or where the
pseudocode hides an argument (0x120a20, 0x120ae0, 0x120b70, 0x120d40,
0x120e10, 0x120970, 0x120e70, 0x1209d0, 0x122840, 0x122990, 0x122b30,
0x122bf0, 0x142ba0, 0x142ca0, 0x143640, 0x1434a0, 0x144580, 0x1441c0,
0x1451d0, 0x145330, 0x145f00, 0x146ca0 (a caller), 0x15e750); bytes for the
key 0x3037b0 ("Kill"). The class ids are the registry's (slots 178, 180,
212-215, 245).

x87: the unit has no `x87_review` entries; the stores were checked in the
assembly all the same (notes on the rows): IsNearAnyCamera keeps the squared
distance and the squared reach unrounded; StepClamp steps with the timer's
double frame time and compares the unrounded sum before the stored float;
the respond Rotate rounds each angle once (t * offset + start), the respond
Translate rounds the y and z products to float before adding the start (the
x product stays on the stack); AttachEffect stores the x87 emission rate as
a float.

Frame rate (port plan 4.11): the modifiers run in game frames only (the
Update pass); what they move (node positions and rotations, effect nodes)
are scene nodes, whose drawn matrices E07 blends. Nothing here keeps a drawn
state of its own.

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAModSubObject::MAModSubObject` | `0x001225f0 MAModSubObject::MAModSubObject` | verified | resource 0, not a 'Mech, location -1, heating 0..100, no listener, bind pending, not in range; flags \| 0x100 |
| `MAModSubObject::create` | `0x00122a60 MAModSubObject::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap (E01): memory only. Likewise every Create below |
| `MAModSubObject::~MAModSubObject` | `0x00122680 ~MAModSubObject`, `0x00122b10` scalar deleting, `0x00122670` (the listener's slot 0) | verified | OpenMA addition (openma): a listener still on its node leaves it, so that a node never calls a destroyed modifier (the original relies on OnRemove) |
| `MAModSubObject::typeName` | `0x00122450` (slot 4) | verified | "MAModSubObject" (also several G23-G26 classes' slot 4) |
| `MAModSubObject::update` | `0x00120950 MAModSubObject::Tick` (the subclasses' slot 7), `0x00122570` (E15's body, MAModSubObject's own slot 7) | verified | ShouldRun, then slot 23 (its answer dropped), then the no-op 0x127c00 |
| `MAModSubObject::activate` | `0x00122440 MAModSubObject::Reset` (slot 9) | verified | MoeEntitySubModifier's Reset |
| `MAModSubObject::onRemove` | `0x001226b0 MAModSubObject::OnRemove`, `0x001440e0 OnRemoveShared` (Rotate's, Translate's and most subclasses' slot 10) | verified | the no-op 0x124670, then the listener leaves the node (Subject slot 2) if registered |
| `MAModSubObject::copyFrom` | `0x001225a0 MAModSubObject::CopyFrom` | deviation | ResourceType, MinHeating, MaxHeating whatever keepIdentity says. OpenMA: taken from a MAModSubObject only (the original asks IsKindOf, ignores the answer and reads src's fields); the same guard in every CopyFrom below, as E15's |
| `MAModSubObject::classInfo` | `0x00122430` (slot 20) | verified | |
| `MAModSubObject::targetLabel` | `0x00122580` (slot 21) | verified | "null - Node" |
| `MAModSubObject::isActiveNow` | `0x00122590 MAModSubObject::IsActiveNow` (slot 23) | verified | MoeEntitySubModifier's window (0x214310) |
| `MAModSubObject::shouldRun` | `0x00122bf0 MAModSubObject::ShouldRun` (slot 24) | verified | assembly read: disabled false; no target true; MAEntity +0x9c bit 20 false; the distance cull (not editor, target not exactly MASky2, MABuildingDestroyed or MACorporalDestroyed, this not exactly MAModSubObjectKillEntity) with IsNearAnyCamera(600.0f); a warning level compared with the target's slot 26; MoeEntity flag 0x100 true; not a 'Mech: Min <= MAEntity +0x8c <= Max; a 'Mech: the resource byte (0xef020), heat +0x59c in [MinHeating, **MaxDamagePercent**] (MaxHeating is never read; the data relies on it), MechArmor::GetPercent(location 0) in the window; entering sends effect event 200 to an effect modifier's effect, leaving resets the modifier (slot 9) and sends 201 |
| `MAModSubObject::node` | `0x00122b30 MAModSubObject::GetNode` (slot 29) | verified | assembly read: first call BindNode(2) (failure disables the modifier), a target exactly MAMech gets the armour location of the node and the 'Mech flag; later a node without bit 14 (active in its switch) is unbound and bound with mode 1, and **the node it had** is returned (not the new one) |
| `MAModSubObject::bindNode` | `0x00122840 MAModSubObject::BindNode` | verified | assembly read: no target: SetPendingDelete(1) on the modifier itself, false; the IsKindOf(MACorporal) answer is ignored; the model (MACorporal +0xa8) finds the node by name hash (slot 22, the mode passed on); the listener joins the node (Subject slot 1). The error texts built from the descriptions are dropped by the original and not ported |
| `MAModSubObject::unbindNode` | `0x00122930 MAModSubObject::UnbindNode` | verified | |
| `MAModSubObject::NodeListener::notify` | `0x00122970 MAModSubObject::NodeListener::OnEvent` | verified | event 2: not listening (+0xdc), disabled (+0x94), no node (+0xb4) |
| `MAModSubObject::isNearAnyCamera` | `0x00122990 MAModSubObject::IsNearAnyCamera` | verified | x87: assembly read: no library false; MAEntity +0x9c bit 8 or no model true; each camera with view enabled (+0xba): (dz² + dx²) + dy² < max(far plane +0xb0, radius)² unrounded, the max kept the far plane unless radius > it (NaN keeps it) |
| `MAModSubObject::saveProperties`, `loadProperties` | `0x00122dd0`, `0x00122fe0` | verified | ResourceType, MinHeating, MaxHeating (int32), then the sub-modifier's |
| `MAModSubObject::stepClamp` | `0x0015e750 MAModSubObject::StepClamp` | verified | x87: assembly read: frameDt (the double 0x364600, not rounded) * rate * sign + v; FST to v, then the unrounded value compared with max (ordered >) and min (ordered <) |
| `MAModSubObject::precacheEffect` | `0x00149520 MAModSubObject::PrecacheEffect` (slot 11 of Effect, RespondEffect, MoveFX, TerrainHit) | verified | the World's ResourceCache::PreloadEffect for a non-empty file, and'ed with the parent's PreActivate (0x11690, true). The World's +0x28 read first is dropped |
| `MAModSubObject::bindVertexShaderToMeshes` | `0x00145f00` (named MAModSubObject::BindVertexShaderToMeshes; called by Shield 0x146100 and UVAnimate 0x146ca0, unit G23) | deviation | assembly read: `this` is the G23 modifier, whose colour +0xe0 and flag +0xea are parameters here. The global light colour (World +0x14's SceneMgr::GetGlobalLightColor), the environment's directional colour packed (white in the editor); for an Object3D each mesh (GetMesh, AddRef'd) gets the shader (slot 7), its +0x2c resource released, its material's diffuse (slot 9) becomes the colour as it is with the flag, else per B, G, R clamp(diffuse + global/2 + directional/2 - 128); material and mesh released. OpenMA: without the World's scene manager the global colour is 0, without an environment the directional colour 0 (uninitialised in the original) |
| `MAModSubObject::respondLabel` | the common body of `0x00143070`, `0x00143980`, `0x00144a20`, `0x001456b0` | openma | one helper for the four copies (rows below) |
| `MAModSubObject::effectFileExists` | the common body of `0x00121170`, `0x00142f40` | deviation | "Effect file '%s' does not exist" (formatted by 0x200d70 and copied). File::Exists asks the file manager singleton (0x26790 FileManager::Get), which the vfs foundation lacks: without it the check passes (the original would ask the host drive) |
| `MAModSubObjectEffect::MAModSubObjectEffect` | `0x00120f40` | verified | assembly read: the byte +0x104 is 1, +0xf0 and every other field 0; +0x12c is not set by the original (Reset clears it), 0 here |
| `MAModSubObjectEffect::create` | `0x001210a0 MAModSubObjectEffect::Create` | deviation | allocator (above) |
| `MAModSubObjectEffect::~MAModSubObjectEffect` | `0x00121030`, `0x00121150`, `0x00121010` (listener slot 0) | verified | |
| `MAModSubObjectEffect::validate` | `0x00121170 MAModSubObjectEffect::ResolveTemplate` | verified | the parent's (0x170970 -> 0x16dee0 -> 0x70e90, MoeEntity::Validate), then the file check (above) |
| `MAModSubObjectEffect::typeName`, `targetLabel` | `0x00120780` (slot 4), `0x00120960` (slot 21, named GetTypeName) | verified | "MAModSubObjectEffect", "EFX - Node" |
| `MAModSubObjectEffect::activate` | `0x00120710 MAModSubObjectEffect::Reset` | verified | the parent's; state 0; GetNode; start pending; looping when any of the four times is set |
| `MAModSubObjectEffect::onRemove` | `0x00120b70 MAModSubObjectEffect::OnRemove` | verified | assembly read: an enabled modifier's effect is marked stopped in the editor, with Kill (+0x110), when it never started (bit 0 clear) or while the level unloads (0x387ad8), then destroyed (slot 4); then MAModSubObject's. The World's +0x14 read first is dropped |
| `MAModSubObjectEffect::preActivate` | `0x00149520` | verified | PrecacheEffect |
| `MAModSubObjectEffect::copyFrom` | `0x00121470 MAModSubObjectEffect::CopyFrom` | deviation | the file (unless the same object), offset, +0x108, RainOnly, Kill, the four times whatever keepIdentity says; guard as above |
| `MAModSubObjectEffect::classInfo` | `0x00120700` | verified | |
| `MAModSubObjectEffect::isActiveNow` | `0x00120e70 MAModSubObjectEffect::Update` (slot 23) | verified | assembly read: outside the window true; a pending start needs at least 0x64000 bytes free (signed compare of 0x33d8b4, else false) and an effect (else false), then AttachEffect; RainOnly waits for CheckRain then follows the intensity; the start; the loop; not in the editor, a finished effect deletes the modifier. The World's +0x28 read is dropped |
| `MAModSubObjectEffect::saveProperties` | `0x00121530 MAModSubObjectEffect::SaveProperties` | verified | EffectFile, Offset (vec3), StartTime from **+0x108**, Delay from the schedule's StartTime **+0x74**, RainOnly and Kill (int32), the four times (uint32), then the parent's (whose StartTime is refused by PropertyBag::Set, the effect's being first) |
| `MAModSubObjectEffect::loadProperties` | `0x00121b50 MAModSubObjectEffect::LoadProperties` | verified | the same keys (Delay into +0xf4; strings up to the first NUL), the parent's, then a non-zero Delay becomes StartTime with TimingFlags \| 1 (every shipped Delay is 0: the data uses StartTime) |
| `MAModSubObjectEffect::checkRain` | `0x00120970 MAModSubObjectEffect::CheckRain` | verified | assembly read: g_precipEnabled, g_precipIntensity > 0.15f (0x3036c0, ordered), g_rainEffect; the remembered rate restored, bit 0x10 |
| `MAModSubObjectEffect::ensureEffect` | `0x001209d0 MAModSubObjectEffect::EnsureEffect` | verified | assembly read: ResourceCache::InstantiateEffect on World +0x58, named after the file |
| `MAModSubObjectEffect::attachEffect` | `0x00120a20 MAModSubObjectEffect::AttachEffect` | verified | x87: assembly read: position = offset (slot 12), drift velocity **(2, 0, 0)** (0x40000000, which the pseudocode shows as 0), emission rate stored as float, child of the bound node (slot 1); without one MarkStopped and DestroyTree |
| `MAModSubObjectEffect::startEffect` | `0x00120ae0 MAModSubObjectEffect::StartEffect` | verified | state \| 9; next toggle now + RandRange(AliveMin, AliveMax) on the game's MT19937 when AliveMax, else now; Start; position = offset |
| `MAModSubObjectEffect::updateLoop` | `0x00120d40 MAModSubObjectEffect::UpdateLoop` | verified | assembly read: only when now > next (unsigned); alive -> dead (next = now + RandRange(DeadMin, DeadMax) or now, emission 0); dead -> start pending (emission restored) |
| `MAModSubObjectEffect::applyRainIntensity` | `0x00120e10 MAModSubObjectEffect::ApplyRainIntensity` | verified | assembly read: the sequencer's emitter 0 gets the intensity as its alpha override (mgFX::Emitter slot 8, 0x2105b0), and the node's +0x190 takes it in every case (the pseudocode shows a register instead) |
| `MASubObjRespondEffect::MASubObjRespondEffect`, `~`, `create` | `0x00142d60`, `0x00142e00`, `0x00142f20`, `0x00142df0` (listener slot 0), `0x00142e70 Create` | verified | respond-capable; Create: allocator deviation |
| `MASubObjRespondEffect::validate` | `0x00142f40` | verified | as the effect modifier's |
| `MASubObjRespondEffect::typeName`, `targetLabel`, `helpText`, `classInfo` | `0x00142b60`, `0x00143070`, `0x00142de0` (shared with Rotate: "Rotates a sub object in response to a game state"), `0x00142b10` | verified | the label: "<Response> Effect: " and None/Activate/Deactivate (nothing for another state) |
| `MASubObjRespondEffect::activate` | `0x00142ba0` (slot 9) | verified | assembly read: the parent's; without an effect and with a file the cache instantiates it (false when it cannot); position 0, child of the bound node |
| `MASubObjRespondEffect::onRemove` | `0x00142b20` | verified | MAModSubObject's first, then an enabled modifier's effect destroyed |
| `MASubObjRespondEffect::preActivate` | `0x00149520` | verified | PrecacheEffect |
| `MASubObjRespondEffect::copyFrom` | `0x00143190` | deviation | the file without keepIdentity; guard as above |
| `MASubObjRespondEffect::isActiveNow` | `0x00142b70` (slot 23) | verified | a finished effect destroyed; no window |
| `MASubObjRespondEffect::activateRespond` | `0x00142ca0 MASubObjRespondEffect::Respond` (slot 25) | deviation | assembly read: with a file a new effect (the old one not released), position 0, drift (2, 0, 0), child of the node, Start. OpenMA: the new effect is named only when the cache gave one (the original names a null node; the class is in no shipped tree) |
| `MASubObjRespondEffect::deactivateRespond` | `0x000117e0` (slot 26) | verified | nothing: the activated byte stays |
| `MASubObjRespondEffect::saveProperties`, `loadProperties` | `0x001431f0`, `0x001432b0` | verified | EffectFile |
| `MASubObjRespondSound::MASubObjRespondSound`, `~`, `create` | `0x00143640`, `0x001436f0`, `0x00143810`, `0x001436e0`, `0x00143760 Create` | verified | assembly read: distances 1.0f and 1000.0f, override on; **not respond-capable** (+0xb0 stays 0, unlike the other three; corrects subobj.md 2.2) |
| `MASubObjRespondSound::validate` | `0x001647d0 MAModSubObject::ResolveTemplate` (also Rotate's, Translate's and 26 G23-G26 classes' slot 2) | verified | the parent's answer |
| `MASubObjRespondSound::typeName`, `targetLabel`, `helpText`, `classInfo` | `0x001433d0`, `0x00143980`, `0x001436d0`, `0x00143390` | verified | |
| `MASubObjRespondSound::activate` | `0x00143510 MAModSubObject::ResetShared` | verified | the parent's Reset |
| `MASubObjRespondSound::onRemove` | `0x001433a0` | verified | the voice released (mode 0), then the parent's |
| `MASubObjRespondSound::copyFrom` | `0x00143aa0` | deviation | without keepIdentity the resource and the three distance fields; guard as above |
| `MASubObjRespondSound::isActiveNow` | `0x001435c0` (slot 23) | verified | a responding modifier waits for its activation; with a voice and not stopped: a silent voice deactivates it, the voice follows the node's world position |
| `MASubObjRespondSound::activateRespond`, `deactivateRespond`, `isDone` | `0x001434a0`, `0x001434d0`, `0x001434e0` | verified | assembly read: without a voice (nothing creates one) Activate jumps to slot 26, which only clears +0xe0; an activated sound never reports done |
| `MASubObjRespondSound::saveProperties`, `loadProperties` | `0x00143b20`, `0x00143db0` | verified | SoundResource, SoundMinDist and SoundMaxDist (float, stored from the x87 return), SoundOverrideDist (int32) |
| `MASubObjRespondRotate::MASubObjRespondRotate`, `~`, `create` | `0x001442f0`, `0x001440b0`, `0x00144370`, `0x001442e0`, `0x00144740 Create` | verified | duration 1 ms, respond-capable |
| `MASubObjRespondRotate::validate` | `0x001647d0` | verified | |
| `MASubObjRespondRotate::typeName`, `targetLabel`, `helpText`, `classInfo` | `0x001440f0`, `0x00144a20`, `0x00142de0`, `0x001440a0` | verified | |
| `MASubObjRespondRotate::activate`, `begin` | `0x001447f0 Reset`, `0x001446a0 Begin` | deviation | the start time, the node's rotation copied and read as Euler angles (Transform::GetEuler), not done. OpenMA: without a bound node the angles stay (the original reads through a null node; the data always binds) |
| `MASubObjRespondRotate::copyFrom` | `0x00144270` | deviation | offset, TranslateTime, TranslateDelay whatever keepIdentity says; guard as above |
| `MASubObjRespondRotate::isActiveNow` | `0x00144580 MASubObjRespondRotate::Update` (slot 23) | deviation | x87: assembly read: waits for activation when responding; until done and past the delay: t = (elapsed - delay) / duration with both unsigned values loaded exactly (FILD, + 2^32 when negative), unrounded; each angle t * offset + start rounded once; past the duration start + offset and done; SetEuler (0x1f56c0) and the node's SetRotation (slot 13). OpenMA: without a node (never bound, or destroyed) nothing is turned, where the original calls through the null node |
| `MASubObjRespondRotate::activateRespond`, `isDone` | `0x00144730 Activate`, `0x00144240 IsDone` | verified | Activate: the sub-modifier's, then Begin (its row above); IsDone = !activated or done |
| `MASubObjRespondRotate::deactivateRespond` | `0x001441c0 Deactivate` | deviation | x87: assembly read: the sub-modifier's, done, GetNode, then SetEuler(start + offset, each angle rounded once) and the node's SetRotation (slot 13). OpenMA: without a node nothing is turned, where the original calls through the null node (a modifier whose node was never bound or was destroyed) |
| `MASubObjRespondRotate::saveProperties`, `loadProperties` | `0x00144810`, `0x00144b40` | open | TranslateRotation is a type-14 Variant converted to and from a Transform by `0x0011d640` and `0x0011eff0` (unit G13, pending): saved as None and loaded as 0, 0, 0 until G13 lands. TranslateTime, TranslateDelay verified |
| `MASubObjRespondTranslate::MASubObjRespondTranslate`, `~`, `create` | `0x00144f90`, `0x00144de0`, `0x00145010`, `0x00144f80`, `0x00145390 Create` | verified | |
| `MASubObjRespondTranslate::validate` | `0x001647d0` | verified | |
| `MASubObjRespondTranslate::typeName`, `targetLabel`, `helpText`, `classInfo` | `0x00144e20`, `0x001456b0`, `0x00144e10`, `0x00144dd0` | verified | |
| `MASubObjRespondTranslate::activate`, `activateRespond`, `captureStart` | `0x00145440 Reset`, `0x001452f0 Activate` | deviation | the start time and the node's position (0x4c200), not done. OpenMA: without a node the position stays |
| `MASubObjRespondTranslate::copyFrom` | `0x00144f20` | deviation | guard as above |
| `MASubObjRespondTranslate::isActiveNow` | `0x001451d0 MASubObjRespondTranslate::Update` | deviation | x87: assembly read: as the rotation's, but the y and z products t * offset are stored as floats before the start is added while the x product is not; done: offset + start; the node's SetPosition (slot 12). OpenMA: without a node nothing is moved, where the original calls through the null node |
| `MASubObjRespondTranslate::deactivateRespond` | `0x00145330 Deactivate` | deviation | x87: offset + start rounded per axis, then the node's SetPosition (slot 12). OpenMA: without a node nothing is moved, where the original calls through the null node |
| `MASubObjRespondTranslate::isDone` | `0x00144ef0 IsDone` | verified | !activated or done |
| `MASubObjRespondTranslate::saveProperties`, `loadProperties` | `0x00145490`, `0x001457d0` | verified | TranslateOffset (vec3), TranslateTime, TranslateDelay |
| `MAModModelReplace::MAModModelReplace`, `~`, `create` | `0x001657b0`, `0x00165810`, `0x00165930`, `0x00165880 Create` | verified | |
| `MAModModelReplace::validate` | `0x00165950 MAModModelReplace::ResolveTemplate` | verified | MoeEntity's (0x70e90), then "Model replacement does not specify a model" for an empty name |
| `MAModModelReplace::copyFrom`, `classInfo`, `targetLabel` | `0x00165ad0`, `0x00165700`, `0x00165a10` (named GetDescription; slot 21) | verified | "Model Replacement: " and the name; CopyFrom guard as above |
| `MAModModelReplace::isActiveNow` | `0x00011690` (slot 23) | verified | always active (slot 24 also true) |
| `MAModModelReplace::saveProperties`, `loadProperties` | `0x00165b30`, `0x00165be0` | verified | ModelReplaceName (the Variant made by 0x2c950, moe's string Variant) |
| `registerG22` | `0x00235730`, `0x00235770`, `0x00235b70`, `0x00235b90`, `0x00235bb0`, `0x00235bd0`, `0x00235f90` StaticInit_Register_* | verified | the registry holds the classes in their slots; the unit attaches the factories |
| `pendingG22::*` | | openma | the stubs (below) |

## Not ported

| MA | What | Why |
| --- | --- | --- |
| `0x00151b30 MAModSubObject::DeclareBarrelEnablers` | the "Barrel Enablers" attribute group of RotRecoil's and PosRecoil's DeclareAttributes (slot 16) | editor only (the attribute schema); the editor slots are not ported |

## Calls into other units (pending stubs, `src/game/subobj/G22Pending.cpp`)

| MA | Owner | Called by | Neutral value |
| --- | --- | --- | --- |
| `0x000cb000 World::Get`, World +0x58 (ResourceCache), World +0x14 (SceneMgr) (cited with `0x000c8b90 World::World`) | G02 | the effect classes, PrecacheEffect, BindVertexShaderToMeshes | none |
| `0x000c74a0 GameRandom::Get` | G02 | StartEffect, UpdateLoop | a stand-in MT19937 seeded 4357 |
| 0x387ad8 (cited with `0x000ccec0 Game::UnloadLevel`) | G02 | MAModSubObjectEffect::OnRemove | false |
| `0x000fc680 ResourceCache::InstantiateEffect`, `0x000fcc10 PreloadEffect` | G27 | the effect classes | none; true |
| MAEntity +0x9c, +0x8c (`0x00103400`), MACorporal slot 26 and +0xa8 (`0x000eb280`) | G04 | ShouldRun, IsNearAnyCamera, BindNode | 0, 100 %, 0, none |
| `0x000ef020`, MAMech +0x59c, +0x1e4 (`0x000f3cd0`) | G05 | ShouldRun, GetNode | false, 0, none |
| `0x00104e90 MechArmor::GetPercent`, `0x00104f30 LocationFromHitNode` | G07 | ShouldRun, GetNode | 0, -1 |
| `0x00011820 CameraManager::Get`, its list (`0x000dd470`), MACamera +0xba, +0xa0, +0xb0 (`0x001409f0`) | G15 | IsNearAnyCamera | none |
| g_precipEnabled, g_precipIntensity, g_rainEffect (`0x000d4e60`, `0x000d4e30`, `0x000da690`), `0x000d4ee0 MAEnvironment::Get`, `0x000d4e00 GetDirectionalColor` | G18 | CheckRain, ApplyRainIntensity, BindVertexShaderToMeshes | false, 0, false, none |
| `0x000d4ef0 ColorF::ToPackedARGB` | G34 | BindVertexShaderToMeshes | 0 |
| `0x0011d640`, `0x0011eff0` (the Variant / Transform conversions) | G13 | Rotate's Save/LoadProperties | None; identity Euler |
| `0x00030130`, `0x00030240`, `0x00030900`, `0x00030340` SoundVoice | E02 | MASubObjRespondSound (no voice is ever created) | |
| `0x0020e330`..`0x0020e510` mgFX::SceneNode, its +0x16c and +0x190 (`0x0020ea10`), `0x0005cf90 Sequencer::GetEmitter`, `0x002105b0 Emitter::SetAlphaOverride` | E11/E12 | the effect classes, ShouldRun | nothing, 0, false |
| `0x00054310 Object3D::GetMesh` and its mesh list (`0x00054eb0`), mgMesh slots 7, 8, 10, 29 (`0x000415a0`, `0x00041360`, `0x000413c0`, `0x0003c500`), mgMaterial slots 9, 14 (`0x0003c840`, `0x0003c500`) | E08/E04/E05 | BindVertexShaderToMeshes | no meshes |
| `0x00026790 FileManager::Get` | vfs foundation (no singleton) | the effect-file checks | none |

Called directly: E15's modifier bases and respond helpers, E07's SceneNode
(FindByHash, the Subject's observers, SetPosition, SetRotation, AddChild,
DestroyTree, SetName, GetPosition, GetTransform, GetWorldPosition, the
global light colour), E01's free-memory sample, the timer, core's
Transform and MTRandom, moe's Variant and PropertyBag.

## Missing

| MA | What | Needs |
| --- | --- | --- |
| `0x0011d640`, `0x0011eff0` | MASubObjRespondRotate's TranslateRotation (24 instances in the shipped trees, 4 in Mission01) | unit G13 |
| the effect node | every effect modifier plays nothing until mgFX and the ResourceCache land | units E11, E12, G27, G02 |
| the target's model | no modifier binds a node until MACorporal lands (GetNode then disables the modifier) | unit G04 |
| `dumpState` (port plan 4.5) | field dumps in offset order | a `core::StateWriter` |

## Tests

`tests/game/subobj/test_subobj_modifiers.cpp`: the factories; the
constructors' defaults (the sound not respond-capable); the type names,
labels and help texts; the properties of every class (the effect's Delay
moved into StartTime, its save order against PropertyBag::Set's first-wins
rule); CopyFrom and keepIdentity; Validate; ShouldRun's gate (no target,
flag 0x100, the damage window, the warning level, disabled); GetNode's
self-delete and disable; the node listener on destruction, OnRemove and the
rebind that returns the old node; StepClamp's unrounded compare (1 +
0.25e-9 above a maximum of 1 clamps); the effect's Reset, the memory
threshold, attach, start, the alive/dead loop and the release with a plain
node standing in for the effect; the respond rotation and translation on a
real node at 856 of 1000 ms with values where rounding the product first
changes the result (2.622866153717041 against 2.622865676879883: x and the
angles unrounded, y and z rounded); E15's respond helpers over G22's
classes; Tick's gate. `test_retail_subobj.cpp` (gated): Mission01.mgf's 158
.mtb trees load with every record of G22's classes made as its class with
its fields (335 effect, 4 respond rotate, 8 respond translate modifiers);
Mission01's 152 corporals with a CorporalMTB get their trees attached as
last children (150 load; 1 path names a tree only Mission18 ships), the 126
G22 sub-modifiers target their corporal, activate and run three game
frames.

## Summary

87 rows (covering the 135 ported functions): verified 67, fixed 0,
deviation 17, inferred 0, open 1, openma 2; not ported 1 (editor); missing 4.
