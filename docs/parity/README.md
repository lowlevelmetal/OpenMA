<!-- Adapted from OpenMM2 (GPL-3.0-or-later, same author): the parity method. -->
# Parity records

OpenMA reimplements MechAssault function by function from the original
executable. This directory records, for every original function that
matters to the game, what in OpenMA ports or replaces it and how close the
port is. The records are the project's map from the original to the port
and its list of what is still missing.

No records exist yet: the skeleton is class O throughout. Records start
with the first ported subsystem.

## What a record cites

The original has no symbols. Every function is cited by its address in the
retail executable (as converted by `tools/re/xbe2pe.py`, where every
section keeps its Xbox address) and the name OpenMA gives it
(`local/re/names/_merged.tsv`), for example `0x0001f280 Timer::Tick`. The
same citation appears in a comment at the port (`// MA 0x0001f280
Timer::Tick`). Names are ours, derived from strings, asserts, the attribute
tables and behaviour; when a name changes, the records and comments that
cite the address are updated with it.

Records describe the original **in words**: what a function computes, in
which order, with which constants, under which conditions. They never
contain generated code: no Ghidra or REA pseudocode, no disassembly, no
copied listings. (The same rule holds for the source: the executable is
documentation, the port is readable C++ written in this project's style.)

## Classes

Every source file has one class, listed in the manifest.

- **P**: reproduces the original game's behaviour. Every function is mapped
  to the original function(s) it reproduces and compared operation by
  operation: constants, operation order, 32-bit float math, branch
  conditions, update order, defaults.
- **F**: reads an original data format (XBE certificate, XDVDFS, `.mgf`,
  XPR, `.gr2`, XACT banks, `.d1Bank`, Bink). Checked against the original's
  loader for the same data where the game has one, and against the retail
  data (tests with `MA_REQUIRE_GAME_DATA()`).
- **M**: mixed. The area record splits it per function into P/F work and
  OpenMA-only work.
- **O**: OpenMA-only, with no counterpart in the original: the platform
  layer, the Vulkan/OpenGL backends, the network transport, game data source
  detection, the setup screen and settings page, the tools. Replacements of
  libraries linked into the executable (Direct3D 8, DirectSound, XInput,
  XNet, Bink, the C runtime) are O code whose behaviour follows the
  library's documented semantics. O code is not audited against the
  executable but must not change game behaviour; the OpenMA-only record
  checks that.

## Verdicts

Each function in a P, F or M file gets one verdict in its area record:

- **verified**: same behaviour as the cited original function(s).
- **fixed**: differed; corrected (the record says what changed).
- **deviation**: differs on purpose (a modern convenience, a platform need,
  an enhancement that is off by default); the record gives the reason.
- **inferred**: no original counterpart found, or the behaviour lives
  outside the game's code (in a replaced library, in the Xbox kernel or
  hardware); the record says what it is based on (XDK documentation,
  observation, the data).
- **open**: differs and is not fixed yet; the record says why.
- **openma**: OpenMA-only code inside a P or M file (glue, backends).

## Record layout

One record per area (`docs/parity/<area>.md`), with:

1. its scope: the source files and the original's address ranges or
   classes it covers;
2. a table, one row per OpenMA function (the row below shows the shape; no
   such port exists yet):

   | OpenMA | MA | Verdict | Notes |
   | --- | --- | --- | --- |
   | `game::Timer::tick` | `0x0001f280 Timer::Tick` | verified | 4-frame average, 0.2 s hitch rule, `_ftol` truncation to ms |

3. a "Missing" table: original functions in the area that nothing ports
   yet, with what porting them needs;
4. a summary line counting rows per verdict.

Parity tests sit beside the module's tests as
`tests/<module>/test_parity_<area>.cpp`; each test's comment names the
original function whose rule it checks.

## The reverse audit

Records written from the port's side miss what the port never had. The
reverse audit starts from the original: every function in
`local/re/index/functions.tsv` (all `.text` functions of the analysis,
including those reached only through vtables, the static-initialiser table
and callbacks) gets a row in one subsystem record saying whether it is

- **ported** (by which OpenMA function),
- **replaced** (by OpenMA's own code or a library: the code linked into
  `.text` from libraries, such as the C runtime and STL, XAPI, RAD Granny
  and zlib, wholesale),
- **not needed** (with the evidence: debug-only, unreachable in retail,
  development tools), or
- **open** (still to port).

The library sections outside `.text` (D3D, D3DX, XGRPH, DSOUND, WMADEC,
DOLBY, XPP, XNET, XONLINE and the BINK sections) are replaced wholesale
and get one row per section.

## Cross-cutting themes

Some bugs only show when data is followed across systems: where things are
drawn (frames and attachment points), the random streams and their
consumers, init/update/draw order, units, signs, axes and conventions in
the data. These get their own records once the port reaches them, one theme
per record, with the same verdicts.

## Manifest

Every source file with its line count, class and area. Until the first
records, every file in `src/`, `tools/` and `tests/` is class O (the
skeleton taken from OpenMM2 and OpenMA's own infrastructure); `src/game/`
is P or M by default.
