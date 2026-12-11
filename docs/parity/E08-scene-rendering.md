# Parity record: E08 (scene rendering, the render queue, Object3D, the scene queries)

## Scope

Unit E08 of the port plan: the scene renderer (`SceneRenderer`, 0x50
bytes), the render queue and its sort strategies (`RenderQueue`, 0x40
bytes; `NoSortStrategy`, `FrontToBackSort`, `BackToFrontSort`, `ByMeshSort`
on the abstract base vtable 0x2ec0c0) with STLport's introsort, the
render-item interface (`RenderItem`, vtable 0x2ebdf8), the camera and
animation-control interfaces (vtables 0x2ec108 and 0x2ebe14),
`Object3D` (vtable 0x2ebfe0, 48 slots, 0x180 bytes; its render item 0x2ebfb0
at +0x160, its Subject 0x2ebfcc at +0x14) and the two query objects of the
scene manager (`SceneCollisionQuery`, `SceneRayQuery`, 0x14 bytes each).
Maps: `local/re/maps/scene.md` 4.6, 5, 6, 9, 10; `render.md` 4, 9;
`numerics.md` 7.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/core/StlSort.h` | 243 | P | STLport 4's `std::sort` (introsort) as the executable's instances run it |
| `src/engine/scene/RenderItem.h/.cpp` | 134 / 28 | M | RenderItem, CameraItem, AnimationControl (P); the drawn frame's alpha (O) |
| `src/engine/scene/RenderQueue.h/.cpp` | 156 / 269 | P | RenderQueue, the four strategies |
| `src/engine/scene/SceneRenderer.h/.cpp` | 213 / 626 | P | SceneRenderer, SceneShadowHandler |
| `src/engine/scene/Object3D.h/.cpp` | 170 / 619 | P | Object3D |
| `src/engine/scene/SceneQueries.h/.cpp` | 108 / 278 | P | SceneCollisionQuery, SceneRayQuery, SceneQuery's initialisers |
| `src/engine/scene/E08Pending.h/.cpp` | 136 / 308 | O | the pending stubs (PLAN 4.7) |
| `tests/engine/core/test_stl_sort.cpp`, `tests/engine/scene/test_{render_queue,scene_renderer,object3d,scene_queries,retail_render_queue}.cpp`, `RenderTestNodes.h` | 1589 | O | unit tests; `test_retail_render_queue.cpp` is gated on `OPENMA_GAME_DATA` |

Unit E07's files it changed: `SceneQuery.h` (the collision records, the
triangle of a mesh hit, the initialisers), `SceneTypes.h` (the other units'
classes E08 holds pointers to), `SceneMgr` and `SceneNodeFactory` (E07's
stubs into E08 replaced by the real calls), `E07Pending` (those stubs
deleted). Core: `Vec3::lengthSquared` (`0x00053e50`).

Original address ranges: 0x4ea40-0x501a1, 0x513f0-0x51fee, 0x520b0-0x520ff,
0x53e00-0x566b7, 0x5a2a0-0x5b096, 0x1a88f0-0x1a88f5 (125 functions); and the
sort helpers 0x59600-0x5a25f the plan's ranges give unit E10 (see "Owned
elsewhere").

What E08 draws goes through other units' classes: the renderer, its camera
and its lights (E03), the meshes and their vertex and index data (E04), the
materials and the render-state merge (E05), the 2D layer and the debug
drawing (E06/G01), the camera and light nodes and the two vertex shaders
(E10). The renderer and its camera's slots are called directly since E03
landed, and the meshes and their vertex and index data since E04 landed
(without unit E05's vertex buffer pool a mesh has no vertices to draw); the
others go through `E08Pending.cpp` (and E07's stubs for
MaterialRenderState's constructor and the sprite batch) and return neutral
values. Since E10 landed the camera and light nodes and the two shadow
shaders are called directly; a camera node made without a renderer (tests)
has no camera: the view then culls against a frustum of zero planes (every
bounding sphere intersects it), has an empty viewport and a zero near plane
(OpenMA, `SceneRenderer.cpp`'s camera helpers); a mesh has no data. What the unit decides itself runs:
the culling, the queue's lists, sorts and order, the shadow techniques and
their render states, the queries. Since E10 landed the scene manager's Init
gets past `AnimationMgr::InitGranny`; without a renderer it still fails at
the ambient light, and the tests drive the scene renderer directly.

Frame rate (PLAN 4.11): culling, the queue's classification and the shadow
choices use the game frame's state. The render items draw the world matrix
blended by the drawn frame's alpha (`RenderItem::drawnWorld`, which is
`SceneNode::world()` at alpha 1, so Original 30 Hz is the original's), and
the queue's distances use the blended positions (draw order only). Nothing
the renderer computes feeds back into a game frame.

## Functions

### SceneRenderer

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `SceneRenderer::SceneRenderer` | `0x0004f8e0 SceneRenderer::SceneRenderer` | verified | +0xa 0, +0xc null, max type 2, 250.0f, 350.0f, colour (10, 10, 10, 255), angle 0x3f060a92, the vectors empty, the renderer, +8 and +9 false, the queue (`0x000563b0` on the SceneMgr), the shadow material |
| `SceneRenderer::~SceneRenderer` | `0x0004f9b0 SceneRenderer::~SceneRenderer` | verified | the queue and the handler (slot 0 with 1) deleted; the shadow material is not released (as in the original) |
| `SceneRenderer::createShadowMaterial` | `0x0004f540` (named InitShadowResources) | verified | renderer slot +0x34 (type 0) into +0x30; render state: constructor and reset (E05), bits: `&~2 \| 1 \| 0x200`, `&~0xc \| 0x10`, `&~0x400`; mask `\| 0x123`; material slot 4 |
| `SceneRenderer::renderView` | `0x00050080 SceneRenderer::RenderView` | verified | x87: no float arithmetic (the Z biases are 0.0f immediates). Read in assembly: BeginView (camera slot 47), visible cleared, CollectVisible with the camera's frustum (mgD3DCamera slot 11), +0x4c cleared, SubmitVisible, Z bias 0, FindShadowLight, Flush(light, 0); with a light, shadows on and (type + mode-4) != 1: Clear(stencil, 0, 1.0f, 0), FlushSortedAlpha when +0xa, Z bias 0, RenderShadows; Z bias 0, FlushSortedAlpha unless +0xa, Z bias 0, DebugPass when +0x4c, EndView (slot 48) |
| `SceneRenderer::collectVisible` | `0x0004fa30 SceneRenderer::CollectVisible` | verified | +0x40 cleared, the database's QueryFrustum (slot 4), each node with CullTest (slot 20) != 0 appended; returns the count |
| `SceneRenderer::submitVisible` | `0x0004f070 SceneRenderer::SubmitVisible` | verified | CullAndSubmit(node, camera, false) in order |
| `SceneRenderer::cullAndSubmit` | `0x0004ec70 SceneRenderer::CullAndSubmit` | verified | x87: no float stores; the frustum test is E07's/E18's (`(nz cz + ny cy) + nx cx + d` unrounded). Read in assembly: traverse bit 1, the frustum fetched per node, CullTest unless `inside` (2), 0 culls the subtree; bit 0: GetInterface(1), Prepare(frustum, camera's local position +0x30), Submit; the accumulated render state's bits 11-12 (`shl 19; sar 30; & 3`) set +0x4c whether or not the node gave an item; children (mode 1) with inside = (result == 2) |
| `SceneRenderer::findShadowLight` | `0x0004ea40 SceneRenderer::FindShadowLight` | verified | the root's active children: type 6, bit 0, light kind (slot 47) 2 |
| `SceneRenderer::renderShadows` | `0x0004fc70 SceneRenderer::RenderShadows` | verified | x87: the offset's components stored as floats before Math::FastLength3(dx, dy, dz); the distance `len - r * 0.7f` (0x2eba1c) stored as a float (`fstp`); comparisons ordered (`test ah,5; jp` for < 350, `test ah,0x41; jz` for > 250). Mode 4 first draws the visible volumes; the clamped light direction; per caster: its first descendant shadow type, technique 1, and when type > 1 and distance < +0x18: 2 when (type + mode-4) == 2, the caster's type is 2 or distance > +0x14, else 3 when the type (asked again) is 3; the handler (+0xc slot 1) sees every caster and may take it; the volumes depth-fail, or, with the camera along the light, depth-pass with those the camera stands in depth-fail; the projected shadows; the shadow rectangle (colour writes on, Z off, stencil on, LESS against 0, ops 0/0/0, cull CCW, mgD3DCamera slot 10's viewport, SpriteBatch DrawRect with +0x1c and +0x30); Z writes and Z on, stencil off, Z less-equal |
| `SceneRenderer::renderShadowVolumes` | `0x0004f1e0 SceneRenderer::RenderShadowVolumes` | verified | nothing for an empty list; colour and Z writes off, stencil on; +0x24 = the clamped direction of the light's Transform; cull CW, stencil ALWAYS, Z GREATER, INCR/KEEP/1, the trees; cull CCW, DECR/KEEP/1, the trees again; colour and Z writes on, stencil off |
| `SceneRenderer::renderShadowCasters` | `0x0004faf0` (named RenderShadowCasters) | verified | as above with Z LESS, DECR on the back faces and INCR on the front; a caster whose sphere the camera ray hits goes to the list instead (checked again before the second pass) |
| `SceneRenderer::renderProjectedShadows` | `0x0004f5b0` (named RenderProjectedShadows) | verified | x87: h = y + 0.2f (0x2ebc6c) unrounded; `-(m12 h)` stored (`fst`) into +0x30 and +0x38, h into +0x34: the original shifts x by the projection's z term too (kept). States: colour and Z writes off, stencil on, Z bias 75.0f, Z and stencil LESSEQUAL, INCR/KEEP/0, no culling; Z bias 0, writes on, stencil off; no early exit for an empty list |
| `SceneRenderer::renderVisibleShadowVolumes` | `0x0004f300` (named ShadowHelper_4f300) | verified | per node: no culling, Z bias 100.0f; two MaterialRenderStates constructed (E05), the saved one the accumulated state, the modified one mask `\| 0x163`, bits `(&~0x14 \| 8) &~0x400 &~2 \| 1 \| 0x200`, alpha 0.5f, the saved scale; slot 33 and UpdateTransforms(true); the tree with `visible`; Z bias 0; the saved state back through slot 33 (it becomes the node's own) and UpdateTransforms(true) |
| `SceneRenderer::renderProjectedShadowTree` | `0x0004eab0` (named ForEachRenderable_10) | verified | traverse bit; render item slot 4; children (mode 1) |
| `SceneRenderer::renderShadowVolumeTree` | `0x0004eb30` (named ForEachRenderable_0c) | verified | traverse bit; render item slot 3 with +0x24, +0xa, `visible`; children (mode 1) |
| `SceneRenderer::isCameraInShadow` | `0x0004f0b0` (named IsShadowVisible) | verified | x87: the start: x = float(float(2 kx) + px), y = float(py + 2 ky) unrounded, z = float(pz + 2 float(kz)), k = the direction (GetPosDir, normalized) times the near distance (mgD3DCamera slot 9); Ray::Set to -lightDir; InitRay of 250.0f with type 0; the node's Intersect |
| `SceneRenderer::isCameraAlignedWithLight` | `0x0004ed80` (named IsLightAboveAngle) | verified | x87: the dot `(bz az + bx ax) + by ay` stored as a float; cos(1.0471976f) (`0x001f5a70` Math::Cos) stored once in a static (0x3683b0, guard 0x3683b4), ulp-level (FCOS); `test ah,0x41; jnz` = dot > limit. False with +0xa or +9; both directions from GetPosDir, y zeroed, normalized |
| `SceneRenderer::shadowProjection` | `0x0004f420` (named ShadowHelper_4f420) | verified | 1.0f / y unrounded; `-(x inv)` and `-(inv z)` stored; the rest identity but m11 = 0 |
| `SceneRenderer::clampedLightDir` | `0x0004eeb0 GetClampedLightDirFromNode`, `0x0004ef70 GetClampedLightDir` | verified | x87: limit + pi/2 (0x2ebc70) unrounded, compared and stored only when below the pitch; ordered comparisons (`test ah,0x41`, `test ah,5; jp`). GetEuler (yaw, pitch, roll), a fresh Transform's SetEuler (`0x001f56c0`), GetPosDir's direction |
| `SceneRenderer::debugPass` | `0x0004f850 SceneRenderer::DebugPass` | verified | world matrix identity; colour bytes (0xff, 0xff, 0x32, 0x80) |
| `SceneRenderer::debugDrawNode` | `0x0004f790` (named DebugDrawNode) | verified | bits 3 and 4; mode = render state bits 11-12; with bit 2 the volume; children unless bit 12 or a root child in mode 1 |
| `SceneRenderer::debugDrawNodeVolume` | `0x0004f6c0` (named ShadowHelper_4f6c0) | verified | mode 0 nothing; 1 a root child's culling sphere (false); 2 a SphereVolume of the volume's world sphere (`0x001fa7c0`); 3 the volume |
| `SceneRenderer::debugDrawVolume` | `0x0004f4a0` (named ShadowHelper_4f4a0) | verified | an OBB's world box, a compound's parts (`0x001f8830`), else the world sphere with 8 segments (RenderHelper, G01/E06) |
| `setShadowsEnabled`, `setShadowMode`, `setShadowDistances`, `setLightmapPassEnabled`, `areShadowsActive`, `setShadowColor` | `0x0004ebc0`, `0x0004ebd0`, `0x0004ec10`, `0x0004ec30`, `0x0004f030`, `0x0004f050` | verified | mode 4 = type 3 with +9; the flag into +0xa; the colour copied byte by byte (2, 1, 0, 3) |
| `SceneRenderer::setShadowHandler` | `0x0004ec40` (named SetHelper) | deviation | a former handler is deleted (slot 0 with 1); OpenMA does not delete it when the same one is given again (the original would free it and keep the pointer) |
| `SceneRenderer::setMaxShadowAngle` | `0x0021b390` (an /OPT:ICF setter of +0x20; SceneMgr `0x0004b740`) | verified | true; E17 ports the shared body as MoeAIBrainRoot::attach |
| `SceneShadowHandler` | (the game's helper at +0xc, slots 0 and 1) | inferred | the interface from the two calls the renderer makes; its implementations are the game's |

### RenderQueue and the strategies

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `RenderQueue::RenderQueue` | `0x000563b0 RenderQueue::RenderQueue` | verified | enabled, reservations 1024/1024/256, strategies in index order, index 3 |
| `RenderQueue::~RenderQueue` | `0x00055f00`, `0x00055fd0` (unwinding thunk) | deviation | the lists cleared, disabled; the strategies are freed with the vector (the original frees only the vector) |
| `RenderQueue::submit` | `0x000560b0 RenderQueue::Submit` | verified | x87: the offset stored as floats, `(dz dz + dx dx) + dy dy` unrounded, stored as the item's float. Disabled or bit 9: drawn at once (slot 1); Object3D (type 3): mesh count, GetMesh(0) (AddRef) released at once; others 100 and null. OpenMA (frame rate): the blended positions, the world matrices' at alpha 1. OpenMA: the item also keeps the first mesh's serial (`keySerial`, 0 without one) for `ByMeshSort` |
| `RenderQueue::addItem` | `0x00056030 RenderQueue::AddItem`, `0x00055fe0` (push_back) | verified | slot 6 transparent; else with +0x2c and shadow type 5 the lightmap list; else opaque |
| `RenderQueue::flush` | `0x000558b0 RenderQueue::Flush` | verified | x87: zbias + 16.0f (0x2ec0bc) stored as the argument (`fstp`). Read in assembly: the strategy's Sort; type 10 held (the last one kept), the others drawn; the list cleared (`0x000513f0`); the lightmap pass: the light off (slot 48) and UpdateTransforms(true), the global light colour saved and set to (0x80, 0x80, 0x80, 0xff), the items drawn, GetGlobalParams and LightmapPassShader::SetWorldSize (E10), Renderer::Get (E03): Z bias +16, Z LESSEQUAL, Z writes off, stencil on (mode and enable), stencil GREATEREQUAL, DECR/KEEP/1, slot 5 of each, then Z writes and Z on, stencil off, Z LESSEQUAL, the bias back, the colour back, the light on and updated, the list cleared; the held terrain drawn |
| `RenderQueue::flushSortedAlpha` | `0x000565b0 RenderQueue::FlushSortedAlpha` | verified | a BackToFrontSort of its own; drawn; cleared |
| `RenderQueue::setLightmapPassEnabled` | `0x000556f0` | verified | +0x2c |
| `renderItemOf` (RenderQueue.cpp) | (inline GetInterface(1) calls) | deviation | an item the node does not give is skipped (the original calls through null; every queued node gave one) |
| `NoSortStrategy` | `0x000561b0`, slot 0 `0x00011b30` (ICF, nothing) | verified | "No sorting" |
| `FrontToBackSort` | `0x00056230`, slot 0 `0x0005afe0`, `0x0005aef0`, `0x0005a2a0` | verified | "Front to back"; `a < b` on the distance |
| `BackToFrontSort` | `0x000562b0`, slot 0 `0x0005b000`, `0x0005af40`, `0x0005a320` | deviation | "Back to front"; the difference stored as a float, Math::Abs below 0.001 (the double 0x2eca58) compares the node addresses (`cmp; seta`: the higher first), else `a > b` (`test ah,0x41; jz`). OpenMA compares the order the nodes were made in instead (`SceneNode::serial`: the later first; inferred, the console's heap layout is not reproduced). The console's heap gave the same addresses in every run; the host's allocator does not, so ties were broken differently in every run and on each backend: an explosion's emitters, at their sequencer's one position, blended in another order (DES_RiverCity, an input recording's game frames 1505-1535: two Vulkan runs differed by up to 125 per channel in a pixel, Vulkan and OpenGL by up to 0.5 mean; with the serial, identical) |
| `SceneNode::serial` | | openma | the creation order the two sorts compare in place of addresses |
| `ByMeshSort` | `0x00056330`, slot 0 `0x0005b020`, `0x0005af90`, `0x0005a3d0`, `0x00059600` | verified | "By mesh"; the count (`setl`), the key (`setc`), the distance (`test ah,5; jnp`); the key is the first mesh's address. OpenMA compares the first mesh's creation order (`mgMesh::serial`, `RenderQueueItem::keySerial`, 0 for none as the null address is the lowest) instead, for the reason `BackToFrontSort` gives: items still group by mesh, and the groups come in the same order in every run (inferred order, as above) |
| `stlport::sort` and its helpers | `0x0005aef0`/`0x0005af40`/`0x0005af90`, `0x0005ab30`/`0x0005ac30`/`0x0005ae40`, `0x0005a770`/`0x0005a7c0`/`0x0005a810`, `0x0005a470`/`0x0005a4d0`/`0x0005a530`, `0x0005a860`/`0x0005a920`/`0x0005aa20`, `0x0005a590`/`0x0005a630`/`0x0005a6d0`; E10's range: `0x000596e0`, `0x00059740`, `0x000597d0`, `0x000598e0`, `0x00059aa0`, `0x00059af0`, `0x00059b40`, `0x00059b90`, `0x00059c50`, `0x00059d60`, `0x00059850`, `0x00059930`, `0x000599f0`, `0x00059e60`, `0x00059ef0`, `0x00059fe0`, `0x00059650`, `0x0005a0c0`, `0x0005a160`, `0x0005a200` | verified | depth limit 2 floor(log2 n); median of (first, middle, last - 1) copied as the pivot; unguarded partition; partial_sort (make_heap, the pops, sort_heap) at depth 0; partitions down to 16 elements, then insertion sort of the first 16 and unguarded insertion of the rest. Checked against an independent reference on keys with ties and on a median-of-three killer input (the heapsort path) |

### Object3D

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `Object3D::Object3D` | `0x00054eb0 Object3D::Object3D` | deviation | type 3, renderer, empty meshes, no shadow mesh, +0x178 false, shadow type 2; the shared materials made (0x3683d4 by `0x00053e70`, 0x3683d8 by `0x00054530`) or AddRef'd (slot 13); the shadow shaders made in "GraphRend\VertexShaders" (flag 0x1000; ShadowVolumeShader(3), LightmapPassShader, E10) and AddRef'd (slot 2) every time; OpenMA skips the AddRef of a shader not made (the original calls through null). The heap is E03's `vertexShaderHeap()` (the same global 0x367638); a node of a scene without a renderer (E07's SceneMgr allows one in OpenMA) makes no materials |
| `Object3D::~Object3D` | `0x000550b0 Object3D::~Object3D`, `0x00055320` (deleting), `0x00055090`, `0x000550a0` (the Subject's and the render item's thunks), `0x001a88f0` (jump thunk) | deviation | each mesh and the shadow mesh released (slot 29); each shared resource: its count read (materials slot 12, shaders slot 1), released, cleared at 1; OpenMA skips a resource not made |
| `Object3D::releaseSharedResources`, `forgetSharedResources` | (none) | openma | the soft relaunch (G01's teardown; the original's process ends holding them): the lightmap-pass shader's reference to itself from its construction (`0x00058f40`), which the last Object3D's release never reaches, is released while the renderer exists (as an Object3D's own release: cleared at 1); once the World and the renderer are gone the four shared pointers (0x3683cc-0x3683d8) are dropped, their objects gone with their last holder or the renderer, so that the next boot's first Object3D makes them again. |
| `Object3D::clone` | `0x00055270 Object3D::Clone` | verified | a new Object3D with the renderer, CopyFrom (result not checked) |
| `Object3D::copyFrom` | `0x00055340 Object3D::CopyFrom` | verified | the node's CopyFrom, the renderer, the meshes appended (a mesh whose slot 30 says so cloned through slot 1, the others AddRef'd), the shadow mesh shared and AddRef'd, the source's slot 28 into this slot 27; OpenMA also copies the file manager |
| `Object3D::getInterface` | `0x0020e410` (an /OPT:ICF body, E12's range) | verified | id 1: the render item (+0x160); others false |
| `Object3D::clearBoundingVolume` | `0x00054ca0 Object3D::ClearBoundingVolume` | verified | the node's, then (bit 11 clear) the box, bit 11 cleared |
| `Object3D::setShadowType`, `shadowType` | `0x00053e20`, `0x00053e40` | verified | kept, then SceneNode's (the children) |
| `Object3D::loadExtra` | `0x00053e00 Object3D::LoadExtra` | verified | slot 47 |
| `Object3D::postLoad` | `0x00054ce0 Object3D::PostLoad` | verified | bit 10 set and bit 11 clear: the box |
| `Object3D::queryType3` | `0x00054ba0` (named QueryType3) | verified | TestQuerySphere (no fill) into *descend; TestQueryVolume (no fill); IntersectMeshes |
| `Object3D::loadMeshes` | `0x000554d0 Object3D::LoadMeshes` | verified | `num_meshes` (" %i"), `mesh` lines (` "%[^"]`), renderer slot +0x24 (E03's `findMesh`; OpenMA: a scene without a renderer finds no mesh), AddMesh(true); "shadow/" + name through File::Exists, found: +0x174, the shadow material (slot 6) and shader (slot 7), shadow type 3; the mesh released; FrameHashTable::Get around; a missing count or line fails (the report `0x00011a10` is compiled out); one mesh of 4 vertices (slot 17) sets +0x178. The file manager is OpenMA's (the factory's) |
| `Object3D::render` | `0x00053ed0 Object3D::Render` | verified | the world matrix (renderer slot +0x74), each mesh with +0xc0 (slot +0x7c). OpenMA (frame rate): the blended matrix, the current one at alpha 1 |
| `Object3D::renderShadowVolume` | `0x00054070 Object3D::RenderShadowVolume` | verified | false without a shadow mesh; bits 0 and 8, not a quad, and (transparent or visible or not IsTransparent); the shader's light direction, extrusion, radius (+0xe4); visible: opacity 0.1f, drawn with +0xc0; else the own state's field (bits 5-6) forced to 1 with mask bit 2, opacity 0.5f, drawn plainly (slot +0x80), the field back. OpenMA: the blended matrix |
| `Object3D::setShadowExtrusion` | `0x00054000` (named ShadowVolumeSide) | verified | x87: -y stored as a float; `(y + r * 1.5f) / -y` unrounded (0x2ebfac), stored when > 0 (`test ah,0x41`), else 0; the shader's +0x1c. OpenMA: the drawn position |
| `Object3D::renderProjectedShadow` | `0x000541c0 Object3D::RenderProjectedShadow` | verified | bits 0 and 8, not a quad, not transparent; world x projection (`0x001f6830`); each mesh with the projected-shadow material, its own material back and released |
| `Object3D::renderLightmapPass` | `0x00053f10 Object3D::RenderLightmapPass`, `0x00053f40` (its loop) | deviation | per mesh: material and shader saved, the renderer's helper material, the vertex data's FVF to the lightmap shader, the shader set, drawn with +0xc0, material and shader back, the three released; OpenMA checks the saved material and the helper for null (the original releases them unchecked) |
| `Object3D::isTransparent` | `0x00054280 Object3D::IsTransparent` | verified | +0xc0 mask bit 1 with blend mode (bits 2-4) 3, 4 or 2; else the first mesh's material's state, the material released |
| `Object3D::mesh` | `0x00054310 Object3D::GetMesh` | verified | AddRef'd (slot 28) |
| `Object3D::addMesh`, `removeMesh` | `0x00055450 Object3D::AddMesh`, `0x00054bf0` | verified | appended and AddRef'd / erased and released; with the flag and bit 11 clear the box, then bit 11 cleared |
| `Object3D::computeBoundsFromMeshes` | `0x000548d0 Object3D::ComputeBoundsFromMeshes` | verified | x87: the corners take a mesh's value unless already beyond it (NaN takes it: `test ah,5; jnp` / `test ah,0x41; jz`); centre x from the stored sum, z and y from the unrounded sums, y's half kept unrounded (`fst`) for its extent; OBB::Set with the world axes; OBBVolume in "Math\Volume" |
| `Object3D::intersectMeshes` | `0x000545e0` (named IntersectMeshes) | verified | x87: the inverse world matrix (TransformPointInPlace, RotateByMatrix3), the direction normalized, 1/len stored, the length scaled unrounded and stored; with more than one mesh each mesh's sphere (centre x and y from unrounded sums, z from the stored sum; radius SqrtClamped of the stored squared diagonal, halved and stored) must take the ray; the nearest (or first) hit; back to world: the distance times the stored reciprocal, the triangle through the world matrix, the normal (v2 - v0) x (v1 - v0) with a.y unrounded, normalized |
| `Object3D::intersectMesh` | `0x00054350` (named Helper_54350) | deviation | x87: an empty box (`(dz dz + dy dy) + dx dx < 1e-6f`) misses; vertices locked (1), indices locked; Math::RayMeshIntersect (E18's `rayMesh`) with the primitive count, 3 or 1 indices a primitive (index count / primitive count == 3), the vertex count and stride; a hit nearer than the length fills +0xc, the triangle and (details) the normal; unlocks and releases. OpenMA: no division by a zero primitive count, no test without mesh data |
| `Object3D::createProjectedShadowMaterial` | `0x00053e70` (named CreateShadowVolumeMaterial) | verified | the name was crossed: this material draws the projected shadows. Type 0; mask `\| 0x21`; bits `&~2 \| 1 \| 0x200` |
| `Object3D::createShadowVolumeMaterial` | `0x00054530` (named CreateProjectedShadowMaterial) | verified | the name was crossed. Type 0; the material's own state (slot 5): bits `&~0x18 \| 4 \| 0x400`, then `&~2 \| 1 \| 0x100`, mask `\| 0x113`; colour (1, 1, 1, 0x80) (slot 6) |

### Interfaces

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `RenderItem` | `0x000520b0` (slot 0), `0x000520a0` (its body); slots 3 and 5 the ICF bodies `0x00203230`, `0x00011690` | verified | 7 slots: destructor, Render, Prepare, RenderShadowVolume, RenderProjectedShadow, RenderLightmapPass, IsTransparent |
| `CameraItem` | `0x000566b0` (the destructor's body) | verified | one slot; CameraNode's (E10, its thunk `0x000566c0`) |
| `AnimationControl` | `0x000520e0` (slot 0), `0x000520d0` (its body) | verified | 15 slots, all but the destructor pure; the parameter types are AnimNode's (E10 settled them: PlayAnimation takes the loop count, the primary flag and the synch point; the progress is left unrounded) |
| `RenderItem::drawAlpha`, `setDrawAlpha`, `drawnWorld` | — | openma | the drawn frame's alpha (PLAN 4.11); `drawnWorld` is the world matrix at alpha 1 |
| `SceneRenderer::prepareView`, `prepareItems`, `setPrepareItems` | — | openma | PLAN 4.11 (added by E10's review, see E10's record "Frame rate"): RenderView's culling and preparing alone (BeginView at alpha 1, CollectVisible, the CullAndSubmit walk preparing without queueing) for a game frame that is not drawn; CullAndSubmit prepares only while `prepareItems()` is true, which the frame driver turns off around a drawn frame between game frames, so that the LOD choice and the animation wake-up happen in game frames only |

### The query objects

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `SceneQuery::initRay` | `0x00051f70` (named InitRay) | verified | the 6 floats copied, the length, nearest, no exclusion, type 2, no details, no filter, collidables only |
| `SceneQuery::initRayFiltered` | `0x00051fb0 SceneQuery::InitRayFiltered` | verified | the same with the filter |
| `SceneCollisionQuery::SceneCollisionQuery` | `0x000516a0` (named SceneRayQuery::SceneRayQuery) | verified | sds, root, 256 reserved |
| `SceneCollisionQuery::testSpheres` | `0x00051740` | deviation | bits 3 and 4 on both; the world SphereVolumes' slot 4 (precise 0); a recorded hit: +4/+8 the request's A and the node, +0x10/+0x14 B, the direction A - B (`0x000300e0`) when contacts are wanted; returns 1. The fields the original leaves as its stack had them (+0, +0xc, +0x18, the direction without contacts) are zero |
| `SceneCollisionQuery::testVolumes` | `0x00051820` | deviation | bit 2, bit 10 clear, bit 4 on both; the static contact vector (0x3683bc) cleared when wanted; the volumes' slot 4 (precise for types above 1); one hit per contact: +0xc 0, +0x18 the contact's volume, its direction. As in testSpheres, the record's +0x00 is never written by the original (its stack as it was); it is zero here |
| `SceneCollisionQuery::testTrees` | `0x000519e0` | verified | spheres first; a side with children (no bit 12, not forced) descends: its own volume (bit 10 clear, bit 4) first as a leaf, then each active child; A before B; two leaves test the volumes; without findAll the first hit returns |
| `SceneCollisionQuery::queryPair` | `0x00051bb0` | verified | type 0 spheres (recorded), 1-2 the trees, else 0 |
| `SceneCollisionQuery::queryNearby` | `0x00051c00` | deviation | bits 3 and 4; the database's QueryHandle (slot 7) of +0xf8; the request copied, each candidate as B; the sum. OpenMA returns 0 for a node without a handle (the original dereferences it) |
| `SceneRayQuery::SceneRayQuery` | `0x00051e00` (named SceneSphereQuery::SceneSphereQuery) | verified | sds, root, 256 reserved |
| `SceneRayQuery::run` | `0x00051cf0 SceneRayQuery::Run` | verified | the database's QueryRay (slot 6, the length as a float); the query copied after; exclusion, filter (slot 0), Intersect (slot 26); a hit shortens the copy's length unless the first is enough; result +0 = the query's type on a hit |
| `SceneRayQuery::runAll` | `0x00051ec0` (named SceneSphereQuery::Run) | verified | the original query each time, never shortened; one result record for all candidates; inserted by distance |
| `SceneRayQuery::insertByDistance` | `0x00051e60`, `0x00051dd0` (the list node) | verified | before the first entry at the same or a greater distance (`test ah,0x41; jnp`: ordered), else at the end |

## Owned elsewhere, replaced, or reassigned

| MA | What | Where |
| --- | --- | --- |
| `0x00051440`, `0x00051480`, `0x000514b0`, `0x000514e0`, `0x0005167a`, `0x00051700` | STLport `vector<SceneCollisionHit>` (deallocate, uninitialized copy and fill, insert overflow, its unwinding, push_back) | replaced by `std::vector` |
| `0x000513f0`, `0x00055700`, `0x00055fe0`, `0x00055fd0` | STLport `vector<RenderQueueItem>` (erase to the end, deallocate, push_back) and the strategy vector's unwinding thunk | replaced by `std::vector` |
| `0x00051dd0` | STLport `list<SceneQueryResult>` node | replaced by `std::list` |
| `0x00053e50` | Vector3::LengthSquared (`(x x + y y) + z z` unrounded), called by the game | core: `Vec3::lengthSquared` |
| `0x0005b040` | CameraController::~CameraController (vtable 0x2eca60; the class, its constructor `0x0005b150` and deleting destructor `0x0005b1a0` are E10's) | reassigned to E10, ported there |
| the sort helpers in E10's range (see the strategies) | STLport's sort instances for the render queue | ported here by `stlport::sort`; E10 should not port them again |
| `0x0020e410` | GetInterface (an /OPT:ICF body in E12's range) | written as `Object3D::getInterface` |
| `0x0021b390` | the +0x20 setter (an /OPT:ICF body E17 ports) | written as `SceneRenderer::setMaxShadowAngle` |

## Missing

| MA | What | Needs |
| --- | --- | --- |
| the pending stubs (`E08Pending.cpp`) | RenderHelper::Get (`0x00011900`, reassigned from G01 to E06) | the owning unit replaces its stub (E04's, E05's, E06's and E10's were replaced) |
| the retail draw-order check against the original | the queue's order is checked between runs and against the original's formulas, not against the running game | a reference dump from the original |

## Summary

verified 68, fixed 0, deviation 10, inferred 1, open 0, openma 2 (81 rows;
several rows cover more than one function); 8 rows owned elsewhere,
replaced or reassigned; missing 2.

Review (E08 reviewer): every function of `local/re/port/units/E08.tsv` is
cited in `src/` except `0x0005b040` (reassigned to E10 above; the check is
`local/work/E08/coverage.py`). A second reading against the assembly of the
four functions of the x87 review list (CullAndSubmit, IsLightAboveAngle,
RenderView, RenderQueue::Flush) and of RenderShadows, IsShadowVisible,
GetClampedLightDir, ShadowHelper_4f420 and RenderProjectedShadows,
RenderShadowVolumes, RenderShadowCasters, the visible volumes
(`0x0004f300`), CollectVisible, FindShadowLight, DebugDrawNode, the constructor and
InitShadowResources, RenderQueue::Submit, AddItem and FlushSortedAlpha, the
front-to-back introsort loop and the back-to-front and by-mesh comparisons,
Object3D's IntersectMeshes, its per-mesh test, ComputeBoundsFromMeshes,
ShadowVolumeSide, RenderShadowVolume, IsTransparent, PostLoad, RemoveMesh,
QueryType3, LoadMeshes, the constructor and destructor and
RenderProjectedShadow, Vector3::LengthSquared, and the query objects' Run,
RunAll, the insertion by distance, InitRay, InitRayFiltered, the sphere,
volume and tree tests and the nearby query found the port as described
(float stores, the unrounded intermediates, the ordered comparisons and
their NaN outcomes, the slots and the constants 0.7f, 0.2f, 1.5f, 16.0f,
pi/2, 0.001 as a double and the vtables 0x2ebdf8, 0x2ebe14, 0x2ebfb0 and
0x2ebfe0, all 48 of Object3D's slots). Only testVolumes' verdict changed:
it leaves the record's +0x00 unwritten as testSpheres does.
