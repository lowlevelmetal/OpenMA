<!-- Adapted from OpenMM2 (GPL-3.0-or-later, same author). -->
# Architecture

OpenMA is split into static-library modules under `src/`, linked into the
`openma` executable, the `matool` developer tool and the `rendertest`
renderer check. **Lower modules never depend on higher ones**: a module may
link only the modules listed before it in `OPENMA_MODULES` (root
`CMakeLists.txt`). A module is built once `src/<module>/CMakeLists.txt`
exists, so modules land independently.

```
core  vfs  fmt  model  moe  platform  render  xgfx  input  audio  video  ui  net  nal  engine  game  app
 ───────────────────────────────────────── may use any module to its left ───────────────────────────▶
```

Each ported area has a parity record (`docs/parity/`, results in
[parity/README.md](parity/README.md)).

| Module | Status | Responsibility |
|--------|--------|----------------|
| core | partly ported | logging, INI settings, files (`RandomAccessFile`, `SubFile`), paths, strings, the engine's CRC-32 name hashes, the platform-identical libm, the x87 model (`X87.h`: `ftol`, the FISTP roundings); ported from the original: the math module, vectors, matrices, transform and box geometry (`core/Math.h`), the MT19937 and C runtime random streams (one `crtRand()` stream that every caller of rand draws from in call order), the game clock and stopwatch, the command line and the launch-data store ([parity/core.md](parity/core.md)); the `[Audio]`, `[Game]` and `[Advanced]` settings other modules read (`GameSettings.h`) |
| vfs | ported | read-only sources of the game's files: the Xbox disc image (XDVDFS, XISO or full dump), a folder of the disc's files, the `.mgf` archives (plain and packed), the mount stack, the game source's identification and check; the engine's file layer (path rules, `FileManager`, `StreamIO`, `FileCache`) ([parity/files.md](parity/files.md)) |
| fmt | ported (readers) | readers of the game's formats as their loaders read them: MGIc chunk files, the engine's INI dialect, PIC and DDS textures (swizzle, DXT), string tables and fonts, vertex and index data, meshes, materials, scene nodes and bounding volumes, effect sequences, roads, path graphs, movie descriptors, the mission tables ([parity/fmt.md](parity/fmt.md)) |
| model | ported (reader and sampler) | the Granny `.gr2` reader (container, relocations, type tree, skeletons, animations) and the runtime's animation playback (basis conversion, B-spline curves, controls, local pose blending) that replace RAD Granny ([parity/model.md](parity/model.md)) |
| moe | ported (readers and loader) | the engine's object model: `Variant` values, the property bags, both class registries and the key dictionary, the Moe entity and DBNode stream readers and the entity library's load order ([parity/moe.md](parity/moe.md)) |
| platform | skeleton | SDL3 window and display modes, raw keyboard/mouse/gamepad devices (rumble kept, no force feedback), clock and frame limiter, native dialogs, ImGui platform glue |
| render | in progress | the RHI: `Device` with Vulkan 1.1 and OpenGL 3.3 backends (automatic Vulkan -> OpenGL fallback) carrying the D3D8 state model (FVF-style vertex layouts, the Xbox texture formats, cube maps, render targets, D24S8 stencil, D3D blending, shader-side fixed function, runtime GLSL/SPIR-V shaders), scene target with MSAA and render scale, composite, `Overlay2D`, ImGui renderer, screenshots, `[Display]` settings; `rendertest --conformance` compares every feature on both backends, headless ([parity/render.md](parity/render.md)) |
| xgfx | in progress | a Direct3D 8 (Xbox) shaped layer over `render` (`xgfx::Device`, the XDK's names and values): render and texture stage states with the Xbox numbering, transforms, material, lights, textures and buffers in the Xbox layouts, render targets, gamma; the fixed function as generated GLSL; the game's NV2A vertex programs translated to GLSL and its register-combiner pixel shaders emulated, both read from the user's XBE; the ported renderer calls it where the original called D3D ([parity/xgfx.md](parity/xgfx.md)) |
| input | ported (input layer) | the original's input layer (the pad driver's translation into channels, the channel table and its menu helpers, the rumble mixer, the input recorder) and OpenMA's four virtual Xbox controllers fed by the keyboard, the mouse and any SDL gamepad through rebindable `[Controls]` bindings ([parity/input.md](parity/input.md), [controls.md](controls.md)) |
| audio | in progress | the `.d1Bank` sound banks with Xbox ADPCM, the game's volume table and rolloff curve, DirectSound's 3D arithmetic, a software mixer with the Xbox DirectSound's semantics and its SDL3 output ([parity/audio.md](parity/audio.md)); the game's SoundMgr and its streams are the engine's (`engine/sound`, unit E02) |
| video | started | Bink 1 movies: the container, video and DCT audio decoders translated from FFmpeg, a player (`Movie`) and its 5.1 sound stream (`MovieAudio`); see `docs/formats/bink.md` and [parity/video.md](parity/video.md) |
| ui | in progress | OpenMA's settings as pages of rows (`SettingsModel`: Video, Keyboard & mouse, Key bindings, Advanced; choices, toggles, ranges, actions, texts, bindings), each row bound to the `[Display]`, `[Audio]`, `[Controls]`, `[Game]` or `[Advanced]` value it edits, display changes applied after the frame, a cancelled screen's settings put back, the capture of a new key binding from the devices (`BindingCapture`), the original's defaults ([parity/settings.md](parity/settings.md)); the debug overlays (Dear ImGui). Nothing draws the pages here: the game's own menus show them (`game/frontend/OpenMAMenus.h`) |
| net | planned | transport and LAN discovery replacing Xbox System Link |
| nal | started | Day 1's network abstraction layer ported (transport, messaging, lobby), `ma::nal`; links core, moe and net |
| engine | in progress | the original's engine code ported (buildCore: mgCore, the renderer, the scene, sound, mgFX, the terrain, GoGui, the Moe runtime), `ma::engine`. Ported so far: the class registry and the static-initialiser table (`engine/bootstrap`) and the game clock (`engine/core/GameClock.h`) ([parity/B01-bootstrap.md](parity/B01-bootstrap.md)); mgCore's named heaps and allocator, MemPool, the debug output, the RuntimeObj / SerializeObj / DBNode classes and the DBNode databases that load `.ggf` and `.cbx`, the reference-counted resource root and the string table (`engine/core`, [parity/E01-mgcore.md](parity/E01-mgcore.md)); the scene manager and the scene-node base with the `.node` and `.bv` loaders and the drawn-matrix blend (`engine/scene`, [parity/E07-scene.md](parity/E07-scene.md)); the Moe runtime: entities and their tree, the entity library with its stream loading and deferred deletes, MoeSystem and the pass callbacks, the message queue, sets, references, the modifier bases, the game timer (`engine/moe`, [parity/E15-moe-runtime.md](parity/E15-moe-runtime.md)); the kinematic physics body every moving entity steps (rotation towards commanded rates or angles, drive, free velocity, contacts, impacts, network correction), its motion states, and the MoeSubObject and MoeDamageRange entities (`engine/physics`, [parity/E16-physics.md](parity/E16-physics.md)); the path graphs, the A* solver and the AI's state machine (`engine/ai`, [parity/E17-pathfinding-ai.md](parity/E17-pathfinding-ai.md)); the intersection tests, the bounding volumes, the frustum test and the spatial databases (`engine/spatial`, [parity/E18-spatial.md](parity/E18-spatial.md)); the renderer core: the renderer and its draw path, the device wrapper over `xgfx::Device`, the render-state cache, the render-target stack, the vertex shaders and their cache, the light indices, the cameras (`engine/render`, [parity/E03-renderer.md](parity/E03-renderer.md)); the scene renderer with its culling, stencil and projected shadows, the render queue with STLport's introsort (`engine/core/StlSort.h`), Object3D and the scene's ray and collision queries (`engine/scene`, [parity/E08-scene-rendering.md](parity/E08-scene-rendering.md)); mgSound: the sound manager with its voice pools, the sound resources, the wave banks, the WAV reader and the wave-bank and WMA streams on the audio module's mixer (`engine/sound`, [parity/E02-sound.md](parity/E02-sound.md)); the GoGui framework: the menu stack, the screens, forms, dispatch and components the `.ggf` forms load into (`engine/gogui`, [parity/E14-gogui.md](parity/E14-gogui.md)); the textures and meshes: the texture manager and the textures with their PIC, TIFF and D3DX loaders, the vertex and index data with the vertex buffer pool the vertices live in, the five mesh classes and the mesh manager, the fixed-function shader, the 2D layer's meshes and pools (`engine/render`, [parity/E04-textures-meshes.md](parity/E04-textures-meshes.md)); the resource caches' root and the cached resource with FindOrLoadByCrc and File::GetCrc, one copy shared by every cache (`engine/core/ResourceCache.h`); the materials, their manager and factory, the material render state and the renderer's lights (`engine/render/materials`, [parity/E05-materials.md](parity/E05-materials.md)); the text and font managers, string tables, fonts and the text writer, the Sprite2DMgr and the render helper, the movie manager with Bink and sprite movies (`engine/text`, `engine/sprite`, `engine/movie`, [parity/E06-text-2d-movies.md](parity/E06-text-2d-movies.md)); the switch, LOD, facing, light and camera nodes, the glows, the shadow and lightmap shaders, the animation manager and the animated node, which blends its bone matrices between game frames (`engine/scene`, [parity/E10-scene-node-types.md](parity/E10-scene-node-types.md)); mgFX: the manager, the sequencer and its clock, the controllers, the particle pool and emitters with their drawn state blended between game frames, the particle shaders and the effect node (`engine/fx`, [parity/E11-fx-sequencer.md](parity/E11-fx-sequencer.md), [parity/E12-mgfx-library.md](parity/E12-mgfx-library.md)); the terrain engine (`engine/terrain`, [parity/E13-terrain.md](parity/E13-terrain.md)). |
| game | in progress | the game's own code ported (buildMA: the App, the world and its entities, AI, weapons, cameras, the HUD and menus), `ma::game`; `game::registerAll`. Ported so far: the World, the Game and MAGame with their frame passes, level load and reshaping, respawns, level changes and restarts, MAEntityLibrary, MAGameState's work budget, GlobalSettings, the game RNG and the blob shadows (`game/world`, [parity/G02-world.md](parity/G02-world.md)); the gameplay entity base: MAEntity, MADummyObj, MACorporal's model, collisions, damage, destruction and terrain alignment, the nations (`game/entity`, [parity/G04-entity.md](parity/G04-entity.md)); the weather: MAEnvironment's fog, lights, shadow settings, precipitation and lightning, and the timed transition MAEnvState (`game/world/environment`, [parity/G18-weather.md](parity/G18-weather.md)); the sub-object modifier base with its damage gate, the effect, respond and model-replacement modifiers (`game/subobj`, [parity/G22-subobj-modifiers.md](parity/G22-subobj-modifiers.md)); the App (`game/app`, [parity/G01-app.md](parity/G01-app.md)): main and its soft relaunch, Init and Shutdown, the front end's loop, the game session with the level load and its loading screen, GameSession::Frame, the end-of-game loop, run by the game screen one game frame at a time on the GameClock; the player and its controls, GameOptions and MechAssaultSettings (`game/player`, [parity/G03-player.md](parity/G03-player.md)); the damage chassis: MAMover, the 'Mech armour, MAPhysicsBody, the damage messages (`game/mech`, [parity/G07-damage-chassis.md](parity/G07-damage-chassis.md)); the other units: the infantry, flyers, turrets, tanks, soft vehicles and the elemental (`game/units`, [parity/G10-units.md](parity/G10-units.md)); the mission root and state, the game's resource cache and the mission entities (`game/mission`, [parity/G27-mission.md](parity/G27-mission.md)), the triggers ([parity/G28-triggers.md](parity/G28-triggers.md)) and the actions ([parity/G29-actions.md](parity/G29-actions.md)); the ChatterBox sound events and the music controller (`game/audio`, [parity/G30-chatterbox.md](parity/G30-chatterbox.md)); the front end's core screens and the HUD screen (`game/frontend`, [parity/G32-frontend-core.md](parity/G32-frontend-core.md)) and the GoGui component bases (`game/gui`, [parity/G34-gogui-components-a.md](parity/G34-gogui-components-a.md)); the terrain entities: MATerrain, which makes the level's terrain and keeps the samplers the gameplay reads, and MATerrainInfo's zone layers (water, lava, impassable ground) (`game/world/terrain`, [parity/G17-terrain.md](parity/G17-terrain.md)); the sky node that follows the camera and draws first with its own fog, MASky and MASky2, the drifting clouds, the precipitation entity and the placed lights (`game/world/sky`, [parity/G19-sky-lights.md](parity/G19-sky-lights.md)); the effect entities and the wrecks with their limit (`game/fx`) and the power-ups, their drops, their limit and the crate generator (`game/pickups`, [parity/G21-effects-pickups.md](parity/G21-effects-pickups.md)); the Shield, UVAnimate, DecalStamp, MoveFX, CamShake, Spawn, MoeEFX, RotSnap, LensFilter and Show modifiers and the modifiers' vertex shaders (`game/subobj`, [parity/G23-subobj-modifiers-a.md](parity/G23-subobj-modifiers-a.md)); the campaign runner, the player profiles with their save games and every campaign and single-player menu (`game/frontend`, [parity/G33-campaign-menus.md](parity/G33-campaign-menus.md)); the HUD's instruments: the radar, the compass and directicator, the statistic text, the targeting mode indicator (`game/gui`, [parity/G37-gogui-components-d.md](parity/G37-gogui-components-d.md)); the AI states of the flyers, turrets, tanks and vehicles and the shared patrol, defend and follow bodies (`game/ai/states`, [parity/G42-ai-states-2.md](parity/G42-ai-states-2.md)); MAMech with its jump jets, torso, heat, terrain zones, animations, falls and hit reactions (`game/mech`, [parity/G05-mech.md](parity/G05-mech.md)); the weapon barrels and the loadout ([parity/G08-weapons.md](parity/G08-weapons.md)), the projectiles with their blast damage and the decals ([parity/G09-projectiles-decals.md](parity/G09-projectiles-decals.md)) and the weapon groups and target lists ([parity/G43-weapon-groups.md](parity/G43-weapon-groups.md)) (`game/weapons`, `game/fx`); the AI brains and the path database (`game/ai`, [parity/G11-ai-brains.md](parity/G11-ai-brains.md)), the steering and the 'Mech's and infantry's AI states (`game/ai/states`, [parity/G12-ai-states-1.md](parity/G12-ai-states-1.md)), the AI orders, waypoints and roads (`game/ai`, `game/world/roads`, [parity/G13-ai-roads.md](parity/G13-ai-roads.md)); the player's HUD logic and targeting (`game/hud`, [parity/G14-hud-targeting.md](parity/G14-hud-targeting.md)); the cameras, the camera manager and the load log (`game/camera`, [parity/G15-cameras.md](parity/G15-cameras.md)); the buildings with their holes and collapse, the spawners and the windows (`game/structures`, [parity/G20-structures.md](parity/G20-structures.md)); the remaining sub-object modifiers (`game/subobj`, [parity/G24-subobj-modifiers-b.md](parity/G24-subobj-modifiers-b.md), [parity/G25-subobj-modifiers-c.md](parity/G25-subobj-modifiers-c.md), [parity/G26-subobj-modifiers-d.md](parity/G26-subobj-modifiers-d.md)); the GoGui menu widgets and the mission components (`game/gui`, [parity/G35-gogui-components-b.md](parity/G35-gogui-components-b.md), [parity/G36-gogui-components-c.md](parity/G36-gogui-components-c.md)). Wave 4 completed the single-player game's units; the network game and the online menus (G39-G41) are still to come, and the calls into them, into the file layer's open log and content cache and into the format writers still go through pending stubs |
| app | in progress | command line (the original's own one-dash switches go to the game), `openma.ini`, game data setup, the main loop and its screens; it mounts the game source and gives the engine its executable (read as data: the vertex programs and pixel shaders the original embeds), samples the virtual controllers every frame (and the mouse for the game's menus, `engine/gogui/GoGuiPointer.h`), makes the settings model the game's option screens show and opens the sound output; the game screen hosts the ported App (`game::GameMain`) on the GameClock |

