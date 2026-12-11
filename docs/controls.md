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
| Right stick | the mouse (below); I / K / J / L |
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
| Start (pause) | Escape |
| Back | Tab |
| D-pad | the arrow keys |

Escape is Start: it pauses, and like Start on the Xbox it also confirms
the message boxes that accept Start. Backspace (B) and Tab (Back) go back.
F10, F11 and F12 stay OpenMA's (frame counter, full screen, screenshot)
and cannot be bound.

### The mouse as the right stick (OpenMA)

The original reads the right stick as a rate: the deflection sets how fast
the torso twists and the camera pitches, through the game's response curve
(`v^2 + max(|v| - 0.5, 0)^2`, signed) and its smoothing (toward the target
at 3.5 per second for the twist and 4 per second for the pitch, dropping at
once). The mouse therefore drives the stick by its speed:

```
target = clamp(delta / dt x sensitivity / 1000 pixels per second, -1, 1)   per axis
stick  = stick + (target - stick) x (1 - exp(-dt / smoothing))             (smoothing 0: stick = target)
stick  = 0 once |stick| < 0.001 with the mouse at rest
raw    = sign x ceil((0.3 + 0.7 x |stick|) x 32767), at most 32767
```

At sensitivity 1 a mouse moving 1000 pixels per second deflects the stick
fully; slower movement deflects it proportionally, and the stick decays
back to the centre over the smoothing time (default 0.05 s) once the mouse
stops. The last line places the deflection outside the original's 0.3
dead zone, so the slowest movement registers and the channel the game reads
equals `stick`; the response curve, the smoothing and the aim slow-down
(the game scales twist and pitch by 0.3 while it has targets under the
reticle) then apply exactly as they do to a real stick. Moving the mouse
forward pushes the stick up; "Invert mouse Y" reverses it, for the mouse
only, on top of the game's own Invert Y. When a key also moves the right
stick, the larger deflection wins per axis.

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
KEYBOARD & MOUSE sets the keyboard and mouse's port, the mouse's
sensitivity, smoothing and Y invert, gamepad vibration and each connected
gamepad's port, and resets them to the defaults above; as the original's
Volume menu, A accepts the changes and B puts them back. Its KEY BINDINGS
row opens the bindings: per control two keyboard or mouse cells and one
gamepad cell (the stick directions have none). A (or a click) on a cell
captures the next key, mouse button or wheel turn (in the gamepad cell, a
button or a trigger), Delete during the capture clears the cell, X clears
the focused one; a source another control uses is taken only when it is
pressed again, which unbinds it there. The gamepad cell's capture is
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
; The mouse as the right stick: sensitivity 0.1 .. 10, smoothing in
; seconds 0 .. 0.25.
MouseSensitivity = 1
MouseSmoothing = 0.05
MouseInvertY = false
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
[parity/input.md](parity/input.md).
