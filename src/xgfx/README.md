# xgfx: the Direct3D 8 (Xbox) layer

`xgfx::Device` (`Device.h`) is the Direct3D 8 device of the Xbox XDK the
game was built with (4831), drawn with the RHI (`render::Device`). The
ported renderer calls it where the original called D3D, with the XDK's
names and the Xbox's values (`XboxD3D.h`): render states numbered as on the
Xbox (simple, deferred and complex blocks), texture stage states, textures,
transforms, D3DMATERIAL8, D3DLIGHT8 (any index, 8 enabled), vertex shaders
(an FVF code or a program), pixel shaders (register combiners), streams,
inline indices, Clear, viewports, render targets, CopyRects, the gamma ramp.

| File | What it does |
|---|---|
| `XboxD3D.h` | the enumerations and structures, with where their values come from |
| `Device.h/.cpp` | the device: state, passes, draws, the shader cache, the constant blocks |
| `StateMapping.h/.cpp` | render and texture stage states to RHI pipeline, fixed and sampler state |
| `Resources.h/.cpp`, `Swizzle.h/.cpp` | textures in the Xbox layouts (swizzled, LIN_ rows, DXT), cube textures, surfaces, vertex and index buffers |
| `FixedFunction.h/.cpp` | Direct3D 8's transform, lighting, texture coordinate generation and texture stages as GLSL, per state key |
| `VertexProgram.h/.cpp` | NV2A vertex programs: decoder, encoder, disassembler, CPU reference, GLSL translation |
| `VertexDeclaration.h/.cpp` | D3DVSD declarations and how program inputs reach the RHI's vertex inputs |
| `Combiners.h/.cpp` | register combiner programs (D3DPIXELSHADERDEF): GLSL and a CPU reference |
| `ShaderGen.h/.cpp` | joins a vertex part and a pixel part into one runtime shader |
| `Xbe.h/.cpp`, `EmbeddedShaders.h/.cpp` | the game's 14 vertex programs, 2 declarations and 4 pixel shaders, read from the user's XBE at run time |

How a draw becomes RHI work:

```
SetRenderState / SetTextureStageState / SetTexture / SetVertexShader / SetPixelShader ...
DrawVertices(D3DPT_TRIANGLESTRIP, start, count)
  -> pipeline state, depth bias, alpha test, fog, point state (StateMapping)
  -> a state key: the fixed function's (FVF, lighting, lights, texgen, ...)
     or the program's id, plus the texture stages' or the combiners' program
  -> the shader for the key (generated and compiled once; ShaderGen)
  -> the constant block: matrices, material and lights, or the 192
     program constants with the viewport constants c[-38]/c[-37]; the
     combiner and texture factor constants
  -> render::Device::draw
```

Vertex programs keep the Xbox's screen-space output: the program writes
oPos through the viewport constants (the XDK's epilogue), and the
translated shader maps it back to clip space with the same constants.

Every vertex is moved by the D3D library's screen-space offset, 0.53125
back-buffer pixels right and down (MA 0x00265560 SetScreenSpaceOffset with
the (0, 0) of the library's default state; `kScreenSpaceOffsetBias`), as the
library moves them on all three paths (fixed function, programs through
c[-37], pre-transformed vertices), and the moved position is cut towards
zero to the NV2A's 1/16 pixel (`kSubpixelGrid`, from public hardware tests;
`render::FixedState::subpixelGrid`, done in back-buffer pixels by
`ma_finishPosition`). The 0.53125 is half a pixel and half a grid step, so
the cut puts Direct3D's integer pixel centres exactly on the samples at
(i + 0.5): a rectangle from 0 (`Sprite2DMgr::DrawRect`: fades, letterbox,
menu backgrounds) starts at 0.5 and covers the first column and row by the
top-left rule, and a quad whose corners the 2D layer moves by -0.5 starts
at 0 and samples every texel at its centre, so the game's point-sampled
render-target copies (the terrain lightmap every frame) are exact. Where
the scene target is scaled, a pre-transformed position on a back-buffer
pixel centre moves to the pixel's corner, so the 2D layer covers the
back-buffer pixels it covers at 1x (no line along the screen's edges at any
window size or render scale).

A vertex shader wider than the stream's stride is drawn as the NV2A draws
it: each element at its declared offset, reading into the next vertex, and
zeros where the last vertex runs past the buffer (`streamFit`; the game's
salvage auras). Vertices themselves past the end are refused with a warning.

Point sprites follow the Xbox library: with `D3DRS_POINTSPRITEENABLE` the
texture stages start at stage 3 (the D3D library's texture-stage set-up,
MA 0x00270ed0), where the game binds its particles' texture and operations;
stages 0-2 do not run. No point is larger than 63.875 back-buffer pixels,
the NV2A's point size register's limit (MA 0x0026d7f0; `kMaxPointSize`):
a program's oPts, POINTSIZE_MAX and so every fixed-function size are held
to it before the scale to the target, so the game's particles, whose size
is projected by their program (oPts = size * 480 / w), stop growing near the
camera as they did on the Xbox.

A texture stage whose operation reads `D3DTA_TEXTURE` (or the texture's
alpha as its blend factor) with no texture set does not read a texture at
all: the library gives that argument no register (MA 0x00270e30) and makes
that part of the stage (colour or alpha) CURRENT * 1, the diffuse colour on
the first stage, keeping the operation's scale and bias. Such a stage passes
CURRENT on (doubled for MODULATE2X); the game relies on it where a material
leaves stages on for the next draw (Mission01's leaf cards after
`AnimatedMaterial`'s cross-fade).

Development aids: `OPENMA_DEBUG_XGFX_SHADERS=<folder>` writes every
generated shader's sources there. `OPENMA_DEBUG_XGFX_TRACE=<first>[-<last>]`
writes every draw of those frames (counted by `Present` from 0, which can lag
the application's frame count while the game loads) to
`xgfx_trace_<frame>.txt` in the working folder: primitive, counts, stride and
the bytes it reads, target, the stream and first vertex (and every point of a
point list: position, size and colour of each particle), the fixed function's
FVF, lighting, material and lights or the vertex program and its first
constants, the pixel shader or the texture stages that run, the bound
textures with their formats, the files they were loaded from
(`Texture::debugName`, set by the engine's texture loader) and whether the
draw samples them, the sampled stages' addressing, filters and LOD bias, and
the render states (z, cull, blend, alpha test, fog, stencil, points), to see
why a draw comes out wrong. `OPENMA_DEBUG_XGFX_SKIP=<text>[,<text>...]`
leaves out every draw that samples a texture whose file contains one of the
texts (traced as skipped), to find out which draws make something on screen.

Tests: `tests/xgfx` (decoder on hand-built words, CPU references, every
generated shader compiled for both backends with glslang; with
`OPENMA_GAME_DATA`, the game's own shaders) and the headless
`rendertest --conformance` cases `xgfx-*`, which draw through xgfx on both
backends and probe the images against the CPU references. The parity record
is `docs/parity/xgfx.md`.
