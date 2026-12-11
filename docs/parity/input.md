# Parity record: input

## Scope

The original's input layer below the game, in `src/input`:

- the pad driver (mgCore's Xbox layer, `0x000276c0`-`0x00027a40`): the four
  ports' handles and reports, the translation of an `XINPUT_GAMEPAD` report
  into 20 channels, hot plug and the rumble write;
- the channel table (`Input`, `0x0001c400`-`0x0001cfcc`): 5 devices x 20
  channels with press and release stamps, device 0 as the clamped sum of the
  ports, the snapshot every reader uses, the menu stick digitising and the
  menu helpers, the "any button" tests and the channel durations, plus the
  menus' auto-repeat rule (`0x000865a0`);
- the rumble mixer (`Rumble`, `0x0001c680`-`0x0001ca90`);
- the input recorder (`FrameClock` and `Input::ReadPlaybackRecords`,
  `0x0001c560`-`0x0001c680` and `0x0001cdf0`);
- `_ftol2` (`0x001d0a50`) for the conversions these use.

XAPI's XInput (linked in the XPP section) is replaced: the reports come from
OpenMA's virtual Xbox controllers (keyboard, mouse, SDL gamepads), which are
OpenMA's own (class O, last section). The layers above (ControlMap,
`MAInput`, the player controllers, the menus) are listed under Missing.

## Constants

Read from the executable with REA and checked against the retail XBE by
`tests/input/test_parity_retail.cpp` (with `OPENMA_GAME_DATA`):