## The port's modules

`engine`, `nal` and `game` hold the original's own code, ported function by
function in units (the port plan's units, each with a parity record
`docs/parity/<UnitId>-<slug>.md`). So that units can land side by side
without touching each other's files, nothing in them is listed by hand:

- **Sources and tests are globbed** (`cmake/PortModules.cmake`,
  `file(GLOB_RECURSE ... CONFIGURE_DEPENDS)`): a unit adds `.cpp` files under
  its own directories (`src/engine/scene/`, `src/game/mech/`, ...) and its
  tests under `tests/<module>/<subsystem>/test_*.cpp`; the next build finds
  them. A module without sources yet is an interface library.
- **Registration**: the original registers its 246 classes and constructs
  its process-lifetime objects in C++ static initialisers, 379 slots that
  `_cinit` runs in order before `main` (`engine/bootstrap/StaticInitTable.h`,
  checked against the user's executable by a retail test). OpenMA does it
  explicitly. `engine::Registry` holds the classes in the original's slot
  order (the order its class lists give, newest first, is observable in the
  menus' class enumeration), each class's factory, and the static
  initialisers of the objects whose construction matters, each in its
  slot. Every unit names its registration function in a `<UnitId>.regunit`
  file next to its sources (one line, e.g. `ma::game::registerG05`); the
  build generates `game::registerUnits` from them, and `game::registerAll`
  resets the registry, calls every unit's function (which attaches its
  factories and adds its static initialisers) and runs the static
  initialisers in slot order. It runs at start, and again where the original
  relaunches its executable.
- **Calls into code not ported yet** go through a stub in the calling unit
  (`<UnitId>Pending.cpp`, one function per target, named after it) whose body
  is `MA_PENDING(0x000f3990, "MAMech::Update")` (`core/Pending.h`, a warning
  logged once per call site) and a neutral return value. The unit that ports
  the target replaces the stubs it finds by searching for
  `MA_PENDING(0x<address>`.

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
drive as the Xbox did. The same executable, read from the source as data,
is given to the engine (`engine::setGameExecutable`): the vertex programs,
declarations and register-combiner pixel shaders the original's renderer
points at in its own `.data` are read from it by address, so that none of
their bytes are in OpenMA.

## The main loop

`app::run` owns the frame: events (to ImGui first, then to `platform::Input`),
`Screen::update`, `drawScene`, the overlay pass with ImGui, present. Each
frame it also samples the four virtual Xbox controllers (`Context::pads`)
after the events (a key binding being captured takes the devices first,
`ui::BindingCapture`), gives the game's menus the mouse in their 640x480
screen (`engine::GoGuiPointer`), draws the debug overlays and sends the
controllers' rumble to the gamepads; while another window has the focus and
`[Game] PauseInBackground` is on, `Context::gamePaused` is set. OpenMA's
settings (`Context::settingsModel`, `ui::SettingsModel`) are shown by the
game's own Options and pause menus (`game/frontend/OpenMAMenus.h`: screens
of the game's GoGui components copied from its own forms); there is no
settings overlay. The sound output (`Context::mixer` played by
`Context::audioOut`) is opened at start from `[Audio]` and opened again when
the options change the speakers or the device. OpenMA's own screens (setup)
are `Screen`s; the original's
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
- **Drawn frames** happen at the display rate the Video options select:
  - *Original (30 Hz)*, the default, draws once per game frame, exactly as
    the console did.
  - 60, 120 and 144 Hz.
  - *Unlimited*, with vsync on or off.

  Between two game frames a drawn frame blends every drawn state from the
  previous game frame's to the current one by `alpha` (time since the last
  game frame / the game frame's length). This follows OpenMM2's StepHistory
  (`game/Interpolation.h` in OpenMM2):
  - scene nodes' world matrices: positions lerped, orientations slerped,
    scales lerped; a move larger than a jump limit, or a node with nothing
    to blend from, drawn on its parent's drawn matrix (as it is under the
    root)
  - the cameras
  - animated models, through their bone nodes' world matrices (the pose is
    sampled at the game frame's clock)
  - particle positions and sizes; an attached particle (a newborn one
    included) with the effect's drawn node
  - time-driven sprite and UV animation

  Menus and the HUD show the state of the last game frame. The input is
  sampled every drawn frame and read every game frame: what a game frame
  reads covers every drawn frame since the game frame before (the mouse's
  motion over that time, as direct aim's angles or the right stick's speed,
  every button held in it).

