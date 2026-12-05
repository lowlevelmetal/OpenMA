# OpenMA

OpenMA is an open source reimplementation of **MechAssault** (Day 1 Studios /
Microsoft Game Studios, Xbox, 2002) for 64-bit Linux and Windows.

The main goal is preservation: the original game's behaviour (mech handling,
weapons, AI, missions and multiplayer rules) is reimplemented function by
function from the original game, so it plays as it did on the Xbox. On top of
that, OpenMA adds:

- a Vulkan renderer with an automatic OpenGL fallback, at any resolution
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
Visual Studio 2022 17.10+), `glslc` or `glslangValidator`, and Git.

```sh
cmake --preset linux-gcc-release
cmake --build --preset linux-gcc-release
ctest --preset linux-gcc-release
```

## License

OpenMA is free software, released under the GNU General Public License,
version 3 or later (see [LICENSE](LICENSE)). Parts of it come from
[OpenMM2](https://github.com/lowlevelmetal/OpenMM2), by the same author.
