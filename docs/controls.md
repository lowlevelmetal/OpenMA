# Controls

MechAssault reads up to four Xbox controllers, one per port. OpenMA gives
the game four virtual Xbox controllers (`src/input`, `XINPUT_GAMEPAD`
shaped: eight pressure-sensitive buttons A, B, X, Y, Black, White and the
two triggers; the D-pad, Start, Back and the two stick clicks; two sticks)
and feeds them from the keyboard, the mouse and any gamepad SDL knows.
Below them runs the original's own input layer, ported unchanged (see
[parity/input.md](parity/input.md)): its 0.3 stick dead zone, its trigger
threshold, its menu repeat and its rumble mixer apply to whatever device
drives a port.

What a control does in the game is the game's own choice, as on the Xbox:
its Controller Settings menu offers two stick schemes (Default, Southpaw),
three button schemes, Invert Y and Vibration. OpenMA's bindings only decide
which key, mouse button or gamepad control presses which control of the
virtual Xbox controller.

## Ports

| Device | Default port |
| --- | --- |
| Keyboard and mouse | 1 |
| First gamepad | 1 (together with the keyboard and mouse) |
| Second, third, fourth gamepad | 2, 3, 4 |

Devices on one port are merged: buttons by OR, the analog buttons and
each stick axis by the larger value. A gamepad can be given a fixed port
(or none) in the KEYBOARD & MOUSE options; the others take the free ports in the order
they were connected. Two pads of the same model are told apart by their
connection order. The keyboard and mouse can move to another port or to
none.

## What the controls do (default schemes)

The game's default stick scheme ("Default") and button scheme ("A
Default"); the Southpaw scheme swaps the sticks, the other button schemes
move jump jets, weapon cycling and the special weapon.

| Control | In the game | In the menus |
| --- | --- | --- |
| Left stick | Walk (camera relative) | Move the highlight |
| Right stick X | Twist the torso | |
| Right stick Y | Aim up and down (camera pitch; the game's Invert Y decides the direction) | |
| Left stick click | Jump jets | |
| Right stick click | Special / defensive weapon | |
| Left trigger | Cycle the weapon group | |
| Right trigger, A | Fire the selected group | A: accept |
| X / Y / B | Select the energy / ballistic / missile group | B: back |
| White | White button (its use in the game is not known yet) | |
| Black | Black button, multiplayer only | |
| Start | Pause | Accept in message boxes ("Press Start") |
| Back | | Back |
| D-pad | | Move the highlight |

## Keyboard and mouse (default)

| Xbox control | Keys and mouse |
| --- | --- |
| Left stick up / down / left / right | W / S / A / D |
| Right stick | the mouse (direct aim, below); I / K / J / L |
| Left stick click (jump jets) | Space |
| Right stick click (special) | right mouse button, Left Shift |
| Right trigger (fire) | left mouse button, Left Ctrl |
| A (fire, accept) | Enter, F |
| Left trigger (cycle group) | Q, mouse wheel down |
| X (energy) | 1 |
| Y (ballistic) | 2 |
| B (missile, back) | 3, Backspace |
| White | Z |
| Black | C |
| Start (pause) | Escape (B in the menus) |
| Back | Tab |
| D-pad | the arrow keys |

Over the HUD Escape is Start: in play it pauses (and frees the mouse,
below), and like Start on the Xbox it answers the HUD's messages (the
tutorial's "BASIC CONTROLS" and the like, MASingleHUDScreen's Start or A)
and pauses during a cut-scene. While a menu has the screen (the front
end's menus, the pause menu and its pages: any screen but the HUD,
`game::menuHasScreen`) Escape presses B instead, so it backs out of a menu
as on a PC instead of accepting the highlighted item as Start would (B
closes the pause menu: "B Cancel"); Enter (A) accepts, Backspace (B) and
Tab (Back) go back, the arrows move the highlight. A key keeps the meaning
it had when it went down until it is released, so the Escape that closes
the pause menu does not pause again. In the menus the keyboard has no
Start of its own: A does all Start does there, but for the load log's
entity-error screen (MA 0x000ddca0, a development screen that only Start
continues) and a pad's reconnection (Start on the removed pad's port). F10, F11 and F12 stay OpenMA's (frame counter, full
screen, screenshot) and cannot be bound.

