# Parity record: xgfx (the Direct3D 8 layer)

## Scope

`src/xgfx/` (class O): OpenMA's replacement of the Direct3D 8 library
linked into the XBE (the D3D section, 0x002631e0-0x00275b94), shaped like
the XDK's API so that the ported renderer (`mgD3DRenderer` and its
callers, render.md 2-14) calls it where the original called D3D. It ports
no game function; its rows record where its behaviour was taken from:

* the D3D library's own code, read as documentation of the semantics the
  game relied on (render-state tables and handlers, SetPixelShader, the
  fog and final-combiner update);
* the game's calls and data (the values it passes, the 14 vertex programs,
  2 declarations and 4 pixel shaders embedded in its `.data`);
* public documentation where the library's behaviour is the hardware's or
  the API's: the XDK's Direct3D 8 documentation, Direct3D 8's fixed-function
  formulas, the NV_vertex_program and NV_register_combiners OpenGL
  extension specifications (the GeForce3 family's vertex program and
  combiner semantics, which the NV2A shares) and the publicly documented
  NV2A vertex program and XBE layouts. No emulator source was read.

Also covered: `tests/xgfx/` (class O) and `tools/rendertest/XgfxCases.cpp`
(class O, the headless conformance cases). OpenMA-only parts: the RHI glue
(`Device`'s passes, shader cache and constant blocks), the CPU references
`nv2a::execute` and `combiners::evaluate` (tests), the
`OPENMA_DEBUG_XGFX_SHADERS` shader dump and the `OPENMA_DEBUG_XGFX_TRACE`
draw trace.

No embedded program or definition is in the repository: `EmbeddedShaders`
reads them from the user's `default.bak` (else `default.xbe`), read from the
game source through the vfs module (the disc image or a folder), at their
addresses, checked by header and count; the tests and rendertest build their
own programs from the instruction layout.

## Rows

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `D3DRS_*` 0..91 (`XboxD3D.h`) | `0x00266e60` D3DDevice_SetRenderStateNotInline; method table `0x002e87c8` | verified | States below 0x5c index a table of one NV2A method each, read in full: 0..7 combiner alpha inputs, 8/9 final combiner words, 10..25 combiner factors, 26..33 alpha outputs, 34..41 RGB inputs, 42 clip-plane mode, 43/44 final constants, 45..52 RGB outputs, 53 combiner control, 55 dot mapping, 56 other-stage input, 57 depth func .. 81 polygon offset fill enable, 82 z-min/max control, 83 polygon stipple, 84..91 unused. Matches render.md 2.1's anchors |
| `D3DRS_*` 92..135 | dirty-flag table `0x002e85a8` | verified | 0x5c..0x87 are deferred, each marking dirty bits: fog 92-97 bit 0x2000 (the fog and final-combiner update, `0x0026dcb0`), wrap 98-101 the four texture stages (0xf), lighting 102-115 bit 0x1000 (102 LIGHTING also 0x200; 103 SPECULARENABLE also 0x2000, the final combiner adding V1), points 116-123 bit 0x100 (118 POINTSPRITEENABLE also 0x800, the bit SetPixelShader(0) sets for the texture-stage combiners), 124.. none |
| `D3DRS_*` 136..165 | handler table `0x00271780` + 4 * state (`0x002719a0` for 136) | verified | Each handler's NV2A method: 137 skin mode (VERTEXBLEND), 138 fog colour (R and B swapped), 139/140 front/back polygon mode (BACKFILLMODE only with TWOSIDEDLIGHTING, 141), 142 normalization, 143 depth test (2 = w-buffer), 144 stencil test, 145 stencil fail op, 146 front face, 147 cull (`0x00267200`/`0x00267270`: the CULLMODE winding is culled), 148 combiner factors (all 16), 149 polygon offset (`0x00267440`, part 1), 150 logic op, 151 line/polygon smooth, 152/153/158 anti-aliasing control, 156 shadow compare, 157 line width, 161/162 z/stencil occlusion. Answers render.md open question 4 |
| `D3DTSS_*`, `D3DTOP_*`, `D3DTA_*`, `D3DTSS_TCI_*` | `0x00267890` D3DDevice_SetTextureStageStateNotInline; the game's calls (render.md 2.1, 7) | inferred | Stage state indices match the dispatch (render.md 2.1). The operation values follow the XDK order, anchored by the game's 0xd BLENDCURRENTALPHA and 0xf BLENDFACTORALPHA (ENV `0x00043750`, ANIMATED `0x00042510`) and 0x16 DOTPRODUCT3 (BUMP `0x00043ee0`) |
| Other enumerations (`D3DCMP`, `D3DBLEND`, `D3DSTENCILOP`, `D3DPT`, `D3DTS`, `D3DFILL`, `D3DSHADE`, `D3DCOLORWRITEENABLE`, `D3DCLEAR`) | the game's calls (render.md 2.1, `0x00037820`), the methods above | inferred | OpenGL-style values (0x200.., 0x300.., 0x1e00.., 0x8507/0x8508); D3DPT 1/2/4/5/6 at the game's draw calls; COLORWRITEENABLE is the COLOR_MASK method's layout; `0x00037820` maps the engine's clear flags 1/2/4 to 0xf0/1/2 |
| `pipelineState`, `fixedState`, `samplerState`, `depthBias`, `applyZBias` (`StateMapping`) | the handlers above; `0x00267440` | inferred | ZBIAS sets the polygon offset states as the handler does; the RHI draws with them. CLAMPTOEDGE is drawn as CLAMP, QUINCUNX/GAUSSIANCUBIC as LINEAR, BORDERCOLOR as the nearest of the RHI's three borders |
| fog (`fixedState`, `FogSource`) | `0x0026dcb0` (the library's fog and final-combiner update) | inferred | LINEAR/EXP/EXP2 factors as Direct3D defines them (the library programs equivalent NV2A parameters); the distance is the eye depth (generation mode planar), the eye distance with RANGEFOGENABLE (radial), and without a table mode the vertex's specular alpha (or a program's oFog) is the factor itself |
| `combiners::withLibraryFinalCombiner` | `0x00268c30` D3DDevice_SetPixelShader; `0x0026dcb0` | verified | A definition whose final combiner words are both 0 keeps the library's: no fog: D = R0 (V1+R0 with SPECULARENABLE), G = R0.a, sum clamped; fog: A = fog factor, B = R0 (or V1+R0), C = fog colour. The game's four programs rely on it for fog (answers world.md's question on DETAIL_BLENDED fog) |
| `Device::SetPixelShader`, `CreatePixelShader`, `SetPixelShaderConstant`, `pixelShaderConstantColor` | `0x00268c30`, `0x00268ba0`, `0x00268e30` (called by `0x00044cd0` with c0 = the blend level) | verified | CreatePixelShader keeps a copy of the 60-dword definition. SetPixelShader copies its first 57 dwords to render states 0..56 and its texture modes to PSTEXTUREMODES (136), so SetRenderState can change the program; it loads the final combiner only when its two words are not both 0. SetPixelShaderConstant limits each component to 1 (a NaN becomes 1), raises it to 0, multiplies it by 255 and rounds to the nearest integer with ties to even (the SSE conversion in its default rounding mode), packs the four as ARGB and writes it to every stage whose PSC0Mapping/PSC1Mapping nibble, and to the final constant whose PSFinalCombinerConstants nibble, names the constant |
| `combiners::generateGlsl`, `evaluate` | the four programs at `0x00345d78`, `0x00345e68`, `0x00345f58`, `0x00346048`; `0x00044820` | inferred | NV_register_combiners semantics: input mappings, AB/CD products or dot products, sum or mux on R0.alpha (MSB/LSB), scale/bias applied as (x + bias) * scale, -1..1 clamping, blue-to-alpha, R0.alpha starting as T0.alpha, the final combiner A*B + (1-A)*C + D with E*F and V1+R0. Texture modes none, 2D/3D projection, cube, pass-through and clip plane (the game's programs use 2D projection only); the D3D texture-mode adjustment to the bound texture's type. Float arithmetic instead of the NV2A's 9-bit signed registers (results can differ by a step) |
| `nv2a::decodeInstruction`, `encodeInstruction`, `parseVertexProgram`, `disassemble` | `0x00263710` D3DDevice_CreateVertexShader (types 0x2078/0x7378); the 14 programs | verified | The field layout decodes all 14 programs to the expected transforms and the XDK epilogue, and re-encodes every word of them unchanged (tests/xgfx RetailShaders). A paired MAC + ILU writes the ILU result to r1 whatever the temp field says: `0x00345cb0` reads r1 after `mov oD0, v2 + rcp r1.x, r2.w` with temp field 7 |
| `nv2a::execute`, `translateToGlsl` | the 14 programs | inferred | NV_vertex_program operations (MOV, MUL, ADD, MAD, DP3, DPH, DP4, DST, MIN, MAX, SLT, SGE, ARL with floor (OpenMA: an address beyond -256..192, which reaches no constant, is held there, so that no float-to-int conversion overflows); RCP, RSQ of the absolute value, EXP/LOG partial forms, LIT with the power clamped to (-128, 128)); RCC clamped to 5.42101e-20..1.884467e+19 (XDK documentation); reads of c outside 0..191 return 0; temporaries start at 0 and results at (0, 0, 0, 1). The GPU checks against the CPU reference in rendertest cover every operation |
| `vertexProgramPart` (screen space) | the XDK epilogue in all 14 programs (`mul oPos.xyz, r12, c[-38] + rcc r1.x, r12.w; mad oPos.xyz, r12, r1.x, c[-37]`) | inferred | xgfx keeps c[-38] = (w/2, -h/2, zScale * (maxZ - minZ), 1) and c[-37] = (x + w/2, y + h/2, zScale * minZ, 0) of the viewport in back-buffer pixels (zScale 2^24 - 1 for D24S8, inferred) and maps oPos back to clip space with the same constants, so any program, with or without the epilogue, lands where the Xbox put it. oFog.x is the fog distance, oPts the point size in back-buffer pixels (part 1, the particle program), colours clamped |
| `parseVertexDeclaration`, `bindDeclaration`, `bindFvf` | declarations `0x00345bdc` (v0 FLOAT3, v2 FLOAT3, v9 FLOAT2) and `0x00345d54` (v0 FLOAT3, v1 FLOAT1, v2 D3DCOLOR) | inferred | D3DVSD tokens (STREAM, REG, SKIP, END) and the Xbox type codes (low nibble the NV2A type, high nibble the count); FVF programs read the D3DVSDE registers |
| `EmbeddedShaders` (`kEmbeddedVertexPrograms`, `kEmbeddedDeclarations`, `kEmbeddedPixelShaders`) | census.md 4.12; render.md 7; `0x00044820` DetailBlendedMaterial::CreatePixelShader | verified | Addresses, instruction counts and combiner counts checked against the user's executable at load time and by the gated tests |
| `Swizzler`, `swizzle`, `unswizzle` | `0x002016f0` (masks of `0x00201950` Swizzle16Bit / `0x00201a70` Swizzle32Bit) | verified | x on the even bits of the shared range, the larger dimension's extra bits above. No retail `.mgp` holds a swizzled uncompressed level (the power-of-two textures are DXT, the others linear), so only textures the game makes at run time (the TIFF path, `0x0003f590`) use it |
| `xboxFormatInfo` (`Resources`) | engine format table `0x00345c58`; `0x000370b0`; `0x00036990` | inferred | Swizzled, linear (LIN_, 64-byte pitch: the XDK's alignment, inferred), DXT and depth formats. 0x3d, the table's entry 10, is LIN_R5G5B5A1 (answers render.md open question 5); it, R6G5B5 and AL8 are converted on the CPU. P8 is refused (render.md 6.1: the game rejects palettised textures) |
| YUY2 (0x24), UYVY (0x25), `yuvRowToBgra` | `0x00207630` BinkMovie::Open (image type 0x12, Bink copy format 13: the movies' `ImageType = YUV2`, e.g. `Movie\MAIntro\MAIntro.mgv`) | inferred | Linear rows of texel pairs (Y0 U Y1 V; U Y0 V Y1), converted on the CPU to A8R8G8B8 with BT.601 studio range in the 8-bit integer form of Microsoft's YUV format documentation (C = Y - 16, D = U - 128, E = V - 128; R = (298C + 409E + 128) >> 8, G = (298C - 100D - 208E + 128) >> 8, B = (298C + 516D + 128) >> 8, clipped). The NV2A's own conversion is not documented |
| texel coordinates of linear textures (`PsConst::TexScale`, `Texture::IsLinear`) | `0x00048d00` (Sprite2DMgr: texels for a linear texture, 0..1 otherwise); `0x00206cd0` BinkMovie::Draw (u 0..width, v 0..height) | inferred | A 2D texture of a linear format (LIN_, YUY2, UYVY) is addressed in texels, as the NV2A samples linear textures; the engine relies on it. Each stage's 2D coordinates are scaled by (1 / width, 1 / height) of its texture, 1 for swizzled and DXT textures; point sprites keep their 0..1 coordinates |
| `FixedFunction` vertex part (lighting) | light Apply functions `0x0003d990` (directional, type 3), `0x0003dc50` (point, type 1, attenuation 1, 0, 2/range^2), `0x0003df90` (spot, type 2); `0x0003c750` SetupLighting | inferred | Direct3D 8's formulas: emissive + ambient * (global + sum of light ambient) + diffuse * sum(N.L) + specular with the half vector (local viewer), per-light attenuation 1 / (a0 + a1 d + a2 d^2) within the range, spot cones with falloff, colour sources with COLORVERTEX, NORMALIZENORMALS; lights given in world space are moved to eye space |
| `FixedFunction` vertex part (texture coordinates) | ENV `0x00043750` (CAMERASPACEREFLECTIONVECTOR, COUNT3, camera inverse) | inferred | Generation (normal, position, reflection vector, Xbox sphere map), texture matrices with D3D's padding (2D coordinates as (u, v, 1, 0)), COUNTn and PROJECTED |
| `FixedFunction` pixel part (texture stages) | the material pass functions (render.md 7) | inferred | Every D3DTOP but PREMODULATE (taken as SELECTARG1) and the bump-mapping ones; COMPLEMENT/ALPHAREPLICATE; TEMP; DOTPRODUCT3 replicated to alpha; each stage clamped to 0..1; a stage without a texture reads white; 2D coordinates divided by w as the NV2A projects them |
| `Device::LightEnable` (8 active) | `0x00036130` D3DLightMgr (a pool of 64 indices) | inferred | Any index; at most 8 enabled, the NV2A's limit |
| `Device::Clear`, `SetViewport`, `SetRenderTarget`, `CopyRects`, `Present`, fences | `0x00266a10` D3DDevice_Clear; `0x00033890` Renderer::Clear, `0x00037820`; `0x00036df0`/`0x00036f30`/`0x00036d30` RenderTargetStack; `0x00034590`; `0x00037490` DeviceWrapper::Present | inferred | The back buffer is the game's 640x480, scaled to the RHI's scene target; viewport reset to the target by SetRenderTarget; Clear clears the viewport, or its rectangles clipped to the viewport, and leaves depth and stencil alone without a depth buffer, as D3DDevice_Clear does; any of D3DCLEAR_TARGET_R/G/B/A clears all four channels, where the NV2A clears only those named (the game always passes all four, `0x00037820`). Fences complete with the frame (the RHI paces the CPU) |
| render target depth | `0x00036df0` RenderTargetStack::Push, `0x00036990` | deviation | The original renders into a texture with the main depth buffer when it is large enough; the RHI needs depth and colour of one size, so xgfx uses a private depth texture of the target's size: depth written in a target pass is not seen by the scene (and the reverse) |
| `Device::GetStreamSource` | `0x00263b30` D3DDevice_GetStreamSource (called by the vertex buffer pool's Free, `0x00046680`) | inferred | Stream 0's buffer and stride (the RHI has one stream: null and 0 for the others). No reference is taken: the game compares the pointer and drops it |
| `Device::SetGammaRamp` | none (XDK D3DDevice_SetGammaRamp) | inferred | The Xbox applies the ramp at scan-out; xgfx applies it to the scene target at Present (a copy and a lookup pass, nothing when the ramp is the identity) |
| `Device` passes, shader cache, constant blocks, `ShaderGen`, `OPENMA_DEBUG_XGFX_SHADERS`, `OPENMA_DEBUG_XGFX_TRACE` | none | openma | Generated GLSL per state key, compiled once through `render::Device::createShader`; vertex buffers written after a draw in the same frame are drawn from per-frame memory. The trace writes every draw of the frames it names (counted by Present) to `xgfx_trace_<frame>.txt`: primitive, counts, stride and the bytes read, target and viewport, the fixed function's FVF, lighting, material and lights or the program, the pixel shader or the texture stages, the textures and the render states |
| `tools/rendertest` xgfx cases | none | openma | Headless; probes against the CPU references; both backends compared |

## Missing

| MA | What porting it needs |
| --- | --- |
| BUMPENVMAP/BUMPENVMAPLUMINANCE stage operations; combiner texture modes 6..18 (bump, BRDF, dot products, dependent reads) | the game uses neither (render.md 7: BUMP uses DOTPRODUCT3; its four pixel shaders project in 2D) |
| VERTEXBLEND (137), skinning by several world matrices | not used by the retail renderer (Granny poses are applied on the CPU, render.md 8.3); add if a caller appears |
| TWOSIDEDLIGHTING, BACK* material sources, BACKFILLMODE, oB0/oB1 | two-sided lighting in the fixed-function generator and back colours in program translation |
| state programs (type 0x7378) and programs writing constants | no game program does |
| multi-stream declarations, SHORT/NORMSHORT/PBYTE/NORMPACKED3/FLOAT2H types | the RHI has one stream and float/colour formats |
| 16-bit back buffer (R5G6B5 + D16, `0x000370b0` depth mode 1) | the RHI's 16-bit scene target (render.md Missing) |
| WRAP0-3, MAXMIPLEVEL, COLORKEYOP/ALPHAKILL/COLORSIGN, DITHERENABLE, LOGICOP, LINEWIDTH, EDGEANTIALIAS, MULTISAMPLE* states | stored and ignored |
| P8 textures (device palettes) | not used by retail data |
| D3DX loaders (`0x002764f6`, `0x00276892`, `0x002760fb`, `0x0027621e`) | the texture loaders of the `fmt`/`game` port |
| `0x002653e0` (renderer vtable[23] query) | unidentified |

## Summary

27 rows: 8 verified, 16 inferred, 1 deviation, 2 openma.