While an input recording plays back (`OPENMA_DEBUG_INPUT_PLAYBACK`, the
original's /Si switch, which replaces the frame clock with the recording's)
the clock runs in lockstep: every drawn frame runs exactly one game frame,
whatever real time passed, as the original ran one recorded frame per
presented picture. Lockstep starts with the first drawn frame, at every
frame cap: the recorder reads its file when it is set, before the first
`FrameClock::Now` decides the mode (`app::timing::playbackLockstep`), so the
n-th drawn frame runs the n-th game frame and `OPENMA_DEBUG_SHOT_FRAMES`
numbers the same pictures on every machine. A playback then reaches the same
game frame at the same drawn frame on any machine and backend, however slowly
the frames are drawn (screenshots being saved, a slower backend), and the
game's other clocks
follow the recording too: GetTickCount (`game::World::tickCount`, which
seeds the game RNG) and Bink's clock, which decides when a movie's next frame
is due (`engine::BinkMovie::setClockOverride`; on the console both read the
performance counter behind the game's own clock), read the recording's clock
while one plays back. `OPENMA_DEBUG_GAME_TRACE` writes the game state of each
game frame to compare two runs. What still follows real time in a playback is
the sounds' playback (a sound event whose sample has ended starts its next
one), as it did on the console. Under a synthetic display schedule
(`OPENMA_DEBUG_DISPLAY_RATE`, [framerate.md](framerate.md)) a playback does
not run in lockstep: the schedule's frame times are the same in every run, so
the game frames come at the same drawn frames all the same, and the
frame-rate harness plays a recording back precisely to blend the drawn frames
between its game frames at the schedule's rate.

