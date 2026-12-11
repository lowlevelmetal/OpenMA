# Parity record: G03 (the player and its controls: MAPlayer, MAInput, the control map, the player controllers, GameOptions, MechAssaultSettings)

## Scope

Unit G03 of the port plan: how a pad's input becomes a vehicle's actions,
and the player entity that ties them together (local/re/maps/input.md 3-5
and 8, vtables.md 7.9, gameobj.md 7, files.md 8.4).

* `MAInput` ("Gamepad (user control)", MoeClassInfo 0x0034cdbc, 0x8f4
  bytes, vtables 0x307a00 / 0x3079f4 at +0x20 / 0x3079ec at +0x24) reads one
  pad through its `ControlMap` (31 `InputAction`s, each combining channel
  values into an `InputEvent`) and each frame posts one `MAInputMsg` (type
  0x67) per active action, then the end-of-frame marker (id 31), to its
  parent `MAPlayer`. The queue delivers them after the render: input acts a
  frame late, as in the original.
* `MAPlayer` (0x0034bd34, 0x1e0 bytes, vtables 0x2fa4c0 / 0x2fa4b4 /
  0x2fa4ac) hands the events to the controller its vehicle needs, creates
  the HUD (unit G14), keeps the camera, the statistics (`PlayerStats`,
  vtable 0x2fa3e8), the lives and respawn data, the powerup timer and the
  voice warnings ("Betty"), and belongs to the player list (0x387cf4).
* The controllers (vtables 0x311e80, 0x311ee8, 0x311090, 0x311180,
  0x311290, 0x311488, 0x311ff0, 0x311398) store the events and, at the end
  of the frame, run one handler per dirty action through their slots:
  weapons, look pitch, steering, and the mech's camera-relative movement
  (`MechController::UpdateMovement`).
* `GameOptions` (the 0x134-byte singleton 0x387d68 that about 130
  functions read) and `MechAssaultSettings` (0x0034d674, 0x7c bytes, vtables
  0x30e520 / 0x30e514 / 0x30e50c).
* The debug drive (0x137a70), MAElemental's input handler, ported as a
  free function for unit G10.

Address ranges (units.json): 0xd2350-0xd4487 (MAPlayer, the player list,
Betty), 0xe5100-0xe587c (GameOptions, AddStat), 0x102f50-0x103064
(PlayerStats), 0x137a70, 0x1422b0-0x142b03 (MAInput), 0x16f460-0x16fc0f
(MechAssaultSettings), 0x183d50-0x18509e and 0x1974c0-0x197b6e (InputEvent,
the controllers), 0x192870-0x193e91 (MAInputMsg, ControlMap), the three
class registrations 0x235300, 0x235b50, 0x236230 and the action names'
static initialiser 0x236670.

| File | Lines | Class | Covers |
| --- | --- | --- | --- |
| `src/game/player/InputEvent.h/.cpp` | 42 / 48 | P | InputEvent |
| `src/game/player/ControlMap.h/.cpp` | 202 / 336 | P | InputAction, ControlMap, the action names |
| `src/game/player/MAInputMsg.h/.cpp` | 46 / 22 | P | MAInputMsg |
| `src/game/player/MAInput.h/.cpp` | 104 / 168 | P | MAInput |
| `src/game/player/PlayerController.h/.cpp` | 257 / 279 | P | the abstract base, PlayerController, NullController |
| `src/game/player/CorporalController.h/.cpp` | 174 / 293 | P | CorporalController, FlyerController, MoverController, the stick curve |
| `src/game/player/MechController.h/.cpp` | 92 / 241 | P | MechControllerBase, MechController |
| `src/game/player/MAPlayer.h/.cpp` | 368 / 687 | P | MAPlayer, the player list |
| `src/game/player/MAPlayerBetty.cpp` | 173 | P | the voice warnings |
| `src/game/player/PlayerStats.h/.cpp` | 40 / 66 | P | the statistics |
| `src/game/player/GameOptions.h/.cpp` | 184 / 174 | P | GameOptions |
| `src/game/player/MechAssaultSettings.h/.cpp` | 73 / 74 | P | MechAssaultSettings |
| `src/game/player/DebugDrive.h/.cpp` | 23 / 73 | P | the debug drive |
| `src/game/player/MouseAim.h/.cpp` | 91 / 128 | O | OpenMA's direct mouse aim (game side) and the pointer-lock query |
| `src/game/player/PlayerAccess.h` | 90 | P | MAPlayer's members for code that holds a player as a MoeEntity |
| `src/game/player/RegisterG03.cpp`, `G03.regunit` | 24 / 1 | P | the factories, the static initialiser |
| `tests/game/player/PlayerTestSupport.h` | 68 | O | the tests' fixture |
| `tests/game/player/test_player_input.cpp` | 358 | O | events, actions, bindings, MAInput (no data) |
| `tests/game/player/test_player_controllers.cpp` | 294 | O | the controllers and the input pipeline (no data) |
| `tests/game/player/test_player.cpp` | 303 | O | MAPlayer, the list, Betty, statistics, GameOptions, settings (no data) |
| `tests/game/player/test_retail_player.cpp` | 142 | O | Mission01's players and pads, the global settings |
| `tests/game/player/test_mouse_aim.cpp` | 242 | O | OpenMA's direct mouse aim through the controllers (no data) |
| `tests/game/player/test_retail_mouse_aim.cpp` | 349 | O | direct mouse aim turning Mission01's 'Mech and view, alike at two display rates (retail, a hidden window) |

Class layout: members in the original's offset order with the offsets in
comments (PLAN.md 4.5). The controllers' events and dirty bytes are arrays;
the HUD (G14) and the target list (G43) are opaque pointers until their
units land; the voice-warning queue (an STLport deque of 8-byte requests)
is a `std::deque`; the player list a `std::vector`. A binding is a pointer
to the value of the input layer's snapshot entry (the input module's
`ChannelTable::get`, MA 0x0001c460), as the original's `InputBinding` is.

