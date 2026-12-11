# Parity record: render (the RHI)

## Scope

`src/render/` (class O: OpenMA's replacement of the Direct3D 8 library
linked into the XBE, which the game reaches through `mgD3DRenderer`,
render.md 2-3) and `tools/rendertest/` (class O). The RHI ports no game
function; it carries the D3D8 (Xbox) state model the game uses, with the
same results on Vulkan and OpenGL, for the `xgfx` layer that will port the
renderer. The rows below are the places where the RHI's behaviour was taken
from the executable (game code, or the replaced D3D library's code read as
documentation) rather than from public D3D8 semantics, and the
OpenMA-only parts that must not change what the original showed.

Library sections are replaced wholesale (README "The reverse audit"); the
addresses `0x0026xxxx` below are in the D3D section, read to settle
semantics only.

## Rows

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `render::DepthBias::fromXboxZBias` | `0x00267440` D3D ZBIAS render-state handler (library, replaced); `0x00034390` Renderer::SetZBias | inferred | The handler converts the (unsigned) ZBIAS to float and sets POLYGONOFFSETZSLOPESCALE = -0.25 * zbias, POLYGONOFFSETZOFFSET = -zbias and enables the solid, wireframe and point offsets when zbias != 0. The RHI keeps constant = zbias, slope = 0.25 * zbias (towards the viewer) and both backends enable the offset for every fill mode. The NV2A offset unit is taken as one step of the 24-bit depth buffer (inferred); a D32F fallback has the same unit for depths 0.5..1 |
| `render::PointState`, `ma_pointSize`, `ma_pointSizePixels` (`shaders/prelude_common.glsl`) | `0x002112f0` mgFX::ParticleEmitter::RenderSprites, `0x00041f30` (unnamed point-list draw), vertex program at `0x00345cb0` (bound at `0x00041ee1`) | inferred | The particles are point lists drawn with RS 118/119 = 1 (POINTSPRITEENABLE / POINTSCALEENABLE by the XDK's deferred-state order, anchored at render.md 2.1's 102 LIGHTING, 110 and 115) and LIGHTING 0, through a 10-instruction program that writes oPts = v1.x * c4.x / w with c4 = (back buffer height, 0, 0, 1) set by `0x00041f30` from the display settings, oFog = w, oD0 = v2. Sizes are therefore back-buffer pixels of a projected world size: the RHI measures point sizes in `rhwViewport` pixels and scales them to the target, so sprites keep their size relative to the screen at any resolution. A program's oPts is used as given (POINTSCALEENABLE applies to the fixed function only; inferred, NV2A), held by xgfx to the NV2A's largest point, 63.875 back-buffer pixels, before the scale to the target, as are POINTSIZE_MAX and so the fixed-function sizes (xgfx.md, `kMaxPointSize`). Answers fx.md open question 1 |
| `render::TextureFormat::D24S8`, scene depth-stencil | `0x000370b0` BuildPresentParameters | inferred | The 32-bit modes use X8R8G8B8 + D24S8 (16-bit mode R5G6B5 + D16 is not provided yet, see Missing). Vulkan uses D24S8 where the device has it, else D32F + S8; OpenGL D24S8 |
| scene target alpha (X8R8G8B8 semantics) | `0x000370b0` BuildPresentParameters | inferred | The back buffer has no alpha: writes to it are masked and clears store 1, so DESTALPHA reads 1 in blending as on the Xbox |
| `render::VertexLayout::fromFvf` | `0x00033b20` FVFFlagsToD3DFVF; `0x00040380` VertexData::GetStride | inferred | D3D8 FVF order and sizes (XYZ/XYZRHW/XYZB1-4, NORMAL, PSIZE, DIFFUSE, SPECULAR, TEX0-4 with TEXCOORDSIZE1-4). The game's own flag set (POINT, NORMAL, POINTSIZE, DIFFUSE, SPECULAR, RHW, UV1-4) converts to these codes; note that `0x00033b20` drops POINTSIZE (the particle stream's size reaches the vertex program through the declaration, not the FVF) |
| `render::StencilOp`, `render::StencilState` | `0x0004f1e0` shadow volumes, `0x000558b0` RenderQueue::Flush lightmap pass, the renderer's compare-function and stencil-op mappings (`0x000371e0`, `0x00037640`; scene.md 6.2) | inferred | The game's INCR/DECR are the Xbox's 0x8507/0x8508, wrapping (IncrementWrap/DecrementWrap); the two-pass z-fail volumes (ZFUNC GREATER, cull CW + INCR, cull CCW + DECR, ref 1) and the stencil-tested darkening rectangle are exercised by the conformance case `stencil` |
| `render::AlphaTestState` | `0x00034200` SetDefaultRenderStates, `0x0003d160` MaterialRenderState::Apply | inferred | ALPHAFUNC GREATER with ALPHAREF 0xe0 (normal blend) or 0; the shader compares the alpha quantised to 8 bits with the 8-bit reference (the NV2A's comparison precision is inferred) |
| `render::FogState` (table fog) | `0x000342f0` Renderer::ApplyFog; `0x0026dcb0` (the D3D library's fog update) | inferred | FOGTABLEMODE LINEAR with world-unit start/end; the factor is computed per pixel from the eye depth (w), D3D's table-fog formula. With FOGSTART equal to FOGEND the library programs a slope of 8192 per unit instead of 1 / (end - start), and so does `ma_fogFactor` |
| `render::BlendState`, `render::BlendOp` | `0x0003d160` MaterialRenderState::Apply | inferred | Normal/alpha/additive/subtractive use ONE/ZERO, SRCALPHA/INVSRCALPHA, SRCALPHA/ONE and SRCALPHA/ONE with REVSUBTRACT; the RHI offers every D3DBLEND factor and D3DBLENDOP, colour and alpha alike (`BlendState::d3d`) |
| `render::Topology::QuadList` (`Device::draw`) | `0x00268770` D3DDevice_DrawVertices (library, replaced) | inferred | The NV2A draws quads; both APIs get (0,1,2), (0,2,3) per quad. Which diagonal the hardware uses only matters for non-planar or interpolated quads (inferred) |
| `render::FixedState::screenOffset`, `subpixelGrid` | `0x00265560` D3DDevice_SetScreenSpaceOffset (through xgfx); the NV2A's subpixel grid (hardware, xgfx.md) | inferred | The offset is added to every vertex's screen position, in rhwViewport pixels (`ma_finishPosition`); with a grid of n the position (the viewport's origin included) is then cut towards zero to 1/n rhwViewport pixel, and where the target is scaled a pre-transformed position on a rhwViewport pixel centre moves to the pixel's top-left corner, so that edges through pixel centres bound the same pixels at any scale. Both are off (0) for the RHI's own draws; xgfx gives every draw the D3D library's 0.53125 + the game's (0, 0) (read in the library, `kScreenSpaceOffsetBias`) and the NV2A's 16 (`kSubpixelGrid`, from public hardware tests). That the NV2A samples pixels at (i + 0.5) and decides centres on an edge by the top-left rule, as both APIs do with top-row-first targets, is inferred; rendertest `xgfx-screen-edges*` checks both backends |
| `render::TextureFormat::A8` sampling (1, 1, 1, A) | none | inferred | No retail texture uses A8 (census.md 4.2) |
| `render::Device`, `vulkan/VulkanDevice.cpp`, `opengl/GlDevice.cpp`, `TextureFormats`, `ShaderSource`, `ShaderCompiler`, `Primitives` | none | openma | The backends; the y-up clip space, top-row-first offscreen targets on both APIs, the CPU decoders for devices without BCn, runtime GLSL/SPIR-V compilation, pipeline and program caches |
| `tools/rendertest` `--headless`, `--conformance` | none | openma | The two-backend conformance check (Conformance.h); headless through SDL's offscreen driver |

## Missing

| MA | What porting it needs |
| --- | --- |
| `0x000370b0` 16-bit mode (R5G6B5 + D16 back buffer) | a 16-bit scene target option and a D16 depth format |
| `0x00037490` DeviceWrapper::Present vsync (TWO_OR_IMMEDIATE, one-frame fence) | presentation pacing in the app (the RHI's vsync and frame cap); `xgfx`'s fences complete with the frame |

Provided since by `xgfx` (docs/parity/xgfx.md): the texture stage
states, D3DMATERIAL8 and the lights (generated fixed-function shaders), the
14 embedded vertex programs (NV2A translation), the DETAIL_BLENDED pixel
shaders (register combiners), render targets with the main depth buffer (a
private depth texture of the target's size, a deviation) and the gamma ramp
(a pass at Present).

## Summary

14 rows: 12 inferred, 2 openma (one row covers the backends as a whole).
