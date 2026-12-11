# OpenMA

Open source (GPL-3.0) reimplementation of MechAssault (Day 1 Studios /
Microsoft Game Studios, Xbox, 2002). Goals, in priority order: accuracy and
preservation of the original game's behaviour, then portability (64-bit Linux
and Windows), then modern conveniences (any resolution, Vulkan with an OpenGL
fallback, any frame rate including uncapped, keyboard and mouse, generic
controllers laid out like the Xbox controller, OpenMA's options in the game's
own Options and pause menus).

## Hard rules

- **No DRM circumvention.** Never bypass, patch or emulate the Xbox
  executable's signature, media or region checks, and never use or ship a
  patched executable. The analysis uses the unpatched retail XBE only (a disc
  image's `default.xbe` can be a media-patched copy; `default.bak` next to it
  is then the original). Xbox Live authentication and console keys are out
  of scope.
- **No game data in git.** Original files, extracted assets and anything
  derived from the retail executable (the converted PE, the REA/Ghidra
  analysis, pseudocode exports, maps, name tables) stay under the gitignored
  `local/` directory. Tests that need retail data read `$OPENMA_GAME_DATA`
  (the disc image, or a folder holding the disc's files) and skip when it is
  unset.
- **Reverse engineering uses REA** (the `rea` MCP server, Ghidra provider) on
  `local/re/mechassault.exe`, a flat PE made from the unpatched XBE by
  `tools/re/xbe2pe.py` with every section at its original Xbox address.
  `local/re/decomp/` holds REA's pseudocode export of every `.text`
  function, `local/re/index/` the indexes built from it by
  `tools/re/build_index.py`, `local/re/maps/` the subsystem maps and
  `local/re/names/_merged.tsv` the function names we have given (REA's
  Ghidra edits are not persistent, so names live in that file). The original
  has no symbols: names are ours, derived from strings, asserts, the
  attribute tables and behaviour.
- The executable is documentation only. Port behaviour to readable C++ in
  this project's style (same operation order, 32-bit float math, same
  constants), cite the original function by address and name in a comment
  (`// MA 0x0004f2a0 Mech::UpdateTorso`) and in the parity records, and never
  copy Ghidra's pseudocode or assembly into this repository. Where an
  inference and the executable disagree, the executable wins.
- Libraries linked into the XBE are replaced, not ported: Direct3D 8, D3DX,
  DirectSound, XAPI, XOnline/XNet, the C runtime and STL, RAD Granny and Bink,
  the WMA decoder, Dolby. Their file formats (Granny `.gr2`, Bink `.bik`,
  XPR, XACT banks) are read by our own code, written from format notes and
  the retail data. Where the game's behaviour depends on how such a library
  computes something (Granny's curve evaluation and blending, DirectSound's
  3D attenuation, Direct3D's fixed-function lighting and fog, `_ftol`), the
  replacement reproduces that result, using the library code in the XBE as
  evidence; those rows are ordinary parity rows.
- What may go into git: everything a faithful port needs to say in code.
  That covers the names the data and the original use (class names, the
  attribute and key names whose CRCs the data files store, file and path
  names, string literals the code looks data up by), the code's numeric
  constants, and short tables that are part of the logic (a few dozen
  entries, cited). This is the same practice as OpenMM2 with the original's
  names. What may not: content and bulk data. That includes textures,
  models, sounds, text, movies, the embedded vertex programs and
  register-combiner programs, and large byte or float tables. They are read
  at run time from the user's game files instead.
- Evidence order: the original executable, then the game's data files, then
  public documentation (the XDK's documentation for the semantics of the
  libraries OpenMA replaces), then observation of the original running.
- Code translated from other projects (FFmpeg for Bink/WMA, emulator
  documentation or code for NV2A semantics) keeps its licence notice in the
  file and in `packaging/licenses/`, and must be GPL-3.0 compatible: "or
  later" licences only (GPL-2.0-only code cannot be combined). Check each
  file's licence before reading it for porting.
- OpenMM2 (`~/Projects/OpenMM2`, GPL-3.0, same maintainer) may be reused
  freely; say so at the top of a file that came from it
  (`// Adapted from OpenMM2 (GPL-3.0-or-later, same author).`) and drop or
  re-justify any MM2/Angel citation it carries: an MM2 function is no
  evidence for MechAssault.

- The game logic always runs at the original's cadence (one game frame per two
  NTSC fields, fed through the ported `Timer::Tick`); drawing runs at any rate
  and blends between game frames. Nothing drawn may feed back into the game.
  See "Frame rate" in `docs/architecture.md`.