The plan's class names VehicleController, HoverController and
WalkerController are changed to CorporalController, FlyerController and
MoverController: their slot 5 names the behaviour ("Default Corporal
Behavior", "Default Flyer Behavior", "Default Mover Behavior") and their
Bind accepts an MACorporal, an MAFlyer (0x388b84) and an MAMover (0x388b2c).
The abstract base 0x311e80 is `PlayerControllerInterface`.

Numerics: every function that loads, stores or compares a float was read in
assembly (REA `procedure_assembly`, or the bytes for the short ones):
0x00183d70, 0x00184420, 0x00184970, 0x00184b60, 0x00137a70, 0x000d3340,
0x000d3dc0, 0x000d3e70, 0x000d3ce0, 0x000d2f90, 0x000d2fe0, and the
argument passing of 0x000d2600, 0x000d2940, 0x000d3140, 0x000d3580,
0x000d3660, 0x000d3720, 0x000d28c0, 0x000d2bc0, 0x000d2c20, 0x000d2ef0,
0x000e5260, 0x000e52d0, 0x000e54a0, 0x000e5800, 0x000e5850, 0x00184060,
0x00184150, 0x00184170, 0x00184270, 0x00236670. The ports keep x87
intermediates in `X87` and round where the original stores a float;
comparisons keep the original's polarity (the `TEST AH, 0x41 / 0x05 / 0x44`
idioms), noted per function. The two `_ftol2` callers (0x000d3ce0,
0x00137a70) use core's `ftol32`. Constants are the original's: the curve
1.0/1.0/0.5 and the rates 4.0 (pitch) and 3.5 (twist) (0x34da40-0x34da5c,
data words nothing writes), 3.0 and 20.0 (0x34da64/60), 57.295776f
(0x2f6cc0), 720.0 (0x2fd040), Betty's 0.35, 0.05, 3.15, 1/15, 2.4, 1.1 and
85.0 (0x2fa528-0x2fa540), the debug drive's 0.1 (double), 100, 15 and 30.
The debug bytes 0x389410/0x389411 that skip the curve are zero in retail and
nothing sets them.

## Functions

