# OpenMA

Open source (GPL-3.0) reimplementation of MechAssault (Day 1 Studios /
Microsoft Game Studios, Xbox, 2002). Goals, in priority order: accuracy and
preservation of the original game's behaviour, then portability (64-bit Linux
and Windows), then modern conveniences (any resolution, Vulkan with an OpenGL
fallback, keyboard and mouse, generic controllers laid out like the Xbox
controller, a settings page).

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
  the retail data.
- OpenMM2 (`~/Projects/OpenMM2`, GPL-3.0, same maintainer) may be reused
  freely; say so at the top of a file that came from it.

## Layout

- `src/<module>/` — one static library `ma_<module>` per module. Order and
  purpose are listed in `src/CMakeLists.txt`; the list itself is
  `OPENMA_MODULES` in the root CMakeLists.txt.
- `tests/<module>/test_*.cpp` — gtest executable `test_<module>`.
  `tests/TestData.h` provides `MA_REQUIRE_GAME_DATA()` / `test::gameData()`.
- `tools/matool/` — developer tool for the game data; `tools/re/` — the
  analysis scripts (they read local files and write under `local/`).
- `docs/formats/*.md` — file format notes, written as formats are verified.
- `docs/parity/` — the parity records: every original function, what ports
  it and the verdict (see `docs/parity/README.md`).

## Conventions

- C++23, CMake ≥ 3.25, warnings clean on GCC, Clang and MSVC.
- Namespaces `ma::<module>`; files `PascalCase.cpp/.h`; members `m_name`.
- Formatting: `.clang-format` (4 spaces, 110 columns).
- Math follows the original's conventions (see `src/core/Math.h`): 32-bit
  floats, the same vector/matrix layout and handedness as the Xbox code.
- Parsers take bytes (`std::span<const std::byte>`) and return
  `std::optional`/`bool` plus an error string; they never throw or abort on
  malformed input.
- When behaviour is inferred rather than known, say so in a comment and in the
  format or parity doc, so it can be revisited.

## Building

```
cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
OPENMA_GAME_DATA=/path/to/MechAssault.iso ctest --preset linux-gcc-release
```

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
