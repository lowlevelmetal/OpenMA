<!-- Adapted from OpenMM2 (GPL-3.0-or-later, same author). -->
# Architecture

OpenMA is split into static-library modules under `src/`, linked into the
`openma` executable, the `matool` developer tool and the `rendertest`
renderer check. **Lower modules never depend on higher ones**: a module may
link only the modules listed before it in `OPENMA_MODULES` (root
`CMakeLists.txt`). A module is built once `src/<module>/CMakeLists.txt`
exists, so modules land independently.

```
core  vfs  fmt  platform  render  xgfx  input  audio  video  ui  net  game  app
 ──────────────────────────── may use any module to its left ────────────────▶
```

| Module | Status | Responsibility |
|--------|--------|----------------|
| core | partly ported | logging, INI settings, files (`RandomAccessFile`, `SubFile`), paths, strings, the platform-identical libm; ported from the original: the math module, vectors, matrices, transform and box geometry (`core/Math.h`), the MT19937 and C runtime random streams, the game clock and stopwatch, the command line and the launch-data store ([parity/core.md](parity/core.md)) |
| vfs | ported | read-only sources of the game's files: the Xbox disc image (XDVDFS, XISO or full dump), a folder of the disc's files, the `.mgf` archives (plain and packed), the mount stack; the engine's file layer (path rules, `FileManager`, `StreamIO`, `FileCache`), see `docs/parity/files.md` |
| fmt | planned | readers of the game's formats: XBE certificate (as data), XPR textures, Granny `.gr2`, XACT `.xwb`/`.xsb`, `.d1Bank`, ... |
| platform | skeleton | SDL3 window and display modes, raw keyboard/mouse/gamepad devices (rumble kept, no force feedback), clock and frame limiter, native dialogs, ImGui platform glue |
| render | in progress | the RHI: `Device` with Vulkan 1.1 and OpenGL 3.3 backends (automatic Vulkan -> OpenGL fallback) carrying the D3D8 state model (FVF-style vertex layouts, the Xbox texture formats, cube maps, render targets, D24S8 stencil, D3D blending, shader-side fixed function, runtime GLSL/SPIR-V shaders), scene target with MSAA and render scale, composite, `Overlay2D`, ImGui renderer, screenshots, `[Display]` settings |
| xgfx | in progress | a Direct3D 8 (Xbox) shaped layer over `render` (`xgfx::Device`, the XDK's names and values): render and texture stage states with the Xbox numbering, transforms, material, lights, textures and buffers in the Xbox layouts, render targets, gamma; the fixed function as generated GLSL; the game's NV2A vertex programs translated to GLSL and its register-combiner pixel shaders emulated, both read from the user's XBE; the ported renderer calls it where the original called D3D |
| input | planned | the virtual Xbox controller per port (`XINPUT_GAMEPAD` shape) fed by keyboard, mouse and any SDL gamepad, with bindings |
| audio | planned | software mixer with DirectSound semantics, SDL3 output, the game's sound banks |
| video | started | Bink 1 movies: the container, video and DCT audio decoders translated from FFmpeg, a player (`Movie`) and its 5.1 sound stream (`MovieAudio`); see `docs/formats/bink.md` |
| ui | planned | the OpenMA settings page and ImGui widgets |
| net | planned | transport and LAN discovery replacing Xbox System Link |
| game | planned | the ported game code: the original executable's own logic |
| app | skeleton | command line, `openma.ini`, game data setup, the main loop and its screens |

## Game data

The original game is never modified or executed. At startup the configured
game data source (`[GameData] Source` in the user's `openma.ini`, `--source`
for one run, or an installer's `openma-install.ini`) is checked
(`vfs::checkGameSource`): the disc image, or a folder holding the disc's
files. The source is identified by the title id in the certificate of
`default.bak` when present (the original executable kept next to a
media-patched `default.xbe`), else `default.xbe`, and must hold
`Common.mgf`, `text.mgf`, `movies.mgf` and `Audio/SFX.d1Bank`, names
matched without regard to case. The XBE is only ever read as data: it is
never loaded as code, and no protection is bypassed. The source's root is
mounted in `app::Context` (`disc`); the game's file layer maps it as `D:`
and reads the packed archives in place instead of copying them to a cache
drive as the Xbox did.

## The main loop

`app::run` owns the frame: events (to ImGui first, then to `platform::Input`),
`Screen::update`, `drawScene`, the overlay pass with ImGui, present. OpenMA's
own screens (setup, later the settings page) are `Screen`s; the original's
per-frame body (its timer, input poll, game state machine and renderer, see
the boot map) runs inside the game screen once ported, so the original's own
front end, missions and multiplayer stay in ported code. The original
measures its own frame time (a smoothed variable step fed to the game in
whole milliseconds); that rule is ported with the game, not imposed by
`platform::FrameClock`, which only paces OpenMA's own screens.

## Frame rate: the game's clock and drawing between its frames

OpenMA can draw at any frame rate, uncapped included, without changing how
the game plays.

The original ran its whole frame (input, game update, drawing, menus,
sound) once per presented frame. It presented every second vertical blank
(present interval `0x80000002`): about 29.97 frames a second on an NTSC
console. Its timer (MA 0x1f280 `Timer::Tick`) turns the measured interval into
a whole number of milliseconds by truncation. Game behaviour depends on that
step:

- At 144 frames a second a 6.94 ms frame becomes 6 ms, so the game runs
  14% slow.
- Above 1000 frames a second the step is 0.
- Rates, decays and snaps tuned at 33 ms change at other steps.

So OpenMA separates the two halves of the original frame:

- **Game frames** run everything the original frame did except drawing:
  input, `Game::Update`, the execute pass, messages, deletes, menus' and the
  HUD's logic, sound. They run on a virtual clock that advances in the
  original's cadence: one game frame every two NTSC fields, 1001/30000 s.
  The ported `Timer::Tick` reads that clock, so it sees the same intervals the
  console produced and hands the game the same steps (33 ms, the original's
  truncation included). Real time decides how many game frames are due. An
  accumulator runs up to a few game frames per drawn frame. When the machine
  falls further behind, the original's own rule applies: one game frame with
  the real elapsed time, so the game slows the way it did on the console.
- **Drawn frames** happen at the display rate the settings page selects:
  - *Original (30 Hz)*, the default, draws once per game frame, exactly as
    the console did.
  - 60, 120 and 144 Hz.
  - *Unlimited*, with vsync on or off.

  Between two game frames a drawn frame blends every drawn state from the
  previous game frame's to the current one by `alpha` (time since the last
  game frame / the game frame's length). This follows OpenMM2's StepHistory
  (`game/Interpolation.h` in OpenMM2):
  - scene nodes' world matrices: positions lerped, orientations slerped,
    scales lerped, and a move larger than a jump limit drawn without blending
  - the cameras
  - the Granny animation sample times
  - particle positions and sizes
  - time-driven sprite and UV animation

  Menus and the HUD show the state of the last game frame.

Drawing never feeds back into a game frame, so the game's behaviour is the
same at every display rate. That is what the parity records check. The
cost is the same as in OpenMM2: what is drawn lags real time by up to one
game frame. Simulating at the display rate instead would change the game, so
it is not offered by default.

## Accuracy

Behaviour is reproduced from evidence, in this order:

1. **the original executable** (the unpatched retail XBE, analysed as
   described in CLAUDE.md; documentation only, never shipped or run);
2. **the game's data files** (the retail disc);
3. **public documentation** (the Xbox Development Kit's documentation of
   Direct3D 8, DirectSound, XInput and the other libraries the executable
   links, for the semantics of library calls OpenMA replaces);
4. **observation** of the original game running.

Where the executable and an inference disagree, the executable wins. Code
and docs cite the original function each rule comes from by address and
name (`// MA 0x0001f280 Timer::Tick`), since the original has no symbols;
anything inferred is marked as such so it can be checked later. The
per-function record is kept in [parity/](parity/README.md).

Enhancements (any resolution, widescreen, Vulkan, keyboard and mouse,
remapping) sit on top and are off by default where they would change what
the original showed or did; development aids are `OPENMA_DEBUG_*`
environment variables, off unless set.

## Conventions

Math follows the original (Direct3D 8 / D3DX): 32-bit floats, row vectors,
row-major 4x4 matrices with the translation in row 3, left-handed with +Y up
and +Z forward, depth 0..1. The RHI uses the same clip space on both
backends. Colours are gamma-space RGBA8 throughout, like the Xbox frame
buffer.
