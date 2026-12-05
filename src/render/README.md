<!-- Adapted from OpenMM2 (GPL-3.0-or-later, same author). -->
# Rendering (`ma_render`) and platform (`ma_platform`)

## Platform (SDL3)

| Header | Purpose |
|---|---|
| `platform/Platform.h` | `init()`/`shutdown()`, `pollEvents()` (feeds `Input`, an optional raw-event hook for ImGui, and dispatches dialog callbacks), monotonic clock, `sleepPrecise()` |
| `platform/Window.h` | `Window` (Vulkan or OpenGL), `applyMode()` for windowed / borderless / exclusive fullscreen on any display, pixel size and DPI scale, `enumerateDisplays()` |
| `platform/Input.h` | Polled keyboard (HID scancodes), mouse (window pixels), text input, gamepads (SDL mappings, hotplug, rumble, type, face labels, GUID) and raw joysticks. The virtual Xbox controller the game reads (the `input` module) is built on this. |
| `platform/Dialogs.h` | Blocking message boxes; async native file/folder pickers (callbacks run on the main thread from `pollEvents()`) |
| `platform/Clock.h` | `FrameClock` (frame delta with a configurable clamp) and `FrameLimiter` (frame cap independent of vsync) |
| `platform/ImGuiPlatform.h` | Dear ImGui SDL3 platform glue |

## Render hardware interface

`render/Device.h` is the API the engine draws with (the ported game reaches
it through the Direct3D 8 shaped `xgfx` layer). One `Device` draws into one
window; `render/Renderer.h` creates both, trying Vulkan first and falling back
to OpenGL 3.3 (the reason is kept in `Renderer::fallbackReason`).

```
device.beginFrame()                     // false while minimised
  device.beginRenderTarget(rt, clear)   // optional: passes into textures
  device.endRenderTarget()
  device.beginScene(clear)              // offscreen 3D target: MSAA + render scale
    setFrameConstants(camera, fog, lights)
    draw(DrawCall{state, shader, layout, buffers, textures, fixed, constants}) ...
    copyToTexture(rect, texture, ...)   // D3D's CopyRects from the back buffer
  device.endScene()
  device.beginOverlay(clearColor)       // scene composited onto the window
    Overlay2D / ImGuiRenderer / draw()  // native resolution
  device.endOverlay()
device.endFrame()                       // present
```

What the RHI carries (`render/Types.h`), the same on both backends:

* **Vertices**: `VertexLayout`, one interleaved stream described like a D3D8
  FVF (`VertexLayout::fromFvf`): XYZ or pre-transformed XYZRHW positions,
  blend weights, normals, point size, diffuse/specular `D3DCOLOR`s, up to
  four texture coordinate sets of 1-4 floats. Each semantic has a fixed
  shader input location; semantics a layout lacks read Direct3D's defaults
  (`kVertexDefaults`). The baseline `Vertex3D`/`Vertex2D` formats drive the
  built-in shaders.
* **Textures**: A8R8G8B8, X8R8G8B8, R5G6B5, X1R5G5B5, A1R5G5B5, A4R4G4B4, L8,
  A8, A8L8 (stored natively with a swizzle so sampling returns what Direct3D
  returns), DXT1/3/5 (uploaded as BC1/2/3, decoded on the CPU where the
  device lacks them or `OPENMA_DEBUG_NO_BC=1`), P8 (expanded through its
  palette on upload), D24S8 (depth targets, sampled as depth), plus
  OpenMA's RGBA8. 2D and cube textures with mip chains;
  `render/TextureFormats.h` has the sizes and the CPU decoders.
* **Render targets**: colour textures (RGBA8, A8R8G8B8, X8R8G8B8, R5G6B5; a
  level or a cube face) and D24S8 depth textures, both sampleable; targets
  without alpha keep alpha 1, as does the scene target (Direct3D's
  X8R8G8B8 back buffer). `copyToTexture` copies (and scales, bilinearly) a
  rectangle of the scene or of the current target into a texture.
* **State** (`PipelineState`): every D3D blend factor and operation
  (constant colour from the draw), colour write mask, cull none/CW/CCW
  (`d3dCull`), solid/wireframe/point fill, depth test/write/function, depth
  bias with the Xbox ZBIAS mapping (`DepthBias::fromXboxZBias`), the full
  stencil state (front/back faces, reference, read and write masks, all
  operations) for the game's two-pass shadow volumes and two-sided stencil,
  stencil-only clears; triangle list/strip/fan, line list/strip, point list
  and quad list (converted to triangles by `Device::draw`), 16 or 32-bit
  indices.