### InputEvent, InputAction and ControlMap

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `InputEvent` (members) | `0x00183d50 InputEvent::InputEvent` | verified | id -1, the rest 0 |
| `InputEvent::update` | `0x00183d70 InputEvent::Update` | verified | x87: the stamp difference FILD (signed), + 2^32 as a float when negative, times 0.001f (float); delta = old value - old previous (FSUB, rounded at the store); the zero tests keep FCOMP's NaN polarity |
| `InputEvent::wasPressed` | `0x000d2350 InputEvent::WasPressed` | verified |  |
| `InputAction` (members) | `0x00192f90 InputAction::InputAction`, `0x00192ff0 InputAction::~InputAction` | verified | three empty lists, flags 0, the event |
| `InputAction::combineSum` | `0x00192a90 InputAction::CombineSum` | verified | x87 sum from 0 |
| `InputAction::combineMaxAbs` | `0x00192ac0 InputAction::CombineMaxAbs` | verified | Math::Abs of each value compared as a float with \|best\|; equal magnitudes keep the first |
| `InputAction::combineMinAbs` | `0x00192b30 InputAction::CombineMinAbs` | verified | the 2.0 sentinel; 0 for none or when it stayed |
| `InputAction::combineFirstNonZero` | `0x00192bc0 InputAction::CombineFirstNonZero` | verified |  |
| `InputAction::combine` | `0x00192c00 InputAction::Combine` | verified | modes 1, 2, 4, 8; any other gives 0 |
| `ControlMap::ControlMap`, `~ControlMap` | `0x00193180 ControlMap::ControlMap`, `0x00193060 ControlMap::~ControlMap` | deviation | the device (+0x00), which the original leaves uninitialised, starts at 0 |
| `ControlMap::init` | `0x00193e00 ControlMap::Init` | verified |  |
| `ControlMap::setup` | `0x00193db0 ControlMap::Setup` | verified | the layouts of profile 1 or 2 (0x386380/84, 0x384b10/14) through `Profile_stickScheme`/`Profile_buttonScheme` (unit G33's profile blocks, pending: a new profile's 0 and 0) |
| `ControlMap::clearBindings` | `0x00193080 ControlMap::ClearBindings` | verified | flags 0x111, id = index, Update(1,0) then three Update(0,0) |
| `ControlMap::bindWhiteBlack` | `0x001931b0 ControlMap::BindWhiteBlack` | verified | 29 White, 30 Black, \|= 0xa000 |
| `ControlMap::bindThumbsticks` | `0x00193270 ControlMap::BindThumbsticks` | verified | `scheme == 0 \|\| scheme != 1` is the default; 1 swaps the sticks |
| `ControlMap::bindButtons` | `0x00193510 ControlMap::BindButtons` | verified | the six layouts of input.md 3.3 (the jump table 0x193d94; other values use 0); RT before A for action 20; the same eight actions get 0xa000 in every layout |
| `ControlMap::bind` | `0x00193140 InputChannelVector::PushBack` | verified | InputChannelVector::PushBack; its reallocation 0x00192df0 (STLport insert) is std::vector's |
| `bindInputChannel` | - | openma | InputBinding::Bind 0x0001c460 (the input module's) on the World's input layer; without one, or out of range, a value that stays 0 |
| `ControlMap::modifiersSatisfied` | `0x00192c80 ControlMap::ModifiersSatisfied` | verified |  |
| `ControlMap::evaluateAction` | `0x00192d00 ControlMap::EvaluateAction` | verified | the game time in ms (0x364608); then the 0x1000/0x2000 suppression |
| `ControlMap::evaluateAll` | `0x00192da0 ControlMap::EvaluateAll` | verified | the shift after action 1 |
| `ControlMap::getActionEvent` | `0x00192a60 ControlMap::GetActionEvent` | verified |  |
| `inputActionName`, `constructInputActionNames` | `0x00236670 StaticInit_InputActionNames` | verified | static-initialiser slot 300: the 31 strings at 0x3894f8 (checked from the ECX values the constructor calls take); no reader in the executable |

### MAInputMsg

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAInputMsg::MAInputMsg` | `0x00192870 MAInputMsg::MAInputMsg` | verified | (receiver, sender) swapped into MoeMsg's; type 0x67, device 0 |
| `~MAInputMsg` | `0x001928e0 MAInputMsg::~MAInputMsg`, `0x00192940 MAInputMsg::ScalarDeletingDtor` | verified |  |
| `MAInputMsg::post` | `0x00192960 MAInputMsg::Post` | deviation | a copy on the queue; the C++ allocator instead of the "Moe\MoeMsg" pool (as E15's messages) |
| (inherited `isValid`) | - | verified | slot 1 is MAMsg::IsValid 0x00195180 (unit G28's), MoeMsg::IsValid's answer |

### MAInput

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAInput::MAInput` | `0x001424f0 MAInput::MAInput` | verified | device 0, camera-only 0, connected 1, both bindings channel 0 of device 0, flag 0x8 |
| `MAInput::create` | `0x00142800 MAInput::Create` | deviation | the C++ allocator instead of the "Moe\MoeEntity" heap |
| `~MAInput` | `0x00142590 MAInput::~MAInput`, `0x001428b0 MAInput::ScalarDeletingDtor` | verified |  |
| `MAInput::classInfo` | `0x001422b0 MAInput::GetClassInfo` | verified |  |
| `MAInput::isValidParent` | `0x001422c0 FUN_001422c0` | verified | the true is the ICF 0x00070d30 with one argument |
| `MAInput::typeName` | `0x001423a0 FUN_001423a0` | verified |  |
| `MAInput::isConnected` | `0x00142360 MAInput::IsConnected` | verified | Input::IsDeviceConnected through the World's input layer; none: not connected |
| `MAInput::sendActions` | `0x001423b0 MAInput::SendActions` | verified | the end marker is the last event fetched (action 30's, active or not) renumbered 31 |
| `MAInput::copyFrom` | `0x001424b0 MAInput::CopyFrom` | deviation | the device copied only from an MAInput (the original's IsKindOf answer is ignored) |
| `MAInput::activate` | `0x00142600 MAInput::Activate` | verified |  |
| `MAInput::update` | `0x00142740 MAInput::Tick` | verified | Tick |
| `MAInput::saveProperties` | `0x001428d0 MAInput::SaveProperties` | verified | CameraController only (MAEntity's keys are not written) |
| `MAInput::validate` | `0x001429a0 MAInput::Validate` | verified |  |
| `MAInput::loadProperties` | `0x00142a30 MAInput::LoadProperties` | verified | CameraController with 0 (not the current value) by default |

### The player controllers

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `PlayerControllerInterface` | `0x001974c0 FUN_001974c0` | verified | vtable 0x00311e80: the deleting destructor, slots 1-25 `_purecall` |
| `PlayerController::PlayerController`, `~PlayerController` | `0x00197720 PlayerController::PlayerController`, `0x001974e0 PlayerController::~PlayerController`, `0x00197790 FUN_00197790` | verified |  |
| `PlayerController::setOwner` | `0x00183e50 FUN_00183e50` | verified |  |
| `PlayerController::bind` | `0x00197540 PlayerController::Bind`, `0x00184140 PlayerController::Bind` | verified | 0x00184140 (5 bytes) is CorporalController's copy of the slot; the weapon loadout is MACorporal +0xbc |
| `PlayerController::onAction` | `0x001979c0 PlayerController::OnAction` | deviation | OpenMA ignores a negative id (never sent; the original would write before the events) |
| `PlayerController::onActionInactive` | `0x00197590 PlayerController::OnActionInactive` | verified |  |
| `PlayerController::behaviourName` | `0x001975c0 FUN_001975c0` | verified |  |
| `PlayerController::onAltMode` | `0x001975d0 PlayerController::OnAltMode` | verified |  |
| `PlayerController::onHeadingReset` | `0x00197600 PlayerController::OnHeadingReset` | verified |  |
| `PlayerController::applyHeadingOffset`, `onHeadingLeft`, `onHeadingRight` | `0x00197650 FUN_00197650`, `0x001979a0 FUN_001979a0`, `0x001979b0 FUN_001979b0` | verified | -1.0f and +1.0f |
| `PlayerController::onWhite` | `0x001976b0 PlayerController::OnWhite` | verified | World +0x41 |
| `PlayerController::onBlack` | `0x001976d0 PlayerController::OnBlack` | fixed | World::netSlot18 (0x000c73a0) passes the player and the button on to the network object's slot 18; unit G02's wrapper took no arguments and was corrected |
| `PlayerController::dispatchAction` | `0x001977b0 PlayerController::DispatchAction` | verified | the slot of each id as the jump table gives it |
| (base slots) | - | verified | the shared ICF bodies 0x00212410 (null, `ret 8`), 0x00011b30, 0x001a9fa0, 0x0018d830 (0.0f), 0x000117e0, 0x00011690 written inline |
| `NullController::NullController`, `~NullController` | `0x00183e30 NullController::NullController`, `0x00183e60 FUN_00183e60`, `0x00183f70 FUN_00183f70` | verified |  |
| `NullController::bind` | `0x00183e70 FUN_00183e70` | verified |  |
| `NullController::readFreeCameraInput` | `0x00183eb0 NullController::ReadFreeCameraInput` | verified | actions 4, 8, 5, 10, 7, 11 |
| `NullController::createFreeCamera` | `0x00183f90 NullController::CreateFreeCamera` | verified |  |
| `NullController::onFrameEnd` | `0x00183fe0 NullController::Update` | verified | MACameraFree::Move (G15) |
| `NullController::getCamera` | `0x00184060 NullController::GetCamera` | verified | FindFreeCamera on the parent; OpenMA: none without a parent (the original reads through it) |
| `CorporalController::CorporalController`, `~CorporalController` | `0x001840b0 VehicleController::VehicleController`, `0x00184130 FUN_00184130`, `0x00184400 FUN_00184400` | verified | 0.9f, 0.9f, 0.4f, 0.3f (0x3f666666, 0x3ecccccd, 0x3e99999a) |
| `CorporalController::setInvertY`, `invertY` | `0x00184110 VehicleController::SetInvertY`, `0x00184120 FUN_00184120` | verified |  |
| `CorporalController::deactivate` | `0x00184150 VehicleController::Deactivate` | verified | OpenMA: the direct mouse aim waiting is dropped as well |
| `CorporalController::onCycleWeapon` | `0x00184170 VehicleController::OnCycleWeapon` | verified | MACorporal::CycleWeaponGroup (unit G04) |
| `CorporalController::onSelectEnergy`, `onSelectBallistic`, `onSelectMissile` | `0x001841b0 VehicleController::OnSelectEnergy`, `0x001841f0 VehicleController::OnSelectBallistic`, `0x00184230 VehicleController::OnSelectMissile` | verified |  |
| `CorporalController::onFireDefensive`, `onFire` | `0x00184270 VehicleController::OnFireDefensive`, `0x001842c0 VehicleController::OnFire` | verified | the HUD's slot 23 (MA 0x0005bf00, an /OPT:ICF byte getter of +4; unit G14's PlayerTargeting::fireEnabled since G14 landed) decides; the event is handed as the trigger input |
| `CorporalController::onToggleSteer` | `0x00184310 VehicleController::OnAltAction28` | verified | MACorporal slot 35 |
| `CorporalController::isTargetDead` | `0x00184350 VehicleController::IsTargetDead`, `0x00197b30 MechController::IsTargetDead` | deviation | OpenMA: a vehicle that is not an MACorporal (a stand-in) reads as dead; 0x00197b30 is MechControllerBase's copy |
| `CorporalController::behaviourName` | `0x00184370 FUN_00184370` | verified |  |
| `CorporalController::setParam0` .. `param3` | `0x00184380 FUN_00184380`, `0x00184390 FUN_00184390`, `0x001843a0 FUN_001843a0`, `0x001843b0 FUN_001843b0`, `0x001843c0 FUN_001843c0`, `0x001843d0 FUN_001843d0`, `0x001843e0 FUN_001843e0`, `0x001843f0 FUN_001843f0` | verified |  |
| `CorporalController::onLookPitch`, `applyStickCurve` | `0x00184420 VehicleController::OnLookPitch` | deviation | x87 (assembly read): the curve in x87 with the float stores; the HUD's scale (an x87 product rounded at the store); the smoothing at 4.0/s with frameDt (double) * rate, the rounded new value in the overshoot test; the TEST AH idioms' NaN polarity; a dead player's view tips by the profile's invert Y. OpenMA (docs/controls.md): after the invert the direct mouse aim's pitch is added (`DirectAim::pitch`, at most a full deflection with the stick's value; nothing for a dead player), and what reaches the camera's pitch limit is dropped. Without mouse motion the value is the original's bit for bit |
| `CorporalController::throttleToVehicle` | `0x00184700 VehicleController::OnThrottle` | verified | the vehicle's slot 45 (`MAMover::setThrottle`, unit G07, called directly; OpenMA: nothing without a vehicle) |
| `CorporalController::twistToVehicle` | `0x00184780 VehicleController::OnTwist` | verified | assembly read: the vehicle's slot 44 with the value and the released seconds (`MAMover::setTurn`, unit G07) |
| `FlyerController::FlyerController`, `~FlyerController` | `0x00184670 HoverController::HoverController`, `0x00184690 FUN_00184690`, `0x001847d0 FUN_001847d0` | verified | named HoverController in the plan |
| `FlyerController::bind` | `0x001846a0 FUN_001846a0` | verified |  |
| `FlyerController::behaviourName` | `0x001846f0 FUN_001846f0` | verified |  |
| `FlyerController::onTurn` | `0x00184740 HoverController::OnTurn` | verified | MAFlyer slot 47 (unit G10's MAFlyer::setClimb, MA 0x00112270) |
| `MoverController::MoverController`, `~MoverController` | `0x00184f60 WalkerController::WalkerController`, `0x00184f80 FUN_00184f80`, `0x00185080 FUN_00185080` | verified | named WalkerController in the plan |
| `MoverController::bind` | `0x00184f90 FUN_00184f90` | verified |  |
| `MoverController::behaviourName` | `0x00184fe0 FUN_00184fe0` | verified |  |
| `MoverController::onTurn` | `0x00184ff0 WalkerController::OnTurn` | verified | assembly read: MAMover slot 46 with the lateral value as a float (`MAMover::slot46`, unit G07, whose parameter was an untyped word; MAMech's MA 0x000ef160 forwards it) |
| `MoverController::onSpecial` | `0x00185030 Controller::OnSpecial` | verified | slot 43 (1, 0): `MAMover::setDefense(true, false)` (unit G07) |
| `MechControllerBase::MechControllerBase`, destructor | `0x00197a10 MechControllerBase::MechControllerBase`, `0x00197a30 FUN_00197a30`, `0x00197b50 FUN_00197b50` | verified |  |
| `MechControllerBase::deactivate` | `0x00197a40 MechController::Deactivate` | verified |  |
| `MechControllerBase::bind` | `0x00197a80 MechController::Bind` | verified |  |
| `MechControllerBase::onJumpJets` | `0x00197ad0 MechController::OnJumpJets` | verified | MAMech::SetJumpJets (pending) |
| `MechControllerBase::behaviourName` | `0x00197b40 FUN_00197b40` | verified |  |
| `MechController::MechController`, destructor | `0x001847f0 MechController::MechController`, `0x00184850 FUN_00184850`, `0x00184900 FUN_00184900` | verified | heading 0, turn factor 1.0f, the parameters |
| `MechController::setMechParam0` .. `mechParam3` | `0x00184880 FUN_00184880`, `0x00184890 FUN_00184890`, `0x001848a0 FUN_001848a0`, `0x001848b0 FUN_001848b0`, `0x001848c0 FUN_001848c0`, `0x001848d0 FUN_001848d0`, `0x001848e0 FUN_001848e0`, `0x001848f0 FUN_001848f0` | verified |  |
| `MechController::deactivate` | `0x00184920 FUN_00184920` | verified |  |
| (legs, through `MAMech_hasLegs`) | `0x00184860 MechController::GetLegs` | verified | GetLegs: MAMech +0x23c when +0x4b0 is set (pending fields) |
| `MechController::readSticks` | `0x00184970 MechController::ReadSticks` | verified | x87 (assembly read): as the pitch, at 3.5/s, but the overshoot test uses the unrounded new value (FST, then the subtraction from ST); throttle and lateral uncurved |
| `MechController::onFrameEnd` | `0x00184b60 MechController::UpdateMovement` | deviation | x87 (assembly read): camera-relative heading through the camera node's transform copy (0x0011d5f0), GetPosDir, SetPosDir2 and GetEuler; 57.295776f; WrapDegrees360/180 with their float arguments; the 3.0/20.0 constants; the clamp of the turn factor. The turn rate on the held heading and the torso aim's rate are the mech's +0x228 times the twist, and the stopped mech's SetBodyTurn takes the twist: input.md 5.3 said the magnitude (corrected there in the hand-off). OpenMA (docs/controls.md): the direct mouse aim's yaw joins ReadSticks' twist where it turns the aim (`DirectAim::twist`), as the share of a full deflection at that place's rate: the torso's (+0x4b4) standing or in the air, the body's turn rate (+0x228) on the move; unused (turn locked, the early returns) it is dropped. Without mouse motion the twist is ReadSticks' bit for bit |
| `debugDriveUpdate` | `0x00137a70 DebugDriveController::Update` | verified | x87 (assembly read): the 0.1/-0.1 doubles, 100/-100, 15 * frameDt capped at 30 (the cap skipped when the sum rounds up to the float, as the FST/FCOMP pair does), the clamp by MAElemental +0x1e8 (unit G10's runThreshold), the two _ftol2 calls (ftol32); the body unchecked in the original (OpenMA returns without one) |

### MAPlayer, the player list and Betty

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAPlayer::MAPlayer` | `0x000d3fe0 MAPlayer::MAPlayer` | verified | index 12, local 1, may be "it" 1, the target list (G43, pending), the queue, flag 0x8 |
| `MAPlayer::create` | `0x000d42b0 MAPlayer::Create` | deviation | the C++ allocator |
| `~MAPlayer` | `0x000d3c30 FUN_000d3c30`, `0x000d3da0 FUN_000d3da0` | verified | the queue (0x00036b30 frees its nodes), the target list, MADummyObj's |
| `MAPlayer::classInfo` | `0x000d2380 MAPlayer::GetClassInfo` | verified |  |
| `MAPlayer::isValidParent` | `0x000d23c0 FUN_000d23c0` | verified |  |
| `MAPlayer::typeName` | `0x000d2410 FUN_000d2410` | verified |  |
| (inherited `saveProperties`, `loadProperties`) | `0x000d23a0 MAPlayer::SaveProperties`, `0x000d23b0 FUN_000d23b0` | verified | copies of MADummyObj's |
| (inherited `position`, `setPosition`) | `0x000d3cb0 FUN_000d3cb0`, `0x000d3cc0 FUN_000d3cc0` | verified | MADummyObj's slots 24 and 25, written inline by unit G04 |
| `MAPlayer::copyFrom` | `0x000d2510 FUN_000d2510` | verified |  |
| `MAPlayer::validate` | `0x000d43a0 FUN_000d43a0` | verified |  |
| `MAPlayer::update` | `0x000d4360 FUN_000d4360` | verified |  |
| `MAPlayer::execute` | `0x000d3450 MAPlayer::Execute` | verified |  |
| `MAPlayer::activate` | `0x000d4150 FUN_000d4150` | deviation | the statistics replace any earlier ones (the original's second activation would leak them) |
| `MAPlayer::onRemove` | `0x000d37e0 FUN_000d37e0` | verified |  |
| `MAPlayer::handleMessage` | `0x000d3660 MAPlayer::HandleMessage` | verified | 0x69 with a HUD reads the sender (0x00071660) and keeps nothing (bytes read) |
| `MAPlayer::onInputMsg` | `0x000d2600 MAPlayer::OnInputMsg` | verified | action 22's press: CameraManager::GetPlayerSlot, GetNextPlayerCamera(index), ActivateCamera(next, slot) (the slot pushed first serves the last call); the controller gets the message's event, not the copy |
| `MAPlayer::onCameraActiveMsg` | `0x000d3140 MAPlayer::OnCameraActiveMsg` | deviation | OpenMA: an activation without a sender takes UID 0 (the original reads through null); the message goes on with MoeMsg::setReceiver (0x00071690) |
| `MAPlayer::onWeaponGroupSelected` | `0x000d2460 MAPlayer::OnWeaponGroupSelected` | verified | HUD slot 4 and +0xe4 (pending) |
| `MAPlayer::port` | `0x000d2390 MAPlayer::GetPort` | verified | +0xcc |
| `MAPlayer::setInputActive` | `0x000d2490 MAPlayer::SetInputActive` | verified |  |
| `MAPlayer::destroyController` | `0x000d24a0 FUN_000d24a0` | verified |  |
| `MAPlayer::drawHUDMarkers` | `0x000d24c0 MAPlayer::DrawHUDMarkers` | verified |  |
| `MAPlayer::destroyHUD` | `0x000d24e0 MAPlayer::DestroyCameraController` | verified | named DestroyCameraController: +0xf4 is the HUD (MAPlayerHUD 0x00185190), see the hand-off |
| `MAPlayer::setControllerInvertY` | `0x000d2540 FUN_000d2540` | verified |  |
| `MAPlayer::powerupTimerId` | `0x000d2560 FUN_000d2560` | deviation | only slot 0 exists (the index +0x1a8 is always 0); OpenMA answers 0 for others |
| `MAPlayer::setName`, `name` | `0x000d2580 FUN_000d2580`, `0x000d25d0 FUN_000d25d0` | verified | a std::u16string |
| `MAPlayer::localIndex` | `0x000d2700 MAPlayer::GetLocalIndex` | verified | the argument the original takes is ignored |
| `MAPlayer::vehicleUid`, `vehicle` | `0x000d2840 MAPlayer::GetVehicleUID`, `0x000d2880 MAPlayer::GetVehicle` | verified |  |
| `MAPlayer::findInput` | `0x000d28c0 FUN_000d28c0` | verified | returns the matched child itself, as the original (assembly read) |
| `MAPlayer::createVehicleController` | `0x000d2940 MAPlayer::CreateVehicleController` | verified | assembly read: the classes in the order MAMech (type 0x16: MoverController), MAFlyer, MAMover, MACorporal |
| `MAPlayer::bindController` | `0x000d2bc0 MAPlayer::BindController` | verified |  |
| `MAPlayer::updateHUD` | `0x000d2c20 MAPlayer::UpdateHUD` | verified | 0x34bd5c is 1 in retail |
| `MAPlayer::findFreeCamera`, `findFreeCameraOf` | `0x000d2ca0 MAPlayer::FindFreeCamera` | verified |  |
| `MAPlayer::setFrozen` | `0x000d2da0 MAPlayer::SetFrozen` | verified |  |
| `MAPlayer::startPowerupTimer` | `0x000d2f90 FUN_000d2f90` | verified | the game time stored as a float |
| `MAPlayer::powerupTimeLeft` | `0x000d2fe0 FUN_000d2fe0` | verified | x87 (bytes read): duration + start, compared with the double game time |
| `MAPlayer::hasMechType16` | `0x000d30f0 FUN_000d30f0` | verified |  |
| `MAPlayer::createHUD` | `0x000d3580 MAPlayer::CreateHUD` | verified | HUD slot 1 is Init(library, sceneMgr, camera UID, vehicle) (bytes read), then slot 22 (fire enabled); the HUD is unit G14's MAPlayerHUD since G14 landed (until then a null HUD counted as created: a deviation, now gone) |
| `MAPlayer::attachController` | `0x000d3720 MAPlayer::AttachController` | verified | assembly read: slot 34 with the player index |
| `MAPlayer::addStat` | `0x000e5850 MAPlayer::AddStat` | verified | (stat, amount): bytes read |
| `MAPlayer::playHeatCritical`, `playDamageCritical` | `0x000d3200 Betty::PlayHeatCritical`, `0x000d32a0 Betty::PlayDamageCritical` | verified | the time stored as a float; ChatterBox pending |
| `MAPlayer::healthFraction` | `0x000d3340 Betty::GetHealthFraction` | verified | x87 (assembly read): FILD/FIDIV rounded to the float; a mech's armour location 0 (current HP rounded to a float, then FDIVR; MechArmor's GetCurHP/GetMaxHP called directly, the armour pointer MAMech +0x1e4 pending G05) |
| `MAPlayer::heat` | `0x000d33f0 Betty::GetHeat` | verified |  |
| `MAPlayer::bettyUpdate` | `0x000d3ce0 Betty::Update` | fixed | x87/ftol (bytes read): ftol of the threshold below the heat. Review: a request of another kind was kept queued; the original pops the front request whatever its kind (its default case jumps to the same pop_front) |
| `MAPlayer::pushBettyRequest` | `0x000d3d70 FUN_000d3d70` | verified | push_back |
| `MAPlayer::checkDamage` | `0x000d3dc0 FUN_000d3dc0` | verified | x87 (assembly read): the unrounded health tested > 0, the float < 0.35; (h - 0.05) clamped, divided by (0.35f - 0.05f) in x87, * 3.15 + 0.35 + the last time |
| `MAPlayer::checkHeat` | `0x000d3e70 FUN_000d3e70` | verified | x87 (assembly read): (heat - 85) * 1/15 capped at 1, 1.1 + 2.4 * (1 - f) + the last time; request (0, 85.0f) |
| `MAPlayer::scheduleBettyChecks` | `0x000d41e0 FUN_000d41e0` | verified |  |
| `PlayerList::getPlayer` | `0x000d2770 PlayerList::GetPlayer` | verified |  |
| `PlayerList::playerUid` | `0x000d2740 FUN_000d2740` | verified |  |
| `PlayerList::resetLives` | `0x000d2cd0 FUN_000d2cd0` | verified |  |
| `PlayerList::setInputBlocked`, `inputBlocked` | `0x000d2d10 FUN_000d2d10` | deviation | OpenMA skips players past the twelfth (the original reads through GetPlayer's null) |
| `PlayerList::collectPlayerCB` | `0x000d2e20 PlayerList::CollectPlayerCB` | verified |  |
| `PlayerList::local` | `0x000d2e70 PlayerList::GetLocal` | verified |  |
| `PlayerList::countLocal` | `0x000d2ec0 PlayerList::CountLocal` | verified |  |
| `PlayerList::detachVehicles` | `0x000d2ef0 PlayerList::DetachVehicles` | deviation | bytes read; OpenMA skips a player without a vehicle (the original unlinks null) |
| `PlayerList::removeNetPlayer` | `0x000d3030 FUN_000d3030` | verified |  |
| `PlayerList::localInputConnected`, `setLocalInputConnected`, `localInputDevice` | `0x000d3460 FUN_000d3460`, `0x000d34a0 FUN_000d34a0`, `0x000d34e0 FUN_000d34e0` | verified |  |
| `PlayerList::remove` | `0x000d36c0 FUN_000d36c0` | verified |  |
| `PlayerList::add` | `0x000d3f60 FUN_000d3f60` | verified | the STLport insert 0x000d3920 is std::vector's |
| `PlayerStats::get` | `0x00102f70 FUN_00102f70` | verified | the derived counters 3, 4, 10, 13, 22 in the original's call order; OpenMA reads 0 out of range |
| `PlayerStats::set` | `0x00103050 FUN_00103050` | verified |  |
| `PlayerStats::reset` | `0x00102f50 FUN_00102f50` | verified |  |
| `~PlayerStats` | `0x000d25e0 FUN_000d25e0` | verified |  |

### GameOptions and MechAssaultSettings

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `GameOptions::GameOptions` | `0x000e52d0 GameOptions::GameOptions`, `0x000e5710 FUN_000e5710` | verified | assembly read: the six strings at +0x00..+0x3c, five at +0x48, the player choices at +0xa8 |
| `~GameOptions` | `0x000e53e0 FUN_000e53e0`, `0x000e57a0 FUN_000e57a0` | verified |  |
| `GameOptions::create`, `get` | `0x000e5590 GameOptions::Create`, `0x000e5620 GameOptions::Get` | verified | the singleton 0x00387d68 lives until the process ends; OpenMA's soft relaunch destroys it (`GameOptions::destroy`, G01's teardown): it cached the destroyed World's MechAssaultSettings entity (settingsEntity, 0x000e54a0) and PlayerList::ResetLives read it at the relaunched session's start. |
| `GameOptions::loadGameOptIni` | `0x000e5100 GameOptions::LoadGameOptIni` | deviation | no T: drive: the file comes from a source the app may set (none by default, as on a retail console where nothing writes it); "%d" (0x52b09c) |
| `GameOptions::levelMissionType` (was `levelRootField114`) | `0x000e5260 FUN_000e5260` | deviation | the level root's MissionType (MARoot +0x114, unit G27, read directly); OpenMA: 0 without a root or when it is no MARoot |
| `GameOptions::clearAllowedMechs` | `0x000e5290 FUN_000e5290` | verified | named GameOptions_RefreshHeader by unit G02 |
| `GameOptions::settingsEntity` | `0x000e54a0 FUN_000e54a0` | deviation | bytes read; OpenMA does not create the World when there is none (the original's World::Get would) |
| `GameOptions::setPlayerMechUid`, `playerMechUid` | `0x000e57c0 FUN_000e57c0`, `0x000e57e0 GameOptions::GetPlayerMechUID` | verified |  |
| `GameOptions::playerLoadout` | `0x000e5800 FUN_000e5800` | verified | FindByUID in the player choices' own library (+0x108) |
| `MechAssaultSettings::MechAssaultSettings` | `0x0016f570 FUN_0016f570` | verified | flags (flags & ~0xa8) \| 0x100; 3, 1, 0 |
| `MechAssaultSettings::create` | `0x0016f6e0 MechAssaultSettings::Create` | deviation | the C++ allocator |
| `~MechAssaultSettings` | `0x0016f470 FUN_0016f470`, `0x0016f5b0 MechAssaultSettings::ScalarDeletingDtor` | verified |  |
| `MechAssaultSettings::classInfo` | `0x0016f460 MechAssaultSettings::GetClassInfo` | verified |  |
| `MechAssaultSettings::copyFrom` | `0x0016f490 MechAssaultSettings::CopyFrom` | deviation | the fields copied only from another MechAssaultSettings |
| `MechAssaultSettings::typeName` | `0x0016f4d0 FUN_0016f4d0` | verified |  |
| `MechAssaultSettings::saveProperties`, `loadProperties` | `0x0016f7d0 MechAssaultSettings::SaveProperties`, `0x0016f9e0 MechAssaultSettings::LoadProperties` | verified | int32 values; the interface's default (0x00071750) after |

### Registration

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `registerG03` | `0x00235300 StaticInit_Register_MAPlayer`, `0x00235b50 StaticInit_Register_MAInput`, `0x00236230 StaticInit_Register_MechAssaultSettings` | verified | the factories; the registrations themselves are the registry's (slots 145, 211, 266) |

### Replaced and not ported

| MA | What | Verdict |
| --- | --- | --- |
| `0x00193e20 FUN_00193e20` | ShieldShader's destructor (vtable 0x00311d64, unit G23's ShieldShader::Create 0x00193ea0): moved to unit G23 | ported in G23 (`ShieldShader::~ShieldShader`, [G23](G23-subobj-modifiers-a.md)) |
| `0x00193e80 FUN_00193e80` | a ShieldShader setter (+0x2c, +0x30; called by unit G23's 0x00146100): moved to unit G23 | ported in G23 (`ShieldShader::setRipple`, [G23](G23-subobj-modifiers-a.md)) |
| `0x000d3850 FUN_000d3850` | the queue's node allocation (STLport deque): std::deque | replaced |
| `0x000d38d0 FUN_000d38d0` | the queue's pop_front: std::deque | replaced |
| `0x000d3ab0 FUN_000d3ab0` | the queue's map set-up: std::deque | replaced |
| `0x000d3b92 FUN_000d3b92` | the map set-up's unwinding: std::deque | replaced |

### OpenMA: direct mouse aim (class O)

| OpenMA | What |
| --- | --- |
| `game::DirectAim` (`MouseAim.h`) | the game side of direct mouse aim (docs/controls.md): each game frame's angles from the input layer (`input::InputLayer::aim` of the owner's port), taken once per input stamp; handed out as the stick's unit, a share of a full deflection at the place's rate (the yaw over the frame's whole milliseconds, as MA 0x00219d60 MoePhysics::Step integrates; the pitch over frameDt, as MA 0x000e2f80 MACameraThird::AddUserPitch does), within [-1, 1] with the stick's value; the rest waits at most a quarter second of the full rate; what a frame does not use is dropped. The pitch "as the stick" goes through the controller's invert (+0x39c) as OnLookPitch's value does; the slow-down flag scales by the HUD's input scale (MA 0x00185350) |
| `game::gameTakesPointer` (`MouseAim.h`) | whether the game wants the mouse captured: a session (App::phase), not paused (0x00352411), the HUD screen current and holding no pause (MA 0x00082e20), the start wait over (0x0038385c), input not blocked (0x00387cf0), a local player on the port unfrozen with its camera and controller (MA 0x000d2600's conditions) |
| `game::menuHasScreen` (`MouseAim.h`) | whether a menu has the screen, for the keyboard's Escape (B there, Start over the HUD): anything but a session (App::phase) with the HUD as the current screen |
| `MAMech::torsoMaxSpeed` (unit G05's header) | the accessor of +0x4b4 the twist's rate needs (SetBodyTurn's torso rate, MA 0x000f06d0) |

## Calls into other units

The units merged before G03 are called directly: G04 (MACorporal's weapon
groups, triggers, body, slot 34 and 35, MAEntity's hit points; MADummyObj
as MAPlayer's base), G02 (the World: its input layer, scene manager,
libraries, frame byte, "it" player and network wrapper; MAEntityLibrary for
GameOptions' player choices), E15 (the entity library, the tree, the
message queue), E16 (the body's rates, flags and setters), E07/E03 (the
scene node's transform, the vector length) and the input module (the
channel table, IsDeviceConnected). Every call into a unit not landed went
through `G03Pending.h` (emptied by the wave-4 merge and deleted) (one stub per target, `MA_PENDING` with the target's
address): G33 (the profile blocks' invert Y and layouts: a new profile's
values while pending), G15 (the camera manager, MACameraFree::Move,
MACameraThird's pitch and heading offset, the camera message's byte, the
camera's node), G43 (the target list), G30 (ChatterBox::PlayEvent,
IsEventPlaying). MAMover's slots 43-46 and MechArmor (G07) and MARoot's
MissionType (G27) are called directly since the stub sweep after wave 3;
MAMech (G05: slots 49-58, its move-input test 0x000f0b40 and fields, the
armour +0x1e4), MAFlyer and MAElemental (G10: slot 47, +0x1e8) and the HUD
(G14: its constructor, slots 0, 1, 3, 4, 6, 8, 17, 22, 23 and +0xe4) since
those units landed.

What this record calls the mech's legs (+0x23c, +0x4b0) is MAMech's torso
body (unit G05).

Changes to other units' code at this unit (hand-off):

* The pending stubs to this unit's functions were replaced in units G02
  (GameLevel, World, Game, WorldScreens) and G04 (MAEntity, MACorporal):
  GameOptions' fields and the player choices, the settings entity (a real
  MechAssaultSettings on the stack for ConsumePlayerLife), the player list,
  MAPlayer's members (through `PlayerAccess.h`), AddStat (inlined in
  0x000e7310) and OnWeaponGroupSelected. GameOptions' string setters
  (0x000e5640, 0x000e5670, 0x000e56a0, 0x000e56d0: STLport assigns the plan
  files as library code) and the allowed mechs' assignment (0x000e99c0) are
  GameOptions members now. The text setters 0x000e50e0 and 0x000e50f0
  (stores of +0x9c and +0xa0; the second an /OPT:ICF body shared with
  other classes' +0xa0 setters, both in the camera code's range, which is
  why the plan gives them to G15) are GameOptions' `setBriefingText` and
  `setTitleText` since the boot drive after wave 3: without them the loading
  screen's mission title, description and objectives read text ids 0, 1
  and 2 ("LOADING", "MECHASSAULT", "MISSION SELECT").
* G02's stubs that cited this unit's constructor for other owners' data were
  re-cited: the profile's +0x95 and the difficulty to MA 0x00089ac0
  (MACampaignManager::CreateDefaultProfile, G33), and the HUD draw that
  `Game::RenderPlayerHUDs` calls to MAPlayerHUD's slot 7 (MA 0x00186c80,
  G14): MAPlayer +0xf4 is the HUD, not the controller (+0xf0).
* `World::netSlot18` and `NetGameHook::slot18` take the player and the
  button (MA 0x000c73a0 passes its two arguments on); `MoeMsg::setReceiver`
  is the folded setter MA 0x00071690.

## Name corrections (for `_merged.tsv`)

| MA | Name in `_merged.tsv` | Name here |
| --- | --- | --- |
| 0x001840b0 | VehicleController::VehicleController | CorporalController::CorporalController |
| 0x00184670 | maybe_HoverController::HoverController | FlyerController::FlyerController |
| 0x00184f60 | maybe_WalkerController::WalkerController | MoverController::MoverController |
| 0x000d24e0 | MAPlayer::DestroyCameraController | MAPlayer::DestroyHUD |
| 0x000e5290 | FUN_000e5290 (G02: GameOptions_RefreshHeader) | GameOptions::ClearAllowedMechs |
| 0x000e54a0 | FUN_000e54a0 | GameOptions::GetSettingsEntity |
| 0x00137a70 | maybe_DebugDriveController::Update | MAElemental::DebugDrive |
| 0x000d28c0 | FUN_000d28c0 | MAPlayer::FindInput |
| 0x00197650 | FUN_00197650 | PlayerController::ApplyHeadingOffset |

input.md 5.3 says the mech's turn rate on the held heading, the torso aim's
rate and the stopped mech's body turn use the stick's magnitude: the
assembly (0x184e85, 0x184f17, 0x184f3d) reads the twist. input.md 4.4's
"+0x08 player" is the active camera (the player is +0x04).

## Missing

| MA | Function | Needs |
| --- | --- | --- |
| `0x0016f4e0` (listed as the body without a function 0x0016f4db), `0x0016f5d0`, `0x0016f660`, `0x00142300`, `0x001426b0`, `0x00142700`, `0x000d2420`, `0x000d2440`, `0x000d2450` | DeclareAttributes / SetAttribute / GetAttribute of MechAssaultSettings, MAInput and MAPlayer | not ported: the editor's (slots 16-18) |

## Tests

`tests/game/player/test_player_input.cpp` (no data): InputEvent's edges,
times (with the 2^32 correction) and delta (0x00183d70, 0x000d2350); the
combine modes (0x00192a90-0x00192c00); the action names (0x00236670); every
thumbstick and button layout against input.md 3.3 with the flags and primed
events (0x00193080-0x00193510); evaluation, the active bit at 0, the shift
rule and the modifiers (0x00192c80-0x00192da0); MAInput's defaults,
parents, validation, properties, activation and connection (0x001424f0,
0x001422c0, 0x001429a0, 0x00142a30, 0x00142600, 0x00142360); the action
stream MAInput posts, the end marker carrying action 30's event
(0x001423b0, 0x00192960).

`tests/game/player/test_player_controllers.cpp` (no data): the handler
slots and their order at the end of the frame and the unbind (0x001979c0,
0x001977b0), the inactive frame end (0x00197590), the controllers' names
and defaults, the stick curve's table against input.md 5.1, ReadSticks'
smoothing (0x00184970), the Bind filters, and scripted pad input going from
the input layer through MAInput, the queue and MAPlayer to its controller,
with blocked input, a missing camera and a player not executing.

`tests/game/player/test_player.cpp` (no data): MAPlayer's defaults,
validation, the player list (add, remove, the index, the local players),
the children (vehicle, input, SetFrozen), the powerup timer, PlayerStats'
derived counters and AddStat, Betty's damage warning (check, queue, play,
delay, a request of another kind dropped), MechAssaultSettings,
GameOptions (defaults, the player choices, the settings fallback,
T:\gameopt.ini), ResetLives.

`tests/game/player/test_mouse_aim.cpp` (no data, OpenMA): without mouse
motion the stick's twist and pitch pass bit for bit; the yaw as the share
of the full rate over the frame's whole milliseconds, with the stick's
share, the room against a full stick, the quarter second of backlog; what
a frame does not use dropped, a request taken once, another port's mouse
not this player's; the pitch's direction (look up, as the stick through
the invert flag) and the slow-down; OnLookPitch moving the camera's user
pitch by the degrees asked, at most its rate, stopping at its limit; the
pointer and menu queries on the App the static initialiser makes for a host
(the front end, a session without a screen, the HUD, the pause menu).

`tests/game/player/test_retail_mouse_aim.cpp` (retail, a hidden window,
OpenMA): Mission01 with OpenMA's virtual controllers as the World's input
layer and the mouse captured; once the player's 'Mech takes input (game
frame 550, A tapped through the intro), 30 game frames of 40 counts turn its
aim (body heading plus torso twist) by 60 degrees, 2 a frame, in the
direction of the right stick's right, and 10 frames of 20 counts forward
lower the camera's user pitch by 10 degrees; the same 720 game frames run
alike (every entity, scene node and random stream) when each game frame's
counts are spread over the drawn frames of 144 a second.

`tests/game/player/test_retail_player.cpp` (retail): loads
GlobalEntities.wdf and Mission01.wdf through MoeSystem::LoadRoot with every
unit registered; Mission01's players and pads (as many as the stream's
records of the classes) are real MAPlayer and MAInput entities with their
records' values, each pad under a player and valid; the global library's
MechAssaultSettings has its record's values and is the root's child the
settings lookup finds.

## Review

A second reading against REA's assembly (constants, operation order, float
stores, ftol, branch polarity, slots) of 0x00184970, 0x00184b60,
0x00184420, 0x00137a70, 0x000d3ce0, 0x000d3dc0, 0x000d3e70, 0x000d3340,
0x00183d70, 0x000d2350, 0x001977b0 (with its jump table), 0x001979c0,
0x00193510 (with its jump table), 0x00192ac0, 0x00192b30, 0x00192d00,
0x00192da0, 0x00142740, 0x001423b0, 0x000d2600, 0x000d2940, 0x000d3720,
0x000d2f90, 0x000d2fe0 and 0x000e5850, and the controllers', MAInput's,
MAPlayer's, MechAssaultSettings', MAInputMsg's and PlayerStats' vtables
slot by slot, found one difference: Betty's update kept a request of an
unknown kind queued where the original pops it (fixed above).

## Summary

176 rows: verified 154, fixed 2, deviation 19, inferred 0, open 0, openma 1 (many rows cover several functions; the 235 functions of the unit's list are all cited); replaced 1 row group (four STLport deque helpers); not ported 2 (ShieldShader's destructor and setter, unit G23's, in this unit's list by address); missing 1 row (the editor's nine attribute functions).