A playback is also isolated from the live devices. The recording replaces
port 1's channels only in the game frames' `Input::Update(1)`; the game polls
the pads in its other calls, which on the console read a controller nobody
held. These are `App::Init`'s `Input::Update(1)` (MA 0x00012ba0), which runs
before the first `FrameClock::Now` decides the mode,
`App::TryDirectMissionLaunch`'s two `Input::Update(0)` (MA 0x000143d0) and
`LoadLog::ShowEntityInitErrors`' (MA 0x000ddca0). The recording holds only the
channels that change, so a value one of these polls latched from the keyboard
would stay for the whole run. From the start of the run until the recording
ends, `input::Pads` therefore feeds the pad driver an untouched controller in
port 1 and nothing in the other ports, whatever the keyboard, the mouse and
the gamepads do, whichever window has the focus and whatever `[Controls]`
says. The game always finds a controller in port 1, and the gamepads get
none of the game's rumble. The recorder reads the playback file when it is
set (`InputRecorder::playbackActive`); the mode is still decided at the first
`FrameClock::Now`, as the original decides it.

The clock is `engine::GameClock` (`src/engine/core/GameClock.h`): each
drawn frame tells it the real time that passed (`advance`), the game frames
due run one by one (`beginGameFrame` returns the virtual clock's reading,
which the ported `Timer::Tick` takes as the original's `FrameClock()`), and
the drawing reads `alpha`. It runs up to four game frames per drawn frame;
further behind, one with all the real time. In the Original mode the due
frames are rounded to the nearest whole number (the frame limiter paces the
pictures at the cadence, 30000/1001 a second, so each runs one game frame)
and `alpha` is 1. While OpenMA's own pause holds (the window in the
background) it stands still; the game's pause is the game's
and its frames go on. With vsync the real time a drawn frame reports is given
out in whole refresh periods (`platform::VsyncPacer`), as the pictures are
shown. Blocking work inside a game frame (a modal dialog's own frames, the
loading screen) reads the same clock plus the real time since the game frame
began; the clock goes on from its last reading.