Movement keys have no ramp: a key deflects its stick axis fully at once.
The original reads the left stick straight (no curve or smoothing on the
throttle and the lateral stick, MA 0x00184970 MechController::ReadSticks);
the walk's speed then ramps through the drive's own acceleration and the
legs turn toward the new heading at their own rate (MA 0x00184b60
MechController::UpdateMovement), so a ramp would only add latency. Two
keys on a diagonal deflect each axis by 1/sqrt(2) (past the dead zone), a
full deflection in all as a stick's round gate gives, not sqrt(2) of one:
the length of the left stick's vector is the walk's throttle and, in the
air, the jump jets' steering speed on both axes, which a square diagonal
would make 41% faster than the stick can.

The mouse's buttons, its wheel and its motion reach the controller only
while the game has captured the mouse (below); in the menus the mouse is
the menus' (below).

### Pointer lock

While a mission is played the game captures the mouse: SDL's relative
mouse mode hides the cursor and keeps it inside the window, and the
mouse's motion is unbounded (`input::PointerLock`, applied by
`app::GameScreen`). It is captured exactly while

* the window has the input focus,
* a game session runs with the HUD as the top screen and no menu, pause,
  message box or start-of-match wait over it (`game::gameTakesPointer`:
  `App::phase()` Session, `app_state::paused()` false, the current screen
  an `MASingleHUDScreen` that holds no pause, MA 0x00082e20, the pause
  request 0x0038385c not 1, input not blocked, 0x00387cf0),
* the keyboard's player takes input: a local player on the keyboard's port
  that is not frozen (a cut-scene freezes the players, CameraManager slot
  0) and has its camera,
* no loading screen or modal dialog is up (their pictures come outside the
  drawn frames: `pictureOutsideDrawFrame` lets the mouse go at once),
* the game is not standing still in the background ([Game]
  PauseInBackground, `Context::gamePaused`),
* the keyboard and mouse feed a port, no input recording plays back, and
  `OPENMA_DEBUG_POINTER_LOCK` is not `0`.

Otherwise the cursor is free: in the menus, the pause menu (Escape), on
alt-tab and whenever the window loses the focus. Leaving the capture for a
menu puts the cursor in the middle of the window. Coming back, a mouse
button held as the game takes the mouse (the click that closed a menu), or
pressed within 0.25 s after the window got the focus back (the click that
focused it, which some systems deliver a frame late), is kept from the game
until it is released; the next click fires. "Raw mouse input" (on by
default) reads relative motion straight from the device; off, the system's
pointer speed and acceleration apply (SDL's
`SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE`).

### Direct mouse aim (OpenMA, the default)

The original reads the right stick as a rate: its deflection, through a
response curve (`v^2 + max(|v| - 0.5, 0)^2`, signed) and a smoothing
(toward the target at 3.5 per second for the twist and 4 per second for the
pitch, dropping at once), sets how fast the torso twists and the view
pitches (MA 0x00184970 MechController::ReadSticks, 0x00184420
VehicleController::OnLookPitch, input.md 5.1). A mouse is a position
device: driven through that rate path it lags, overshoots and depends on
the speed of the hand. Direct aim turns the mouse's motion into the angles
it asks for and gives them to the same game state the stick drives, once
per game frame:

```
yaw   = counts.x x 0.05 x sensitivity x scaleX            degrees, + right
pitch = -counts.y x 0.05 x sensitivity x scaleY           degrees, + up ("Mouse forward: looks up")
```

