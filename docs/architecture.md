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
| core | skeleton | logging, INI settings, files (`RandomAccessFile`, `SubFile`), paths, strings, the platform-identical libm, the vector/matrix library (a D3DX-convention placeholder until the original's math is ported) |
| vfs | planned | read-only sources of the game's files: the Xbox disc image (XDVDFS, XISO or full dump), a folder of the disc's files, the `.mgf` archives, the mount stack |
| fmt | planned | readers of the game's formats: XBE certificate (as data), XPR textures, Granny `.gr2`, XACT `.xwb`/`.xsb`, `.d1Bank`, ... |
| platform | skeleton | SDL3 window and display modes, raw keyboard/mouse/gamepad devices (rumble kept, no force feedback), clock and frame limiter, native dialogs, ImGui platform glue |
| render | in progress | the RHI: `Device` with Vulkan 1.1 and OpenGL 3.3 backends (automatic Vulkan -> OpenGL fallback) carrying the D3D8 state model (FVF-style vertex layouts, the Xbox texture formats, cube maps, render targets, D24S8 stencil, D3D blending, shader-side fixed function, runtime GLSL/SPIR-V shaders), scene target with MSAA and render scale, composite, `Overlay2D`, ImGui renderer, screenshots, `[Display]` settings |
| xgfx | in progress | a Direct3D 8 (Xbox) shaped layer over `render` (`xgfx::Device`, the XDK's names and values): render and texture stage states with the Xbox numbering, transforms, material, lights, textures and buffers in the Xbox layouts, render targets, gamma; the fixed function as generated GLSL; the game's NV2A vertex programs translated to GLSL and its register-combiner pixel shaders emulated, both read from the user's XBE; the ported renderer calls it where the original called D3D |
| input | planned | the virtual Xbox controller per port (`XINPUT_GAMEPAD` shape) fed by keyboard, mouse and any SDL gamepad, with bindings |
| audio | planned | software mixer with DirectSound semantics, SDL3 output, the game's sound banks |
| video | planned | Bink decoding and playback |
| ui | planned | the OpenMA settings page and ImGui widgets |
| net | planned | transport and LAN discovery replacing Xbox System Link |
| game | planned | the ported game code: the original executable's own logic |
| app | skeleton | command line, `openma.ini`, game data setup, the main loop and its screens |

## Game data

The original game is never modified or executed. At startup the configured
game data source (`[GameData] Source` in the user's `openma.ini`, `--source`
for one run, or an installer's `openma-install.ini`) is checked
(`app::checkGameSource`): the disc image, or a folder holding the disc's
files. Until the `vfs` module lands, only folders are accepted, and a
folder is taken for the disc when it holds `default.xbe` and `Common.mgf`
(`app/GameData.cpp` has the seam for images). The `vfs` module identifies
the disc by the title id in the XBE's certificate. The XBE is only ever
read as data: it is never loaded as code, and no protection is bypassed.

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
