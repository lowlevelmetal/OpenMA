# OpenMA

> **Work in progress: OpenMA is not complete.** It is under active
> development and not ready for general use. Expect missing features,
> bugs, crashes and visual differences from the original game. Multiplayer
> (system link and the network game modes) is not ported yet, and
> single-player is still being tested and corrected against the original.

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
- OpenMA's options (video, keyboard and mouse, key bindings, sound output and
  more) in the game's own Options and pause menus, which also work with the
  mouse

> **Status:** work in progress. The original game's own code for the single
> player game (front end, campaign, missions, 'Mechs, weapons, AI, HUD) is
> ported and runs from your disc, and is being tested and corrected; the
> network code (system link and multiplayer modes) is still to be ported.
> Each part is checked against the original executable and the retail data
> (see [docs/parity](docs/parity/README.md)).

What works today:

- **Game data**: OpenMA reads your disc image (`.iso`, XDVDFS) or a folder
  of the disc's files directly, including the packed `.mgf` archives, and
  recognises the game by its executable's title id. The setup screen
  accepts either.
- **OpenMA's options in the game's menus**: the front end's Options menu
  (and, in a mission, the pause menu) has VIDEO (renderer, window and display
  mode, frame rate, picture), KEYBOARD & MOUSE (ports, the mouse, gamepad
  vibration, and KEY BINDINGS for keys, mouse buttons and gamepads) and
  ADVANCED (master volume, speakers, output device, language, OpenMA's game
  options, what a new profile starts with, development options, the game
  data) next to the original's own Volume and Controller Options. They are
  built from the game's own menu components (its fonts, highlights, barrels,
  sliders and sounds, read from your disc), follow its Volume menu's rules (A
  accepts, B cancels and puts the settings back) and apply at once. Every
  menu also works with the mouse: point at a button to highlight it, click to
  choose it, right-click to go back, turn the wheel to move through a list or
  change the value under the pointer.
- **Controls**: four virtual Xbox controllers fed by the keyboard, the mouse
  and any SDL gamepad, with rebindable bindings (KEY BINDINGS) and rumble on
  the pads; the mouse is captured while a mission is played and aims the
  torso and the view directly (see [docs/controls.md](docs/controls.md)).
- **Engine foundations ported from the original**: its math library,
  random number streams, game clock, file layer, object model (entity and
  form streams), the input layer, the volume tables and DirectSound
  arithmetic, and the readers of its data formats.
- **Replacements for the libraries the Xbox game linked**: a Direct3D 8
  (Xbox) layer over Vulkan and OpenGL that runs the game's own vertex
  programs and pixel shaders, a DirectSound-style software mixer, a Granny
  animation reader and sampler, and a Bink movie decoder.
- **`matool`**, the developer tool for the game's files: `source` (check a
  game data source), `ls`, `cat` and `extract` (the disc's files and the
  archives' contents), `tex` (textures to PNG), `text`, `font`, `mesh`,
  `mat`, `node`, `cfx`, `obj` (a model's meshes as Wavefront OBJ), `gr2`
  (Granny files), `moe` and `db` (entity and form streams) and `bank`
  (sound banks, extracted as WAV). `matool` without arguments lists them.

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
