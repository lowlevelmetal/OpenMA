# Frame rate: game frames, drawn frames and what was measured

This note describes how OpenMA runs MechAssault at any display rate (uncapped
included), how that was measured, what the measurements found and what each
fix changed. The design itself is "Frame rate" in
[architecture.md](architecture.md); the port rules are PLAN 4.11.

## 1. How it works, end to end

### The two clocks

The original ran one whole frame (input, game, drawing, menus, sound) per
picture, presented every second vertical blank: 30000/1001 pictures a second
on an NTSC console. Its `Timer::Tick` (MA 0x0001f280) turns each interval into
whole milliseconds, so the game's behaviour depends on that step. OpenMA
keeps the step and separates the halves:

* **Game frames** run on a virtual clock that advances 1001/30000 s per game
  frame (`engine::GameClock`, `src/engine/core/GameClock.h`). The ported
  `Timer::Tick` reads that clock (as the original's `FrameClock()`), so the
  game sees the console's 33.4 ms steps whatever the display does.
* **Drawn frames** happen at the display's rate. Each one tells the clock the
  real time that passed (`advance`); the game frames due run one by one
  (`beginGameFrame`, at most 4 per drawn frame; beyond that the original's
  own rule, one game frame with all the time, which `Timer::Tick` treats as a
  hitch over 0.2 s); then the picture is drawn at `alpha`, the share of the
  next game frame the clock has accumulated (0 = the previous game frame's
  state, 1 = the last one's). The picture is one game frame behind real time.

The application's loop (`app::run`) per drawn frame:

1. `FrameClock::tick` measures the real time since the last frame (clamped
   to 0.25 s). With vsync the time is given out in whole refresh periods
   (`platform::VsyncPacer`, section 3.5). `OPENMA_DEBUG_FIXED_DT` and
   `OPENMA_DEBUG_DISPLAY_RATE` replace it.
2. The events; the virtual controllers are sampled (`input::Pads::sample`).
3. `GameScreen::update`: the GameClock advances and the due game frames run
   (`GameMain::gameFrame` -> `App::gameFrame`: one pass of the current loop,
   the original's frame without its drawing, in its order).
4. `GameScreen::drawScene`: `App::drawFrame(alpha)` draws what the last pass
   drew, blended; ImGui on top; the frame limiter waits; present.

**Original mode** (the settings' "30", the default) draws once per game
frame, as the console: the due game frames are rounded to the nearest whole
number, alpha is 1, and the last game frame before a picture draws itself at
the original's places in its frame. The limiter paces it at 30000/1001 a
second, the game frames' cadence.

### What is blended between game frames

Everything drawn keeps the previous game frame's value next to the current
one and draws the blend by alpha; nothing computed for drawing feeds back.

| Drawn state | Where | How |
| --- | --- | --- |
| Scene nodes (models, bones, lights, effects' nodes, sky, decals) | `SceneNode::drawWorld` (E07), `RenderItem::drawnWorld` | the world matrix before its first change in a game frame is kept (a game frame being all of it, ended by `App::gameFrame`: the scene's update and what moves after it, section 3.10); drawing blends it with the current one (positions lerped, orientations slerped, scales lerped; OpenMM2's `blendTransform`). Each node blends its own world matrix (children are not re-derived from blended parents; for rigid parts the difference is the chord against the arc of a rotation, a few millimetres). A move over the jump limits is drawn as it is. |
| Animated models | `AnimNode` (E10) | the pose is the game frame's; the bone nodes' world matrices blend |
| Cameras | `CameraNode::beginView` (E10) | the view is the camera node's blended world matrix; `endView` puts the game frame's pose back, so `WorldToScreen` and the frustum the game reads stay the game frame's |
| Particles | `Particle::drawState` (E12) | each particle's previous position, size, rotation and colour |
| Flipbook materials | `AnimatedMaterial` (E05) | drawn at the game time blended by alpha (`App::drawFrame` sets it) |
| Tree rustle, UV scroll, shield shaders | `ModifierShaders` (G23) | the blended game time or scroll offsets |
| Blob shadows | `BlobShadow::render` | the casters' blended positions |
| Stencil and projected shadows | `Object3D::renderShadowVolume`, `renderProjectedShadow` | the blended world matrix; the shadow choices use the game frame's state |
| Terrain | | static, nothing to blend |
| HUD, menus, sprites, movies | E06, E14, G14, G32-G37 | updated in game frames, drawn in drawn frames: they show the last game frame |
| Reticle | `MAPlayerHUD::render` | a fixed screen point; lock markers and objective carats are scene nodes drawn in the view (blended) |

The cull pass's preparing (a LOD switch's choice, an animation node's
wake-up) is game state: a game frame that is not drawn runs it at the
original's place (`App::prepareScene`), and a drawn frame between game
frames culls and draws without preparing.

### Input

The game reads the pads once per game frame (`Input::Update`, MA
0x0001cf20). The devices are sampled once per drawn frame, so the reports a
game frame reads cover every drawn frame since the game frame before
(`Pads::sample`, section 3.3): the mouse's speed over that whole time and
every button held at any of those samples. While OpenMA's pause holds (no
game frames) nothing is kept: what was pressed on the settings page (its
gamepad navigation) does not reach the first game frame after it.

### Pause, background, minimised, slow machines, blocking work

* OpenMA's pause (the settings page, the window in the background with
  `[Game] PauseInBackground`) stops the GameClock: no game frames, the real
  time is not counted, alpha is frozen, the picture stays.
* Minimised, the loop sleeps without drawing or advancing the clock.
* The game's own pause is the game's: its frames go on (menus, sound) with
  `Timer::Tick` told it is paused; the scene does not update and the frame
  driver ends the blending's game frame all the same (it ends every game
  frame), so the last moves are not blended again.
* Slower than 29.97 drawn frames a second: up to 4 game frames run per drawn
  frame and the game keeps real time; further behind (below 7.5 frames a
  second) one game frame takes all the time, as the original's variable step
  did (measured below).
* Blocking work inside a game frame (a modal dialog's own frames, the
  loading screen, the debug text pages) reads the frame clock as the game
  frame's reading plus the real time since (`App::midFrameClock`); its
  pictures come at most at the original's rate; afterwards the virtual
  clock goes on from its last reading and the real time it took is not run
  again as game frames (section 3.7).

## 2. The measurement harness

Two development aids (off unless set):

* `OPENMA_DEBUG_DISPLAY_RATE=<hz>|unlimited` replaces the real time each
  frame tells the game with a synthetic schedule
  (`app::timing::DisplaySchedule`): a fixed rate, or an irregular one the
  same in every run (2-10 ms frames, 45 ms every 61st and 90 ms every 211th,
  which run two or three game frames at once). The game frames then follow
  the same schedule at every display rate, whatever the machine does.
* `OPENMA_DEBUG_FRAME_LOG=<file>` writes per game frame the state's hashes
  (every entity's UID, class, flags, hit points, position and heading; every
  scene node's type, name, flags and world matrix; the rand() stream, the two
  MT19937 statics and the game's MT19937), the nodes that moved and those
  drawn unblended (with a `J` line each); per drawn frame the real and
  synthetic time, the game frames run, alpha, the view drawn (the camera's
  position and forward axis as RenderView gave them to the renderer) and the
  player 'Mech's drawn world matrix, its torso's and its position in the
  drawn view (`src/game/app/FrameLog.h`).

`tools/framerate/mkplay.py` writes the scenario used below: an input
recording in the original recorder's format (`OPENMA_DEBUG_INPUT_PLAYBACK`)
that taps A through the intro and briefing until game frame 1200, then walks,
turns, sweeps the torso with the right stick (the chase camera follows the
torso), pitches the view and fires in bursts. A recording also replaces the
frame clock with its own, so the game frames see exactly 1001/30000 s steps
and the runs at different display rates are comparable frame for frame
(`OPENMA_DEBUG_SEED=1234` fixes the game's MT19937). The keyboard, mouse and
gamepads do not reach a playback from its first poll to its end
(architecture.md, "Frame rate"), so the window's focus and a key held during
the run change nothing. A playback otherwise
runs in lockstep, one game frame per drawn frame at alpha 1, from the first
drawn frame on (architecture.md, "Frame rate"); under `OPENMA_DEBUG_DISPLAY_RATE` it does not: the schedule's
frame times are the same in every run, so they decide how many game frames
each drawn frame runs, and the drawn frames between them are blended. A run
of a recording on the real clock (without the variable) is in lockstep, so
`pacing` measures the game frames per drawn frame on a run without a
recording (the frame times it measures either way).

```
python3 tools/framerate/mkplay.py play.bin 2600
OPENMA_DEBUG_SEED=1234 OPENMA_DEBUG_INPUT_PLAYBACK=play.bin \
OPENMA_DEBUG_DISPLAY_RATE=144 OPENMA_DEBUG_FRAME_LOG=b144.log \
  openma --source <disc> --windowed --config <FrameCap=0, VSync=off> --frames 11780 '-m:"Mission01"'
python3 tools/framerate/framelog.py compare orig.log b60.log b144.log bunl.log
python3 tools/framerate/framelog.py smooth b144.log
python3 tools/framerate/framelog.py view b144.log
python3 tools/framerate/framelog.py jumps b144.log
python3 tools/framerate/framelog.py pacing r0vs.log     # a run on the real clock
```

`framelog.py compare` compares the game frames' hashes; `smooth` checks each
drawn camera and 'Mech position against the blend of the two game frames'
positions by its alpha, alpha's progression against the real time, and that
the drawn velocity is constant inside a game interval (a linear blend's is);
`view` measures the 'Mech's motion in the drawn view (with a chase camera it
should hardly move: any back-and-forth there is camera-relative jitter);
`jumps` lists what is drawn unblended; `pacing` the drawn frames' intervals
and the game frames per drawn frame.

The automated part is `RetailFrameRate.Mission01GameFramesAreTheSameAtEveryDisplayRate`
(`tests/game/app/test_retail_frame_rate.cpp`): Mission01's first 150 game
frames, headless, once in the Original mode at 29.97 Hz and once blended on
the irregular uncapped schedule, must give the same state after every game
frame, and no drawn frame may change it (it fails at once if a drawn frame
draws a random number, for instance). Without a renderer it reaches less of
the drawing than the application; the runs below cover the rest.

## 3. Findings and fixes

All measurements: Mission01, the scenario above, the drawn frames of game
frames 1250-2400 (the walk), Vulkan on an RX 7900 XTX, a 180 Hz display.

### 3.1 Determinism: no feedback found

The game frames' hashes were identical, before and after the fixes, for all
2450 game frames at Original 29.97 Hz, blended 30, 60, 144 and 240 Hz, the
irregular uncapped schedule, and Original mode drawn at exactly 30 Hz. The
existing separation (prepareScene, the cull pass without preparing in drawn
frames, the camera's EndView restoring the game frame's pose, particles'
previous states) holds: nothing drawn reaches the game state.

### 3.2 The camera was drawn unblended (the jitter)

`CameraNode::beginView` blended the view only while the node was not dirty
(`kLocalDirty`), to catch a camera moved after its world matrix was
computed. But a camera controller (the fade overlay every camera with
FadeIn/FadeOut has, the letterbox bars) marks the node dirty again every
time its world matrix is computed (MA 0x00056970, the original's behaviour),
so the player's camera was never blended: it moved in 30 Hz steps while the
'Mech and everything else moved smoothly. The 'Mech swung back and forth in
the view by up to one game frame of motion, every game frame.

The fix: the view is blended unless the node's position or rotation was set
since its world matrix was computed (`CameraNode::m_poseMoved`, set by its
SetPosition, SetRotation and LookAt).

| Run | Camera drawn unblended | Camera vs. blend, mean / max (units) | 'Mech in the view: path / smoothed path | median view-space speed (units/s) |
| --- | ---: | ---: | ---: | ---: |
| Original 29.97 | (alpha 1) | 0 | 1.06 | 0.002 |
| 60 Hz, before | 2145 of 2210 | 0.46 / 2.32 | 7.08 | 19.1 |
| 144 Hz, before | 5234 of 5304 | 0.44 / 2.71 | 10.44 | 21.0 |
| uncapped, before | 5199 of 5263 | 0.45 / 3.04 | 9.46 | 20.7 |
| 60 Hz, after | 0 | 0.00003 / 0.00007 | 1.07 | 0.005 |
| 144 Hz, after | 0 | 0.00003 / 0.00007 | 1.08 | 0.010 |
| 240 Hz, after | 0 | 0.00003 / 0.00008 | 1.08 | 0.017 |
| uncapped, after | 0 | 0.00003 / 0.00008 | 1.09 | 0.014 |

After the fix the drawn camera and 'Mech are the blend of the game frames to
float precision, alpha never goes back, the drawn time follows the real time
to under a microsecond, and the drawn velocity is constant inside every game
interval (no change over 10% between the 3003 pairs of drawn frames inside
one game interval at 144 Hz). What is left in
the view is the chord of the camera's orbit: the 'Mech's distance dips by
about 5 mm at 45 units in the middle of an interval while the chase camera
turns.

Two more ways the blend could be lost, found by reading:

* The camera's view hook (`MACamera::OnViewBegin`, MA 0x00140530) re-parents
  the weather's precipitation under the camera node and updates its
  transforms (MA 0x000d6280), which recomputed the always-dirty camera node in
  every view, after the game frame had ended: the node then took that matrix
  as the next game frame's starting point and was drawn unblended. A node now
  keeps its previous matrix only when a computation changes its world matrix
  (`SceneNode::keepPreviousWorld`); recomputing the same matrix leaves the
  blend alone.
* `MAComponent3D` (a menu's 3D model) updates its own scene in its Render, in
  drawn frames, and `SceneMgr::Update` ended the blending's game frame, a
  count all scenes share: had one been drawn during a mission, nothing would
  have blended. No scene's update ends a game frame any more: the frame
  driver does (section 3.10).

### 3.3 Mouse look sampled per drawn frame

The mouse moves the right stick by its speed: the motion over the frame's
time. That was computed per drawn frame from that frame's motion alone, and
the game frame read whichever drawn frame came last. A 1000 Hz mouse reports
whole pixels, so at high rates a frame's motion is 0, 1 or 2 pixels and its
speed swings; and the speed is clamped to full deflection per frame, so very
short frames lose speed. Simulated (`PadsFrameRate` tests: 600 pixels a
second, 0.6 deflection expected):

| Display rate | Before: mean stick per game frame | After |
| ---: | ---: | ---: |
| 29.97 | 0.60 | 0.60 |
| 240 | 0.63 (single frames 0.48 or 0.72) | 0.60 (within 0.04) |
| 1000 | 0.50 | 0.60 |
| 2000 | 0.23 | 0.60 |

Uncapped (1270 frames a second with vsync off on the test machine), mouse
look was both slower and uneven per game frame. Now the reports a game frame
reads cover everything since the game frame before (`Pads::sample`, told by
`XboxPad::polls` when a game frame read them): the mouse's speed is its whole
motion over the whole time, smoothed over that time, and a button or key held
at any sample stays pressed until a game frame has seen it (a click shorter
than the time between two game frames was lost before). With one drawn frame
per game frame this is the frame's own input, as before.

Direct mouse aim (the default since; docs/controls.md) needs no speed at
all: a game frame's aim is the sum of the mouse's counts over the same
window, latched by its `Input::Update` and recorded with the channels, so
the same hand motion asks the same angles of each game frame at any display
rate (`MouseKeyboard.DirectAimIsPerGameFrameAtAnyDisplayRate`). The
update takes what it latches: where several game frames run after one drawn
frame (a display below 30 Hz, the catch-up after a hitch) the first gets the
motion and the others none, instead of each turning it again
(`MouseKeyboard.DirectAimSumsToTheMotionBelowTheGameRate`); the pointer's
clicks for the menus likewise. Mission01's game frames are the same
whether a game frame's counts arrive in one drawn frame or spread over the
drawn frames of 144 a second
(`RetailMouseAim.Mission01DirectAimTurnsTheAimAlikeAtEveryDisplayRate`).
`tools/framerate/mkplay.py --mouse` writes the harness's scenario with the
torso sweep and the pitch as mouse aim.

### 3.4 Fast objects drawn unblended

OpenMM2's jump limit (10 units in one game frame) drew every projectile
unblended: a pulse laser bolt moves 10 units in its first frame and
accelerates to 48. At 144 Hz they stepped at 30 Hz through smooth scenery
(over the whole run 1640 of the 7603 moves drawn unblended were the bolts'
nodes; after the change 5977, none of them a bolt's). The limit now grows by
twice the node's move in the game frame before (`kJumpSpeedFactor`), so what
keeps moving fast blends and a teleport (a respawn, a node taken again from
a pool, about 1800 units) does not. Left unblended, correctly: the fans and
propellers that turn more than 92 degrees per game frame (a slerp would take
the short way back), effects placed where something was hit, and each
infantryman's single 22-47 unit move when it is placed.

### 3.5 Vsync: the frame times wander

With vsync on and no cap, the drawn frames came at the display's 180 Hz, but
the times between the loop's ticks (where alpha comes from) wandered from 1
to 13 ms (sd 1.8 ms on 5.56): the wake-up after the blocking present is not
locked to the vertical blank. Each picture is shown for exactly one refresh,
so blending by those times shows the motion unevenly.
`platform::VsyncPacer` now gives out whole refresh periods (the display's
rate from SDL), with the difference carried (a missed refresh at once, the
rest a hundredth a frame, so nothing drifts); it stands aside while the
frames do not keep to whole periods on average (a variable refresh display,
frames slower than the display, mailbox), and with vsync off.

| Setting (real clock) | drawn fps | frame time sd / p1 / p99 (ms) | game frames per drawn frame |
| --- | ---: | ---: | --- |
| Original (30), vsync off | 30.0 | 0.008 / 33.34 / 33.39 | 1 always |
| 60, vsync off | 60.0 | 0.06 / 16.64 / 16.70 | 0 or 1 |
| 120, vsync off | 120.0 | 0.03 / 8.31 / 8.36 | 0 or 1 |
| 144, vsync off | 144.0 | 0.23 / 6.49 / 7.32 | 0 or 1 |
| Unlimited, vsync off | 1270 | 0.41 / 0.44 / 2.73 | 0 or 1 |
| Original (30), vsync on | 30.0 | 0.12 / 33.07 / 33.54 | 1 always |
| 60, vsync on | 60.0 | 0.01 / 16.64 / 16.70 | 0 or 1 |
| Unlimited, vsync on, before | 179.9 | 1.80 / 1.01 / 10.45 | 0 or 1 |
| Unlimited, vsync on, after | 179.9 | 0.16 / 5.51 / 5.60 | 0 or 1 |

(The frame time is what the game clock was told: the measured one, or after
the change the paced one. The last row was measured while the machine was
busy with other work. Measured again on a quieter machine, load 4, in the
review: 179.8 drawn frames a second, p1/p99 5.27/5.59 ms; one stall of the
machine, 141 ms, ran 4 game frames in one drawn frame, after which about 25
frames came 1 ms apart while the presentation queue refilled: the pacer let
them through as they came and took up whole periods again once the average
settled, with the carry, at most one period, given out within a few frames.
Unlimited with vsync off ran at 1357 frames a second, sd 0.39 ms, p99 2.55 ms,
4 frames over twice the median plus 4 ms in the 38 s of the walk.)

Unlimited with vsync off runs uncapped: 10 frames in 38 s took over twice
the median plus 4 ms (at most 21.5 ms); the frames that run a game frame take
about 2 ms longer (the p99), and the next frame's alpha makes up for it.

### 3.6 The Original setting's pace

The limiter paced "30" at exactly 30 pictures a second while the game frames
come at 30000/1001: every 33 seconds a picture ran no game frame and showed
the last one again (2 in 82 s, measured with `OPENMA_DEBUG_DISPLAY_RATE=30`).
It now paces at 30000/1001 (`limiterRate`): one game frame per picture,
always. On a display whose refresh is not a multiple of 29.97 a picture is
still held one refresh longer now and then, as with any 30 Hz content.

### 3.7 Blocking work used a second clock

Found by reading the code (no scenario of the harness opens a popup). The
modal message boxes' own frames (MA 0x00085d20) and the entity-error
pages (MA 0x000ddca0) ticked the game timer with the real clock (seconds
since boot) while every game frame ticks it with the virtual one (seconds
since the game started). The first game frame after one, unpaused (the front
end), saw a step of minus the machine's uptime: the game time jumped back
by that much. They now read `App::midFrameClock` (the game frame's reading plus
the real time since, through the input recorder), the GameClock goes on from
the last reading taken (`GameClock::resumeAt`), the real time spent is not
run again as game frames, and their pictures come at most 30000/1001 a
second (with vsync off a modal box spun uncapped, running its menus'
updates at that rate).

### 3.8 Smaller fixes

* Flipbook materials (`AnimatedMaterial`) had a blended clock no one set:
  `App::drawFrame` now gives it the game time blended by alpha, as the tree
  shader takes it.
* Quitting during a mission crashed in the World's destructor: the scene's
  teardown let the node emitters destroy nodes the tree walk had freed. The
  destructor now sets the emitters' teardown flag, as Game::UnloadLevel
  (MA 0x000ccec0) does. (The playback-drift fix found the same crash; its
  form, the flag set while the World has particles and kept until the
  particle module is gone, is the one kept: G02's `World::~World`.)

### 3.9 Slow machines

With the drawn frames at 20 a second (`OPENMA_DEBUG_DISPLAY_RATE=20`), 1 or
2 game frames run per drawn frame and every game frame steps 33 ms: the game
keeps real time. At 5 a second the late rule runs one game frame per drawn
frame with 199-200 ms steps: still real time, in the big steps the console's
variable step would have taken. Slower still, `Timer::Tick` takes a step
over 0.2 s for a hitch and repeats the last one, so the game slows down, as
the original did.

### 3.10 What moved after the scene's update was drawn unblended (review)

The blending's game frame used to end at the end of `SceneMgr::Update`. The
game frame goes on after it: the effects' update (`Game::Update` runs the
mgFX manager after the scene, MA 0x000cc3f0) and `Game::PostUpdate`'s
Execute pass move nodes too, and the type-1 emitter's nodes (debris, shells,
flashes, shockwaves) follow their particles there and compute their world
matrices at once (MA 0x00211570). Those changes counted as the next game
frame's, so they were never blended: they stepped at 30 Hz and were drawn a
game frame ahead of the blended scene (a muzzle flash ahead of the moving
gun). In the scenario at 144 Hz, 9677 node changes were made after the
scene's update, 7214 of them the node particles' (`Plane01` facing nodes),
none of them blended.

The frame driver now ends the game frame after the whole game frame
(`App::gameFrame`); `SceneMgr::Update` no longer does, so the menu scene's
flag (3.2) is gone, and so is the session's own end for a game frame without
a scene update. The particles' previous states are now kept in the game frame
before the drawing's (`Particle::drawState` compares the stamp plus one). The
shield and UV-scroll shaders advance once per tick of the game timer instead
of once per scene game frame, so that a game frame's own picture (Original)
and a picture drawn after it without a new game frame count as one.

After the change, in the same run: the node particles' 6780 moves are 6600
blended and 180 drawn as they are (each of those is a node's first step from
a size of 0 or nearly 0, which `isJump` cannot measure a turn on); a muzzle
flash is drawn as it lands when it is placed and blended after it. The game
frames' hashes are the same as before for Original 29.97, 144 Hz and the
uncapped schedule, the camera and 'Mech measurements of 3.2 are unchanged,
and `RetailFrameRate` checks that each game frame ends exactly one blending
game frame and a drawn frame none.

## 4. Not changed (noted for later)

* The players' names over vehicles (network games only, MA 0x00185c20) are
  projected with the game frame's camera and the vehicle's current position,
  so between game frames they lead the blended picture by up to one frame.
* The sky's own rotation (MASky, dormant: every shipped sky has MotionSpeed
  and WindSpeed 0) advances per view, so it would turn faster above 30 Hz.
* With more than one local player the precipitation's effects update per
  view (MA 0x000d5b70): per drawn frame in OpenMA, so faster above 30 Hz, and
  their random numbers would then depend on the display rate.
* Alpha comes from the time at the frame's start; the picture is presented
  after the frame's work. At uncapped rates the frames that run a game frame
  are about 2 ms longer, an offset the next frame corrects.
* In the scenario's game frames 1301-1302 the player's 'Mech turns 24
  degrees in one game frame as the left stick's turn starts with the torso
  twisted (in every mode, Original included): a game-side behaviour to check
  against the original.
