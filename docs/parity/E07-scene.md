# Parity record: E07 (scene manager and scene nodes)

## Scope

Unit E07 of the port plan: the scene manager (`SceneMgr`, 0x3c bytes), the
scene-node base classes (`SceneNodeBase`, vtable 0x2ebb4c; `SceneNode`,
vtable 0x2ebb78, 47 slots, 0x160 bytes), the root node (`RootNode`, vtable
0x2ebd00), the node factory and the `.node` loader (`SceneNodeFactory`), the
loaders of the bounding-volume lines of `.bv` files, and the engine's
subject/observer pair (`Subject`, vtable 0x31a9f4; the observer interface
`SceneObserver`, vtable 0x2ebde4; SceneMgr's observer, vtable 0x2ebdec).
Maps: `local/re/maps/scene.md` 1-4, `vtables.md` 7.1, `census.md` 4.10.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/scene/SceneNode.h/.cpp` | 444 / 1068 | M | SceneNodeBase and SceneNode (P); the frame-rate blend (O) |
| `src/engine/scene/RootNode.h/.cpp` | 42 / 40 | P | RootNode |
| `src/engine/scene/SceneNodeFactory.h/.cpp` | 79 / 214 | P | SceneNodeFactory, `.node` loading |
| `src/engine/scene/SceneMgr.h/.cpp` | 206 / 401 | P | SceneMgr, SceneMgrObserver, SceneRenderer::RenderViews (0x501b0) |
| `src/engine/scene/Subject.h/.cpp` | 69 / 29 | P | Subject, SceneObserver |
| `src/engine/scene/VolumeHeap.h/.cpp` | 20 / 29 | P | Volume::operator new (0x4c750) |
| `src/engine/scene/SceneQuery.h` | 92 | P | the query and result records the node slots read and fill (the collision records and the initialisers are E08's) |
| `src/engine/scene/SceneTypes.h` | 48 | O | forward declarations of other units' classes (MaterialRenderState comes from E03's header) |
| `src/engine/scene/Blend.h/.cpp` | 27 / 160 | O | blendTransform, isJump (adapted from OpenMM2) for drawing between game frames |
| `tests/engine/scene/test_scene_{loader,node}.cpp`, `test_retail_scene_nodes.cpp` | 1166 | O | unit tests; `test_retail_scene_nodes.cpp` is gated on `OPENMA_GAME_DATA` (the other tests in the directory are E08's) |

Original address ranges: 0x4b5c0-0x4c6c3, 0x4c750-0x4c7a2, 0x4c7d0-0x4ea35,
0x501b0-0x50a14, 0x50a80-0x50f42, 0x51ff0-0x520a7, 0x203110-0x203207; and
0x4de80/0x4def0 (see below).

Most of what the scene does goes through other units' classes: the volumes,
the spheres, the frustum and the spatial database (E18, `engine/spatial`),
the memory heaps and the per-frame table (E01, `engine/core`), the scene
renderer, the query objects and Object3D (E08), the node types and the
animation manager (E10), the renderer and its lights (E03/E05), the
render-state merge (E05). E01's and E18's landed with wave 1 and are called
directly: the nodes embed E18's `SphereVolume` as their world sphere, own
their `BoundingVolume`, test rays and frusta with E18's tests and are filed
in E18's `SDS`. E08's (the scene renderer, the query objects, Object3D)
landed with wave 2 and are called directly too, as is core's OBB corner
points (0x001f71e0, `Obb::corners`) since it was ported; no pending stub is
left. Before that the others' calls went through `E07Pending.cpp` and
returned neutral values: SceneMgr::Init fails at
`AnimationMgr::InitGranny` (and shuts down cleanly), and a `.node` file loads
only when all its sections are `NODE` (22 of Mission01's 381 trees; a
`3DOBJECT` now stops at its meshes, which the renderer, unit E03, finds). The ported code calls them where
and in the order the original does; the unit that ports a target replaces its
stub.

Two functions the plan classed as STL (`range-inherited from 0x4de40`) are
SceneNode's virtual slot 3 and are ported here: `0x0004de80
SceneNode::UnlinkKeepChildren` (SceneNodeBase slot 3) and `0x0004def0
SceneNode::Unlink` (SceneNode slot 3).

## Functions

### SceneNodeBase and SceneNode

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `SceneNode::SceneNode` | `0x0004e440 SceneNode::SceneNode` | verified | type 2, flags 0x653f, `Transform::SetIdentityEuler`, scale and world scale 1, world identity; the two render states (E05's constructor); the embedded world sphere is E18's `SphereVolume` (`0x001fa8d0` SphereVolumeDefault). OpenMA: the node's creation order (`serial`), which the render queue's sorts compare where the original compares node addresses (E08) |
| `SceneNodeBase::~SceneNodeBase` | `0x0004e110`, `0x0004e160` (deleting) | verified | the children are not freed |
| `SceneNode::~SceneNode` | `0x0004e180`, `0x0004e2d0` (deleting), `0x0004e260` (the Subject's thunk) | verified | Destroyed (2) to the observers, then the volume freed; no detach, no children freed |
| `SceneNode::operator new` | `0x0004b5c0 SceneNode::operator new` | deviation | the "SceneMgr\SceneNode" heap is created on first use with flag 0x1000 (E01's `mem::createHeap`); the memory is the C++ allocator's |
| `SceneNodeBase::addChild` | `0x0004c640 SceneNodeBase::AddChild` | verified | detach from the old parent, slot 5, then the parent |
| `SceneNodeBase::detach` | `0x0004c670 SceneNodeBase::Detach` | verified | |
| `SceneNodeBase::unlink` | `0x0004de80 SceneNode::UnlinkKeepChildren` | deviation | the children go to the former parent in order; without a parent the original dereferences null with children present, OpenMA keeps them |
| `SceneNodeBase::destroyTree` | `0x0004e090 SceneNode::DestroyTree` | verified | the first child n times, then detach and delete |
| `SceneNodeBase::insertChildRaw` | `0x0004e290 SceneNode::InsertChildRaw` | verified | push_back (`0x0004df00`, STLport's insert, replaced by std::vector) |
| `SceneNodeBase::removeChildRaw` | `0x0004e0d0 SceneNode::RemoveChildRaw` | verified | the last entry of the child |
| `SceneNode::addChild`, `detach`, `unlink` | `0x0004cc10`, `0x0004cc40`, `0x0004def0` | verified | MarkDirty first |
| `SceneNode::cloneTree` | `0x0004c0f0 SceneNode::CloneTree` | verified | all children; a child that does not clone destroys the copy |
| `SceneNode::clone` | `0x0004e570 SceneNode::Clone` | verified | a 0x160 node, CopyFrom (slot 9), DestroyTree on failure |
| `SceneNode::copyFrom` | `0x0004e640 SceneNode::CopyFrom` | verified | name, position, rotation, scale, flags, hash, render state, the volume's clone through SetBoundingVolume(v, 0), +0x150, bit 5; not +0x154, not the type. The original copies the Transform's 0x20 bytes only when the source is dirty (its matrix is rebuilt before any read); OpenMA copies it whole |
| `SceneNode::getInterface` | `0x0006bd60` (ICF) | verified | false |
| `SceneNode::load` | `0x0004c5a0 SceneNode::Load` | verified | LoadTransform, LoadExtra, LoadChildren, LoadBoundingVolume (with a .bv), PostLoad |
| `SceneNode::loadTransform` | `0x0004e780 SceneNode::LoadTransform` | fixed | x87: the version test is `fcomp 2.0f` then `jp` to the version 2 path, so only a version below 2 (ordered) takes the `name` key and a NaN version takes the section's (the port first wrote `2 <= version`, which sent NaN the version 1 way); version 2 or more: the section's name (`" [%[^]]"`), else the `name` key; position (slot 12), rot_axis, rot_angle applied when `Math::Abs` > 0.0002f (`fcomps` of a float constant), scale (slot 14); retail-checked on all 2,332 node sections of Mission01 |
| `SceneNode::loadChildren` | `0x0004cef0 SceneNode::LoadChildren` | verified | `num_children " %i"`, `child` lines through LoadNodeFile, then CreateAndLoad of the next sections |
| `SceneNode::loadExtra`, `postLoad` | `0x002134c0`, `0x00011690` (ICF) | verified | true |
| `SceneNode::loadBoundingVolume` | `0x0004cff0 SceneNode::LoadBoundingVolume` | verified | "[name]" section; collidable sets bits 2 and 3, volumecoverschildren bit 12; retail-checked (45 nodes made not collidable, 38 covering their children) |
| `SceneNode::parseBoundingVolume` | `0x0004db60 SceneNode::ParseBoundingVolume` | deviation | strtok(", \t") kind, `_stricmp` sphere/obb, a compound volume from the second line; the original scans past the string when the kind ends the line (OpenMA scans nothing) and leaks the volumes made before a bad line (OpenMA frees them) |
| `SceneNode::parseSphere` | `0x0004d110 Volume::ParseSphere` | verified | `" %f, %f, %f, %f"` = 4, then E18's SphereVolume (`0x001fa7c0`) from Volume::operator new |
| `SceneNode::parseObb` | `0x0004d9c0 Volume::ParseOBB` | verified | 15 floats straight into an OBB (centre, half extents, axis rows), then E18's OBBVolume (`0x001fb320`) |
| `SceneNode::setPosition`, `setRotation`, `setScale`, `setRenderState` | `0x0004c7d0`, `0x0004c800`, `0x0004c850`, `0x0004c8d0` | verified | bit 15 for position and rotation; bit 13 from `Vector3::NearlyEqual(1,1,1, 0.0002f)`; MarkDirty |
| `SceneNode::setPositionChecked` etc. | `0x0004e220`, `0x0004e250`, `0x0004e240`, `0x0004e230` | verified | slots 30-33: slots 12-15, true |
| `SceneNode::childCount`, `childBegin`, `childNext` | `0x0004cc70`, `0x0004d2e0`, `0x0004d2f0` | verified | the iterator is an index (the original keeps a pointer) |
| `SceneNode::testFrustum`, `cullTest` | `0x0004e270`, `0x0004c580` | verified | 2 without bounds; E18's Frustum::ClassifySphere (`0x001f9490`) |
| `SceneNode::find`, `findRecursive`, `findByHash` | `0x0004d310`, `0x0004cc80`, `0x0004d3a0` | verified | the query lower-cased except for the hash; substring (strstr against the unlowered name), exact without case, CRC-32 without case |
| `SceneNode::findAll`, `collectMatches` | `0x0004e3e0`, `0x0004e2f0` | verified | exact compares with case here; the hash mode matches nothing; pre-order |
| `SceneNode::clearBoundingVolume` | `0x0004cda0` | verified | bit 10 set, bit 11 cleared |
| `SceneNode::setBoundingVolume` | `0x0004cd30` | verified | bits 10 (no volume) and 11, MarkDirty, bit 4 of the active descendants = !arg |
| `SceneNode::rayIntersect` | `0x0004d620` | verified | InitRay (E08's `SceneQuery::initRay`), Intersect, *hit = result +8, *length = result +0xc |
| `SceneNode::intersect` | `0x0004d890 SceneNode::Intersect` | verified | collidables-only gate (bits 3 and 4), dispatch, children (active) with the query shortened to the nearest hit unless +0x20 is 0 or bit 12 covers them for types below 3; result +4 = this on a hit |
| `SceneNode::dispatchQuery` | `0x0004d410` | verified | a node without bit 2 under a collidables query: no hit, its sphere decides the descent; else slots 43-46 by type, nothing for other types |
| `SceneNode::queryType0` … `queryType3` | `0x0004d4e0`, `0x0004c4c0` (jumps to slot 43), `0x0004d550`, `0x0004d5c0` | verified | E18's ray/sphere test (`0x001f8f00`) on the world sphere, the volume's slot 5 for type 2 (its detail, result +0x34, is the surface normal at the hit); a hit counts unless at or beyond the length (ordered) from outside |
| `SceneNode::testQuerySphere`, `testQueryVolume` | `0x0004cde0`, `0x0004ce40` | verified | as above; the volume's slot 5 with the detail point when asked |
| `SceneNode::setShadowType`, `shadowType`, `findShadowType` | `0x0004c400`, `0x00105c20` (ICF), `0x0004c460` | verified | to all children; 0; the first non-zero of the active descendants |
| `SceneNode::updateTransforms` | `0x0004c910 SceneNode::UpdateTransforms` | verified | the stats counters 0x3683a4/0x3683a0/0x36839c; bits 5, 6, 15 cleared; recompute = bit 5 or force; Moved (3) for a dynamic root child |
| `SceneNode::updateChildren` | `0x0004c2b0` | verified | force or any child's result |
| `SceneNode::computeWorldMatrix` | `0x0004c9d0 SceneNode::ComputeWorldMatrix` | verified | x87: the world scale products are stored as floats (`fstps`); the fast path (Transform bit 1 and unit scale) through `Matrix4::TransformPoint`, the general one `Matrix4::ScaleRows` and `operator*=`; a root parent is skipped; the render state merge is E05's |
| `SceneNode::updateBounds` | `0x0004d1f0 SceneNode::UpdateBounds` | verified | the volume's Transform and sphere, or Sphere::Set(world position, 0.0002f); merged with the active children with bit 4 (E18's `0x001fa7a0`) |
| `SceneNode::worldTransform`, `inverseWorldMatrix`, the accessors | `0x0004c220`, `0x0004c250`, `0x0004c200`, `0x0004c210`, `0x0004c240`, `0x0004c290`, `0x0004c2a0`, `0x0004c900`, `0x0004c160`, `0x0004c170` | verified | |
| `SceneNode::setName` | `0x0004e740` | verified | name and CRC-32 without case |
| `SceneNode::setVisible`, `setCollidable` | `0x0004c180`, `0x0004c1c0` | verified | bit 0 (and 1), bit 2 (and 3) when the second argument is 1 |
| `SceneNode::setChildrenBoundsFlag`, `setCastShadow`, `setDynamic` | `0x0004c310`, `0x0004c390`, `0x0004c4d0` | verified | active descendants, all descendants, active descendants |
| `SceneNode::markDirty` | `0x0004c540 SceneNode::MarkDirty` | verified | bit 5, then bit 6 up to the first ancestor with 5 or 6 |
| `SceneNode::lacksOwnBounds` | `0x0004c0d0` | verified | |
| `SceneNode::expandAabb` | `0x0004d680 Volume::ExpandAABB` | verified | x87: sphere low corners compared unrounded and stored rounded, high corners rounded before the comparison (`fstps`); OBB corners (core's `0x001f71e0`, pending); compound parts recursively (E18's `0x001f8830`) |
| `SceneNode::accumulateAabb` | `0x0004dae0 SceneNode::AccumulateAABB` | verified | bits 10 clear, 4 and 2 set |
| `SceneNode::computeWorldObb` | `0x0004dd10 SceneNode::ComputeWorldOBB` | verified | x87: dz rounded before halving, centre components rounded; `OBB::SetAxisAligned` |
| `SceneNode::drawWorld`, `drawsBlended`, `drawsOnParent`, `finishGameFrame`, `keepPreviousWorld`, `settlePreviousWorld` | | openma | PLAN 4.11: the world matrix before the first change of the game frame (the frame driver ends a game frame after the whole game frame, App::gameFrame; docs/framerate.md 3.10), blended with OpenMM2's blendTransform; a computation that gives the same matrix is no change (a camera kept dirty by its controllers, recomputed by a view hook after the game frame, keeps blending; docs/framerate.md 3.2); the jump's distance limit raised by twice the node's move in the game frame before (projectiles blend, teleports do not; docs/framerate.md 3.4); a jump (a fan's 133 degrees a game frame) or a first matrix drawn on the parent: world x inverse(parent world) x the parent's drawn matrix, so that it stays with a moving model (the Cougar's fans, a muzzle flash put on a hardpoint; docs/framerate.md 3.11), as it is under the root or under a parent drawn as it is; nothing in the game reads it. `settlePreviousWorld` makes the current matrix where the node starts in the game frame the changes now belong to, with nothing to blend from (drawn on its parent, with no move before it to raise the jump limit), for a subtree a switch selects again after it was not updated (E10's SwitchNode::Select). The game frame is not ended by SceneMgr::update (which does not run while the game is paused, runs twice when two scene managers update in one game frame, and is followed by the effects' update and the Execute pass, whose moves were drawn unblended) but by the frame driver after each whole game frame |
| `blendTransform`, `isJump` (Blend.cpp) | | openma | adapted from OpenMM2 |

### RootNode

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `RootNode::RootNode`, `~RootNode` | `0x00050dd0`, `0x00050e00`, `0x00050e80` (deleting, no Ghidra function), `0x00050e70` (the Subject's) | verified | type 1, the observer at +0x160 |
| `RootNode::insertChildRaw` | `0x00050ee0` | verified | push, UpdateTransforms(true), attach the observer, Added (0) |
| `RootNode::removeChildRaw` | `0x00050ea0` | verified | erase, Removed (1), detach the observer |
| `RootNode::updateRootChildren` | `0x00050e20 RootNode::UpdateChildren` | verified | not the virtual slot (that stays `0x0004c2b0`); the spatial database argument is not used |
| `RootNode::updateBounds` | `0x00011690` (ICF) | verified | the root has no bounds |

### SceneNodeFactory

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `SceneNodeFactory::SceneNodeFactory` | `0x00050240` | verified | renderer, animation manager, flags 0; the file manager is OpenMA's (the original's singleton) |
| `createObject3D` | `0x00050260` | deviation | E08's Object3D and AddMesh; a failed AddMesh destroys the node, and OpenMA clears *out (the original leaves the freed node there); OpenMA gives the node the factory's file manager (its LoadMeshes looks for the shadow meshes) |
| `createCamera` | `0x00050340` | verified | CameraNode (E10) in a 0x180-byte block |
| `createDirectionalLight`, `createPointLight`, `createSpotLight`, `createFakeLight` | `0x000503f0`, `0x000504a0`, `0x00050550`, `0x00050600` | verified | the node (E10) and its slot 49, CreateLight |
| `createByTypeName` | `0x000506b0` | verified | next section; `type " %s"`, 3DOBJECT when missing; `_stricmp` against NODE, 3DOBJECT, ANIMNODE, FACING, SWITCHBASIC, SWITCH, SWITCHLOD, LIGHT (+ `light_type` point, spot, fake) |
| `createAndLoad` | `0x00050a80` | verified | Load (slot 11) with the factory; DestroyTree on failure |
| `loadNodeFile` | `0x00050ae0 SceneNodeFactory::LoadNodeFile` | fixed | Path::Split, PushDir, StreamIO flags 9 (0x89 with factory flag 1), IniFile::Parse (always true), the version rounded to float (`fst`) and refused only below 2.0f (ordered; `jp` passes NaN, which the port first refused), `<name>.bv` through File::Exists and flags 0x89, PopDir; FrameHashTable::Get (E01's) around the opens; retail-checked on Mission01's 381 files (without a renderer, 24 whole trees match `fmt::loadNodeTree` node for node; 357 stop at a mesh, a glow's map or an ANIMNODE's skeleton, which comes through the resource cache, still pending) |
| `loadNodeFileWithFlags` | `0x00050da0` | verified | |
| `parseStream` | `0x001ff000 IniFile::Parse` (fmt's) | verified | GetSize and one Read, the result unchecked |

### SceneMgr and its observer

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `SceneMgr::SceneMgr`, `~SceneMgr` | `0x0004ba60`, `0x0004bde0`; the map's `0x0004e9a0`, `0x0004ea30` | verified | the map at +4 (no reader found) is a std::map; Shutdown when initialised |
| `SceneMgr::init` | `0x0004be50 SceneMgr::Init` | verified | the observer, AnimationMgr + InitGranny, the factory, the global light (renderer +0x98) enabled, SceneRenderer, the root, the two query objects, the sprite batch's renderer; a failure shuts down |
| `SceneMgr::initWithDummySds` | `0x0004c060` | verified | |
| `SceneMgr::shutdown` | `0x0004bd00 SceneMgr::Shutdown` | deviation | the original's order; it also dereferences what a failed Init did not make (the root), OpenMA skips the missing parts and clears the pointers |
| `loadNodeFile`, `createObject3D`, `createCamera`, `createDirectionalLight`, `createPointLight` | `0x0004b620`, `0x0004b630`, `0x0004b640`, `0x0004b650`, `0x0004b660` | verified | the factory's |
| `addToScene` | `0x0004b670` | verified | SetDynamic, root AddChild |
| `update` | `0x0004b6a0 SceneMgr::Update` | verified | +1, ResetStats, mode 2 frozen, AnimationMgr::Update (`0x00071750`, an ICF body returning true), RootNode::UpdateChildren(mode == 1); OpenMA: the game frame for drawWorld is ended by the frame driver (App::gameFrame), not here |
| `render`, `renderViews` | `0x0004b840`, `0x000501b0` (SceneRenderer::RenderViews) | inferred | active cameras (+0x16c) in list order, then the world matrix to identity; the renderer is the SceneRenderer's +0, which `0x0004f8e0` sets to SceneMgr's |
| `prepareViews` | — | openma | PLAN 4.11 (added by E10's review): Render's game half for a game frame that is not drawn, each active camera in list order through `SceneRenderer::prepareView` |
| the shadow, light, fog and renderer settings | `0x0004b6f0`, `0x0004b700`, `0x0004b710`, `0x0004b720`, `0x0004b730`, `0x0004b740`, `0x0004b750`, `0x0004b760`, `0x0004b770`, `0x0004b780`, `0x0004b7e0`, `0x0004b830` | verified | forwards to +0x20, +0x34, +0x08 |
| `setGlobalParams`, `getGlobalParams` | `0x0004b7f0`, `0x0004b810` | verified | 2048.0f at start |
| `collisionNearby`/`queryA`, `collisionPair`/`queryB`, `rayQuery`, `sphereQuery` | `0x0004b7a0`, `0x0004b7b0`, `0x0004b7c0`, `0x0004b7d0` | verified | +0x18 (E08's SceneCollisionQuery, made by `0x000516a0`) and +0x1c (E08's SceneRayQuery, made by `0x00051e00`): the name table's SceneRayQuery/SceneSphereQuery names are crossed (RayQuery runs `0x00051cf0` on +0x1c); both collision entry points return the hit count; `queryA`/`queryB` keep the untyped arguments |
| `rayPick` | `0x0004b890` | verified | result +4 and +8 |
| `collectSegmentNodes` | `0x0004bbd0`; the list helpers `0x0004b940`, `0x0004ba50`, `0x0004b990` | verified | the helpers are STLport's list (std::list); on the retail data with the chase camera's segments in G15's `test_retail_camera_blockers.cpp` (G15-cameras.md, "The blockers on the retail data") |
| `addNode` | `0x0004bb20 SceneMgr::AddNode` | verified | cameras (interface 3) listed; SDS flags 2 for static nodes; the radius >= 512 report (`0x0002fbb0`) is compiled out |
| `removeNode`, `updateNodeInSds`, `unregisterCamera`, `clearCameraList`, `resetStats` | `0x0004ba00`, `0x0004b860`, `0x0004b9c0`, `0x0004b900`, `0x0004c620` | verified | |
| `SceneMgrObserver` | `0x00052060`, `0x00052010`, `0x00052080` | verified | Added, Removed, Moved |
| `SceneObserver` | `0x00051ff0` (its body `0x0018d8c0`) | verified | |
| `Subject` | `0x00203180`, `0x002031b0`, `0x002031e0`, `0x00035d90` (ICF), `0x002031c0`, `0x00203110` | verified | list order; Detach removes every entry; NotifyAll reads the next entry first |
| `volumeOperatorNew` | `0x0004c750 Volume::operator new` (named SceneNode::SetBoundingVolumeFromSphere before) | deviation | Volume::operator new: the "Math\Volume" heap created on first use with flag 0x1000 (E01's `mem::createHeap`); E18's volumes (`BoundingVolume::operator new`, the clones included) allocate through it; the memory is the C++ allocator's |

### Owned elsewhere, not code, or reassigned

| MA | What | Where |
| --- | --- | --- |
| `0x0004c6a0` | out = v * s | core `Vec3::operator*(float)` (cited there) |
| `0x0004bb10` | the query objects' destructor (their vector) | E08's query classes (`delete` in Shutdown) |
| `0x000520a0` | RenderItem's destructor body (vtable 0x2ebdf8) | E08 |
| `0x00203200` | the spatial database interface's destructor body (vtable 0x31aa04) | E18 |
| `0x0004c0c5`, `0x0004c30e`, `0x0004d407`, `0x0004deea` | NOP padding between functions | not code |
| `0x0004c6d0 Vector3::NearlyEqual` | core's, missing there | added to core (`Vec3::nearlyEqual`) |
| `0x00050a20 IniFile::GetFileVersion` | fmt's, private there | made public (`fmt::IniFile::getFileVersion`) |

## Missing

| MA | What | Needs |
| --- | --- | --- |
| `MaterialRenderState` | the stand-in once in `SceneTypes.h` is now unit E03's struct (`engine/render/MaterialRenderState.h`); its constructor (`0x0003d530`) and Merge (`0x0003d570`) are E05's, called directly since E05 landed (as are the global light's slots) | done |
| `dumpState` | the field dump of PLAN 4.5 | core's StateWriter (not there yet) |

## Summary

verified 74, fixed 2, deviation 6, inferred 1, open 0, openma 3 (86 rows;
several rows cover more than one function); 7 rows owned elsewhere, not code
or reassigned; missing 2.
