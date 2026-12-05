# OpenMA

OpenMA is an open source reimplementation of **MechAssault** (Day 1 Studios /
Microsoft Game Studios, Xbox, 2002) for 64-bit Linux and Windows.

The main goal is preservation: the original game's behaviour (mech handling,
weapons, AI, missions and multiplayer rules) is reimplemented function by
function from the original game, so it plays as it did on the Xbox. On top of
that, OpenMA adds:

- a Vulkan renderer with an automatic OpenGL fallback, at any resolution and
  any frame rate, uncapped included (the game itself keeps the original's
  timing, so it plays the same at every frame rate)
- keyboard and mouse controls, and generic controller support laid out like
  the original Xbox controller
- a settings page for controls, video, audio and gameplay options

> **Status:** early development. The executable is being mapped and the
> engine foundations are being built.

## You need the original game

OpenMA contains **no** MechAssault content: no models, textures, sounds,
music, movies or text. It loads them from your own copy of the game: the
Xbox disc image (`.iso`, XDVDFS) or a folder holding the disc's files.

OpenMA never runs, modifies or bypasses the original executable's
protection. It is not affiliated with or endorsed by Microsoft, Day 1
Studios or the owners of the BattleTech and MechWarrior trademarks.

## Building from source

Requirements: CMake 3.25+, Ninja, a C++23 compiler (GCC 14+, Clang 18+ or
Visual Studio 2022 17.10+), `glslc` or `glslangValidator`, and Git. SDL3
and GoogleTest are taken from the system when present (Linux) and fetched
otherwise, with the other pinned dependencies (Dear ImGui, volk, Vulkan
headers, VMA, miniz, stb, ENet, miniupnpc).

```sh
cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
ctest --preset linux-gcc-release
out/build/linux-gcc-release/bin/openma
```

Other presets: `linux-clang-release`, the `-debug` variants,
`windows-msvc` (from a Visual Studio developer prompt), `windows-vs2022`
(a Visual Studio solution) and `mingw-cross-release` (Windows build from
Linux with MinGW-w64). Tests that need the game read `OPENMA_GAME_DATA` (the
disc image or a folder of its files) and are skipped without it.

Useful command-line options: `--source <path>` (game data for this run),
`--backend vulkan|opengl`, `--windowed`/`--fullscreen`, `--setup`; in the
game F10 shows the frame rate, F11 toggles full screen and F12 saves a
screenshot. `openma --help` lists the rest.

## License

OpenMA is free software, released under the GNU General Public License,
version 3 or later (see [LICENSE](LICENSE)). Parts of it come from
[OpenMM2](https://github.com/lowlevelmetal/OpenMM2), by the same author.
