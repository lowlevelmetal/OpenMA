<!-- Adapted from OpenMM2 (GPL-3.0-or-later, same author): the parity method. -->
# Parity records

OpenMA reimplements MechAssault function by function from the original
executable. This directory records, for every original function that
matters to the game, what in OpenMA ports or replaces it and how close the
port is. The records are the project's map from the original to the port
and its list of what is still missing.

## Results

One record per area so far. Rows count OpenMA functions (a row may cover
several original functions); "Missing" counts the rows of each record's
Missing table, original functions or areas nothing ports yet.

| Area | Record | Module | Rows | Verified | Fixed | Deviation | Inferred | Open | OpenMA | Missing |
| --- | --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Math, random numbers, game clock, command line, launch data | [core](core.md) | core | 84 | 72 | 2 | 5 | 0 | 0 | 5 | 3 |
| The file layer, the disc and its archives | [files](files.md) | vfs | 48 | 32 | 0 | 9 | 2 | 0 | 5 | 9 |
| Data formats: chunks, INI, textures, text, fonts, meshes, materials, scene nodes, effects, roads, path graphs, movie descriptors, mission tables | [fmt](fmt.md) | fmt | 124 | 79 | 2 | 24 | 9 | 0 | 10 | 25 |
| Granny .gr2 files and animation sampling | [model](model.md) | model | 69 | 56 | 1 | 8 | 0 | 3 | 1 | 12 |
| Variant values, property bags, class registries, entity and DBNode streams | [moe](moe.md) | moe | 37 | 28 | 0 | 1 | 4 | 0 | 4 | 7 |
| The RHI's Direct3D 8 features | [render](render.md) | render | 14 | 0 | 0 | 0 | 12 | 0 | 2 | 2 |
| The Direct3D 8 (Xbox) device, NV2A vertex programs, register combiners | [xgfx](xgfx.md) | xgfx | 35 | 11 | 0 | 1 | 21 | 0 | 2 | 10 |
| Pad driver, channel table, rumble, input recorder | [input](input.md) | input | 46 | 40 | 0 | 2 | 1 | 0 | 3 | 11 |
| Sound banks, volume and rolloff tables, DirectSound 3D, the mixer | [audio](audio.md) | audio | 25 | 8 | 4 | 2 | 9 | 1 | 1 | 4 |
| Bink movies and the game's movie code | [video](video.md) | video | 26 | 1 | 1 | 0 | 10 | 0 | 14 | 4 |
| OpenMA's options and their defaults (display, sound, controls, game) | [settings](settings.md) | ui | 19 | 7 | 0 | 4 | 2 | 1 | 5 | 5 |
| Modules of the port, registration, static initialisers, game clock | [B01](B01-bootstrap.md) | engine, game | 20 | 12 | 0 | 2 | 0 | 0 | 6 | 4 |
| Heaps and allocator, MemPool, debug output, RuntimeObj / SerializeObj / DBNode and the DBNode databases, string table, TIFF helpers | [E01](E01-mgcore.md) | engine | 69 | 54 | 0 | 9 | 2 | 0 | 4 | 2 |
| mgSound: the sound manager, voices and their pools, sound resources, wave banks, the WAV reader, the wave-bank and WMA streams | [E02](E02-sound.md) | engine | 138 | 113 | 1 | 17 | 1 | 0 | 6 | 1 |
| The renderer core: the renderer and its draw path, the device wrapper and presentation, the render-state cache, render targets, vertex shaders, light indices, cameras | [E03](E03-renderer.md) | engine | 94 | 84 | 2 | 2 | 2 | 0 | 4 | 1 |
| Textures, vertex and index data, meshes: the texture and mesh managers, the textures and their loaders, the vertex buffer pool, the five mesh classes, the fixed-function shader, the 2D layer's meshes, the resource caches' roots | [E04](E04-textures-meshes.md) | engine | 93 | 79 | 1 | 6 | 2 | 0 | 5 | 2 |
| Materials and lights: the material manager and factory, the eight material classes, the material render state's rules, the renderer's ambient, directional, point and spot lights | [E05](E05-materials.md) | engine | 59 | 53 | 1 | 3 | 0 | 0 | 2 | 3 |
| The 2D layer, text and movies: the text and font managers, string tables, fonts and the text writer, the Sprite2DMgr's shapes and quads, the debug geometry and the render helper, the movie manager, Bink and sprite movies | [E06](E06-text-2d-movies.md) | engine | 115 | 103 | 4 | 8 | 0 | 0 | 0 | 5 |
| Scene manager, scene nodes, .node loading, subject/observer | [E07](E07-scene.md) | engine | 86 | 74 | 2 | 6 | 1 | 0 | 3 | 2 |
| Scene rendering: the scene renderer, its culling and shadows, the render queue and STLport's sort, Object3D, the scene's ray and collision queries | [E08](E08-scene-rendering.md) | engine | 81 | 68 | 0 | 10 | 1 | 0 | 2 | 2 |
| Scene node types: switch, LOD, facing, light and camera nodes, light glows, the shadow-volume and lightmap shaders, the animation manager, controls and node | [E10](E10-scene-node-types.md) | engine | 146 | 119 | 3 | 18 | 1 | 0 | 5 | 1 |
| mgFX: the effects manager, the effect sequencer that runs .cfx scripts, its clock | [E11](E11-fx-sequencer.md) | engine | 48 | 38 | 0 | 9 | 0 | 0 | 1 | 0 |
| mgFX library: the controllers, the particle pool, the particle, node and oriented-mesh emitters, the particle shaders, the effect scene node | [E12](E12-mgfx-library.md) | engine | 111 | 96 | 0 | 12 | 0 | 0 | 3 | 2 |
| The terrain engine: the heightfield and its samplers, the ray casts, the cells and their mesh streaming, the patches, the terrain scene node | [E13](E13-terrain.md) | engine | 80 | 68 | 5 | 5 | 0 | 0 | 2 | 3 |
| The GoGui framework: the menu stack, screens, forms, dispatch and components | [E14](E14-gogui.md) | engine | 70 | 57 | 0 | 7 | 0 | 0 | 6 | 0 |
| The Moe runtime: entities, the tree, the entity library, MoeSystem, messages, sets, references, modifier bases | [E15](E15-moe-runtime.md) | engine | 116 | 103 | 1 | 8 | 0 | 0 | 4 | 3 |
| The Moe physics: kinematic bodies, motion states, impacts; MoeSubObject, MoeDamageRange | [E16](E16-physics.md) | engine | 73 | 65 | 0 | 6 | 0 | 0 | 2 | 0 |
| Pathfinding (path graphs, A*) and the AI state machine | [E17](E17-pathfinding-ai.md) | engine | 82 | 68 | 0 | 5 | 2 | 0 | 7 | 1 |
| Intersection tests, bounding volumes, the spatial database (loose quadtree) | [E18](E18-spatial.md) | engine | 96 | 93 | 2 | 0 | 0 | 0 | 1 | 0 |
| The App: main and the soft relaunch, Init and Shutdown, the front end, the game session, the level load, GameSession::Frame, the end-of-game loop, the loading screen, the debug overlays | [G01](G01-app.md) | game | 69 | 50 | 2 | 10 | 0 | 0 | 7 | 2 |
| The World, the Game and MAGame: frame passes, level load, reshaping, respawns, restarts; MAEntityLibrary, MAGameState, GlobalSettings, the game RNG, blob shadows | [G02](G02-world.md) | game | 135 | 110 | 9 | 14 | 0 | 0 | 2 | 2 |
| The player and its controls: MAPlayer, the player list, the voice warnings, MAInput and its control map, the input messages, the player controllers, the statistics, GameOptions, MechAssaultSettings | [G03](G03-player.md) | game | 176 | 156 | 2 | 17 | 0 | 0 | 1 | 1 |
| The gameplay entity base: MAEntity, MADummyObj, MACorporal (model, collisions, damage, destruction, terrain alignment, weapon groups), the nations | [G04](G04-entity.md) | game | 92 | 81 | 5 | 6 | 0 | 0 | 0 | 1 |
| MAMech: attributes and skins, the frame, jump jets and air control, the torso, heat, terrain zones, the animation-driven speed and the animation table, falls, hit reactions, footfalls, the stomp, the sun-shadow dimming | [G05](G05-mech.md) | game | 86 | 74 | 8 | 2 | 0 | 0 | 2 | 4 |
| The damage chassis: MAMover and its defensive systems, the 'Mech location armour, MAPhysicsBody with the ground probe, slope slide and zones, the damage and destroyed messages | [G07](G07-damage-chassis.md) | game | 85 | 77 | 1 | 4 | 0 | 0 | 3 | 1 |
| Weapons: MABarrel (fire, charge, fuse, effects, the projectile and its arc walk, bursts), MAWeaponLoadout (classes, levels, salvos) | [G08](G08-weapons.md) | game | 93 | 87 | 0 | 2 | 0 | 1 | 3 | 3 |
| Projectiles and decals: MAProjectile (flight, swarm, homing, hit test, impact), BlastDamage, the decal manager and its mesh pool, surface, terrain and conforming terrain decals | [G09](G09-projectiles-decals.md) | game | 89 | 83 | 1 | 5 | 0 | 0 | 0 | 3 |
| The other units: MAPerson, MAFlyer (the helicopter's hover and height hold, the plane's bank, the crash), MATurret and MATank with their turret and barrel bodies, MAVehicle and the 'Mech's kick, MAElemental | [G10](G10-units.md) | game | 97 | 91 | 0 | 6 | 0 | 0 | 0 | 1 |
| The AI brains: MAAIBrain (wake rules, target score, accuracy, fire cadence, locomotion modes), the mech, person, flyer, turret, tank and vehicle brains, the path database and its graphs, the decals' base | [G11](G11-ai-brains.md) | game | 80 | 75 | 2 | 3 | 0 | 0 | 0 | 1 |
| AI states part 1: the 'Mech's and the infantry's states, the steering every brain embeds | [G12](G12-ai-states-1.md) | game | 79 | 73 | 1 | 1 | 1 | 0 | 3 | 1 |
| AI orders, waypoints and roads: MAAIGroup and its events, the follow, defend, attack and patrol behaviours, the waypoint routes, the road pieces, their definitions and joins | [G13](G13-ai-roads.md) | game | 103 | 88 | 0 | 13 | 0 | 1 | 1 | 0 |
| The player's HUD logic and targeting: MAPlayerHUD and PlayerTargeting, the engage cone and cylinder, the target finder, the reticle and its caster | [G14](G14-hud-targeting.md) | game | 98 | 91 | 0 | 4 | 0 | 0 | 3 | 0 |
| The cameras: the camera manager and its slots, MACamera and its fades, sequences and render camera, the third-person, first-person, spiral, pan and free cameras, the camera message, the load log | [G15](G15-cameras.md) | game | 189 | 156 | 0 | 29 | 0 | 0 | 4 | 0 |
| The terrain entities: MATerrain (the terrain's creation, settings and samplers), MATerrainInfo's zone layers and channels, the layers' bitfields | [G17](G17-terrain.md) | game | 49 | 29 | 0 | 16 | 0 | 3 | 1 | 1 |
| The weather: MAEnvironment (fog, lights, shadows, precipitation, the lightning state machine, the building effects, the terrain zone tables) and the environment transition MAEnvState | [G18](G18-weather.md) | game | 59 | 33 | 0 | 24 | 0 | 0 | 2 | 0 |
| The sky and the placed lights: the sky node that follows the camera with its own fog, MASky, MASky2, the drifting clouds, the precipitation entity, the point, spot and directional lights | [G19](G19-sky-lights.md) | game | 88 | 66 | 0 | 18 | 0 | 1 | 3 | 0 |
| Buildings and structure helpers: MABuilding with its holes and collapse, MABuildingDestroyed, MASpawner, MAWindow, the iteration lists, the building hole cutter, the decal node, the target ray filter | [G20](G20-structures.md) | game | 81 | 65 | 11 | 5 | 0 | 0 | 0 | 1 |
| Effect entities and pickups: MAEffect, the cluster, the shield, rubble, the wrecks and their limit, the power-ups and their limit, the power-up drops, the crate generator | [G21](G21-effects-pickups.md) | game | 106 | 96 | 0 | 9 | 1 | 0 | 0 | 0 |
| Sub-object modifiers: MAModSubObject with its damage gate and node binding, the effect modifier, the four respond modifiers, the model replacement | [G22](G22-subobj-modifiers.md) | game | 87 | 68 | 0 | 17 | 0 | 0 | 2 | 3 |
| Sub-object modifiers A: Shield, UVAnimate, DecalStamp, MoveFX, CamShake, Spawn, MoeEFX, RotSnap, LensFilter, Show; the modifiers' vertex shaders | [G23](G23-subobj-modifiers-a.md) | game | 78 | 67 | 0 | 11 | 0 | 0 | 0 | 1 |
| Sub-object modifiers B: the elevator, the diffuse animation, the position and rotation recoils, the position snap, the 'Mech heat sink glow, the alpha falloff | [G24](G24-subobj-modifiers-b.md) | game | 66 | 52 | 2 | 10 | 0 | 0 | 2 | 4 |
| Sub-object modifiers C: the tree rustle, terrain hit, position, kill entity, blend, state and scale modifiers | [G25](G25-subobj-modifiers-c.md) | game | 51 | 38 | 0 | 12 | 0 | 0 | 1 | 3 |
| Sub-object modifiers D: the collapse pieces (physics), blink, orient, rotate and sound modifiers | [G26](G26-subobj-modifiers-d.md) | game | 66 | 53 | 0 | 11 | 0 | 2 | 0 | 4 |
| Mission root and state: MARoot, the mission variables and objectives, the statistics, the game types, the ResourceCache, the resource zones, the start and level-change points, MAGroup, MAObjectiveType, MATemplate, MarkerInfo, ArtTestEntity | [G27](G27-mission.md) | game | 117 | 89 | 0 | 24 | 0 | 1 | 3 | 1 |
| The mission triggers: MATrigger and its timer, stat-compare, nation-radius, game-time, height, destroyed, radius and point triggers, the trigger message | [G28](G28-triggers.md) | game | 113 | 85 | 0 | 24 | 0 | 0 | 4 | 1 |
| The actions of the level scripts: MAAction and its 19 action classes | [G29](G29-actions.md) | game | 127 | 98 | 1 | 25 | 0 | 0 | 3 | 1 |
| ChatterBox sound events: the ChatterBox and its database objects, event instances and samples, the dynamic music controller, the blob-shadow handler | [G30](G30-chatterbox.md) | game | 90 | 82 | 2 | 4 | 0 | 0 | 2 | 2 |
| The front end's core: the screens' base and pad model, the popups and the modal message box, the menu stack and the relaunch state, the title, main, briefing and end-of-mission screens, the in-game HUD screen | [G32](G32-frontend-core.md) | game | 94 | 75 | 2 | 12 | 0 | 1 | 4 | 0 |
| The campaign and the single-player menus: the campaign runner over campaign.ini, the player profiles and MASave.sav, the profile, set-up, difficulty and keyboard screens, the credits, campaign movies, pause, objectives, attract, options, volume and controller menus, the 'Mech and mission choice and the confirmation dialogs | [G33](G33-campaign-menus.md) | game | 96 | 81 | 1 | 10 | 0 | 0 | 4 | 0 |
| GoGui component bases: text, image, conditional image, powerup icon, masked image, colour overlay, indicator bar, sprite, movie; the controller monitor | [G34](G34-gogui-components-a.md) | game | 108 | 86 | 1 | 15 | 0 | 0 | 6 | 0 |
| GoGui components B: the barrels and their selection components and arrows, the slider and its arrow, the list, the check box | [G35](G35-gogui-components-b.md) | game | 130 | 106 | 0 | 19 | 1 | 0 | 4 | 0 |
| GoGui components C: the button sound, the briefing voice, movie and image, the statistic sprites and swipes, the right HUD band, the 3D model viewer, the frame rate graph | [G36](G36-gogui-components-c.md) | game | 77 | 63 | 1 | 12 | 0 | 0 | 1 | 0 |
| The HUD's instruments: radar, compass, directicator, statistic text, targeting mode indicator; the weapon text, objective arrow, damage paper doll and linking component no form uses | [G37](G37-gogui-components-d.md) | game | 92 | 76 | 0 | 15 | 1 | 0 | 0 | 0 |
| AI states part 2: the flyers', turrets', tanks' and vehicles' states, the shared patrol, defend and follow bodies | [G42](G42-ai-states-2.md) | game | 69 | 59 | 2 | 6 | 0 | 0 | 2 | 0 |
| Weapon groups and target lists: MAWpnGrp with its aim and targeting helpers (leads, line of fire, arcs, the AI's obstacle probes), MAWpnGrpRef, TargetList | [G43](G43-weapon-groups.md) | game | 63 | 53 | 4 | 6 | 0 | 0 | 0 | 1 |
| d1Net, in part: CD1Net's object, the local game's set-up, the session's players and their start placement, the time limit's start | [G40](G40-d1net.md) | game | 18 | 15 | 0 | 1 | 0 | 0 | 2 | 2 |
| All | | | 5488 | 4506 | 90 | 611 | 84 | 15 | 182 | 169 |

The original's own code is ported in the units of the port plan into the
`engine`, `nal` and `game` modules, one record per unit
(`<UnitId>-<slug>.md`); B01 laid out the modules and the registration, and
wave 1 (E01, E07, E15, E17, E18) ported mgCore's remainder, the scene graph's
base, the Moe runtime, pathfinding and the AI's state machine, and the
spatial code. Wave 2 (E02, E03, E08, E14, E16, G02, G04, G22) ported the
sound manager, the renderer core, the scene renderer, the GoGui framework,
the physics body, the World and the Game, the gameplay entity base and the
sub-object modifiers. Wave 3 (E04, E05, E06, E10, E11, E12, E13, G01, G03,
G07, G27, G28, G29, G30, G32, G34) ported the textures, meshes and the
resource caches' roots, the materials and lights, the 2D layer, text and
movies, the scene node types and the animation manager, mgFX, the terrain,
the App, the player and its controls, the damage chassis, the mission root
and state, the triggers and actions, the ChatterBox, the front end's core and
the GoGui component bases. Wave 4 (G05, G08, G09, G10, G11, G12, G13, G14,
G15, G17, G18, G19, G20, G21, G23, G24, G25, G26, G33, G35, G36, G37, G42,
G43) ported MAMech, the weapon barrels and loadout, the projectiles and
decals, the other units, the AI brains and both parts of the AI states, the
AI orders, waypoints and roads, the player's HUD and targeting, the cameras
and the load log, the terrain entities, the weather, the sky and the placed
lights, the buildings and spawners, the effect entities and pickups, the
remaining sub-object modifiers and their shaders, the campaign and its
menus, the GoGui menu widgets, mission components and HUD instruments, and
the weapon groups and target lists; at its merge every stub between the
game's units was replaced by the real call, leaving only the calls into the
network game and the online menus (G39-G41, N03), the file layer's open log
and content cache, the format writers and a few platform calls still to
come. G40 has since ported CD1Net's object and the local game's session
(the players a multiplayer level gets and their start places), ahead of the
network units it otherwise waits for. The other records cover the engine services,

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
  detection, the setup screen and the settings model, the tools. Replacements of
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
2. a table, one row per OpenMA function (the row below shows the shape):

   | OpenMA | MA | Verdict | Notes |
   | --- | --- | --- | --- |
   | `Timer::tick` | `0x0001f280 Timer::Tick` | verified | 4-frame average, 0.2 s hitch rule, `_ftol` truncation to ms |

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

Every source file with its line count, class and area. Each record lists
its own area's files in its scope or its manifest (audio, files, fmt,
input, model, moe and video with line counts). A file no record lists is
class O (the skeleton taken from OpenMM2 and OpenMA's own infrastructure:
the platform layer, the app, matool, rendertest); `src/game/` is P or M by
default.