| Address | Value | Use |
| --- | --- | --- |
| `0x0033d908` | 32.0f | analog button threshold (on the raw byte) |
| `0x002e97f4` | 0.003921569f (1/255) | analog button scale |
| `0x002e97f0` | 3.051851e-05f (1/32767) | stick scale |
| `0x0033d90c` | 0.3f | stick dead zone, per axis |
| `0x002e83ac`, `0x002e8dc0`, `0x002e8dc4` | 0.0f, 1.0f, -1.0f | the rescale's and the clamps' bounds |
| `0x002e97f8` | 65535.0f | motor scale |
| `0x002e8dc8` | 1000.0 (double) | clock to milliseconds |
| `0x0033d8a8` | 0.5f | menu stick threshold |
| `0x002e98bc`, `0x002e9b94` | 2^32 (float), 0.001f | channel duration |
| `0x0034ae50` | 0.25f | menu auto-repeat |
| `0x0001c8a1` | 5000 | rumble duration clamp (immediate) |
| `0x0001ce11` | 20 | record limit (immediate) |
| `0x002e8da4`-`0x002e8db4` | `D:\`, `/So`, `wb`, `/Si`, `rb` | record and playback switches |

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `ma::ftol` (core/X87.h, shared with the other modules) | `0x001d0a50 _ftol2` | verified | truncation toward zero of the 53-bit x87 value; NaN and \|x\| >= 2^63 give INT64_MIN; callers keep the low 32 or 16 bits |
| `input::analogButtonValue` | `0x000276c0 XboxPad::TranslateToChannels` | verified | 0 below 32 (`b < 32.0f`), else `b * (1/255)` with no rescale, so a press jumps from 0 to 0.1255 |
| `input::stickValue` | `0x000276c0 XboxPad::TranslateToChannels` | verified | `v = raw * (1/32767)` stored as float; **\|v\| <= 0.3 is 0** (the compare is "not greater"; the input map's `<` was wrong); else `(v - 0.3)` or `(0.3 + v)` over `(1 - 0.3)` at 53 bits, stored as float. -32768 gives just below -1, which the channel clamps |
| `input::XboxPad::translateToChannels` | `0x000276c0 XboxPad::TranslateToChannels` | verified | open ports only, port p to device p+1; channels: 8 digital bits, 8 analog buttons, LX LY RX RY |
| `input::XboxPad::update` | `0x00027a10 XboxPad::Update` | verified | Init once (guard bit), PollDevices, TranslateToChannels |
| `input::XboxPad::init` | `0x00027910 XboxPad::Init` | verified | clears each port block, opens the ports present; XInitDevices / XGetDevices / XInputOpen read the virtual ports |
| `input::XboxPad::pollDevices` | `0x00027980 XboxPad::PollDevices` | verified | per port: removal closes, insertion opens (removal first), an open port reads its report. XGetDeviceChanges is derived from the virtual ports' connected flags between polls. OpenMA counts the polls (`polls()`), so that `Pads::sample` knows a game frame read its reports |
| `input::XboxPad::isConnected` | `0x000278f0 XboxPad::IsConnected` | verified | handle non-zero |
| `input::XboxPad::setRumble` | `0x00027830 XboxPad::SetRumble` | verified | each argument clamped to at most 1; nothing on a closed port or while the last request is pending; a motor whose argument is >= 0 gets `ftol(x * 65535.0f)` from the exact x87 product (a float product would round 32815.9993 up); true when the request went out |
| `input::XboxPad::completeRequests` | XInputSetState (XAPI) | inferred | a request stays pending (`ERROR_IO_PENDING`) until the next poll or the next entry into the mixer (`Rumble::update`, `stopPort`, `stopAll`), so of the requests one call of the mixer makes to a port only the first goes out (two slots on one port in one Rumble::Update), while separate calls all get through: the StopAll that App::GameSession (`0x00015420`) makes right after the last frame's Rumble::Update stops the motors instead of being dropped and leaving them running. The XDK has XInputSetState complete asynchronously after the USB transfer (milliseconds); the rule is the timing that follows from it, not observed |
| `input::XboxPad::state`, `requested`, `motors`, `rumblePending`, `setSource` | | openma | what the port reports, the feedback block's speeds, the motors of the controller in the port (what OpenMA sends to SDL) |
| `input::ChannelTable::setChannel` | `0x0001cd50 Input::SetButtonValue` | verified | clamp to [-1, 1] (NaN passes); from zero, the press stamp when non-zero; from non-zero, the release stamp when zero; -0 is zero |
| `input::ChannelTable::advanceStamp` | `0x0001cf20 Input::Update` (step 1) | verified | `ftol(frameClock * 1000.0)` (double constant), low 32 bits, `prev + 1` when not above `prev` (unsigned): past 2^32 ms the stamp creeps by 1 per frame |
| `input::ChannelTable::finishUpdate` | `0x0001cf20 Input::Update` (steps 4-6) | verified | device 0 = devices 1 + 2 + 3 + 4 summed in that order at 53 bits, stored as float, clamped by SetButtonValue; the live table copied to the snapshot; then the stick directions |
| `input::ChannelTable::updateStickDirections` | `0x0001cac0 Input::UpdateStickDirections` | verified | previous copy; device 0 cleared; devices 4, 3, 2, 1, Y then X, `> 0.5` gives 1, `< -0.5` gives -1 (NaN 0); a non-zero result also overwrites device 0, so the lowest-numbered deflected port wins per axis |
| `input::ChannelTable::get` | `0x0001c440 Input::GetButtonState`, `0x0001c460 InputBinding::Bind` | verified | the snapshot entry; the table never moves. OpenMA returns null out of range (the original does not check) |
| `input::ChannelTable::wasPressed` | `0x0001ca90 Input::WasPressed` | verified | `pressStamp > prevStamp` |
| `input::ChannelTable::wasReleased` | `0x00083180 Input::WasReleased` | verified | `releaseStamp > prevStamp` |
| `input::ChannelTable::anyButtonPressed` | `0x0001c480 Input::AnyPressedA` | verified | channels 4-15 (Start, Back, stick clicks, analog buttons) |
| `input::ChannelTable::anyButtonReleased` | `0x0001c4c0 Input::AnyPressedB` | verified | the same with release stamps |
| `input::ChannelTable::stateDuration` | `0x000b8b10 Input::GetChannelStateDuration` | verified | `(value != 0 ? now : release) - press` as int32, +2^32 (float) when negative, times 0.001f; returned unrounded (double) |
| `input::ChannelTable::menuUpPressed` | `0x0001cb90 Input::MenuUpPressed` | verified | D-pad up's press edge, or the digitised y from <= 0 to > 0 |
| `input::ChannelTable::menuUpHeld` | `0x0001cbd0 Input::MenuUpHeld` | verified | D-pad up != 0 (NaN counts), or y > 0 |
| `input::ChannelTable::menuDownPressed` | `0x0001cc00 Input::MenuDownPressed` | verified | D-pad down's edge, or y from >= 0 to < 0 |
| `input::ChannelTable::menuDownHeld` | `0x0001cc40 Input::MenuDownHeld` | verified | |
| `input::ChannelTable::menuLeftPressed` | `0x0001cc70 Input::MenuLeftPressed` | verified | D-pad left's edge, or x from >= 0 to < 0 |
| `input::ChannelTable::menuLeftHeld` | `0x0001ccb0 Input::MenuLeftHeld` | verified | |
| `input::ChannelTable::menuRightPressed` | `0x0001cce0 Input::MenuRightPressed` | verified | D-pad right's edge, or x from <= 0 to > 0 |
| `input::ChannelTable::menuRightHeld` | `0x0001cd20 Input::MenuRightHeld` | verified | |
| `input::MenuRepeat::step` | `0x000865a0 MAGoGui::HandleNavigation` (per direction) | verified | fires on the press, or on the first frame that finds `held >= 0.25` (ordered compare), even after letting go, and resets; otherwise adds the float frame time while held. Letting go keeps the time |
| `input::ChannelTable::live`, `value`, `stamp`, `previousStamp`, `stickDirection`, `previousStickDirection`, `reset` | | openma | accessors for the ported game and the recorder |
| `input::Rumble::start` | `0x0001c7e0 Rumble::Start` | verified | first slot with duration 0, else -1; strength clamped to at most 1, and stored only when > 0 (the free slot's index is returned anyway); motor 0 left, 1 right, else both; duration clamped to 5000; start = game ms |
| `input::Rumble::modify` | `0x0001c720 Rumble::Modify` | verified | sustained slots only; strength clamped to [0, 1]; **motor 1 writes the right motor only** (the input map's "right and left" was wrong), 0 the left, others both; duration clamped to 5000, and 0 zeroes both strengths |
| `input::Rumble::stopPort` | `0x0001c8d0 Rumble::StopPort` | verified | frees the port's slots, (0, 0) to the port for each |
| `input::Rumble::stopAll` | `0x0001c6c0 Rumble::StopAll` | verified | (0, 0) to ports 0-3, then every slot freed |
| `input::Rumble::clearEffects` | `0x0001c680 Rumble::ClearEffects` | verified | every slot freed, nothing sent. Both also clear two dwords (`0x356630`, `0x356634`) nothing reads |
| `input::Rumble::update` | `0x0001c920 Rumble::Update` | verified | paused: (0, 0) to all four ports on the first paused frame only (latch). Otherwise one running maximum of left and right over all slots in index order (not per port), sent to each slot's port; an expired timed slot is freed, sends (0, 0) and resets the maximum; a sustained slot with duration 0 is freed after its send |
| `input::InputRecorder::now` | `0x0001c5f0 FrameClock::Now` | verified | live: the real clock, cached; playing back: the cached clock, read from the stream only while it is 0.0 (the first frame) |
| `input::InputRecorder::decide`, `setFiles` | `0x0001c560 FrameClock::OpenRecordFile`, `0x0001c5f0 FrameClock::Now` (first call) | deviation | the original finds `/Si<file>` (playback, "rb") and then `/So<file>` (record, "wb") on its command line and puts the path on `D:\`; OpenMA takes host paths from `OPENMA_DEBUG_INPUT_PLAYBACK` and `OPENMA_DEBUG_INPUT_RECORD`, in the same order, with the same modes 1-3, still decided at the first `FrameClock::Now`. OpenMA reads a playback file whole, when the files are set (so that `playbackActive` knows of the playback before the first `FrameClock::Now`), and refuses one over 1 GiB (the original streams it with fread) |
| `input::InputRecorder::isPlayback` | `0x0001c5e0 FrameClock::IsPlayback` | verified | |
| `input::InputRecorder::recordOrPlayback` | `0x0001cdf0 Input::ReadPlaybackRecords` | deviation | record: the cached clock's low dword raised to at least 20 (unsigned), the 8 bytes written, then `{int32 channel, float value}` for each of device 1's live channels that differs from the snapshot (float compare). Playback: 8-byte entries read over the cached clock while the low dword is below 20, each applied with SetButtonValue to device 1. Deviation: at the end of the stream OpenMA stops; the original tests feof only after the loop, so when the last frame changed a channel the failed read leaves that record in place and the loop never ends (a hang). A truncated last entry is ignored (the C runtime would have copied the partial bytes) |
| `input::InputRecorder::recordOrPlayback` (the OpenMA extension), `readEntry`, `extended` | `0x0001cdf0 Input::ReadPlaybackRecords` | deviation | OpenMA's direct mouse aim (docs/controls.md) is recorded beside port 0's channels: from the first frame whose aim is not empty the writer puts the 8-byte tag "OpenMA01" (`kExtensionTag`, low dword 0x6e65704f, so the original's reader would take it for a clock) before that frame's clock, raises every clock from there on to a low dword of at least 32 (not 20), and after the frame's channel records writes `{int32 id, float value}` records 20 (yaw, degrees), 21 (pitch, degrees) and 22 (the flags as a float), each when non-zero. The reader passes over the tag wherever it finds it and from then on takes a dword below 32 for a record: 0-19 channels as before, 20-22 the frame's aim, 23-31 skipped. A recording without mouse aim stays the original's format byte for byte, and the original's recordings read as before (a clock whose low dword is 20-31 is a clock until the tag) |
| `input::InputRecorder::inspect`, `startPlayback`, `startRecording`, `stop`, `flush` | | openma | in-memory recordings for tests and tools; a parser that reports malformed streams (it finds the extension's tag and counts its records) |
| `input::InputRecorder::playbackActive` | | openma | a recording plays back, or will at the first `FrameClock::Now`: what `Pads` isolates the live devices by (below) |
| `input::InputLayer::update` | `0x0001cf20 Input::Update` | verified | stamp from the cached clock; the pads unless playing back with `allowRecord`; with `allowRecord` the recorder; device 0, snapshot, directions. OpenMA: where the pads are polled the mouse's aim and pointer are latched from their sources (`setAimSource`, `setPointerSource`) and taken from them (the aim and the pointer's presses, releases and wheel cleared), so the game frames that run between two samples turn a motion and see a click once; playing back, port 0's aim is the recording's and there is no pointer; the recorder records or plays back port 0's aim |
| `input::InputLayer::frameClock` | `0x0001c5f0 FrameClock::Now` | verified | see `InputRecorder::now` |
| `input::InputLayer::isDeviceConnected` | `0x0001c500 Input::IsDeviceConnected` | verified | 0: any port open; 1-4: that port; else false (unsigned) |
| `input::InputLayer::deviceChanges` | `0x0001c400 Input::GetDeviceChanges` | verified | the last poll's masks, either pointer may be null; true when either is non-zero |

The recording format, for tools: a sequence of little-endian 8-byte
entries. An entry whose first dword is 20 or more is a frame's clock (a
double, seconds, its low dword raised to at least 20); one below 20 is a
channel record `{int32 channel (0-19), float value}` for device 1 (port 0)
in the frame whose clock precedes it. The first entry is a clock. OpenMA's
extension (direct mouse aim, above): the entry `4f 70 65 6e 4d 41 30 31`
("OpenMA01") switches the limit to 32 for the rest of the stream; a first
dword of 20-31 is then an OpenMA record `{int32 id, float value}` of the
frame whose clock precedes it (20 the aim's yaw, 21 its pitch, in degrees;
22 its flags as a float: 1 the pitch is the stick's, 2 the game's aim
slow-down applies) and a clock's low dword is at least 32.
`tools/framerate/mkplay.py --mouse` writes one.

The original ran one recorded frame per presented picture; OpenMA's game
screen does the same while a recording plays back (its GameClock in
lockstep, B01, G01), and the game's GetTickCount reads the recording's clock
then (`game::World::tickCount`, G02), as does Bink's clock, which paces the
movies (`engine::BinkMovie::setClockOverride`, E06), so a playback plays the
same game, and shows the same movie frames, at every run and on either
backend.

The recording replaces device 1's channels only in `Input::Update(1)` once
the mode is 3, and stores only the channels that change. The game also polls
the pads outside it: `App::Init`'s `Input::Update(1)` (`0x00012ba0`) runs
before the first `FrameClock::Now` (whose only callers are `Timer::Step`
`0x0001f1b0` and `Timer::Tick` `0x0001f280`, none reached from `App::Init`),
`App::TryDirectMissionLaunch` (`0x000143d0`) calls `Input::Update(0)` twice,
and `LoadLog::ShowEntityInitErrors` (`0x000ddca0`) once. On the console those
polls read a controller nobody held. OpenMA's devices are live, so a key held
then (or typed into another window and delivered to the newest game window)
latched a channel the recording never wrote again, and the run diverged
(Mission02's mech walking from game frame 65). From the start of the run
until the recording ends (`InputRecorder::playbackActive`), `Pads::sample`
therefore reports an untouched controller in port 0 and nothing in ports 1-3,
whatever the keyboard, the mouse and the gamepads do, the focus and
`[Controls]` (the keyboard on no port included). The game's polls and
`Input::IsDeviceConnected` then see what the console saw, and the gamepads
feed no port and get no rumble. The game's own calls are unchanged. A
recording made while a control was already held before its first frame
still plays back without that control: the original writes only the
channels that differ from the snapshot the earlier polls left.

## Missing

| MA | What | Needs |
| --- | --- | --- |
| `0x00192a60`-`0x00193e00` `ControlMap::*`, `0x00192c00 InputAction::Combine` and its four modes | the 31 logical actions, the stick (2) and button (6, 3 reachable) schemes, evaluation | the game module; reads the channel table through `ChannelTable::get` pointers |
| `0x00183d50`, `0x00183d70 InputEvent::Update`, `0x000d2350 InputEvent::WasPressed` | the per-action event (held and released seconds, delta lagging a frame) | the game module |
| `0x00142300`-`0x00142a30` `MAInput::*` | the "Gamepad (user control)" entity: device, camera-only pads, posting the actions | the game module (Moe entities) |
| `0x000d2600 MAPlayer::OnInputMsg`, `0x00197720` family `PlayerController::*`, `0x00184970 MechController::ReadSticks`, `0x00184b60 MechController::UpdateMovement`, `0x00184420 VehicleController::OnLookPitch` | the consumers: weapon select and fire, jump jets, the stick response curve and smoothing, camera-relative movement, look pitch | the game module |
| `0x00104d70 MechArmor::DamageRumble`, `0x001052f0 MechArmor::ApplyDamage`, `0x000f44e0 MAMech::UpdateFootfallSounds`, `0x000f3490 MAMech::UpdateJumpJets`, `0x0010a490`/`0x0010a5e0`/`0x00109240`/`0x00109b60` `MAWeapon::*ChargeRumble`, `0x000cd6b0 Game::SpawnPlayerVehicle`, `0x00104d20`/`0x000f0a10` `*::IsVibrationEnabled` | what starts and stops rumble | the game module; calls `Rumble` |
| `0x000148f0 GameSession::Frame`, `0x00014570 App::FrontEnd`, `0x00012fe0 App::EndOfGameLoop` and the other callers of `Input::Update` and `Rumble::Update` | the frame order (Input::Update after the timer, Rumble::Update after the simulation with the paused-or-dead flag) | the game module; calls `InputLayer::update` and `Rumble::update` |
| `0x000865a0 MAGoGui::HandleNavigation` (the rest), `0x00086220 MAGoGuiDispatch::ResetInputRepeat`, `0x00085d20 MAFrontEnd::RunModalMessageBox`, `0x000a8d60 MAComponentSlider::HandleInput`, `0x0009ee50 MAMenuOnlineStaging::HandlePerPadInput`, `0x000c3b70`/`0x000c3ab0` `Controllers::*`, `0x000868d0 MAGoGuiDispatch::HandleControllerRemoved`, `0x000a2b10 MAGenericLoadingScreen::Update` | the menus' reads of the channel table, controller removal, the idle timeout | the front end (game module); `MenuRepeat` holds HandleNavigation's repeat rule |
| `0x00012f60 App::UpdateDebugCameraToggle`, `0x00012190 App::DrawVersionOverlay`, `0x00012220 App::DrawFpsOverlay`, `0x000143d0 App::TryDirectMissionLaunch` | app-level button reads (debug overlays, LT+RT cancelling a direct mission launch) | the game module |
| `0x000a32b0 MAMenuControllerConfig::Apply`, `0x000a3730`/`0x000a3780` `MAMenuControllerOptions::*`, `0x00088db0`/`0x00088e10`/`0x00089ac0` profile defaults, `0x000e5100 GameOptions::LoadGameOptIni` | the game's own controller options (schemes, invert, vibration) in the player profile | the game module (save lens) |
| `0x000e2ae0 MACameraThird::DebugCameraInput`, `0x00137a70 DebugDriveController::Update` | development controls | optional, behind a debug option |
| `0x001ce870 Voice::ScanDevices`, `0x001ce8d0 Voice::PollDeviceChanges` | the voice communicator through the same XAPI device calls | the net or audio module |

Not needed: `0x0001c71c` and `0x0001cdee` in the function index are
alignment padding before `Rumble::Modify` and `Input::ReadPlaybackRecords`
(seed artifacts, not functions).

## OpenMA-only (class O)

None of these has a counterpart in the original, which reads Xbox
controllers only. They sit below the ported pad driver and change nothing
it does: a virtual port reports an `XINPUT_GAMEPAD` exactly as XInput would,
and the driver's dead zone, threshold and channels apply unchanged.

| OpenMA | What |
| --- | --- |
| `input::XInputGamepad`, `XInputPort`, `PortStates` (`XInputState.h`) | the XDK's `XINPUT_GAMEPAD` and a port's connected flag: XInput's replacement |
| `input::keyboardMouseReport`, `sampleKeyboardMouse`, `MouseStick`, `stickRawFor` | the keyboard and mouse as a controller; the mouse as the right stick (docs/controls.md). `Pads::sample` (frame rate, docs/framerate.md 3.3): the reports a game frame reads cover every drawn frame since the game frame before: the mouse's speed is its motion over that whole time, and a button held at any sample stays pressed until a game frame has read it (not across OpenMA's pause, `InputFocus::gameRuns`) |
| `input::gamepadReport`, `mergeReport`, `assignPadPorts`, `padKey` | SDL gamepads as Xbox controllers, several devices on a port, which pad feeds which port |
| `input::ControlSettings`, `Source`, `Rebinder`, `defaultKeyBindings`, `defaultPadBindings` | the `[Controls]` settings and the rebinding rules (from OpenMM2's controls page) |
| `input::Pads` | the four ports per frame, rumble forwarded to the SDL pads (`planRumble`); while a recording plays back, an untouched controller in port 0 and no device or rumble at all. The mouse aims and presses controls only while the game has captured it (`PointerLock`), less the buttons the lock keeps from the game; its direct aim is the motion since the last game frame (`aims()`); while a menu has the screen (`PointerLock::menu`, any screen but the HUD) the keyboard's Start is B, latched while its keys are held (docs/controls.md) |
| `input::PointerLock`, `PointerState` (`PointerLock.h`) | when the game captures the mouse (SDL's relative mode, applied by `app::GameScreen`), the click that brings it back kept from the game; the menus' pointer |
| `input::AimDelta`, `aimDeltaFor`, `InputLayer::aim` (`MouseAim.h`) | direct mouse aim's angles per port and game frame (the game's side: `game::DirectAim`, docs/parity/G03-player.md) |
| `input::drawControlsPage` | the settings page's Controls tab |

Checks that it does not change game behaviour: with only an Xbox-like
gamepad on port 1 the reports equal the pad's own (`gamepadReport` passes
the sticks and triggers through, digital face buttons give 255 as the
Xbox's pressure buttons do fully pressed); the keyboard's full presses give
255 and 32767, the values a fully pressed Xbox control reports, but for
two keys on a diagonal of the left stick, which deflect each axis by
1/sqrt(2) (a full deflection in all, as a stick's round gate allows); the
mouse as the right stick feeds only the right stick and only through the
original's channel rules, and direct mouse aim leaves the channels alone
(its angles go beside them, and without mouse motion the game's values are
the original's: tests/game/player/test_mouse_aim.cpp).

## Manifest

| File | Lines | Class | Area |
| --- | --- | --- | --- |
| `src/input/XInputState.h` | 55 | O | input (XInput replacement) |
| `src/input/XboxPad.h` | 112 | M | input |
| `src/input/XboxPad.cpp` | 186 | M | input |
| `src/input/Channels.h` | 149 | P | input |
| `src/input/Channels.cpp` | 220 | P | input |
| `src/input/Rumble.h` | 79 | P | input |
| `src/input/Rumble.cpp` | 164 | P | input |
| `src/input/Recorder.h` | 145 | M | input |
| `src/input/Recorder.cpp` | 292 | M | input |
| `src/input/InputLayer.h` | 83 | P | input |
| `src/input/InputLayer.cpp` | 56 | P | input |
| `src/input/Bindings.h` | 244 | O | input |
| `src/input/Bindings.cpp` | 524 | O | input |
| `src/input/VirtualPad.h` | 95 | O | input |
| `src/input/VirtualPad.cpp` | 203 | O | input |
| `src/input/Pads.h` | 173 | O | input |
| `src/input/Pads.cpp` | 245 | O | input |
| `src/input/MouseAim.h` | 60 | O | input (direct mouse aim) |
| `src/input/MouseAim.cpp` | 41 | O | input (direct mouse aim) |
| `src/input/PointerLock.h` | 100 | O | input (pointer lock) |
| `src/input/PointerLock.cpp` | 36 | O | input (pointer lock) |
| `src/input/ControlsPage.h` | 68 | O | input |
| `src/input/ControlsPage.cpp` | 636 | O | input |
| `src/input/CMakeLists.txt` | 18 | O | input |
| `tests/input/test_parity_input.cpp` | 501 | O | input (parity tests) |
| `tests/input/test_parity_recorder.cpp` | 280 | O | input (parity tests) |
| `tests/input/test_playback_input.cpp` | 361 | O | input (a playback isolated from the live devices) |
| `tests/input/test_pads_frame_rate.cpp` | 131 | O | input (the ports over several drawn frames per game frame) |
| `tests/input/test_parity_retail.cpp` | 163 | O | input (parity tests, retail data) |
| `tests/input/test_virtual_pad.cpp` | 368 | O | input |
| `tests/input/test_bindings.cpp` | 247 | O | input |
| `tests/input/test_controls_page.cpp` | 159 | O | input |
| `tests/input/test_robustness.cpp` | 216 | O | input (malformed and extreme inputs) |
| `tests/input/test_mouse_keyboard.cpp` | 539 | O | input (pointer lock, direct aim and its recording, Escape in the menus, the menus' pointer, [Controls]) |

Summary: 40 rows verified, 0 fixed, 3 deviation, 1 inferred, 0 open, 4
openma; 11 Missing rows (the layers above the channel table).