* **Fixed function in shaders** (`FixedState`, `shaders/prelude_common.glsl`):
  the alpha test with every comparison against an 8-bit reference, table
  fog (linear, exp, exp2) from the eye depth, Direct3D point sizes and
  sprites, XYZRHW positions in the original's screen space (`rhwViewport`,
  e.g. 640x480, scaled to the target), the Xbox screen-space offset.
* **Runtime shaders** (`Device::createShader`, `ShaderDesc`): GLSL stage
  bodies written against the preludes; Vulkan compiles them to SPIR-V with
  glslang (`render/ShaderCompiler.h`, built from source), OpenGL compiles
  GLSL 3.30. Identical descriptions share one program, and pipelines (Vulkan)
  are cached by state, shader, vertex layout and pass. Resources: frame
  constants (set 0 / block 0), the fixed-function block and the shader's
  own `USER_BLOCK` (set 1 / blocks 2 and 3), four texture stages `maTex0..3`
  (set 2 / units 0-3), draw constants as push constants (block 1).

Conventions (both backends):

* `Mat44` row-major with row vectors, left-handed, D3D-style clip space
  (y up, depth 0..1); `Mat44::perspectiveFovLH` / `orthoOffCenterLH`.
  Vulkan flips y with a negative viewport height (core in 1.1); OpenGL remaps
  depth in the vertex shader (`clipFixup` in `shaders/prelude_common.glsl`).
* Pixel coordinates have their origin at the top-left in every pass.
  Offscreen targets are stored top row first on both backends: OpenGL
  renders them upside down (`clipFixup` negates y, the front face and the
  point sprite origin are swapped to match), so a rendered or copied texture
  samples the same as an uploaded one.
* Everything is gamma-space with UNORM targets, like the original; no sRGB
  conversion is applied.
* The built-in shaders are written once (`shaders/*.vert|frag`) against the
  preludes and compiled to SPIR-V for Vulkan and to GLSL 3.30 for OpenGL at
  build time (validated by glslangValidator when available); the preludes
  are embedded for the runtime shaders.

## Display options

`render/DisplaySettings.h` holds every option the game persists (`[Display]`
section): backend, window mode, display, window size, fullscreen mode, vsync
(off/on/adaptive/mailbox), frame cap, MSAA, anisotropy, render scale (0.25-2,
super/sub-sampling), UI scale mode, FOV mode, ultrawide limit, GPU, validation.
`applyDisplaySettings()` applies changes live and reports when a new renderer
is needed (backend/GPU/validation).

`render/Projection.h`:

* **FOV**: `computeProjection()` fits a camera given by its vertical FOV on
  the original 4:3 screen to the window: Hor+ (default: vertical FOV kept),
  Vert- or stretched 4:3, with an optional maximum aspect for ultrawide
  screens.
* **UI**: `computeUiLayout()` maps the 640x480 UI space to the
  window (fit with bars, stretch, or integer scale). `UiLayout::left/right`
  expose the visible virtual range so HUD elements can be anchored to the
  real screen edges. `Overlay2D` batches quads in that space.

## Testing

`tools/rendertest` draws a lit, fogged, textured scene with alpha-tested
and translucent geometry, the 640x480 overlay and an ImGui settings panel:

```
rendertest --backend vulkan --frames 60 --screenshot out.png --validation
rendertest --backend opengl --stress    # walks MSAA/scale/vsync/mode/backend changes
rendertest --headless ...               # SDL's offscreen video driver: no window appears
```

With `--frames`, animation is driven by the frame number, so screenshots from
the two backends can be compared pixel by pixel; the exit code is 3 if the API
reported validation errors. The validation layer can be used without
installing it system-wide via `VK_ADD_LAYER_PATH`.

`rendertest --conformance` (always headless; also the `render.conformance`
test) renders one 320x240 image per RHI feature case (texture formats, mip
chains, cube maps, render targets, copies, depth, stencil, blending, alpha
test, fog, culling and fill modes, points and sprites, primitive types,
vertex layouts, the built-in shaders, and the `xgfx-*` cases that draw
through the Direct3D 8 layer) through both backends, checks probe
pixels against values computed on the CPU and compares the two images
(`--out dir` writes them and their difference, `--case name` runs one,
`--msaa n` uses a multisampled scene, `--validation` turns on the debug
layers). It exits 77 when a backend cannot be created.