How this was measured, what was found and fixed, and the development aids
for it (`OPENMA_DEBUG_DISPLAY_RATE`, `OPENMA_DEBUG_FRAME_LOG`) are in
[framerate.md](framerate.md).

Scene nodes keep the world matrix they had before their first change in a
game frame next to the current one and draw `SceneNode::drawWorld(alpha)`
(unit E07); culling and the game read the current matrix. A computation that
gives the same matrix is no change. The frame driver ends the nodes' game
frame after each whole game frame (`App::gameFrame`,
`SceneNode::finishGameFrame`), so that what moves after the scene's update
(the effects' update, the Execute pass) blends too, and a game frame without
a scene update (the game paused) ends as well, so that the last moves are not
blended again. A move far beyond the node's previous one (a teleport, a
respawn), or a turn too far to blend (a fan's 133 degrees a game frame), is
not blended: the node is drawn on its parent, its place on the parent as the
game frame left it on the parent's drawn matrix, so that a spinning fan or a
muzzle flash put on a hardpoint stays with the walking 'Mech; under the root
or a parent drawn as it is (a teleport moves the subtree) that is the node as
it is ([framerate.md](framerate.md) 3.11). A switch updates only its selected
child, so a child it selects again (a LOD, a damage state) starts where
Select's update puts it (`SceneNode::settlePreviousWorld`), drawn on its
parent like a node computed for the first time, rather than blending from
where it was left.

The original's cull pass is not only drawing: a LOD switch picks its child
there and an animation node wakes up there (its next scene update samples
Granny only when it is dirty), and the game reads both (the scene's queries,
the sub-objects, the bones). So the cull pass's preparing stays in the game
frame, at `App::RenderScene`'s place: a game frame that is not drawn runs
`App::prepareScene` (each view culled and its render items prepared, with
the game frame's camera), and a drawn frame between game frames culls and
draws without preparing (`SceneRenderer::setPrepareItems`).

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
