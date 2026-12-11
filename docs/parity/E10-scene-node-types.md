# Parity record: E10 (scene node types: animation, cameras, lights, switches, facing; their shaders)

## Scope

Unit E10 of the port plan: the node classes the scene's factory makes
besides NODE and 3DOBJECT, and what they need. The animation manager
(`AnimationMgr`, vtable 0x2ebdbc, 0x68 bytes) with its two Granny resources
(vtables 0x2ec970 and 0x2ec950, 0x20 bytes), the animation controls
(`AnimControl`, 0x40 bytes) and the animation node (`AnimNode`, vtable
0x2ebec8, 0x1a0 bytes; its animation interface 0x2ebe78 at +0x160 and render
item 0x2ebe5c at +0x164); the camera node (`CameraNode`, vtable 0x2ec120,
0x180 bytes) and its controller (`CameraController`, vtable 0x2eca60, 0x40
bytes: the screen overlay); the light nodes (`LightNode` 0x2ecab0 and
`DirectionalLightNode`, `PointLightNode`, `SpotLightNode`, `FakeLightNode`,
0x190 bytes; the light interface 0x2eca78 at +0x160 and the glow render item
at +0x164), the light glow (`LightGlow`, 0x20 bytes) and its vertex shader
(`LightGlowShader`, vtable 0x2ecce0, 0x60 bytes); the switches
(`SwitchNode` 0x2ec7a0, 0x170 bytes; `SwitchLODNode` 0x2ec6a0, 0x190 bytes,
its render item 0x2ec670 at +0x170); the billboard (`FacingNode`, vtable
0x2ec890, 0x190 bytes); the Object3D nodes' two shared vertex shaders
(`ShadowVolumeShader` 0x2eca20, 0x28 bytes; `LightmapPassShader` 0x2eca00,
0x14 bytes). Maps: `local/re/maps/scene.md` 4.5, 4.7-4.9, 7; `render.md`
8.3, 9; `census.md` 4.8; `vtables.md` 7.1, 7.4, 7.5.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/scene/AnimationMgr.h/.cpp` | 185 / 160 | P | AnimationMgr, GrannyResource, GrannyAnimationResource, GrannyModelResource |
| `src/engine/scene/AnimControl.h/.cpp` | 138 / 268 | P | AnimControl |
| `src/engine/scene/AnimNode.h/.cpp` | 233 / 565 | P | AnimNode |
| `src/engine/scene/CameraNode.h/.cpp` | 119 / 209 | M | CameraNode (P); the blended view (O) |
| `src/engine/scene/CameraController.h/.cpp` | 77 / 122 | P | CameraController |
| `src/engine/scene/LightNode.h/.cpp` | 269 / 458 | P | LightItem, LightNode and its four kinds |
| `src/engine/scene/LightGlow.h/.cpp` | 145 / 327 | P | LightGlow, LightGlowShader, the glows' quad |
| `src/engine/scene/SwitchNode.h/.cpp` | 149 / 236 | P | SwitchNode, SwitchLODNode |
| `src/engine/scene/FacingNode.h/.cpp` | 47 / 90 | P | FacingNode |
| `src/engine/scene/SceneShaders.h/.cpp` | 121 / 185 | P | ShadowVolumeShader, LightmapPassShader |
| `tests/engine/scene/test_{switch_light_nodes,camera_nodes,scene_shaders,animation_nodes,retail_animation}.cpp` | 1289 | O | unit tests; `test_retail_animation.cpp` is gated on `OPENMA_GAME_DATA` |

Other units' files E10 changed: E07's `SceneNodeFactory` (the node classes
made directly), `SceneMgr` (the animation manager made, initialised, shut
down and deleted; the camera nodes' active flag), `RenderItem.h` (the
animation interface's slot types settled, as E08 left them to E10),
`SceneTypes.h`, `E07Pending` (its E10 stubs deleted); E08's `SceneRenderer`
(the camera nodes' camera, BeginView and EndView, the light kind),
`RenderQueue` (LightNode::SetOn, LightmapPassShader::SetWorldSize),
`Object3D` (the two shaders made and AddRef'd, their setters), `E08Pending`
(its E10 stubs deleted); E18's `SphereVolume::setLocal` (the glow bounds
write the local sphere alone). The E07 and E08 tests now use camera nodes
where they used plain nodes as cameras, and E07's retail tree count follows
the classes that load.

Original address ranges: 0x50f50-0x513ec, 0x52100-0x53df5, 0x566c0-0x5a29a,
0x5b0a0-0x5ca22 (282 functions), and `0x0005b040` (reassigned from E08) and
`0x00058c00` (the AnimControl constructor, in no unit's list).

What the unit calls of other units: the renderer, its cameras and its
light manager (E03), the renderer's light objects and MaterialRenderState's
constructor and reset (E05), the meshes, vertex groups and index lists (E04),
the sprite batch's drawing (E06) and the engine's resource cache root
(`engine/core/ResourceCache.h`, with FindOrLoadByCrc `0x001ff670`) directly
since the wave 3 merge; SpriteBatch::Get (`0x000111d0`) through E07's stub.
Granny is `ma::model` (the model module replaces the runtime
0x71990-0x7ab6f); the embedded vertex programs 0x346140, 0x346268 and
0x346350 are read from the user's executable (`EmbeddedPrograms.h`) and
translated by xgfx like every program the renderer is given.

`GrannyResource` derives from the cache root's `CachedResource` and
`AnimationMgr` from its `ResourceCache` (merged at the wave 3 merge), so
`AnimationMgr::GetSkeleton` and `GetAnimation` find and load their files by
content CRC. The tests also give the resources to the nodes directly
(`AnimNode::setSkeleton`, `AnimControl::setAnimation`, both OpenMA) and the
retail test plays all 30 animations of the Cougar through the node.

## Functions

### AnimationMgr and the Granny resources

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `AnimationMgr::AnimationMgr` | `0x00050f50 AnimationMgr::AnimationMgr` | verified | the cache root's vtable (`0x001ff5d0`), +4 false, +8 0, no pose, +0x10 false; "SceneMgr\Animation" made with Mem::CreateHeap (no pool flag) into 0x3683b8 cleared first |
| `AnimationMgr::~AnimationMgr` | `0x00050fc0` (named `~AnimationMgr`), slot 0 `0x00051310` | verified | the pose freed (GrannyFreeLocalPose), then the root's destructor `0x001ff5e0` |
| `AnimationMgr::createResource` | slot 4 `0x00051050 CreateResource` | verified | type 0: `0x00058770`, any other: `0x000586b0`, 0x20-byte blocks; the name is not used |
| `AnimationMgr::getAnimation`, `getSkeleton` | `0x00050fe0`, `0x00051010` | verified | FindOrLoadByCrc(name, &cached, 0 / 1); the version argument is not used |
| `AnimationMgr::computeBasis` | `0x000510f0 ComputeBasis` | verified | GrannyComputeBasisConversion (`0x00071a00`, `model::computeMechAssaultBasisConversion`) with 1.0, origin 0, right (-1, 0, 0), up (0, 1, 0), back (0, 0, 1) into +0x14/+0x20/+0x44; +0x10 set whatever it returned |
| `AnimationMgr::localPose` | `0x00051190 GetLocalPose` | deviation | a new pose (GrannyNewLocalPose) when the bone count is below the one asked for; OpenMA also makes one when there is none (the original's InitGranny always ran before) |
| `AnimationMgr::initGranny` | `0x00051330 InitGranny` | verified | only the first time: the allocator and the file reader (below), a pose of 0x40 bones, +4 set; returns whether it ran |
| `AnimationMgr::shutdownGranny` | `0x00051370` | verified | false when not initialised, else +4 cleared; the pose stays |
| `AnimationMgr::loadGrannyFile` | `0x00051390 LoadGrannyFile` | deviation | GrannyReadEntireFile through the open callback (StreamIO flags 0x81), GrannyGetFileInfo, and with `convert` the basis computed from this file when it is the first, then GrannyTransformFile; OpenMA returns no file when its data do not decode (the runtime would return a null file info) |
| (replaced) | `0x000511c0 GrannyCloseFileCallback`, `0x000511f0` (read), `0x00051220 GrannyOpenFileCallback`, `0x000512e0` (allocate; `0x000512df` is the byte before it), `0x00051300` (free) | inferred | the Granny runtime's file reader and allocator callbacks: `loadGrannyFile` reads through vfs::StreamIO with the same flags, ma::model allocates as C++ does |
| `GrannyResource::GrannyResource` | `0x00026880` (the base, vfs's in the plan) | verified | the count (`0x0002d760`), +8 0, +0xc the owner, +0x10 false |
| `GrannyResource::~GrannyResource` | `0x000268b0` (the base) | verified | the owner's slot 3 (`0x001ff630`, the base's destructor), then `0x0002d7a0` |
| `GrannyResource` slots 5-7 | `0x001a9fa0`, `0x0021cca0`, `0x00026910` | verified | false, false, the +0x10 byte |
| `GrannyAnimationResource` | `0x00058770` (constructor), `0x00058790` (destructor: GrannyFreeFile when a file), slot 0 `0x000587b0` | verified | |
| `GrannyAnimationResource::load` | slot 4 `0x000587d0` | verified | LoadGrannyFile(name, true); exactly one animation (+0x50 == 1), kept at +0x1c |
| `GrannyModelResource` | `0x000586b0` (constructor: +0x14-+0x1c cleared), `0x000586e0` (destructor), slot 0 `0x00058700` | verified | |
| `GrannyModelResource::load` | slot 4 `0x00058720` (`0x0005871e` is the padding before it) | verified | LoadGrannyFile(name, true); the model count below 2 and not 0 (signed): one model, kept at +0x1c |

### AnimControl

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `AnimControl::AnimControl(id)` | `0x00058c00` (named `maybe__STL__template_fn_58c00`) | verified | id, empty name, loop count 0, not primary, synch -1.0f, +0x1c 0, speed 1, weight 1, not reversed, blends 0.2f (0x3e4ccccd), not loaded, not playing, no animation or control |
| copy constructor, `operator=` | `0x00058e90`, `0x00058ee0` (self check), `0x00058cb0` | deviation | every field but the control (+0x3c is not copied: a copy of a playing animation has none, which OpenMA treats as complete); the animation AddRef'd (OpenMA: when there is one, and the old reference released; the original leaks it) |
| move constructor | (OpenMA) | openma | keeps the control when a vector grows; the original never grows the vector while one plays |
| `AnimControl::~AnimControl` | `0x00058c50` | deviation | the animation released when loaded; the control is not freed by the original (a leak), OpenMA frees it with the member |
| `setWeight` | `0x00058820 AnimControl::SetWeight` | verified | kept, GrannySetControlWeight while playing; true |
| `setSpeed` | `0x00058850 AnimControl::SetSpeed` | verified | kept, GrannySetControlSpeed of -speed when reversed while playing; true |
| `updatePlaying` | `0x00058890` | verified | a complete control (`0x00071a90`) is freed and the flag cleared; the flag returned |
| `progress` | `0x000588d0 AnimControl::GetProgress` | fixed | x87: the raw local clock stored to a float, the duration on the stack; reversed: float(duration - clock); clock / duration (unrounded) unless the clock is at or past the duration, else 0.0. The comparison tests C0 alone (`test ah,1`), so an unordered (NaN) clock divides; the port had made it ordered (0.0 for a NaN) and was fixed in the review |
| `reset` | `0x00058930` | verified | calls `0x00071b10` (the duration) and keeps nothing: no effect |
| `running` | `0x00058940` | fixed | playing; a loop count other than 1 runs; else the raw clock (float) or duration - clock (unrounded) below the duration or unordered (`test ah,1`, as in GetProgress: a NaN runs; fixed in the review, the port had made it ordered) |
| `play` | `0x00058990 AnimControl::Play` | verified | x87: the game clock (double 0x364610) stored as the float start; a playing non-primary refuses, a primary one is freed first; weight; ease-in when blend-in > 0 (ordered) from 0; speed kept and set (negated when reversed); loop count -1: GrannySetControlLoopCount 0 and complete at 0x7e967699; else the argument's loop count, and non-primary completes at float(clock + duration left, negated when reversed). OpenMA: no instance or animation makes no control (the original reads through them) |
| `stop` | `0x00058ab0 AnimControl::Stop` | verified | false when not playing; complete at the ease-out's end (when asked and blend-out > 0, ordered) or at the game clock, stored as a float; freed when complete |
| `setSynchPoint` | `0x00058b30` | verified | -1 (ordered equal), or not below 0 and below or equal to 1; NaN refused |
| `loadAnimation` | `0x00058b80` | verified | `animation " \"%[^\"]"` (reported when missing), GetAnimation into +0x38, loaded |
| `loadSettings` | `0x00058d30` | verified | `name` (" \"%[^\"]"), `loop_count` (" %i"), `primary` (" %s", exactly "true" or "false"), `synch_point` (" %f") required and reported; SetSynchPoint's refusal is not reported; `blend_in_duration`, `blend_out_duration` (" %f") and GetBool `reversed` optional |
| `load` | `0x00058f00` | verified | the settings, then the animation |
| `setAnimation` | (OpenMA) | openma | the resource a test or a tool gives it, as loadAnimation takes it from the cache |

### AnimNode

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `AnimNode::AnimNode` | `0x00053150 AnimNode::AnimNode` | verified | SceneNode's; manager; +0x16c/+0x16d false, +0x16e true, +0x170 0; empty bones, animations, lists; type 5 (+0x198 is not set by the original: OpenMA null) |
| `AnimNode::~AnimNode` | `0x00053290`, slot 0 `0x00053440`, thunks `0x00053260`, `0x00053270`, `0x00053280` | verified | loaded: GrannyFreeModelInstance, the skeleton's Release; the containers (`0x000529b0`, `0x00052ca0`) |
| `cloneTree` | slot 7 `0x00053dd0` | verified | SceneNode::CloneTree, then the copy's bones bound (`0x00053d30`; OpenMA skips a null copy) |
| `clone` | slot 8 `0x00053370 AnimNode::Clone` | verified | a 0x1a0-byte "SceneMgr\SceneNode" block, CopyFrom, DestroyTree and null on failure |
| `copyFrom` | slot 9 `0x000538e0 AnimNode::CopyFrom` | verified | manager, +0x16c, +0x16d, the animations (`0x00052fe0`), the primary, the lists (`0x000537e0`, `0x00053860`), the skeleton AddRef'd (OpenMA: when there is one) and a new instance of its model (`0x00071990`) |
| `getInterface` | slot 10 `0x00052100` | verified | 4 the interface, 1 the render item |
| `updateTransforms` | slot 29 `0x00053cb0 AnimNode::UpdateTransforms` | verified | x87: HasActiveAnimation sets +0x170 = float(clock) and +0x16e; else +0x16e = (double clock - float last) < 1.0f (0x2ebdf4; `jp` makes a NaN false); Prune, ProcessTransitions (false stops), SceneNode's; FrameHashTable::Get around (E01's) |
| `computeWorldMatrix` | slot 35 `0x000526b0 AnimNode::ComputeWorldMatrix` | verified | with a control in the active list: GrannySetModelClock(float clock), the skeleton's bone count, the manager's pose, GrannySampleModelAnimations(0, count), ApplyPoseToBones; then SceneNode's |
| `loadExtra` | slot 39 `0x00053c30 AnimNode::LoadExtra` | verified | LoadSkeleton, GrannyInstantiateModel (null: reported, not loaded), LoadAnimations, FindSection "[node]" (failing: reported, not loaded); +0x16c the outcome |
| `postLoad` | slot 42 `0x00053df0` (a jump to `0x00053d30`) | verified | |
| `findAnimation` | interface slot 1 `0x000521f0` | verified | strstr of the name (with case) in each animation's name; its id or 0 |
| `playAnimation` | slot 2 `0x00053a00` | verified | the transition record (anim, weight, speed, loop count, primary, synch) queued |
| `playAnimationIndex` | slot 3 `0x00053990` | verified | the animation's loop count, primary flag and synch point |
| `stopAnimation` | slot 4 `0x00052b80` | verified | the first queued start of it erased; Stop(true); with the flag, slot 3 (1, 1.0, 1.0) |
| `animationProgress` | slot 5 `0x00052410` | verified | -1.0f (0x2e8dc4) when not playing, else GetProgress (unrounded) |
| `animationCount` | slot 6 `0x000521d0` | verified | 0 when not loaded |
| `animationName`, `animationWeight`, `animationSpeed`, `synchPoint` | slots 7, 9, 11, 13: `0x000523f0`, `0x00052450`, `0x00052470`, `0x00052490` | verified | +0x04 (the string's characters), +0x24, +0x20, +0x18 of the control |
| `setAnimationWeight` | slot 8 `0x000525d0` | verified | SetWeight on a copy of the control, which is destroyed: the weight stays (the copy's GrannySetControlWeight goes to what the stack held, OpenMA's copy has no control) |
| `setAnimationSpeed`, `setSynchPoint`, `resetAnimation` | slots 10, 12, 14: `0x00052650`, `0x00052680`, `0x000524b0` | verified | SetSpeed, `0x00058b30`, `0x00058930` |
| the handle checks | every interface slot | deviation | the original calls slot 6 when the handle is not 0 (an assertion whose answer is unused; kept) and then reads the control by handle unchecked; OpenMA answers neutrally for a handle outside the animations |
| `render`, `renderProjectedShadow`, `isTransparent` | render item slots 1, 4, 6: `0x00011690`, `0x00071750`, `0x001a9fa0` | verified | true, true, false |
| `prepare` | render item slot 2 `0x00052170 AnimNode::Prepare` | verified | MarkDirty when +0x16e: the cull pass wakes a recently animated node, which gates its Granny sampling in the next scene update. OpenMA (frame rate): called in every game frame at RenderScene's place (see Frame rate below), never by a drawn frame between game frames |
| `primaryAnimation` | `0x00052160` | verified | +0x18c |
| `loadSkeleton` | `0x00052230 AnimNode::LoadSkeleton` | verified | `skeleton " \"%[^\"]"` (reported when missing), GetSkeleton into +0x198 |
| `loadAnimations` | `0x00053610 AnimNode::LoadAnimations` | verified | `num_animations " %i"`; for 1..n: "[animation%i]" found, `0x00058c00`, `0x00058f00`, push_back (`0x00058e90`, `0x00052d70` when it grows); any failure reported and false |
| `bindBones` | `0x00053d30` | deviation | the table emptied and resized to the bone count (`0x00053790`), cleared, then only the first active child's subtree bound; true when any was. OpenMA returns false without a child (the original binds through null) |
| `bindBonesByName` | `0x000522a0 AnimNode::BindBonesByName` | verified | GrannyFindBoneByName (`model::findBoneByName`, without case) on the model's skeleton with the node's name (`0x0002fbb0`); a free entry takes the node; then every child (mode 2), recursively; the count |
| `boneIndex` | `0x00052590 AnimNode::GetBoneIndex` | verified | GrannyGetSourceSkeleton's bone count; -1 |
| `applyPoseToBones` | `0x000524e0 AnimNode::ApplyPoseToBones` | verified | each bound node without bit 15: GetBoneTransformMatrix (`0x00052340`, written by the model module as `model::getBoneTransformMatrix`), SetPosition (slot 12), a matrix-form Transform (`0x001f5560`), SetRotation (slot 13); true |
| `hasActiveAnimation` | `0x000528a0` | verified | false with both lists empty; with one active and nothing queued, that control's `0x00058940` |
| `pruneFinishedControls` | `0x00052c00` | verified | each active handle whose control stopped (`0x00058890`) erased; the primary cleared with its handle; +0x16d cleared when no primary and no active one is left |
| `queueTransition` | `0x00053460 AnimNode::QueueTransition` | verified | an animation queued already: nothing; a primary start erases the queued ones whose animation is primary; last progress -1.0f; appended; SetSpeed at once |
| `startQueued` | `0x00053540 AnimNode::StartQueued` | verified | primary: the playing primary stopped (Stop(true)), the handle replaced; Play(instance, weight, the control's own speed, loop count); appended to the active list when it played; +0x16d set |
| `processTransitions` | `0x00053a50 AnimNode::ProcessTransitions` | deviation | read in assembly: a primary start after one started this pass is skipped (the original jumps back to the loop's test without taking the next entry, so it would spin on that entry forever; two primary starts can be queued only when PlayAnimation's primary flag differs from the animation's own, as QueueTransition clears the queued starts by the animation's flag. OpenMA goes on to the next entry); no primary playing or a synch point below 0 (ordered) starts at once; else the primary's progress (stored as a float) against the last one: forward past the synch point (last < p, last < s, s <= p), through the wrap (p < last and s > last or s <= p), or both at 0; a last progress below 0 (or NaN) never starts; a start that did not happen stores the progress; after the pass the queued primary starts are dropped when one started |
| `setSkeleton`, `animations` | (OpenMA) | openma | the skeleton and the animations a test or a tool gives the node while the resource cache is pending |
| STL helpers | `0x00052190`, `0x00052730`, `0x00052770`, `0x000527a0`, `0x00052820`, `0x00052920`, `0x00052a00`, `0x00052a60`, `0x00052a8e`, `0x00052ad0`, `0x00052b5c`, `0x00052ca0`, `0x00052d60`, `0x00052d70`, `0x00052e9a`, `0x00052fe0`, `0x00053110`, `0x00053790`, `0x000537e0`, `0x00053860` | verified | STLport's vector<AnimControl>, vector<SceneNode*>, list<int> and list<Transition> code (copy loops, deallocation, node creation, insertion, assignment, resizing, the unwinding funclets `0x00052b5c` and `0x00052e9a`): std::vector and std::list with the same element operations |

### CameraNode and CameraController

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `CameraNode::CameraNode` | `0x00056c90 CameraNode::CameraNode` | deviation | SceneNode's; renderer; camera null, inactive, two lists; renderer slot 34 (CreateCamera) into +0x168; name "Camera"; bit 2 cleared. OpenMA skips the renderer call without a renderer (tests) |
| `CameraNode::~CameraNode` | `0x000569f0`, slot 0 `0x00056c70`, thunks `0x00056bd0`, `0x00056be0`, the interface's `0x000566c0` | verified | renderer slot 35 (DestroyCamera); each controller of +0x174 released (slot 3); both lists freed |
| `clone` | slot 8 `0x00056da0` | verified | a 0x180-byte block, CopyFrom (unchecked) |
| `copyFrom` | slot 9 `0x000567d0 CameraNode::CopyFrom` | verified | read in assembly: SceneNode's; the other camera's slot 9 (near, far, fov) into this one's slot 4 with ortho false; slot 10 into slot 5; +0x16c |
| `getInterface` | slot 10 `0x000566e0` | verified | 3 |
| `setPosition`, `setRotation` | slots 12, 13 `0x00056710`, `0x00056730` | verified | SceneNode's, then the camera's slot 1 / slot 2 (with the node's rotation) |
| `computeWorldMatrix` | slot 35 `0x00056970` | verified | SceneNode's; each enabled controller's slot 4: false erases the list entry (no Release, the count kept), true MarkDirty once |
| `beginView` | slot 47 `0x00056790 CameraNode::BeginView` | deviation | the local position (slot 1) and rotation (slot 2), renderer slot 36; OpenMA (frame rate): below alpha 1, unless the position or rotation was set since the world matrix was computed (SetPosition, SetRotation, LookAt; not the dirty flag, which a controller keeps set: docs/framerate.md 3.2), the blended world matrix instead, put back by EndView |
| `endView`, `applyControllers` | slot 48 `0x00056900` (a copy of), `0x000568c0 CameraNode::ApplyControllers` | verified | each enabled controller's slot 5 with the camera; true |
| `setLens`, `setViewport`, `screenToRay`, `worldToScreen` | `0x00056750`, `0x00056760`, `0x00056770`, `0x00056780` | verified | jumps to the camera's slots 4, 5, 13, 14 |
| `lookAt` | `0x00056850 CameraNode::LookAt` | verified | read in assembly: (target - position) as floats, up (0, 1, 0), SetPosDir (`0x001f55a0`) on the rotation, the camera's slot 2; not dirty |
| `insertController` | `0x00056bf0 CameraNode::InsertController` | deviation | up to `position` entries scanned for the controller (-1), then the entry at the place too; inserted before it, AddRef, count + 1, MarkDirty; the count. At the end of the list the original compares with the list head's uninitialised value; OpenMA does not |
| `removeController` | `0x00056910 CameraNode::RemoveController` | verified | the entry erased, Release, count - 1 |
| `CameraController::CameraController` | `0x0005b150` | verified | the count; +8 true; colour (1, 0, 0, 0); no texture; both rectangles (0, 0, 1, 1) |
| `CameraController::~CameraController` | `0x0005b040` (reassigned from E08), slot 0 `0x0005b1a0` | verified | the texture's slot 10 |
| `update` | slot 4 `0x00011690` | verified | true |
| `apply` | slot 5 `0x0005b1c0` | fixed | read in assembly: SpriteBatch::Get (E07's stub); the camera's viewport; the rectangle ftol(w x0 + x), ftol(h y0 + y), ftol(w x1), ftol(h y1) with the integers loaded by FILD; each colour component * 255.0f (0x2e8518) clamped (a NaN at 255) and truncated, bytes B, G, R, A from +0x18, +0x14, +0x10, +0xc; with a texture and the alpha not 0 (ordered: a NaN draws): the texture's size and `0x00048d00` with the texel rectangle, the view's rectangle, the colour and 1; without: `0x00047a20` DrawRect; the alpha 0 returns false, else DrawRect's answer (fixed in the review: the port returned true). OpenMA: no draw while SpriteBatch::Get (E07's stub) gives no batch |
| `setColor`, `setTexture`, `setRect`, `setEnabled`, `enabled` | `0x0005b0a0`, `0x0005b0d0`, `0x0005b100`, `0x0005b130`, `0x0005b140` (named ScreenOverlay::*) | verified | the four floats at +0xc; the texture (the old one's slot 10, the new one's slot 9; OpenMA checks the new one for null); +0x30; +8 swapped, the old value returned; +8 |
| `setTextureRect` | (OpenMA) | openma | +0x20, which the original's code writes in place |

### Lights and glows

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `LightItem` | `0x0005b460` (constructor), `0x0005b470` (slot 0) | verified | one slot |
| `LightNode::LightNode` | `0x0005b9e0 LightNode::LightNode` | verified | SceneNode's; renderer; no light or glow; type 6; bit 2 cleared; +0x174 false; SetBoundingVolume(SphereVolume default from "Math\Volume", false). +0x178-+0x18f are not set by the original (OpenMA 0) |
| `LightNode::~LightNode` | `0x0005b570`, slot 0 `0x0005bb00`, thunks `0x0005b610`, `0x0005b620`, `0x0005b630` | verified | the glow (`0x0005bec0`) deleted |
| `copyFrom` | slot 9 `0x0005bb20` | verified | SceneNode's; slot 49; renderer; the glow copied (`0x0005c6e0`) or none (the old one not freed); with the other's light: its colour (light slot 5) into slot 50; +0x174-+0x18f |
| `getInterface` | slot 10 `0x0005b490` | verified | 1 the render item, 2 the light interface |
| `computeWorldMatrix` | slot 35 `0x0005b4f0` | verified | SceneNode's, then slot 52's answer |
| `loadExtra` | slot 39 `0x0005bd40` | deviation | read in assembly: `light_on` (GetBool, required) to slot 48; `light_color " %i, %i, %i"` (3 required) as bytes B, G, R to slot 50; `light_glow` true: a 0x20-byte LightGlow and its Load (failing: deleted, false); LoadLightmapParams; true. The colour's alpha is an uninitialised stack byte in the original (OpenMA 0) |
| `kind` | slot 47: `0x001f8680`, `0x0003a170`, `0x0003ded0`, `0x001a9c50` | verified | 2, 3, 4, 5 (/OPT:ICF bodies) |
| `setOn` | slot 48 `0x0005bea0 LightNode::SetOn` | verified | SetVisible(on, 1), UpdateGlowBounds(on) |
| `setColor`, `color`, `applyTransform` | slots 50-52 `0x0005b540`, `0x0005b550`, `0x0005b510 LightNode::ApplyEnable` | verified | the light's slots 4 and 5 (E07's stubs); with a light, its slot 2 with bit 0; true |
| `render` | glow render item slot 1 `0x0005b640 LightNode::RenderGlow` | verified | the glow and 0x34634c (1, never written): LightGlow::Render(world position, world matrix, renderer) at the drawn matrix |
| `prepare`, `renderProjectedShadow`, `isTransparent` | glow render item slots 2, 4, 6: `0x002134c0`, `0x00071750`, `0x00011690` | verified | true, true, true |
| `loadLightmapParams` | `0x0005b680 LightNode::LoadLightmapParams` | deviation | read in assembly: `light_lightmap` present and false: nothing; true: +0x174 set, min/max radius and height (" %f") or 5.0f, min/max colour (" %i, %i, %i" to R, G, B at +0x18a/+0x189/+0x188 keeping the alpha, else 0x80 grey with alpha 0xff). Absent: +0x174 = visible bit or an enabled glow; heights 2, 30, radii 8, 48; the colours from the glow's (B, G, R, A) through ftol(c * 0.5f) (0x2e9e64) near and ftol(near * 0.75f) (0x2eb7c4) far, the alpha copied. Without a glow the original's alpha is the high byte of its IniFile argument's address (OpenMA 0) |
| `updateGlowBounds` | `0x0005bc90` (named UpdateGlowBounds) | verified | read in assembly: with a glow, radius 0.0002f or, when on, float(`0x0005bf10`); Sphere::Set at the origin into the volume's local sphere (+0x14; the volume's slot 3 called, unused); the glow's +4 = on (`0x0001f690`) |
| `DirectionalLightNode` | `0x00056f80` (constructor: "Directional light"), `0x00056e50` (destructor, named CameraNode::Helper_56e50: renderer slot 43), slot 0 `0x00056f60`, thunks `0x00056f30`-`0x00056f50`, slot 8 `0x00057010` | verified | OpenMA skips the renderer without one |
| `DirectionalLightNode::createLight` | slot 49 `0x00056ed0` | verified | renderer slot 39 when there is no light; false when there was one |
| `DirectionalLightNode::applyTransform` | slot 52 `0x00056f10` | verified | ApplyEnable, the light's slot 9 with the node's local rotation |
| `PointLightNode` | `0x000572b0` ("Point light"), `0x000570c0` (destructor, named DirectionalLightNode::Helper_570c0: slot 43, light cleared), slot 0 `0x000571f0`, thunks `0x000571c0`-`0x000571e0`, slot 8 `0x00057340` | verified | |
| `PointLightNode::copyFrom`, `loadExtra`, `createLight`, `applyTransform`, `setRange` | slots 9, 39, 49, 52 `0x00057210`, `0x00057250`, `0x00057150`, `0x00057190`; `0x000571b0` | verified | the other light's range (slot 12, as a float argument) into slot 9; `light_radius " %f"` required; renderer slot 40; ApplyEnable and slot 7 at the world position (`0x0004c900`); slot 9 |
| `SpotLightNode` | `0x00057690` ("Spot light"), `0x000573f0` (destructor: slot 43), slot 0 `0x00057530`, thunks `0x00057500`-`0x00057520`, slot 8 `0x00057720` | verified | |
| `SpotLightNode::copyFrom`, `loadExtra`, `createLight`, `applyTransform` | `0x00057550`, `0x000575c0`, `0x00057470`, `0x000574b0` | verified | range, inner, outer (slots 14/16/18 into 13/15/17); read in assembly: `light_radius`, `light_innerangle`, `light_outerangle` each set as read, the angles times 0.017453292f (0x2ea128) stored as floats; renderer slot 41; ApplyEnable, slot 7 at the world position, slot 9 with a matrix-form Transform of the world matrix |
| `FakeLightNode` | `0x00057880` ("Fake light"), `0x000577d0` (destructor), slot 0 `0x00057840`, thunks `0x00057810`-`0x00057830`, slot 8 `0x00057910`, slot 49 `0x00057800` (no light, true), slot 50 `0x00071750` (true) | verified | |
| `FakeLightNode::color` | slot 51 `0x00057860` | deviation | B, G, R 0; the original's alpha is the high byte of the argument's own address (OpenMA 0) |
| `LightGlow::LightGlow` | `0x0005c080 LightGlow::LightGlow` | verified | +4-+6 false, scale 1, max scale 3, radius 0, colour 0x80 grey (the alpha not set: OpenMA 0), no material or quad; the shader made on first use in "GraphRend\VertexShaders" (0x60 bytes) and AddRef'd |
| copy constructor | `0x0005c6e0 LightGlow::CopyConstruct`, `0x0005c1a0` | verified | the fields and colour; the quad `0x0005bf30`(2, 2); the material AddRef'd (slot 13); the shader AddRef'd |
| `LightGlow::~LightGlow` | `0x0005bec0` | verified | material slot 14, mesh slot 29, the shader's Release and forgotten at 0 |
| `enabled`, `setEnabled`, `maxRadius`, `color` | `0x0005bf00`, `0x0001f690`, `0x0005bf10`, `0x0005c160` | verified | +4; +4; the radius, times the max scale when dynamic (unrounded); B, G, R, A |
| `makeQuad`, `glowQuadMesh` | `0x0005c180`, `0x0005bf30` | verified | read in assembly: the shared mesh AddRef'd (slot 28), or made: renderer slot 11 (FVF 0x1001, 4), Lock(2), (w, h, 0, 0, 1), (-w, h, 0, 1, 1), (w, -h, 0, 0, 0), (-w, -h, 0, 1, 0), Unlock, slot 12 with 0, 1, 2, 3, 2, 1, slot 8 (no name, no material), the group's and the list's Release, kept in 0x3683e4, AddRef'd, the glow shader set (slot 7). OpenMA guards a missing renderer and a vertex group that does not lock (E04 pending) |
| `LightGlow::releaseSharedQuad`, `forgetShared` | (none) | openma | the soft relaunch (G01's teardown; the original's process ends holding the quad's own reference and the shader): the reference `0x0005bf30` keeps on the quad (0x3683e4) is given back while the renderer exists, so the last glow frees the quad and, with its own Release, the shader; once the World and the renderer are gone both pointers are dropped (0x3683e8 was left naming the shader the quad's destruction freed, and the next level's first LightGlow AddRef'd it). |
| `load` | `0x0005c4f0 LightGlow::Load` | deviation | read in assembly: the renderer kept; GetBool `light_glow_facing`, `light_glow_dynamic`; `light_glow_maxscale`; `light_glow_radius` and `light_glow_map` required; `light_glow_color` to R, G, B with alpha 0x80; FindTexture (slot 16), CreateMaterial(1) (slot 13), the texture binding (slot 15), the render state reset (`0x0003d550`) with bits ((b & ~0x10 \| 0xc) & ~0x400 & ~2) \| 1 \| 0x200 and mask \| 0x123 (slot 4), the quad, the texture's Release, enabled. On failure the original releases the material and keeps the pointer (released again by the destructor); OpenMA forgets it |
| `render` | `0x0005c220 LightGlow::Render` | verified | read in assembly: the quad's material set (mesh slot 6); not facing: the world matrix scaled by (radius, radius, scale); facing: SetPosDir of (camera - position) as floats with up (0, 1, 0); dynamic: d = float(FastLength3), within radius * 50.0f (ordered) the roll float((d * 0.025f + yaw) + pitch) (GetEuler, SetEuler), s = d * 0.013333334f clamped up to 1 and down to the max scale (a NaN at the max), +8 stored twice, the scale (float(s r), float(s r), float(s)); else (radius, radius, scale); the row 3 the position, w 1; the shader's matrix and colour (B, G, R, A); drawn with DrawMeshNoMaterial when the material is 0x3683ec's null, else DrawMesh; the material cleared. OpenMA: a glow without a quad (a copy made without a renderer) draws nothing |
| `LightGlowShader::LightGlowShader` | `0x0005c810` | verified | identity, colour (1, 1, 1, 1), FVF 0x1001, the program 0x346350 (renderer slot 59), held, its reference dropped |
| `LightGlowShader` slots | `0x0005c700` (destructor), `0x0005c780` (slot 0), `0x0005c8b0` (slot 4), `0x0005c710` (slot 5), `0x00011690` (slot 6), `0x0005c970` (slot 7) | verified | the clone and copy as the base's plus the matrix and colour; Apply read in assembly: matrix x the active camera's view-projection (slot 17), transposed, c0-c3; the colour c16 |
| `LightGlowShader::setMatrix`, `setColor` | `0x0005c760`, `0x0005c7a0` | verified | the 16 floats; each byte (FILD) * 0.003921569f stored, r from bits 16-23, g 8-15, b 0-7, a 24-31 |

### Switches and the billboard

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `SwitchNode::SwitchNode` | `0x000581b0` | verified | -1, type 7, "Switch" |
| `SwitchNode::~SwitchNode` | `0x00057f60`, slot 0 `0x00058060` (no Ghidra function; carved), Subject thunk `0x00058050` | verified | `0x00058046` is padding (NOPs) |
| `addChild`, `clone`, `copyFrom` | slots 1, 8, 9: `0x00058020`, `0x00058230`, `0x00057f80` | verified | SceneNode's AddChild then SetActiveFlag(0); a 0x170-byte block and CopyFrom (unchecked); the index only |
| `childCount`, `childBegin`, `childNext` | slots 16-18 `0x00058080`, `0x000580b0`, `0x000580f0` | deviation | mode 1: the selected child once, mode 2: all, other modes nothing (begin leaves the iterator). OpenMA ends the walk when the selection is past the children (a LOD switch without children selects 0, see below) |
| `select`, `setActiveFlag` | `0x00058150 SwitchNode::Select`, `0x00057fb0 SwitchNode::SetActiveFlag` | deviation | on a change: bit 14 cleared on the old subtree and set on the new (through mode-1 children), MarkDirty, slot 29 (false); OpenMA marks nothing for an index past the children. OpenMA (frame rate): after the update the new child's subtree is settled (`settlePreviousWorlds`, see Frame rate below) |
| `settlePreviousWorlds` | (OpenMA) | openma | PLAN 4.11: `SceneNode::settlePreviousWorld` on a node and its mode-1 subtree |
| `SwitchLODNode::SwitchLODNode` | `0x00057de0` | verified | enabled, type 8, "SwitchLOD", 40.0f, 300.0f, 0.1f, no thresholds |
| `SwitchLODNode::~SwitchLODNode` | `0x00057b20`, slot 0 `0x00057bb0`, thunks `0x00057b90`, `0x00057ba0` | verified | |
| `addChild`, `detach` | slots 1, 2 `0x00057d40`, `0x00057d60` | verified | then BuildThresholds; Detach rebuilds this node's own thresholds (SceneNode::Detach first) |
| `clone`, `copyFrom`, `getInterface`, `loadExtra` | slots 8, 9, 10, 39: `0x00057eb0`, `0x00057ad0`, `0x000579c0`, `0x00057d80` | verified | a 0x190-byte block; the three distances and the thresholds (`0x000e99c0`); 1 the render item at +0x170; `first_switch`, `last_switch`, `hysteresis` (" %f") optional, then BuildThresholds |
| `buildThresholds` | `0x00057bd0 SwitchLODNode::BuildThresholds` | verified | read in assembly: cleared; n = children - 1; n > 0: float(first * first); n > 1: 1/first and (1/first - 1/last) stored as floats, the step count FILD'd and stored as a float, each float((1 / (inv - (i / steps) range))²) with the quotient unrounded; -1 becomes 0 with children; no children: -1 |
| `prepare` | render item slot 2 `0x000579f0 SwitchLODNode::SelectLOD` | deviation | read in assembly: enabled only; d² = float((dz dz + dx dx) + dy dy) from the eye; with no thresholds Select(0); h1 = float(h + 1.0f); the first i with d² - h1 t[i] < 0 (ordered): i when it is below -(2 h t[i]) or the current one is neither i nor i + 1, else the current one; none: the last child. Select's OpenMA guard above. OpenMA (frame rate): called in every game frame at RenderScene's place (see Frame rate below), never by a drawn frame between game frames |
| render item slots 1, 3-6 | `0x00011690`, `0x00203230`, `0x00071750`, `0x00011690`, `0x001a9fa0` | verified | true, true, true, true, false |
| `FacingNode::FacingNode` | `0x000582e0` | verified | Object3D's; bits 2 and 8 cleared; type 4; +0x180 0 |
| `FacingNode::~FacingNode` | `0x00058330`, slot 0 `0x000584a0`, thunks `0x00058480`, `0x00058490` | verified | Object3D's |
| `clone`, `copyFrom`, `setRotation` | slots 8, 9, 13: `0x00058350`, `0x00058440`, `0x00058470` | verified | the constructor inlined in a 0x190-byte block, CopyFrom (unchecked; OpenMA also gives the copy the file manager); Object3D's then +0x180; +0x180 bit 0, then SceneNode::SetRotation |
| `render` | render item slot 1 `0x000584c0 FacingNode::Render` | verified | read in assembly: visible only; the active camera (renderer slot 37), its position and Transform (slots 6, 7), GetPosDir for its up; (camera - position) as floats; SetPosDir (`0x001f56e0`); with the rotation set: RotationZ(the node's roll) x the basis; rows scaled by the world scale; row 3 the world position, w 1; SetWorldMatrix, each mesh with DrawMeshWithParams and the accumulated state. OpenMA: the drawn world position (frame rate), no camera draws nothing |

### The Object3D shaders

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `ShadowVolumeShader::ShadowVolumeShader(fvf)` | `0x000592b0` (named ShadowVolumeShader::ShadowVolumeShader) | deviation | read in assembly: the base, 75.0f at +0x1c, the FVF at +0xc, the program 0x346268 for it (slot 59), held, released. +0x10-+0x18, +0x20, +0x24 are left unset (OpenMA 0); Object3D makes it with the FVF 3 |
| `ShadowVolumeShader::ShadowVolumeShader()` | `0x00059200` | verified | the same with 0x1003 and the alpha 0.5f |
| destructor, slots 4-7 | `0x000591a0`, `0x00059290`; `0x00059330` (clone in a 0x28-byte block), `0x000591b0` (copy: the base's, then +0x10-+0x24), `0x00011690`, `0x00059420` | verified | Apply read in assembly: the base's transform constants; c9 (0, float(ext * 0.00013333333f), 1, -1); c80 (x, x, x, 1) with x = float(1 - clamp(r * 0.0006f + 0.97f, 0.99f, 0.999f)) (a NaN at 0.999); c12 (0.1f, 0.01f, 0.1f, alpha); the world matrix (slot 30) inverted, the light direction normalized and rotated by it, c8 = float(d * 7500.0f), w 0 |
| `setLightDirection`, `setExtrusion`, `setRadius`, `setAlpha` | `0x000593f0`; the /OPT:ICF setters `0x00070b40`, `0x00027ba0`, `0x0021b0c0` | verified | +0x10 normalized (`0x00037c50`); +0x1c, +0x20, +0x24 |
| `LightmapPassShader::LightmapPassShader` | `0x00058f40` | verified | read in assembly: the base, +0x10 0, its own AddRef (`0x0002d770`: it starts with one reference), the world size 2048.0f by 2048.0f |
| destructor, slots 4-7 | `0x00058fa0`, `0x00059010`; `0x00035870` (the base's clone), `0x0021cca0` (false), `0x001a9fa0`, `0x00059030` | verified | Apply read in assembly: the world matrix (slot 30) times the camera's view-projection, transposed, c0-c3; the world transposed, c4-c7; c8 (float(1 / size x), 0, float(1 / size z), 1); c16 (1, 1, 1, 1) |
| `setFvf`, `setWorldSize` | `0x00058fb0 LightmapPassShader::SetFVF`, `0x00058ff0 SetWorldSize` | verified | a new program 0x346140 only for another FVF; the statics 0x3683e0, 0x3683dc |

## Frame rate (PLAN 4.11)

Granny is sampled at the game clock (the double 0x364610 as a float,
GrannySetModelClock) by `AnimNode::computeWorldMatrix`, which runs in the
scene update of a game frame; the pose goes into the bone nodes' local
transforms. Drawing does not sample again at a blended time (the plan's
first wording): the bone nodes' world matrices are blended between the last
two game frames like every scene node's (`SceneNode::drawWorld`, unit E07,
as `docs/architecture.md` "Frame rate" describes), which gives the drawn
frames the same in-between poses for the rigid parts the models are made
of and leaves every game-side bone query (the weapons' hardpoints, the
sub-objects' nodes) at the game frame's time. The controls' clocks (Play,
Stop, the completion times, UpdateTransforms' activity clock) are the game
clock too.

The original's cull pass changes what the game reads: `AnimNode::prepare`
wakes a recently animated node (its next scene update samples Granny only
when the node is dirty) and `SwitchLODNode::prepare` selects a child (the
scene's ray and collision queries walk the selected child; MAModSubObject's
damage gate reads bit 14), and SwitchNode::Select runs UpdateTransforms on
the switch at once. RenderScene ran that pass once per frame between
Game::Update and Game::PostUpdate. Since the review the frame driver keeps
it there: a game frame that is drawn (the Original mode) runs RenderScene as
the original did; a game frame that is not drawn runs
`App::prepareScene` at the same place (`SceneMgr::prepareViews`,
`SceneRenderer::prepareView`: each active view's BeginView at alpha 1, the
visible trees collected and walked as CullAndSubmit walks them, preparing
without queueing or drawing, then the App's camera active again); a drawn
frame between game frames culls and draws without preparing
(`SceneRenderer::setPrepareItems(false)` around `App::drawFrame`). Before
the review the prepare ran in the drawn frames only, so the sampling of a
still, animated node and the LOD choice depended on how many frames were
drawn between two game frames and on the blended camera's frustum.

What E10 draws and writes during drawing stays drawing state: the glow's
scale (+8, written by LightGlow::Render and read only by it), the overlay's
sprites, the facing node's and the glow's matrices at the drawn world
position and camera.

A switch's children other than the selected one are not updated (the mode-1
children), so a child selected again (a LOD the camera comes back to, a
damage state) keeps the matrices of its last selection until Select's update
recomputes them. Kept as they were, the previous matrices would make the
next drawn frames blend the child from where it was left: a person that ran
a few metres as its far LOD, shown again as its near one, would be drawn
sliding over from its old place for one game frame (beyond the 10-unit jump
limit it would only be drawn unblended). Select therefore settles the new
subtree after its update: its matrices as they are now are the previous ones
of the game frame its changes belong to (tests/engine/scene
`SwitchNodes.ANewlySelectedChildIsDrawnFromWhereItIsNow`). A select made in
a game frame before its scene update starts the child where the frame
starts, and the update's move is blended from there. A select made after the
scene update, as the prepare pass's SelectLOD is, comes after the update's
move (the game frame ends after all of it, App::gameFrame): the new child
starts at its game-frame matrix, and until the next game frame the drawn
frames show it there, up to one game frame's move ahead of its blended
carrier. That is
left as it is: of the 2210 `.node` files in the retail packages only four
have a SWITCH, the people's LOD switches at 100 units, where one game frame
of a person's run is a pixel or two.

Checked on the retail data with a running level (tests/game/units
`RetailPersonAnimation`): a Mission01 person driven forward walks and then
runs with its animations, the walk's progress following the game clock and
the leg bones posed in every game frame, and the player's 'Mech walks with
the rate ApplyAnimSpeed gives; the drawn frames blend the bones. The
people's `.node` files put their bones in the near LOD only (`first_switch
100`, `last_switch` 200 or 250; the other LODs are single meshes), so beyond
100 units from the camera a person is drawn in one pose, sliding, as the
original draws it (SelectLOD `0x000579f0` takes the camera node's position,
`0x0004c200`, in the cull pass `0x0004ec70`; BuildThresholds `0x00057bd0`
scales nothing).

## Owned elsewhere, replaced or reassigned

| MA | What | Where |
| --- | --- | --- |
| `0x00052340 GetBoneTransformMatrix` | the bone's matrix from the pose | written by the model module (`model::getBoneTransformMatrix`), called by ApplyPoseToBones |
| `0x00059600`, `0x00059650`, `0x000596e0`, `0x00059740`, `0x000597d0`, `0x00059850`, `0x000598e0`, `0x00059930`, `0x000599f0`, `0x00059aa0`, `0x00059af0`, `0x00059b40`, `0x00059b90`, `0x00059c50`, `0x00059d60`, `0x00059e60`, `0x00059ef0`, `0x00059fe0`, `0x0005a0c0`, `0x0005a160`, `0x0005a200` | STLport's sort helpers of the render queue in E10's range | ported by E08 (`engine/core/StlSort.h`, see E08's record) |
| `0x0005b040` | CameraController's destructor | reassigned from E08, ported here |
| `0x00058c00` | AnimControl's constructor (named `maybe__STL__template_fn_58c00`, in no unit's list) | ported here |
| `0x000511c0`-`0x00051300` | the Granny runtime's callbacks | replaced (ma::model, vfs) |

## Missing

| MA | What | Needs |
| --- | --- | --- |
| `0x000111d0 SpriteBatch::Get` | the camera controller's sprite batch (E07's stub) | reassigned from G01 to E06 |

## Summary

verified 119, fixed 3, deviation 18, inferred 1, open 0, openma 5 (146
rows; most rows cover several functions); 5 rows owned elsewhere, replaced
or reassigned; missing 1.

Every function of `local/re/port/units/E10.tsv` is cited in `src/` or in
this record (282 functions: 267 cited in `src/`, 278 in this record, none
in neither; the 15 cited only here are the STL helpers and the padding byte
`0x000512df`). The functions whose floats are stored or compared were read in
assembly (the x87 review list of the unit is empty): SelectLOD,
BuildThresholds, FacingNode::Render, LightGlow::Render and Load, the glows'
quad, LoadLightmapParams, UpdateGlowBounds, LightNode::LoadExtra,
SpotLightNode::LoadExtra, CameraNode::CopyFrom and LookAt,
CameraController::Apply, the three shaders' Apply, the shaders'
constructors, AnimControl's GetProgress, the running test, Play, Stop and
SetSynchPoint, and AnimNode's UpdateTransforms, ProcessTransitions,
SetAnimationWeight, BindBonesByName, BindBones and CloneTree. The tests
check the LOD thresholds and selection with hysteresis, the LOD chosen by
the game frame and not by a drawn frame, the switches'
iteration and bit 14, the lights' loading and lightmap defaults, the glows'
defaults and shader colour, the camera node's setters, copy, controllers and
blended view, the overlay colour, the shaders' state and sharing, the
animation manager's resources on a synthetic file, the controls' settings
and a NaN clock, and playback, stopping, queueing and bone posing against
the model module's own sample; on the retail data, all 30 animations of the
Cougar posing its bones as the model samples them (2610 bone comparisons).

### Review (wave 3c)

An adversarial review read 26 functions again with REA (assembly for every
one, the constants with `read_bytes`): SwitchLODNode's constructor,
BuildThresholds and SelectLOD; LightGlow::Render (FastLength3, the roll and
scale, the store points of +8); AnimControl's Play, Stop, GetProgress, the
running test, SetSynchPoint and LoadSettings; AnimNode's UpdateTransforms,
ComputeWorldMatrix, HasActiveAnimation, ProcessTransitions, StartQueued and
ApplyPoseToBones, with GetBoneTransformMatrix (the model module's);
AnimationMgr::ComputeBasis (the basis vectors pushed to
GrannyComputeBasisConversion); CameraController::Apply (the four `_ftol2`
of the rectangle, the colour clamp); LoadLightmapParams (the key strings,
the field offsets, the `_ftol2` of the halved and three-quarter colours);
CameraNode's ComputeWorldMatrix, InsertController and LookAt;
ShadowVolumeShader::Apply (its six constants); LightGlowShader::SetColor;
LightNode::UpdateGlowBounds (0.0002f). Fixed: GetProgress and the running
test compare by C0 alone (a NaN clock is before the end);
CameraController::Apply returns DrawRect's answer; LightGlow::Render checked
its quad after using it; G07's pending stub for `0x00053d30`
(AnimNode::BindBones, called by MechArmor::DestroyArmLocation on the mech's
node) was left after E10 landed and is now the direct call (PLAN 4.7).
Recorded: ProcessTransitions' endless loop on a second primary start. Moved
(frame rate): the render items' prepare from the drawn frames to the game
frames (above). Left: G03's stub `0x0005bf00` is MAPlayerHUD's slot 23,
an /OPT:ICF body it shares with LightGlow's `enabled` getter, so it waits
for the HUD's unit, not for E10 (the stub sweep after wave 3 re-cited it
with MAPlayerHUD's constructor, 0x00185190, so that G14 finds it).