`counts` is all the relative motion since the last game frame read the
pads (`Pads::sample` adds up the drawn frames' motion until a game frame's
`Input::Update` takes it: the same angles at any display rate). Taking it
empties it, so when several game frames run between two drawn frames (a
display below 30 Hz, the catch-up after a hitch) the first of them gets the
motion and the others none, rather than each turning it again. At the
default sensitivity 360 degrees take 7200 counts (4.5 inches at 1600
counts per inch). "Mouse forward" can look up (the default, as PC games
do), look down, or act as the right stick pushed up, so that the game's own
Invert Y (the player profile's, on in a new profile: looking down) decides
as it does for the stick.

The game side (`game::DirectAim`, `src/game/player/MouseAim.h`) hands the
angles to the game in the stick's own unit, a share of a full deflection,
at the rate the game turns a full deflection into at that point:

| Where the twist goes | Full deflection turns the aim at |
| --- | --- |
| standing still, or in the air (MAMech::SetBodyTurn with the torso rate) | the 'Mech's torso speed, +0x4b4 "Max Speed (Torso Rotation)" (164 deg/s for the Cougar) |
| on the move, legs on the heading (the body's yaw rate) | the body's turn rate +0x228 (164 deg/s for the Cougar) |
| on the move, legs turning (MAMech::SetTorsoAim) | the same turn rate |
| the look pitch (MACameraThird::AddUserPitch) | the camera's pitch rate, +0x174 "User Camera Pitch Rate" (65 deg/s) |

```
share = degrees waiting / (rate x frame time)              (the yaw over the frame's whole ms, as the bodies step)
value = stick's value + share, kept within [-1, 1]         (a full deflection at most, the stick's share included)
```

So the mouse never turns the aim faster than a full stick would: that limit
is the game's (the 'Mech's torso and body speeds, the camera's pitch rate)
and stays as fair as the stick. What does not fit in the frame waits for the
next ones, at most a quarter second of the full rate (41 degrees for the
Cougar's torso, 16 of pitch): a fast flick is cut there instead of turning
on long after the hand stopped. The pitch keeps the original's limits
(the camera's "Max Camera Pitch" and "Min Camera Pitch", which
AddUserPitch clamps to) and what pushes against a limit is dropped. What the game does not use in its
frame is dropped too: the player dead (the view tips as in the original),
frozen, in a menu, alt mode, the 'Mech's turn locked (+0x8a6) or its body
steering to an angle. Without mouse motion the stick's value passes through
unchanged, bit for bit, so a controller plays exactly the original.

The game's aim slow-down (the HUD's input scale, 0.3 while it has targets
under the reticle, camera.md 12) is the stick's aim assist; it scales the
mouse too only with "Aim slow-down over targets" (off by default: a mouse
aims precisely, and a slow-down would make the same hand motion turn by
different angles). Direct aim drives the 'Mech's twist (the MechController,
the only controller of the campaign's player) and every vehicle's look
pitch; the other vehicles' twist (MA 0x00184780, unused by the campaign)
reads only the stick.

OpenMA deviations, all off with "Mouse aim: As the right stick" or without
a mouse: the angles' path into ReadSticks' twist and OnLookPitch's value
(after the original's curve, scale, smoothing and invert), the rate cap at
a full deflection with the stick's share, the quarter second of backlog,
and the dropping of what a frame does not use. The original's own limits
(rates, the pitch clamp, the torso's and the legs' physics) are untouched.

### The mouse as the right stick (OpenMA, an option)

"Mouse aim: As the right stick" keeps the earlier way: the mouse drives
the stick by its speed, and the game's curve and smoothing apply to it as
to a real stick:

```
target = clamp(delta / dt x sensitivity x scale / 1000 pixels per second, -1, 1)   per axis
stick  = stick + (target - stick) x (1 - exp(-dt / smoothing))                     (smoothing 0: stick = target)
stick  = 0 once |stick| < 0.001 with the mouse at rest
raw    = sign x ceil((0.3 + 0.7 x |stick|) x 32767), at most 32767
```

At sensitivity 1 a mouse moving 1000 pixels per second deflects the stick
fully; slower movement deflects it proportionally, and the stick decays
back to the centre over the smoothing time (default 0.05 s) once the mouse
stops. The last line places the deflection outside the original's 0.3
dead zone, so the slowest movement registers and the channel the game reads
equals `stick`; the response curve, the smoothing and the aim slow-down
then apply exactly as they do to a real stick. Moving the mouse forward
pushes the stick up; "Invert mouse Y" reverses it, for the mouse only, on
top of the game's own Invert Y. When a key also moves the right stick, the
larger deflection wins per axis.

### The menus' pointer

The game's menus (every GoGui screen, not the HUD) take the free mouse
through `engine::GoGuiPointer`, which the app feeds every drawn frame from
the window's mouse and `MAGoGuiDispatch::processPointer` reads once per game
frame: pointing at a button highlights it, a click chooses it as A does,
right-click is B, the wheel moves through a list or changes the value under
the pointer (docs/parity/E14-gogui.md, G32-frontend-core.md). It has no
pointer while the game has captured the mouse (above), while a recording
plays back, while a key binding is captured and while the window is in the
background. When the game lets the mouse go for a menu the cursor appears
in the middle of the window, which does not count as a move (the focus
stays where the menu put it).

The input layer offers the same free mouse to the game's code: its
`pointer()` (`input::PointerState`, latched by each `Input::Update` as the
channels are) gives `free` (not captured), `inside` (over the window), the
`position` in the window's pixels from the top left, the window's drawable
size (`area`), the `buttons` held and the `pressed` and `released` buttons
and the `wheel` notches since the last `Input::Update`, so that a click
between two game frames is seen once (and only by the first of several
game frames that run after one drawn frame: the update takes the presses,
releases and wheel it latches). While the game has the mouse it is
not free and its buttons are the game's. A recording playing back has no
pointer.

## Gamepads

Any SDL gamepad is laid out as the Xbox controller by position:

| SDL gamepad | Xbox controller |
| --- | --- |
| South / East / West / North face button | A / B / X / Y |
| Left / right trigger | left / right trigger (its travel x 255) |
| Left shoulder | White |
| Right shoulder | Black |
| Back (View, Select, Share) | Back |
| Start (Menu, Options) | Start |
| Stick clicks, D-pad | stick clicks, D-pad |
| Sticks | sticks (Y up, as on the Xbox) |

The Xbox controller's White and Black buttons have no counterpart on
modern pads; the shoulder buttons stand in for them and can be moved. A
digital button gives 255 (a full press); a control bound to a trigger
counts as pressed from half travel. The sticks are passed through, so the
original's dead zone applies to them as to the Xbox's own sticks.

## Rumble

The original's rumble mixer sends its motor speeds to a port; OpenMA
passes them to every SDL gamepad feeding that port (the Xbox controller's
left, heavy motor to SDL's low-frequency one). The game's own Vibration
option still decides whether the game starts any rumble; the KEYBOARD &
MOUSE options' GAMEPAD VIBRATION switches OpenMA's forwarding off
altogether. Rumble
stops while the window is in the background or minimised.

## The KEYBOARD & MOUSE and KEY BINDINGS options

OpenMA's options are screens of the game's own menus (the front end's
Options, the pause menu in a mission; `game/frontend/OpenMAMenus.h`).
KEYBOARD & MOUSE sets the keyboard and mouse's port, the mouse (its aim
mode, sensitivity and the two axes' scales, direct aim's up and down and
slow-down, the stick mode's smoothing and Y invert, raw input), gamepad
vibration and each connected gamepad's port, and resets them to the
defaults above; as the original's Volume menu, A accepts the changes and B
puts them back. The mouse and vibration rows are the settings model's
`ui::addControlsOptions` (`src/ui/ControlsOptions.h`; ids `mouseaim`,
`mousesensitivity`, `mousescalex`, `mousescaley`, `mousey`,
`mouseslowdown`, `mousesmoothing`, `mouseinverty`, `mouseraw`,
`padvibration`); the rows of the mouse mode not in use are dimmed. Its KEY
BINDINGS row opens the bindings: per control two keyboard or mouse cells
and one gamepad cell (the stick directions have none). A (or a click) on a
cell captures the next key, mouse button or wheel turn (in the gamepad
cell, a button or a trigger), Delete during the capture clears the cell, X
clears the focused one; a source another control uses is taken only when
it is pressed again, which unbinds it there. The gamepad cell's capture is
cancelled with Escape, a keyboard cell's with a gamepad's B or Back, any
capture after ten seconds. While a capture waits, and until what it took is
let go, the game sees none of the devices (`ui::BindingCapture`). Each
binding is kept and saved as it is made; the screen's last row resets them
all.

## openma.ini

The `[Controls]` section; every key is optional, and comments go on lines
of their own:

```ini
[Controls]
; Keyboard and mouse bindings that differ from the defaults: Key.<control>
; and Key2.<control> (the second column), "None" for a cleared default.
Key.A = E
Key2.A = None
; Gamepad bindings that differ from the defaults (button controls only).
Pad.White = Pad Misc 1
Pad.Black = Pad Right Paddle 1
; The keyboard and mouse's port, 1-4, or 0 for none.
KeyboardPort = 1
; How the mouse aims: Direct (its motion turns the aim) or Stick (its speed
; deflects the right stick).
MouseAim = Direct
; Both modes: sensitivity 0.1 .. 10 (direct aim: 0.05 degrees per count at
; 1), each axis's share 0.1 .. 4.
MouseSensitivity = 1
MouseScaleX = 1
MouseScaleY = 1
; Direct aim: mouse forward looks up (Normal), down (Inverted), or pushes
; the stick up for the game's Invert Y (Game); the game's aim slow-down
; over targets for the mouse too.
MouseLookY = Normal
MouseAimSlowdown = false
; The mouse as the right stick: smoothing in seconds 0 .. 0.25, Y invert.
MouseSmoothing = 0.05
MouseInvertY = false
; Relative motion without the system's pointer acceleration.
MouseRawInput = true
; Forwarding the game's rumble to the gamepads.
Vibration = true
; Fixed ports of gamepads by SDL GUID (".2" for a second pad of the same
; model): 1-4, or 0 for none.
PadPort.03000000de280000ff11000001000000 = 2
```

Controls: `A B X Y Black White LeftTrigger RightTrigger DpadUp DpadDown
DpadLeft DpadRight Start Back LeftStickClick RightStickClick LeftStickUp
LeftStickDown LeftStickLeft LeftStickRight RightStickUp RightStickDown
RightStickLeft RightStickRight`. Keys are SDL's key names ("W", "Left
Shift", "Return"); mouse sources are `Mouse Left`, `Mouse Right`, `Mouse
Middle`, `Mouse X1`, `Mouse X2`, `Wheel Up`, `Wheel Down`; gamepad sources
are `Pad <button>` (`South`, `East`, `West`, `North`, `Back`, `Start`,
`Left Stick`, `Right Stick`, `Left Shoulder`, `Right Shoulder`, `Dpad Up`,
..., `Misc 1`, paddles) and `Pad Left Trigger`, `Pad Right Trigger`. An
entry OpenMA cannot use keeps the default and is reported in the log.

## Development aids

`OPENMA_DEBUG_INPUT_RECORD=<file>` records port 1's channels and the frame
clock in the original's own record format (its `/So` switch), and
`OPENMA_DEBUG_INPUT_PLAYBACK=<file>` plays such a recording back in place
of the controllers and the clock (`/Si`); see
[parity/input.md](parity/input.md). Port 1's direct mouse aim is recorded
too: from the first game frame with mouse aim the file goes on in OpenMA's
extension of the format (an 8-byte tag "OpenMA01", then the frames' aim as
records 20-22 beside the channel records; parity/input.md), so a recording
replays the mouse's angles game frame for game frame, whatever the settings
of the computer that plays it back. A recording without mouse aim is the
original's format. `tools/framerate/mkplay.py --mouse` writes the frame-rate
scenario with mouse aim in place of the right stick.

`OPENMA_DEBUG_POINTER_LOCK=0` never captures the mouse (to keep the cursor
while debugging a mission). A recording playing back never captures it
either.