## Layout

- `src/<module>/` — one static library `ma_<module>` per module. Order and
  purpose are listed in `src/CMakeLists.txt`; the list itself is
  `OPENMA_MODULES` in the root CMakeLists.txt. Lower modules never depend on
  higher ones: a module links only modules before it in that list. A module
  is built once its `CMakeLists.txt` exists. See `docs/architecture.md`.
- `src/engine/`, `src/nal/`, `src/game/` — the original's own code, ported in
  the units of the port plan. Their sources are globbed: a unit adds files
  under its own directories, names its registration function in a
  `<UnitId>.regunit` file and calls code not ported yet through
  `MA_PENDING` stubs (`core/Pending.h`); see "The port's modules" in
  `docs/architecture.md`.
- `tests/<module>/**/test_*.cpp` — gtest executable `test_<module>`.
  `tests/TestData.h` provides `MA_REQUIRE_GAME_DATA()`, `test::gameData()`
  (the game source's root mounted as a `vfs::Vfs`, the disc image or a
  folder alike), `test::gameSource()`, `test::gameArchive(name)` and
  builders of synthetic discs and archives. Retail tests read the game's
  files through these, never from host paths, so they also run on the
  disc image.
- `tools/matool/` — developer tool for the game data; `tools/re/` — the
  analysis scripts (they read local files and write under `local/`).
- `docs/formats/*.md` — file format notes, written as formats are verified.
- `docs/parity/` — the parity records: every original function, what ports
  it and the verdict (see `docs/parity/README.md`).

## Conventions

