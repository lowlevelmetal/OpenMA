# Parity record: E03 (renderer core)

## Scope

Unit E03 of the port plan: the renderer (`mgD3DRenderer`, vtable 0x2e9e80,
74 slots, 0xb0 bytes, and its abstract base 0x2e9cd8), the device wrapper
and its presentation (`mgD3DDevice`, 0x30 bytes), the render-state cache
(0xc0 bytes, singleton 0x367628), the render-target stack, the vertex shader
classes (the abstract 0x2eab54, `mgD3DVertexShader` 0x2eab68/0x2eab80, the
reference `VertexShaderRef` 0x2e9fa8 and the renderer's overlay quad shader
0x2ea888), the vertex shader cache, the light index manager
(`D3DLightMgr`), the draw statistics, the cameras (the abstract 0x2ea088 and
`mgD3DCamera` 0x2ea0e0, 0x230 bytes), the mip-level view, the abstract
material (0x2ea8a8) and texture (0x2eab90) bases, and three functions of
`MaterialRenderState`. Maps: `render.md` 1-5, 8.2, 13, 14; `vtables.md` 7.2,
7.4; `census.md` 4.12; `numerics.md` 3.

Original address ranges: 0x335b0-0x35c6e, 0x35c80-0x37c49, 0x37cb0-0x37cff,
0x37d50-0x396e8, 0x3bb70-0x3c3ef, 0x3e480-0x3e7c9, 0x3e7e0-0x3e81a; and the
two D3DX matrix builders 0x276c5d / 0x276cf1 the camera calls.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/engine/render/mgD3DRenderer.h/.cpp` | 464 / 1029 | P | the abstract renderer, mgD3DRenderer, the singleton, the draw path, CreateFullscreenQuad |
| `src/engine/render/mgD3DDevice.h/.cpp` | 149 / 360 | P | DisplaySettings, the device wrapper, CompareFuncToD3DCMP |
| `src/engine/render/RenderStateCache.h/.cpp` | 105 / 129 | P | the render-state cache |
| `src/engine/render/RenderTargetStack.h/.cpp` | 90 / 149 | P | the render-target stack |
| `src/engine/render/RenderStats.h/.cpp` | 59 / 47 | P | the draw statistics |
| `src/engine/render/mgD3DCamera.h/.cpp` | 194 / 400 | P | the cameras, BuildRotationMatrix, BuildViewMatrix |
| `src/engine/render/D3DXMath.h/.cpp` | 23 / 59 | P | D3DXMatrixPerspectiveFovLH, D3DXMatrixOrthoLH as the XBE computes them |
| `src/engine/render/VectorOps.h/.cpp` | 26 / 39 | P | the out-of-line vector helpers of the renderer's translation unit |
| `src/engine/render/mgVertexShader.h/.cpp` | 156 / 245 | P | the vertex shaders, their cache, the FVF flag helpers |
| `src/engine/render/VertexShaderRef.h/.cpp` | 119 / 134 | P | VertexShaderRef, the overlay quad shader, the shader heap |
| `src/engine/render/D3DLightMgr.h/.cpp` | 82 / 137 | P | the light manager |
| `src/engine/render/MipLevelDebug.h/.cpp` | 58 / 119 | P | the mip-level view |
| `src/engine/render/mgMaterialBase.h`, `mgTexture.h/.cpp` | 68, 49 / 25 | P | the abstract material and texture; 0x3e7e0 |
| `src/engine/render/MaterialRenderState.h/.cpp` | 90 / 230 | P | Equals, SetBlend, SetAlpha (the struct moved here from E07's stand-in); unit E05 added the rest ([E05](E05-materials.md)) |
| `src/engine/render/CubeTexture.cpp` | 119 | M | LoadCubeTextureFromFile (P) and the D3DX cube loader's replacement (O) |
| `src/engine/render/D3D.h/.cpp`, `EmbeddedPrograms.h/.cpp` | 25 / 17, 32 / 94 | O | the Xbox's global device as an xgfx::Device; the game's embedded vertex programs read from the user's XBE |
| `src/engine/render/E03Pending.h/.cpp` | 185 / 423 | O | the pending stubs (PLAN 4.7) |
| `src/engine/render/RegisterE03.cpp`, `E03.regunit` | 13, 1 | O | the unit's registration (nothing to register) |
| `tests/engine/render/*` | 841 | O | unit tests; `test_retail_render_device.cpp` is gated on `OPENMA_GAME_DATA` and a usable backend |

How the port draws: the original called Direct3D 8 through the Xbox's
global device; the port's device is an `xgfx::Device` (the D3D8-shaped
layer over the RHI) that `mgD3DDevice::create` makes on the RHI device the
application gives in place of the window, published as `d3dDevice()`.
Every D3D call of the original is the same xgfx call in the same order.
Without a device (unit tests) the calls are skipped and the state cache
counts what it would have written. The game's embedded vertex programs
(census 4.12) are read from the user's executable at run time
(`EmbeddedPrograms.h`, given by the application with the game source);
`embeddedVertexProgram(0x00345bf0)` stands where the original passes the
address 0x00345bf0.

Other units' classes the renderer uses (the material manager and objects
of unit E05, the texture manager's E05 functions and E05's lights) are
reached through `E03Pending.cpp` and are null while pending (unit E04's
texture and mesh managers, textures, meshes and fixed-function shader are
called directly since it landed; it gave the renderer's slot 8 the mesh
type, slot 11 the data pointer and slot 66 the printer the original passes): the renderer then
initialises, draws nothing through them and shuts down cleanly. Where the
original dereferences such an object unconditionally the port checks for
null first; each such check is marked "OpenMA" at the call. The abstract
material and texture bases are E03's (they are the vtables 0x2ea8a8 and
0x2eab90), so their slots are called directly.

Frame rate (PLAN 4.11): the renderer and the cameras run in drawn frames
only and keep no history; the camera nodes (E10) give the cameras the
blended matrices. `Present` keeps the original's state toggles and vsync
fence; the pacing is the application's GameClock's.

## Functions

### The renderer (vtable 0x2e9e80) and its singleton

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `mgD3DRenderer::instance`, `get`, `getChecked`, `destroy` | `0x000335b0 Renderer::Instance`, `0x00033620 Renderer::Get`, `0x00033670 Renderer::GetChecked`, `0x00033640 mgRenderer::Destroy` | verified | the shut-down flag 0x367610 is never set by the executable; Get and GetChecked mark the renderer used (0x367614), which Destroy requires |
| `mgD3DRenderer::forgetInstance` | `0x00034120` | verified | clears the singleton pointer; reached only from the data at 0x53c580 (a terminator table, never run in retail) |
| `mgRenderer` | `0x00033790`, `0x000337a0` | verified | the abstract base: 67 pure slots and the deleting destructor |
| `mgD3DRenderer::mgD3DRenderer`, `~mgD3DRenderer` | `0x000350d0`, `0x000351e0`, `0x00035270` (deleting) | verified | becomes the singleton; fog off, start 20, end 150, colour bytes 0x80 (alpha byte not set: OpenMA 0); cull mode 2; +0x88 = 1; the heap "GraphRend\Renderer" made once; MaterialRenderState's constructor at +0x78 is E05's. The destructor shuts down when initialised and clears the singleton. +0x10 and +0x90, which the constructor leaves uninitialised, start null |
| `mgD3DRenderer::init` | `0x000354f0 mgD3DRenderer::Init` (slot 0) | verified | window word +4 kept; Direct3DCreate8 (a constant on the Xbox); the device wrapper and its device; the texture, material and mesh managers (pending), D3DLightMgr, the shader cache; the state cache reset; the render-target stack and the back buffer captured; SetCullMode(+0x68) through the vtable; the default states; the default material (type 0); the cached material flushed; the full-screen quad; the overlay quad shader set on it; initialised |
| `mgD3DRenderer::shutdown` | `0x00034f20 mgD3DRenderer::Shutdown` (slot 1) | verified | the quad's shader cleared and the quad released; the default material released (OpenMA: null-checked); the environment map, the overlay material, the cameras (0x34ec0), the mip-level view off, the light manager (0x35c80), the mesh, material and texture managers (slot 0, pending), the shader cache (0x36520), the render-target stack (0x36cc0), the device (0x37350), the state cache (0x3beb0), in that order |
| `mgD3DRenderer::resetDevice` | `0x00034af0 mgD3DRenderer::ResetDevice` (slot 2) | verified | the texture manager's pre-reset pass (0x3b210, unit E04's) first (OpenMA: not before Init); after a successful reset the state cache reset, the default states, the active camera's viewport {0, 0, width - 1, height - 1} (one pixel smaller than CreateCamera's, as in the original), ApplyFog |
| `getDisplaySettings`, `setStatsEnabled`, `statsText`, `getWindow`, `setWindow` | `0x000337d0` (slot 3), `0x000337c0` (4), `0x000357c0` (5), `0x000340c0` (6), `0x000340e0` (7) | verified | slot 5 copies the statistics' text (0x22860 is the ICF `return this`); slot 6's first word is uninitialised stack in the original, 0 in the port; the window word is the RHI device |
| `createMesh`, `findMesh`, `cloneMesh`, `createVertexGroup`, `createIndexList` | `0x00033980` (8), `0x00033970` (9), `0x00033990` (10, no Ghidra function), `0x00033950` (11), `0x00033960` (12) | verified | forward to the mesh manager (+0x1c): 0x39d10, 0x39ce0, 0x39ca0, 0x398f0, 0x39a20 (E04); slot 8 takes the mesh type, slot 11 the vertices to copy |
| `createMaterial`, `findMaterial`, `createTexture`, `findTexture` | `0x00033ad0` (13), `0x00033ac0` (14), `0x00033af0` (15), `0x00033ae0` (16) | verified | the material manager (+0x24: 0x3a5f0, 0x3a5b0) and the texture manager (+0x28: 0x3b300 with usage 0, 0x3b0e0, unit E04's) |
| `loadEnvironmentMap`, `releaseEnvironmentMap` | `0x000344c0` (17), `0x00034570` (18) | verified | the cube map replaces the current one only when it loads; the "OS" and "OS\Slack" heaps' growth moves to the renderer's heap. OpenMA unbinds the texture before freeing it (xgfx counts no references) |
| `loadCubeTextureFromFile` | `0x000343d0 LoadCubeTextureFromFile` | inferred | the file opened with flags 9 and read whole, as the original; D3DXCreateCubeTextureFromFileInMemoryEx is replaced: `fmt::readDds`, the file's width as the edge, its levels; square DXT faces copied as blocks, others decoded to swizzled A8R8G8B8, a non-square face (mission04_env.dds is 128x126) scaled to the width by nearest texels; from the D3DX documentation, not observed |
| `beginScene`, `endScene` | `0x000343c0` (19), `0x00034d90` (20) | verified | +0x89 set and cleared; EndScene resets the state cache and ends and drops the cached material; the device's Begin/EndScene are the ICF `return true` (0x11690) and the statistics' end the ICF `ret` (0x117e0) |
| `clear`, `persistDisplay`, `setRenderMode`, `enableTest`, `setCompareFunc`, `setStencilOps`, `setAlphaTest` | `0x00033890` (21), `0x000338f0` (23), `0x00033900` (24), `0x00033910` (25), `0x00033920` (26), `0x00033930` (27), `0x00033940` (28) | verified | forward to the device wrapper (+0x18) |
| `present` | `0x000338a0 mgD3DRenderer::Present` (slot 22) | verified | when the boot stopwatch (0x33d8d8) has run more than 5.0 s since the last sample (0x367624, a float), Timer::GetFPS(0) is sampled and dropped and the time kept; the statistics end their frame; the device presents. The stopwatch is B01's boot reading and tick source (`bootStopwatchSeconds`) |
| `setWorldMatrix`, `getWorldMatrix` | `0x00034280` (29), `0x000342a0` (30) | verified | D3DTS_WORLD |
| `setDefaultRenderStates` | `0x00034200` | verified | LIGHTING 1, NORMALIZENORMALS 1, ALPHATESTENABLE 1, ALPHAFUNC GREATER, ALPHAREF 0xe0, SPECULARMATERIALSOURCE 0, ZFUNC LESSEQUAL, ZENABLE 1, DITHERENABLE 1 (test `CullZBiasAndDefaultStates`) |
| `applyFog`, `setFogEnable`, `setFog`, `isFogEnabled`, `getFog` | `0x000342f0`, `0x00034d30` (48), `0x00034d50` (49), `0x00033850` (50), `0x000342c0` (51) | verified | FOGCOLOR is the dword of the four colour bytes at +0x59 (byte 0 lowest), FOGTABLEMODE linear, FOGSTART/FOGEND as float bits, then FOGENABLE either way (test `FogDefaultsAndApplication`) |
| `setCullMode`, `cullMode` | `0x00034350` (52), `0x00033860` (53) | verified | 1 CW, 2 CCW, else NONE; returns the cache's 0 as false |
| `setZBias` | `0x00034390` (54) | verified | ZBIAS = ftol(bias * 0.16f) (0x2e9e60, the product unrounded); returns false like slot 52 |
| `setMipLevelDebug` | `0x00033870` (55) | verified | MipLevelDebug (+0x94) with the material manager |
| `drawMeshPasses` | `0x00034b70 mgD3DRenderer::DrawMeshPasses` | verified | assembly read: the mesh and material kept in 0x367630/0x36762c; bind; the mesh's material (or the mip-level view's, dropping the cache); the draw parameters (mesh +0x84) and the pass count (0x3c6c0); the same single-pass material with an equal cached state and no parameters draws through 0x337f0 only; otherwise the cached material's pass ends, each pass whose setup succeeds draws (a failed draw stops the loop and the result is false), single-pass parameterless materials are cached (0x347b0), others end their pass with the parameters and the cache drops |
| `drawMeshSimple`, `cacheMaterial`, `flushCachedMaterial` | `0x000337f0`, `0x000347b0`, `0x00034ac0` | verified | the cache keeps a reference and a copy of the instance state (+0x78); FlushCachedMaterial ignores its argument |
| `drawMesh`, `drawMeshWithParams`, `drawMeshNoMaterial` | `0x00034de0` (32), `0x00034e20` (31), `0x00034820` (33) | verified | assembly read: DrawMesh resets the material's instance state; with overrides (mask != 0) the overrides merged over the material's own state (0x3d570, E05) become its instance state (0x3d100 is E05's plain copy: a struct assignment here); NoMaterial draws, counts and drops the cache |
| `createCamera`, `destroyCamera`, `setActiveCamera`, `activeCamera`, `destroyAllCameras` | `0x00035290` (34), `0x00035070` (35), `0x00033820` (36), `0x00030ff0` (37, ICF), `0x00034ec0` | verified | a new camera gets the whole display as its viewport and is activated when none is active; SetActiveCamera deactivates the old one through the non-virtual SetActive (OpenMA: the new one is null-checked) |
| `viewMatrix`, `projectionMatrix`, `activeViewProjectionMatrix` | `0x000340f0` (68), `0x00034100` (69), `0x00034110` (70) | verified | the active camera's slots 15-17; OpenMA returns null without a camera |
| `createAmbientLight` ... `destroyLight` | `0x000339a0` (38), `0x000339b0` (39), `0x000339c0` (40), `0x000339d0` (41), `0x000339f0` (42), `0x000339e0` (43) | verified | forward to the light manager (+0x20); slot 38 makes the ambient light (type 1, the 0x10-byte light E07 asks for as the scene's global light) |
| `setOverlayTexture`, `releaseOverlayMaterial`, `overlayMaterial` | `0x00033a00` (44, no Ghidra function), `0x00033a80` (45), `0x00033aa0` (46) | verified | carved and read: the internal material (type 7) with the named texture (0x3a4e0); when the texture is not found the material is released and none kept (false). `0x00033a60` is a mis-decode inside 0x33a00's body, not a function |
| `drawScreenOverlays` | `0x00034860` (47) | verified | assembly read: the overlay material draws its texture into its render target (0x3a240, E05), returning at once without items; with items, target pushed, the quad's material gets `source` and its pass, and each enabled item (0x1c bytes: x +0, y +8, D3DCOLOR +0xc, scale +0x10/+0x14, enabled +0x18) sets the quad shader's colour, offset (2 (x - 0.5), 2 ((1 - y) - 0.5), 0) and scale, then draws (the mesh's own Draw when the device has pixel shaders, else DrawMesh); the target popped |
| `createVertexShaderRef`, `createVertexShaderRefFromDecl`, `fixedFunctionShader`, `loadVertexShader` | `0x00033e20` (56), `0x00033ef0` (71), `0x00033c70` (57), `0x00033d20` (72) | verified | a reference from the shader heap holding the shader of slot 59/58 (one reference each); "SIMPLE" (case-insensitive) is the fixed-function shader (0x3b9f0, E04) |
| `createVertexShaderFromDecl`, `createVertexShaderFromFvf`, `parseShaderFile` | `0x00033fd0` (58), `0x00033fe0` (59), `0x00033fc0` (73) | verified | the shader cache's; OpenMA returns null without the cache or the program |
| `setVertexShaderConstant` | `0x00033ff0` (60) | verified | assembly read: one and four registers through the fast setters (register + 96), others through the generic one; xgfx takes the D3D register |
| `createRenderTargetTexture`, `pushRenderTarget`, `popRenderTarget`, `resetRenderTargets` | `0x00034030` (61), `0x00034070` (62), `0x00034090` (63), `0x00034080` (64) | fixed | assembly read (61): (width, height, linear) to the texture manager's CreateRenderTarget (0x3b3b0, unit E04's) with the out value cleared first; the texture only when it succeeded (the port took (size, alpha, a3) until E04 ported 0x3b3b0 after wave 3) |
| `saveTextureToBmp` | `0x00034590` (65) | verified | assembly read: the four 32-bit formats saved as they are, others through a CopyRects into an X8R8G8B8 copy; the BMP writer (mgBitmap and WinBMP::SaveBMP, F:fmt) is missing from fmt and pending |
| `dumpTextureStats` | `0x000340a0` (66) | verified | the texture manager's DumpStats with the printer given (E04); false without a texture manager |
| `createFullscreenQuad` | `0x00035370 mgD3DRenderer::CreateFullscreenQuad` | verified | assembly read: FVF 0x1001, 4 vertices (x, y, z, u, v) (-1, 1, 0, 0, 0), (1, 1, 0, 1, 0), (-1, -1, 0, 0, 1), (1, -1, 0, 1, 1); a BASE material with the mask | 0x103 and the bits ((bits | 3) & ~0x10 | 0xc) & ~0x400; indices 0 1 2 3 2 1; the mesh unnamed; the parts released |

### The device wrapper

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `DisplaySettings` | `0x000336b0` (named RenderParams::RenderParams before) | verified | 640, 480, depth mode 0, multisample 0, windowed 0, +0x11 = 1, +0x12 0, vsync 0, refresh 0 |
| `compareFuncToD3DCMP` | `0x000371e0 CompareFuncToD3DCMP` | verified | 0 ALWAYS, 1 NEVER, 2 LESS, 3 LESSEQUAL, 4 GREATER, 5 GREATEREQUAL, 6 NOTEQUAL, else 0 |
| `mgD3DDevice::mgD3DDevice` | `0x00037050` | verified | colour and z-write modes on, stencil off, +0x27 0, +0x28 1, the heap "GraphRend\Buffers" made by every construction (a second gives kErrorExists and null) |
| `mgD3DDevice::buildPresentParameters` | `0x000370b0` | verified | full screen: depth mode 1 is R5G6B5 with D16, otherwise X8R8G8B8 with D24S8; the multisample table; SwapEffect 1; vsync gives TWO_OR_IMMEDIATE, else IMMEDIATE; refresh rate below 1 is 0. The windowed path's adapter format is X8R8G8B8 (inferred: the Xbox's display mode; the game never runs windowed) (test `PresentParameters`) |
| `mgD3DDevice::create`, `release`, `reset` | `0x00037280`, `0x00037350` (and its thunk `0x00037810`), `0x000373d0` | verified | the device made with the RHI device in place of the focus window and published as `d3dDevice()`; the "OS" heaps' growth moved to the wrapper's heap and back; Reset copies the settings only on success |
| `mgD3DDevice::present` | `0x00037490 mgD3DDevice::Present` | verified | asks the renderer for its window (slot 6, unused); ALPHATEST, ALPHABLEND, ZWRITE, ZENABLE, LIGHTING off; with vsync waits on the previous fence; D3DDevice_Swap(0) = xgfx Present (closes the RHI pass); with vsync a new fence; ZWRITE, ZENABLE, ALPHATEST on. xgfx's fences complete with the frame (its own inferred replacement) |
| `mgD3DDevice::persistDisplay` | `0x00037540` (D3DDevice_PersistDisplay 0x2653e0) | inferred | keeps the frame buffer on screen across XLaunchNewImage on the Xbox; nothing to keep in OpenMA: true |
| `setRenderMode`, `renderMode` | `0x00037550`, `0x00037250` | verified | colour mode on: no blend, SRCBLEND ONE, DESTBLEND ZERO; off: blend on, ZERO and ONE (the target kept); z write; stencil; multisampling (test `DeviceStateSwitches`) |
| `enableTest`, `setCompareFunc`, `setStencilOps` | `0x00037640`, `0x000376a0`, `0x00037700` | verified | 1 alpha, 2 z, 3 stencil; stencil ops 0 KEEP, 1 REPLACE, 2 INCR, 3 DECR, else 0 |
| `setAlphaTest` | `0x000377c0` | verified | assembly read: ALPHAREF = ftol(ref * 255.0f) (0x2e8518, unrounded product); ALPHATESTENABLE and ALPHAREF locked when on, unlocked when off |
| `targetSize` | `0x00037410` | verified | assembly read: the render-target stack's top texture's size (its reference released) or the display settings' |
| `clear` | `0x00037820` | verified | assembly read: flags 1/2/4 to TARGET/ZBUFFER/STENCIL; 0x10 sets the viewport to the whole current target (MinZ/MaxZ kept) around the clear |
| `supportsPixelShaders` | `0x000370a0` | verified | +0x28 |

### The render-state cache, statistics, render targets

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `RenderStateCache::RenderStateCache`, `~RenderStateCache`, `instance`, `destroyInstance` | `0x0003c0c0`, `0x0003bea0`, `0x0003beb0`, `0x00034130` | verified | the singleton 0x367628, made on first use; Shutdown deletes it |
| `RenderStateCache::reset` | `0x0003bdd0 RenderStateCache::Reset`, `0x0003bd10`, `0x0003bc60`, `0x0003bcec` | verified | assembly read for the tail: 0xa6 render-state slots and 0x20 per stage (STLport reserve: std::vector resize), every slot dirty and unlocked, the 8 texture slots dirty, +0xb8/+0xbc cleared, textures 0-3 unbound, SetStreamSource(0, null, 0x20), SetVertexShader(0x12) |
| `setRenderState`, `setTextureStageState`, `lockRenderState`, `setTexture` | `0x0003bbf0`, `0x0003bba0`, `0x0003bc30`, `0x0003bb70` | verified | a write goes through when the value differs or the slot is dirty, and never when locked; textures always go through (stages 0-3). All return 0. OpenMA counts the writes (`deviceWrites`) and ignores indices outside the slots (tests `RedundantRenderStatesAreFiltered`, `LockedStatesIgnoreWrites`, `StageStatesFilterTexturesDoNot`) |
| `RenderStats` | `0x00037940` (classified STL), `0x000378d0 CountMesh`, `0x00037920`, `0x00037930`, `0x00037990`, `0x00037960`, `0x00037ad0` | verified | assembly read: a mesh counts when counting is on (one quad mesh more at no more than 4 vertices); the text lists "Meshes rendered: %i", "Vertices rendered: %i", "Polygons rendered: %i", "Quad meshes rendered: %i"; the counters reset at the frame's end only while counting; 0x37930 drops Timer::GetFPS(0) |
| `RenderTargetStack` constructor, destructor | `0x00037000`, `0x00036cc0`, `0x00036bb0`, `0x00036ab0`, `0x00036a80`, `0x00036b30`, `0x00036c92`, `0x00036ce0` | verified | the deque (8-byte entries) is a std::vector used at its back |
| `captureBackBuffer`, `createDepthSurface` | `0x00036960`, `0x00036990` | verified | LIN_D24S8 image surface; OpenMA unbinds the old surface before freeing it (xgfx counts no references) |
| `RenderTargetStack::push` | `0x00036df0 RenderTargetStack::Push` | verified | assembly read: without depth the target is bound alone; with depth, a texture no larger than the back buffer is bound with the back buffer's depth and **neither pushed nor reported** (false), as the original does; a larger one gets the private depth surface, made or grown to its size; a pushed texture takes a reference |
| `RenderTargetStack::pop`, `reset`, `top`, `topScalesViewport` | `0x00036f30`, `0x00036d30`, `0x000369e0`, `0x00036a40` | verified | Pop releases the top; with entries left it pushes the new top again (so it is on the stack twice, as in the original); emptied, the back buffer is bound and the private depth surface freed |

### Cameras

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `mgCamera` | `0x00037af0`, `0x00037b00` | verified | the abstract camera, 18 slots |
| `mgD3DCamera::mgD3DCamera`, `~mgD3DCamera` | `0x00038fd0`, `0x000390d0` | verified | inactive, (0, 0, -5), SetIdentityEuler, near 1, far 200, FOV 64, perspective, three identity matrices, +0x220..+0x227 zero; the viewport and ortho width are not set (OpenMA 0) (test `Defaults`) |
| `setPosition`, `setTransform`, `apply`, `setProjection`, `setViewport`, `setActive` | `0x000392f0` (1), `0x00039320` (2), `0x00039360` (3), `0x00039370` (4), `0x000393c0` (5), `0x000392e0` | verified | each sets its value and runs Apply; the Transform copy of slots 2 and 7 skips the matrix when the source is dirty in the original (the matrix is rebuilt before use either way) |
| `position`, `transform`, `unusedSlot8`, `projection`, `viewport`, `frustum`, `isOrtho`, `viewMatrix`, `projectionMatrix`, `viewProjectionMatrix` | `0x00037b20` (6), `0x00037d50` (7), `0x00011b30` (8, ICF `ret 4`), `0x00037b40` (9), `0x00037b70` (10), `0x00037bb0` (11), `0x00037ba0` (12), `0x00037bc0` (15), `0x00037bd0` (16), `0x00037be0` (17) | verified | slot 11 returns +0xa4: E18's Frustum (the planes from +0xb0) |
| `mgD3DCamera::apply` | `0x000390f0 mgD3DCamera::Apply` | verified | assembly read: view = BuildRotationMatrix then BuildViewMatrix, to D3DTS_VIEW and +0x160; aspect = FILD width / FIDIV height stored as float; inverse = 1.0f / aspect unrounded; float(inverse * fov) kept; perspective: D3DXMatrixPerspectiveFovLH(float(that * 0.017453292f), aspect, near, far), so the horizontal FOV becomes vertical linearly (48 degrees at 4:3, not 50.4); ortho: D3DXMatrixOrthoLH(width, float(inverse * width), near, far); to D3DTS_PROJECTION and +0x1a0; view * projection (0x1f6830) to +0x1e0; the viewport from GetViewportRect with z 0..1; the frustum (test `PerspectiveProjectionIsLinearInTheFieldOfView`) |
| `d3dxMatrixPerspectiveFovLH`, `d3dxMatrixOrthoLH` | `0x00276c5d D3DXMatrixPerspectiveFovLH`, `0x00276cf1 D3DXMatrixOrthoLH` | verified | library code reproduced from the XBE (D3DX is replaced, the result kept): half = float(fovY * 0.5f), FSINCOS with both stored as floats (`math::sinCos`), yScale = cos / sin unrounded, m00 = yScale / aspect, q = zf / (zf - zn) stored with FST and used unrounded in m32 = -(q zn), m23 = 1; ortho 2 / w, 2 / h, q = 1 / (zf - zn), m33 = 1. ulp-level: FSINCOS (test `PerspectiveFovLH`) |
| `mgD3DCamera::viewportRect` | `0x00037d80 mgD3DCamera::GetViewportRect` | verified | assembly read: the viewport, or with a pushed target that asks for it, x and width times (target width / display width) unrounded and y and height times float(target height / display height), the display sizes as unsigned (2^32 added when negative), each by ftol. A target that does not ask for it keeps the reference top() took (leaked, as in the original) |
| `buildRotationMatrix` | `0x00037e90 BuildRotationMatrix` | verified | assembly read: the transform's matrix (rebuilt when dirty) with its 3x3 transposed |
| `buildViewMatrix` | `0x00038050 BuildViewMatrix` | verified | assembly read: rows normalized (row 2 first, Vector3::Normalize), transposed into the 3x3; row 3 = -((r.x px + r.z pz) + r.y py) per row (the order the code sums, not the pseudocode's); m03 = m13 = 0, m33 = 1, m23 left as it was |
| `buildFrustumPerspective` | `0x000381b0 mgD3DCamera::BuildFrustumPerspective` | verified | x87 review: assembly read. The rotation-only view transposed (a function-local static in the original, a local here); the origin (+0xa4) = position; plane +0xe8 from (-1, 0, 0) turned about Y by float(fov * -0.008726646f) (x' = z s + x c, z' = z c - s x, products and sums unrounded, stored as floats), +0x104 from (1, 0, 0) by +0.008726646f; inverse = float(1 / aspect), +0x120 from (0, 1, 0) turned about X by float(inverse * fov * -k) (the two products unrounded), +0x13c from (0, -1, 0) by +k; all through the position; near (+0xb0) through (0, 0, near) and far (+0xcc) through (0, 0, far) moved by the position, normals (0, 0, -1) and (0, 0, 1). SinCos results ulp-level (test `PerspectiveFrustum`) |
| `buildFrustumOrtho` | `0x00038650 mgD3DCamera::BuildFrustumOrtho` | verified | assembly read: side planes through (-w/2, 0, 0), (w/2, 0, 0), (0, w/2, 0), (0, -w/2, 0) (the width for the vertical planes too: a square frustum, as the original) with normals (-1, 0, 0), (1, 0, 0), (0, 1, 0), (0, -1, 0), in world space and moved by the position; near and far as the perspective builder |
| `screenToRay`, `screenToRayPerspective`, `screenToRayOrtho` | `0x000392c0` (13), `0x00038dc0`, `0x00038b30` | verified | assembly read: false outside the viewport (integer edges; a NaN passes); NDC x = (x - (vx + w/2)) / (w/2) with the centre unrounded, NDC y = -((y - float(vy + h/2)) / (h/2)) with the centre rounded to float; the inverse of (rotation-only view * projection) (three function-local statics in the original). Perspective: origin the position, direction the normalized unprojection of (x, y, near); ortho: (x, y, 0) and (x, y, 0.5) unprojected, origin the first plus the position, direction their difference normalized (test `ScreenAndRays`) |
| `worldToScreen` | `0x00037f10` (14, no Ghidra function; `0x00038000` is a mis-decode inside it) | verified | carved and read: (p, 1) * view * projection (TransformVec4), divided by w (1 / w unrounded); false when x or y is below -1 or above 1 or z below 0 or above 1 (NaN passes); screen x = (vx + w/2) + (w/2) x, y = (vy + h/2) - (h/2) y |
| `vec3Add`, `vec3Length`, `vec3RotateX`, `setIdentity` | `0x00037bf0`, `0x00037c20`, `0x00037cb0`, `0x00038180` | verified | x87 review (0x37cb0): assembly read: SinCos (both floats), y' = c y - s z, z' = s y + c z; the length is SqrtClamped of float((x x + y y) + z z) (test `LengthRotateAdd`) |

### Vertex shaders and their references

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `parseFvfFlagsString`, `fvfFlagsToD3DFvf` | `0x00033b80 ParseFVFFlagsString`, `0x00033b20 FVFFlagsToD3DFVF` | verified | substrings ("FVF_POINTSIZE" sets FVF_POINT too); RHW replaces XYZ; the point size has no D3DFVF bit (test `FvfFlags`) |
| `mgVertexShader`, `mgD3DVertexShader::mgD3DVertexShader`, `~mgD3DVertexShader` | `0x0003e480`, `0x0003e4d0`, `0x0003e680` | verified | the abstract shader has no destructor slot; deletion goes through the resource interface at +4; the device's shader deleted |
| `refCount`, `addRef`, `release`, `fvf` | `0x0003c4e0`, `0x0003c4f0`, `0x0003c500` (E05's thunks to +4), `0x00071680` (ICF) | verified | slots 0-2 and 4 |
| `setData`, `setDataChecked`, `create`, `set` | `0x0003e560`, `0x0003e610`, `0x0003e630`, `0x0003e660` | verified | the declaration copied up to and with D3DVSD_END, the program as count * 16 + 4 bytes; hash = CRC(declaration) then CRC(program) from it (test `VertexShaderDataAndCache`) |
| `setTransformConstants` | `0x0003e6b0 mgD3DVertexShader::SetTransformConstants` | verified | assembly read: c0-c3 = transpose(world * renderer slot 70), c16 = (128, 128, 128, 128) (fast registers 0x60 and 0x70) |
| `VertexShaderCache` | `0x00036930`, `0x000366d0` (STL), `0x00036520`, `0x00036210`, `0x00036580` | verified | the STLport hash map is std::unordered_map (its order is not observable); ReleaseAll releases the cache's reference and deletes a shader still held elsewhere, and leaves the entries for the destructor to clear |
| `findOrCreate`, `createFromFvf`, `createFromDecl` | `0x000365f0`, `0x00036740`, `0x00036780` | verified | looked up by HashVertexShader (0x3e420, E05), filed under the shader's own hash, the cache's reference and the caller's |
| `parseShaderFile` | `0x000367a0 VertexShaderCache::ParseShaderFile` | deviation | "[shader]", FVFflags, XCodeFile " \"%[^\"]"; the original reads the whole program file into a 1024-byte stack buffer (an overflow for larger files), OpenMA stops at 1024 bytes. No retail file has the section |
| `vertexShaderHeap`, `VertexShaderRef::operator new` | `0x00033730 VertexShaderHeap::Alloc` | verified | "GraphRend\VertexShaders" with the flag 0x1000; an accounting category (engine/core/Memory.h) |
| `VertexShaderRef` | `0x000357f0`, `0x00035810`, `0x000359e0`, `0x00035870` (4, clone), `0x00035950` (5), `0x001a9fa0` (6, ICF), `0x00035980` (7), `0x00035990`, `0x000359c0` | verified | clone makes a plain reference and copies (assembly read for the tail); CopyFrom takes a reference to the other's shader and does not release its own (as the original); OpenMA null-checks the shader where the original calls through it |
| `OverlayQuadShader` | `0x0003c170`, `0x0003c120`, `0x0003c1f0`, `0x0003c210` (7), `0x0003c130`, `0x0003c150`, `0x0003c310`, `0x0021cca0` (5, ICF) | fixed | review: slot 5 of the vtable 0x2ea888 is the ICF `return false` (0x21cca0), not VertexShaderRef's CopyFrom, which the port had inherited; now overridden (test `OverlayQuadShaderSettings`). the program 0x345bf0 with FVF 0x1001 from renderer slot 59; Apply (assembly read): c0 = (offset x, offset y, 0, 0), c1 = (scale x, scale y, 1, 1), c16 = the colour's (r, g, b, a) * float(1 / 255) each rounded; the colour's bytes blue first (retail test `ClearsAndDrawsTheOverlayQuadOnBothBackends`) |

### Lights, the mip-level view, materials, textures

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `D3DLightMgr` constructor, destructor | `0x00036130`, `0x00035b60`, `0x00035ae0`, `0x00035c42`, `0x00035c80` | verified | the indices 0-63 pushed in order (a deque used at its back: std::vector; 0x35c42 is 0x35b60's catch block, which frees the nodes and rethrows); the heap "GraphRend\D3DLightMgr"; the destructor deletes the lights when there are any |
| `allocIndex`, `createAmbientLight`, `createDirectionalLight`, `createPointLight`, `createSpotLight`, `addLight` | `0x00035dc0`, `0x00035d00`, `0x00035e20`, `0x00035ee0`, `0x00035fa0`, `0x00035d90` (ICF, shared with Subject::Attach) | verified | the last free index first; the ambient light takes none; the lights are E05's (test `IndicesAreHandedOutLastFirst`) |
| `freeLight`, `deleteAll`, `findEnabledDirectional`, `findEnabledAmbient` | `0x00036060`, `0x00035a80`, `0x00035a00`, `0x00035a40` | verified | the index of a directional, point or spot light goes back; the light deleted; the finders return the first enabled light of type 2 or 1 |
| `MipLevelDebug` | `0x00039450`, `0x00039640`, `0x00039550`, `0x000393f0` | verified | assembly read: the eight R5G6B5 level colours (and two more), the BASE material with the level texture and the state mask | 1, bits (bits & ~2) | 1; the LOD bias log2(min(width, height) / 256) (negative below 256; 1 when a side is not a power of two) of the mesh material's first texture through the material's +0xa0 (0xe50f0, pending) (test `BiasColoursAndLevels`) |
| `MipLevelDebug::createTexture` | `0x00039490` | deviation | assembly read: the original writes each 16-bit texel as a dword (the high half zero, overwritten by the next), the last one two bytes past the level; OpenMA writes 16 bits |
| `mgMaterialBase`, `MaterialTextureBinding` | `0x0003c370`, `0x0003c380`, `0x00033720` | verified | slot meanings from mgMaterial and its subclasses (1 type, 2 Clone, 3 CopyFrom, 4/5 render state, 6-9 colours, 10/11 textures, 12-14 reference count, 15 SetTexture); 0x33720 is the binding's constructor (no texture, flag set) |
| `mgTexture`, `levelsDownTo4x4` | `0x0003e760`, `0x0003e770`, `0x0003e7e0` | verified | slot meanings from mgD3DTexture; 0x3e7e0: for power-of-two sizes the mip levels down to 4x4 (log2 of the smaller side - 1), 0 below 4, 1 for other sizes |
| `MaterialRenderState::setBlend`, `setAlpha`, `equals` | `0x000341a0`, `0x0003c330 RenderState::SetAlpha`, `0x000336e0` (named DisplaySettings::Equals before) | verified | SetBlend: bits 4:2 = mode, z write off for modes 2-4, mask | 0x102; SetAlpha: assembly read, compared with the doubles 0.0 and 1.0 (a NaN passes), mask | 0x40; Equals: both masks 0, or all four words equal (floats as bits) (tests `EqualsAndAlpha`, `BlendModes`) |

### OpenMA

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `d3dDevice`, `setD3DDevice` | - | openma | the Xbox's global device: the xgfx::Device mgD3DDevice made |
| `setGameExecutable`, `embeddedVertexProgram`, `embeddedDeclaration` | - | openma | the programs the original passes by address, read from the user's XBE through xgfx (never kept in OpenMA). The application gives the executable when it takes a game source (`app::Context::useGameSource` with `app::useGameExecutable` and `app::readGameExecutable`: the source's identity file, default.bak when present, else default.xbe, read as data). Until it did, only the tests gave one, so the game ran without any embedded program: every program was null, a VertexShaderRef held no shader and `mgMesh::Bind` (`0x00041520`) left the device's vertex shader as the previous mesh set it, as the original would. So the shadow volumes' 24-byte vertices were drawn with the previous mesh's 40-byte FVF (past their buffers' ends), the particles with the previous mesh's vertex format (white point-sprite squares), and DETAIL_BLENDED (the terrain) had no pixel shader and drew its stages with the lights its node switches off (black); the glows and the modifiers' shaders had no vertex program either (tests/app `GameData.UsingASourceGivesTheEngineItsExecutable`, `TakingASourceGivesTheEngineItsExecutable`, `RetailSourceGivesTheEngineTheEmbeddedShaders`). Asked for without one, they warn once (again after each new executable) and return null |
| `bootStopwatchSeconds` | - | openma | the stopwatch 0x33d8d8 Present reads (running from its initial data, started by B01's static initialiser slot 9) as B01's boot reading and tick source |
| the accessors, `RenderStateCache::deviceWrites`, `setFileManager` | - | openma | the original reads members directly; the file layer is a singleton there |

## Not functions

`0x000339ab`, `0x000354e7`, `0x00036799` (padding between functions:
`nop`s; listed among the unit's bodies without a Ghidra function),
`0x00033a60` (inside 0x33a00) and `0x00038000` (inside 0x37f10; both in the
unit's function list) are no code of their own.

## Reassigned

| MA | What | To |
| --- | --- | --- |
| `0x0003c3a0` | mgMaterial's destructor (sets 0x2ea908/0x2ea8e8, destroys the +4 interface, then the base vtable 0x2ea8a8); called by the eight material subclasses' destructors | E05 (mgMaterial) |
| `0x0003e790` | mgD3DTexture's SetName: the name at +0x18 duplicated into the texture name heap 0x367904 (true when that fails); its only caller is mgD3DTexture::Load | E04 (mgD3DTexture) |

## Missing

Other units' functions this unit calls through `E03Pending.cpp` (the
owners replace them):

| MA | What | Owner |
| --- | --- | --- |
| `0x001fb900`, `0x001fcf90`, `0x001fe2a0` | mgBitmap and WinBMP::SaveBMP (SaveTextureToBMP's writer) | F:fmt (missing from the module) |

## Summary

verified 84, fixed 2, deviation 2, inferred 2, open 0, openma 4 (94 rows;
most rows cover several functions). The unit lists 240 functions and 6
bodies without a Ghidra function (246 entries): 239 are ported and cited in
the code (236 functions and the bodies 0x33990, 0x33a00 and 0x37f10), 5 are
no code of their own (padding and mis-decodes, above) and 2 are reassigned
(the reassignments still have to be made in the port plan's segments). 15
STLport functions among the ported ones (vector, deque, hash map and string
internals) are replaced by std containers; the D3DX projection builders the
camera calls are reproduced from the XBE.