- C++23, CMake ≥ 3.25, warnings clean on GCC, Clang and MSVC.
- Namespaces `ma::<module>`; files `PascalCase.cpp/.h`; members `m_name`.
- Formatting: `.clang-format` (4 spaces, 110 columns).
- Math follows the original's conventions (see `src/core/Math.h`, the
  original's math library as ported): 32-bit floats, the same
  vector/matrix layout and handedness as the Xbox code (D3D style: row
  vectors, row-major 4x4 with the translation in row 3, left-handed, +Y up,
  +Z forward). Ported code keeps x87 intermediates in double and rounds to
  float where the original stores one (`core/X87.h`), converts with
  `ma::ftol`/`ftol32`/`ftolU32` (the C runtime's `_ftol2`) rather than a
  private copy, and calls `math::` (`core/Scalar.h`) and `core/Libm.h`,
  never the C runtime's transcendental functions (a test scans `src/game`).
- Parsers take bytes (`std::span<const std::byte>`) and return
  `std::optional`/`bool` plus an error string; they never throw or abort on
  malformed input.
- When behaviour is inferred rather than known, say so in a comment and in the
  format or parity doc, so it can be revisited.
- Enhancements are off by default: the default picture, sound and controls
  are the original's. Keyboard and mouse, controller remapping, any
  resolution and widescreen are additions on top; anything that changes what
  the original showed or did is an option, off unless chosen.
- Development aids are `OPENMA_DEBUG_*` environment variables
  (`OPENMA_DEBUG_TIMING`, `OPENMA_DEBUG_HITCHES`, `OPENMA_DEBUG_FIXED_DT`,
  `OPENMA_DEBUG_SHOT_FRAMES`,
  `OPENMA_DEBUG_INPUT_PLAYBACK`/`_RECORD`, `OPENMA_DEBUG_XGFX_SHADERS`,
  `OPENMA_DEBUG_XGFX_TRACE=<first>[-<last>]`: every draw of those frames,
  counted by `Present`, with its geometry (every point of a point list),
  shaders, stages, textures (with the files they came from and the sampled
  stages' addressing and filters) and states, to `xgfx_trace_<frame>.txt` in
  the working directory; `OPENMA_DEBUG_XGFX_SKIP=<text>[,<text>...]`: the
  draws that sample a texture whose file contains one of the texts are left
  out, to see which draws make what is on screen; `OPENMA_DEBUG_GAME_TRACE`,
  `OPENMA_DEBUG_SEED`; `OPENMA_DEBUG_NET_LOCAL=<pad mask>`: a direct launch
  of a multiplayer map is set up as a local game of those pads, as the
  split-screen menus would, where the original's direct launch makes no
  player; `OPENMA_DEBUG_DISPLAY_RATE` (a synthetic display schedule, `<hz>`
  or `unlimited`) and `OPENMA_DEBUG_FRAME_LOG` (per game frame state hashes,
  per drawn frame camera and 'Mech; see `docs/framerate.md`)), off unless
  set. A playback runs one game frame per drawn frame, so two runs of a
  recording (on two backends, with or without screenshots) show the same
  game frame at the same frame number; `OPENMA_DEBUG_GAME_TRACE=<file>`
  writes a line per game frame to check that they played the same game.
- Errors: no exceptions in `src/`; failures return `bool`, `std::optional`
  or a null pointer and fill an optional `std::string* error`. Log with a
  lower-case subsystem prefix (`log::info("vfs: ...")`).
- Dependencies are pinned (a release tag, or a commit plus its SHA-256) in
  `cmake/Dependencies.cmake`; their licences ship in the packages
  automatically (`cmake/Packaging.cmake`).
- Commits: one plain-English imperative sentence describing the change in
  behaviour, no type prefixes.

## Building

```
cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
OPENMA_GAME_DATA=/path/to/MechAssault.iso ctest --preset linux-gcc-release
out/build/linux-gcc-release/bin/openma --source /path/to/disc-folder
out/build/linux-gcc-release/bin/rendertest --backend opengl --frames 60
out/build/linux-gcc-release/bin/rendertest --conformance   # headless, both backends
out/build/linux-gcc-release/bin/matool source /path/to/MechAssault.iso
out/build/linux-gcc-release/bin/matool ls --all /path/to/MechAssault.iso '*.gr2'
```

Presets: `linux-{gcc,clang}-{debug,release}`, `windows-msvc`,
`windows-vs2022`, `mingw-cross-{debug,release}`; build trees go to
`out/build/<preset>`. `OPENMA_VK_VALIDATION=1` turns on the Vulkan
validation layer (add a non-system layer with `VK_ADD_LAYER_PATH`).

## Re-creating the analysis

```
cp <disc>/default.xbe local/re/default.xbe      # the unpatched one (default.bak if present)
python3 tools/re/xbe2pe.py local/re/default.xbe local/re/mechassault.exe local/re/index/symbols.tsv
# REA: open_binary local/re/mechassault.exe (provider ghidra), then
#      decompile_all 0x11000-0x238460 -> local/re/decomp (in chunks with resume)
python3 tools/re/build_index.py local/re/decomp local/re/index
```

`symbols.tsv` is what makes the analysis complete and named: much of the
game is reached only through vtables, the static-initialiser table and
callbacks, which Ghidra does not follow, and Ghidra edits made through REA do
not persist. Every symbol becomes a PE export, so Ghidra creates the function
and keeps our name. To grow it: `seed_functions.py` (new entry points from
data pointers, the init table, `&LAB_` callbacks and gap starts),
`make_symbols.py` (seeds + `local/re/names/_merged.tsv`, low-confidence names
prefixed `maybe_`), regenerate the PE, reopen, re-export, rebuild the index.
The few bodies still without a function (`local/re/index/missing_functions.tsv`)
are read with `carve.py` and REA `inspect_with_objdump`. Beware: REA
`procedure_pseudo_code` on an address with no function silently decompiles
the function at that value read as a file offset (VA + 0x10000); check the
returned locations.
