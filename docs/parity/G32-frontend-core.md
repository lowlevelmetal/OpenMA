# Parity record: G32 (the MAGoGui front-end core)

## Scope

Unit G32 of the port plan: the base of every MechAssault screen
(`MAGoGuiDispatch`: the pad model, the attract mode's idle timer, the
controller-removed overlay, the front-end background form), the game's menu
stack (`MAFrontEndManager`), the front end's shared helpers (fonts, popup
forms, the modal message box, the relaunch with the menu state), and the
screens that the boot and a mission go through: the title screens
(`MAMenuTitle`, `MAMenuTitle2`), the main menu (`MAMenuMain`), the mission
briefing (`MAMenuMissionBriefing`), the end of a mission
(`MAMenuEndMission`) and the in-game HUD screen (`MASingleHUDScreen`).

| File | Class | Covers |
| --- | --- | --- |
| `src/game/frontend/MAGoGuiDispatch.h/.cpp` | P | 0x00086150-0x00086ba0, vtable 0x2f0bd8 |
| `src/game/frontend/MenuInput.h/.cpp` | O | the button handles' reads of the input layer (InputLayer, World::inputLayer) |
| `src/game/frontend/FrontEnd.h/.cpp`, `FrontEndTypes.h` | P | 0x000814b0-0x00082c20 (MAFrontEnd.cpp), 0x00084dd0-0x00086150 (MAMenuMain.cpp's helpers) |
| `src/game/frontend/MAFrontEndManager.h/.cpp` | P | 0x000812c0-0x000814a5, vtable 0x2f06b0 |
| `src/game/frontend/MAMenuMain.h/.cpp` | P | 0x00084a40-0x00084dcf, vtable 0x2f09d8 |
| `src/game/frontend/MAMenuTitle.h/.cpp` | P | 0x000879a0-0x00087cc5, 0x0008ffd0-0x0009022e, vtables 0x2f0ee0, 0x2f20a0 |
| `src/game/frontend/MAMenuMissionBriefing.h/.cpp` | P | 0x00087240-0x00087996, vtable 0x2f0db0 |
| `src/game/frontend/MAMenuEndMission.h/.cpp` | P | 0x00086c40-0x0008723d, vtable 0x2f0cd0 |
| `src/game/frontend/MASingleHUDScreen.h/.cpp` | P | 0x00082c20-0x00084829, vtables 0x2f0778, 0x2f0768 (+0x50), 0x2f0744 |
| `src/game/frontend/WideText.h/.cpp` | O | the C runtime's swprintf and _wtoi as the front end uses them (replaced library) |
| `src/game/frontend/G32Pending.h/.cpp` | O | pending stubs (PLAN 4.7) |
| `src/game/frontend/RegisterG32.cpp`, `G32.regunit` | P | 0x002346a0-0x002346b3, 0x002346e0-0x00234773, 0x00234820-0x00234833 |
| `tests/game/frontend/test_frontend_dispatch.cpp`, `test_frontend_screens.cpp`, `FrontEndTestSupport.h` | O | unit tests |
| `tests/game/frontend/test_retail_frontend.cpp` | O | the screens' retail forms, gated on `OPENMA_GAME_DATA` |

Original address ranges (units.json): 0x812c0-0x83180, 0x831d0-0x84829,
0x84a40-0x87cc5, 0x8ffd0-0x9022e, 0x2346a0-0x2346b3, 0x2346e0-0x234773,
0x234820-0x234833; 162 functions (8 of them one- or two-byte NOP padding
the analysis counted as functions, see below) and 6 bodies without a
function (all inside NOP padding).

Classes: `MAGoGuiDispatch` (RT, 0x2f0bd8, 27 slots, 0x50 bytes),
`MASingleHUDScreen` (0x2f0778, 28 slots, 0xb4 bytes, and the World's HUD
hook 0x2f0768 at +0x50, whose base 0x2f0744 is `Class_2f0744`),
`MAMenuMain` (0x2f09d8, 0x54), `MAMenuEndMission` (0x2f0cd0, 0x5c),
`MAMenuMissionBriefing` (0x2f0db0, 0x94), `MAMenuTitle2` (0x2f0ee0,
0x6c), `MAMenuTitle` (0x2f20a0, 0x58), `MAFrontEndManager` (0x2f06b0, 3
slots, 0x1c).

How it was read: every function with REA's pseudocode; the assembly of the
functions that store or compare floats or whose arguments the pseudocode
lost (0x000865a0, 0x000863c0, 0x00086220, 0x000854c0, 0x00085000,
0x00084c60, 0x00084bb0, 0x00087b30, 0x00087c10, 0x00087450, 0x00087860,
0x00082da0, 0x00083020, 0x000834e0, 0x00084510, 0x00083df0); the vtables
from `local/re/index/vtables.tsv`; the constants 0x0034ae50 (0.25f),
0x002e83ac (0.0f), 0x002e97f4 (1/255, 0x3b808081), 0x002e8548 (10.0f),
0x0034c3e4 (-1.0f), 0x002f08ec / 0x002f08d8 / 0x002f08c4 (301, 61, 31),
0x002f080c (5.0f), 0x002e8678 (0.1f), 0x002eba2c (0.25f), 0x002e9e64
(0.5f), 0x002e8674 (4.0f), 0x002e8dc0 (1.0f), 0x002f0dac (2.0f), the
formats 0x002f0754 (`%02d:%02d`) and 0x002f08ac (`%d`), as bytes. The class
id globals were resolved through the registration stubs (0x00383858
MASingleHUDScreen ... 0x00383d90 MANetDispatch).

x87: no function of the unit is on the plan's x87 review list. The float
stores the assembly shows are kept: the D-pad repeat timers and the frame
time stored as a float first (0x000865a0, through input::MenuRepeat), the
navigation vector's squared length stored as the float argument of
Math::SqrtClamped and compared with 0.0f; the progress times 10.0f through
_ftol2 (0x00087b30, 0x00087c10); the clock read as a float and the
timeout's ordered comparison (0x00087c10); the description hold time
`hold - frameDt` stored as a float and compared ordered with 0 (0x00087450);
the objective text's hold (`5 * scale` and `hold - frameDt`, each stored as
a float) and fade (`alpha - rate * frameDt`, the double frame time, stored
as a float) and their ordered comparisons (0x000834e0); the time left
stored as a float and compared below 301, 61 and 31 (0x00084510); the clock
text's `_ftol2` of the seconds (0x00082da0); every alpha `byte * (1/255)`
rounded once (0x000851a0, 0x000854c0).

Frame rate (PLAN 4.11): the screens' update (slot 5), the forms' updates,
the buttons, the navigation and the HUD's timers run in game frames; Render
(slot 6), RenderUnderlay (slot 7), RenderForm (slot 16) and the movie's
drawing in drawn frames. No original function both updates and draws
except the modal message box's own loop (0x00085d20 with 0x00085000), which
runs its own frames as the original did (see the open rows).

Names corrected (for `local/re/names/_merged.tsv`):

| MA | Was | Is | Why |
| --- | --- | --- | --- |
| `0x00086220` | MAGoGuiDispatch::ResetInputRepeat | MAGoGuiDispatch::BindMenuButtons | binds Start/Back/B/A of the menu device to the four handles (+0x28 Start, +0x2c Back, +0x30 A, +0x34 B; the map had A at +0x28) |
| `0x00086330` | MAGoGuiDispatch::RenderFEBackground | MAGoGuiDispatch::UpdateBackgroundForm | calls UpdateForm (slot 15) on the background form |
| `0x00086300` | maybe_MAGoGuiDispatch::RenderControllerRemoved | MAGoGuiDispatch::RenderControllerRemoved | confirmed |
| `0x00086320` | maybe_MAGoGuiDispatch::Helper_86320 | MAGoGuiDispatch::IsControllerRemovedShown | returns +0x26 |
| `0x000818e0` | maybe_MAFrontEnd::Startup | MAFrontEnd::ConstructAllGuiClasses | makes and destroys one object of each of the 87 GoGui classes |
| `0x000813f0` | FUN_000813f0 | MAFrontEndManager::Start | slot 1 |
| `0x000813d0` | maybe_MenuClassList::Helper_813d0 | MAFrontEndManager::ScalarDeletingDtor | slot 0 |
| `0x00084f00` | maybe_MAFrontEnd::Helper_84f00 | PopupStyle::PopupStyle | the 0x28-byte popup style's defaults |
| `0x00084df0`, `0x00084e00`, `0x00084e10`, `0x00084e20`, `0x00084e30` | maybe_MAFrontEnd::Helper_* | MAFrontEnd::GetLegendLeft, GetPopupRect, GetPopupPanel, GetPopupHeading, GetPopupBody | the last popup's layout getters |
| `0x00084e40`, `0x00084e50` | maybe_MAFrontEnd::Helper_* | MAFrontEnd::SetModalFrameHook, SetModalOwnFrames | 0x00383880, 0x00383894 |
| `0x00084f60` | MAFrontEnd::GetListFont | MAFrontEnd::GetListFontHeight | returns the font's line height |
| `0x00085000` | maybe_MAFrontEnd::Helper_85000 | MAFrontEnd::RenderModalFrame | one drawn frame of the modal box |
| `0x00085100`, `0x00085150` | FUN_00085100, maybe_MAFrontEnd::Helper_85150 | MAFrontEnd::LegendVisitor, MAFrontEnd::FindLegend | |
| `0x00082d90`, `0x00083010`, `0x000833d0` | FUN_ | MASingleHUDScreen::SetVisible, IsVisible, the hook's deleting destructor thunk | the HUD hook's slots 1, 2, 0 |
| `0x00082e20` | maybe_MASingleHUDScreen::Helper_82e20 | MASingleHUDScreen::HoldsPause | asked by GameSession's HUD pass (0x00012600) |
| `0x00082e50`, `0x00082e60` | FUN_ | HudHook::HudHook, HudHook::~HudHook | Class_2f0744 is the World's HUD hook interface |
| `0x00082ed0`, `0x00082f60`, `0x00083df0` | maybe_/FUN_ | MASingleHUDScreen::AddScoreRow, AddWaitingPlayer, CompareScoreRows | |
| `0x00082fb0` | maybe_MASingleHUDScreen::UpdateWaitList | MASingleHUDScreen::UpdateWaitList | confirmed |
| `0x00083140` | maybe_MASingleHUDScreen::Slot27 | MASingleHUDScreen::SetMessageForm | slot 27 |
| `0x000834e0` | maybe_MASingleHUDScreen::Helper_834e0 | MASingleHUDScreen::UpdateObjectiveText | |
| `0x00083860` | FUN_00083860 | MASingleHUDScreen::QueueMessage | called by the App's ForwardToHudScreen (0x000124e0) |
| `0x000872c0` | maybe_MAMenuMissionBriefing::OnGameStart | MAMenuMissionBriefing::StopVoice | stops the briefing voice event; the front-end loop calls it at Game (4) |
| `0x00087370`, `0x000873e0`, `0x00087530`, `0x000875a0`, `0x000876a0` | maybe_MAMenuMissionBriefing::Helper_* | MAMenuMissionBriefing::SetTexts, Classify, ClassifyTree, PlayVoice, ShowCurrent | |
| `0x00087450` | maybe_MAMenuMissionBriefing::IsVoiceDone | MAMenuMissionBriefing::ObjectiveDone | the typing and the 2 s hold, not the voice |
| `0x000877b0` | maybe_MAMenuMissionBriefing::Finish | MAMenuMissionBriefing::FinishCurrent | |
| `0x00086f60`, `0x00087100` | maybe_MAMenuEndMission::Helper_* | MAMenuEndMission::BuildScoreboard, BuildNetworkPopup | |
| `0x00084e60` | maybe_MAFrontEnd::Helper_84e60 | MAFrontEnd::SetTextColour | ECX is a text component |
| `0x00084eb0` | maybe_MAFrontEnd::Helper_84eb0 | MAFrontEnd::SetOverlayColour | ECX is a colour overlay |
| `0x00082ea0` | maybe_MASingleHUDScreen::Helper_82ea0 | MAFrontEnd::ListRowCount | ECX is a MAComponentList |
| `0x00082e80` | maybe_MASingleHUDScreen::Helper_82e80 | MAFrontEnd::SetFormEnabled | sets or clears a form's flag 2; callers are unit G39's |

The retail forms confirm what the code looks for (`test_retail_frontend.cpp`):
legalese.ggf's tab 5 is a MAComponentHealth (MAMenuTitle2 sets its +0xb0
maximum and +0xb4 value) and its tab 4 a MAComponentColorOverlay;
MissionBriefing.ggf has MAComponentDebugText components on tabs 1-6, a
MAComponentImage on tab 7 and one MAComponentMsnSound; main.ggf's buttons
include tabs 1 and 3 and a MAMenuMultiGames command; Objectives.ggf has a
text among its root's children; multi_wait.ggf's ref id 100 is a
MAComponentList.

Corrections to the frontend map: the button handles (+0x28 Start, +0x2c
Back, +0x30 A, +0x34 B; "accept the second button set" +0x22 makes A and B
act besides Start and Back); the end reasons of MAMenuEndMission (1 failed,
2 success, 3 a network game's scoreboard popup; the map says 3 success);
MAMenuTitle2's timeout (0.01 s, not set elsewhere: once Common.mgf is
cached the start time goes to 0 and the next update answers 0x1570a642);
0x00383878 (MAMenuMain's tab 5) is never written by the code.

## Functions

### MAGoGuiDispatch

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAGoGuiDispatch::MAGoGuiDispatch`, `create` | `0x000863c0 MAGoGuiDispatch::ctor` (assembly), `0x00086850 MAGoGuiDispatch::Create` | verified | +0x20 0, +0x21 0, +0x22 1, +0x23 0, +0x24 1, +0x25 1, +0x26 0; the four handles bound to channel 0 of device 0; +0x38..+0x4c 0 |
| `~MAGoGuiDispatch` | `0x00086470 MAGoGuiDispatch::dtor`, `0x000868b0` (deleting) | deviation | the base's; OpenMA also destroys a controller-removed form still up (the original leaves it) |
| `runtimeClass`, `staticClassId`, `description` | `0x00086210`, id global 0x003838f0, `0x00086460` | verified | "Mech Assault Base Dispatch" |
| `process` | `0x00086270 MAGoGuiDispatch::Process` | verified | slot 19, slot 5; overlay up: its form's slot 15, only 4 passes |
| `checkControllers` | `0x000862b0 MAGoGuiDispatch::CheckControllers` | fixed | the local count re-read each round; each local player's input connected (MA 0x000d3460, unit G03, called directly); 0x0038495d = 0. The byte is the controller monitor's (`ControllerMonitor::setNetworkCheck`, unit G34): the first port kept a copy of its own that the monitor never read |
| `renderControllerRemoved`, `controllerRemovedShown` | `0x00086300`, `0x00086320` | verified | |
| `updateBackgroundForm` | `0x00086330` (named RenderFEBackground) | verified | slot 15 on the background form |
| `controllerMonitor` | `0x00086350 MAGoGuiDispatch::GetControllerMonitor` | verified | made once: unit G34's ControllerMonitor, whose constructor stores the singleton 0x00383900 too (`ControllerMonitor::instance`); its HasForm, Attach, Update and the form's clearing (MA 0x000119d0) called directly by dismissControllerRemoved, close and handleControllerRemoved |
| `render` | `0x00086480 MAGoGuiDispatch::Render` | verified | GoGuiDispatch::Render, then the overlay's form |
| `dismissControllerRemoved` | `0x000864a0` | verified | |
| `close` | `0x000864e0 MAGoGuiDispatch::Close` | verified | the overlay dismissed (inline), every form's tree released (the end read each round) |
| `updateForm`, `renderForm` | `0x00086550`, `0x00086570` | verified | flags 2 and 1; slots 22 and 23 around the form's slot 10 |
| `handleNavigation` | `0x000865a0 MAGoGui::HandleNavigation` (assembly) | verified | nothing while a button is pressed; up -1 y, down +1 y, left -1 x, right +1 x through input::MenuRepeat (0.25 s, `kInterval <= held` ordered, `held = dt + held` with the float frame time); the squared length's float to SqrtClamped, `!= 0.0f` (NaN goes on); the idle time; slot 10 (dir, 0); focus first or the direction's component, SetFocus(c, 1), "FE_MoveHighlight" when it moved |
| `loadForm` | `0x000867a0 MAGoGuiDispatch::LoadForm` | verified | ObjectDB::LoadFile with the World's file manager; the root; AddForm; the idle time |
| `handleControllerRemoved` | `0x000868d0 MAGoGuiDispatch::HandleControllerRemoved` | verified | `menus\pause\p_ControllerRemoved.ggf`, initialised and taken off the list |
| `open` | `0x00086960 MAGoGuiDispatch::Open` | verified | `menus\FEBackground\FEBackground.ggf` once, taken off the list |
| `processButtons` | `0x000869f0 MAGoGuiDispatch::ProcessButtons` | verified | Start pressed: notify 1; B/Back pressed with +0x25: "FE_Back"; B/Back released: notify 2, slot 20, RequestPop: 2; A/Start pressed: SetPressed and slot 18 on; released: the port (A or Start on ports 1-4), slot 21 (-1 handled), notify 3, slot 11, ClearPressed, slot 18 off, the button's +0x90 for 0, 2 only when slot 20 agrees |
| `update` | `0x00086ba0 MAGoGuiDispatch::Update` | verified | `45000 < now - last` unsigned; MAGenericLoadingScreen; the forms after a button's command |
| `bindMenuButtons` | `0x00086220` (named ResetInputRepeat; assembly) | verified | |
| `showPopup`, `messageBox` | `0x00086150 MAGoGuiDispatch::ShowPopup`, `0x000861a0 MAGoGuiDispatch::MessageBox` | verified | the heading's text first; 0 gives no text |
| `menuDevice`, `lastInputTime`, `monitorWatchesPorts` | 0x003838f8, 0x003838f4, 0x0038495d | openma | the globals (the last one the controller monitor's) |
| `onHighlight`, `canGoBack`, `onActivate`, `preRenderForm`, `postRenderForm` | slots 18 `0x00011b40`, 20 `0x00011690`, 21 `0x001a9f80`, 22 and 23 `0x00011b30` | verified | defaults |
| `menu_input::bind`, `pressed`, `released` | `0x0001c460 InputBinding::Bind`, `0x0001c440 Input::GetButtonState`, the inline stamp tests | openma | the input foundation's table through World::inputLayer; without one an entry never pressed |

### MAFrontEndManager, MenuClassList

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAFrontEndManager::MAFrontEndManager` | `0x000812c0 MAFrontEndManager::ctor` | verified | |
| `~MAFrontEndManager` | `0x000812e0 MAFrontEndManager::dtor`, `0x000813d0` (deleting) | verified | the background form, then the GoGuiManager |
| `start` | `0x000813f0` | verified | a title launch's class (0x00365378, pending) when registered; else "menu_start" (removed) of the App's launch store (`launch::store`, unit G01) when registered; else MAMenuTitle; after the first time MAMenuMain. The byte 0x00383855 is once per process: OpenMA's soft relaunch clears it (`setStartedOnce(false)` from G01's teardown); before, every relaunched boot went straight to MAMenuMain and left "menu_start" in the store (the campaign's MACampaignManager after a mission). The menus' device 0x003838f8 and the attract timer's 0x003838f4 are cleared too |
| `openHud` | `0x00081330 MAFrontEndManager::OpenHUD` | verified | |
| `MenuClassList::init`, `free`, `push`, `bytes` | `0x00081340`, `0x00081380`, `0x000813b0` | deviation | push refuses past the capacity (the original writes on) |

### MAFrontEnd helpers

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `PopupStyle::PopupStyle` | `0x00084f00` | verified | the copy is the compiler's (MA 0x00091f40, filed under unit G38) |
| `menuFontPath`, `listFontPath` | `0x00084dd0`, `0x00084de0` | verified | |
| `legendLeft`, `popupRect`, `popupPanel`, `popupHeading`, `popupBody`, `setModalFrameHook`, `setModalOwnFrames` | `0x00084df0`-`0x00084e50` | verified | |
| `popupRect` | `0x00084e00` | deviation | an index past the five rectangles gives an empty one (the original reads on past its table; every caller asks for 3) |
| `listFontHeight`, `menuFont` | `0x00084f60` (named GetListFont), `0x00084fc0 MAFrontEnd::GetMenuFont` | verified | the World's font manager's LoadFont (MA 0x0021cb90, unit E06), the line height (MA 0x0007b5f0) and the release (slot 3); OpenMA: no font without a font manager |
| `findLegend` | `0x00085150`, `0x00085100` | verified | exact class GoGuiComponent, `_stricmp` "legend", the tab id; the result through the global 0x00383898 |
| `createTextForm` | `0x000851a0 MAFrontEnd::CreateTextForm` | verified | a MAComponentDebugText appended to the root; text, font (menu font for null), colour of state 1 with its alpha (byte * 1/255 rounded once) |
| (same) | | deviation | null when the class cannot be made (the original faults); the fields written through `MAComponentDebugText`'s members (unit G34), nothing for another class |
| `createButtonLegend` | `0x00085280 MAFrontEnd::CreateButtonLegend` | verified | the legend found or made (tab id, "legend", appended to the root); width + 24 with a sprite; the text in the list font right aligned (2, 0) at (right - width, y, width + 1, h); the 32 x 32 image at (left, fontHeight / 2 - 16 + y); returns left - 20 |
| `createPopupForm` | `0x000854c0 MAFrontEnd::CreatePopupForm` (assembly) | verified | the components' fields through G34's members; the legend's text writer on the stack (E06); the root; the dim overlay (640 x 480, black, alpha 1, blending 1, no frame); the panel; the layout (halves toward zero); heading (32 high, heading font, centred) and body; the legend from the right edge (textW - 11 + textX) in the bits' order 1, 2, 4, 8, 0x10, 0x20, 0x80, 0x40 with texts 8, 0xb9, 5, 0x1c, 0xba, 0x10, 0x7d8a, 0x7d8a and sprites a, a, a, b, b, b, x, b in (0x80, 0x80, 0x80, 0x80); the layout globals stored unless the font fails |
| `renderModalFrame` | `0x00085000` (assembly) | verified | clear (0x16, 0, 1.0f, 0), begin; the owner's slot 7; phase 1; the form's slot 10; the owner's overlay; phase 2; end, flush (Sprite2DMgr::FlushAll, E06), present |
| (same) | | deviation | without a renderer nothing is drawn (the original has one) |
| `runModalMessageBox` | `0x00085d20 MAFrontEnd::RunModalMessageBox` | verified | own frames unless a network game's host byte, a hook and no override (their Timer::Tick(1) on the mid-frame clock, `App::midFrameClock`, FrameClock::Now through the input recorder as in the original: the game frames' clock and the real time since, not a second clock; the steady clock until the drift review; the host paces their pictures at 30000/1001 a second; docs/framerate.md 3.7); MANetDispatch owners check their controllers; the A/Start (0x100: Start only), B/Back, B, X edges on the port with their sounds; 1, 2, 0x40, 0x80 |
| (same) | | open | the loop owns the frame (Timer::Tick(1), Input::Update, present) as in the original; OpenMA's app must pump its events inside it (the same holds for unit G02's error screen) |
| `saveMenuStateForRelaunch` | `0x000814b0 MAFrontEnd::SaveMenuStateForRelaunch` | verified | "menu_start" MAMenuMain when missing; a campaign start queues {2, MAPlayerProfileCampaignSelect, MAMenuMain}; the profiles' names; a network game's queue {3, Login or Lan, NetSelect, Main}, start Lobby / LanList / NetNewGame by mode and +0x85, the recent players (Live), the masks, mode and slots |
| `relaunchXbe` | `0x00081810 MAFrontEnd::RelaunchXbe` | fixed | "cmd" (with its NUL) when not empty; the store serialised; XLaunchNewImage is the App's relaunch request (`launch::requestRelaunch`, unit G01, the data none when the store does not serialise). The first port wrote a store of its own (a stub of LaunchStore::Get) and asked nothing; the App asked for the relaunch with its own store, which lacked the menus |
| `constructAllGuiClasses` | `0x000818e0` (named Startup) | deviation | the 87 classes in the original's order (MAPlayerProfileCampaignSelect twice); only classes whose factory is ported are made |

### MAMenuMain

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAMenuMain::MAMenuMain`, `create`, `~MAMenuMain` | `0x00084b70`, `0x00084d60`, `0x00084a50`, `0x00084b90` | verified | background shown; the form destroyed |
| `runtimeClass`, `description` | `0x00084a40`, `0x00084ab0` | verified | "Mech Assault Main Menu" |
| (not overridden) | `0x00084ad0` (named MAMenuMain::Update), `0x00084ac0` (named MAMenuMain::Close) | verified | jumps to 0x00086ba0 and 0x000864e0, shared by other screens' vtables |
| `open` | `0x00084bb0 MAMenuMain::Open` (assembly) | verified | no back sound; the front-end music's (0x0035242c, the App's `app_state::frontEndMusic`, unit G01) slot 6, Play(1), when there is one; 0x00383a75; options +0x84 0, +0x85 1; the form once (attract on, tab 5 hidden unless 0x00383878); MAGoGuiDispatch::Open; focus |
| `onActivate` | `0x00084c60 MAMenuMain::OnActivate` (assembly) | verified | the reroutes; the message box (0x7e10, 0x7ce0, 0x41, 200 high, opaque) and the dashboard (pending) on 0x40 |
| `hasEnoughFreeSpace` | `0x00084ae0 MAMenuMain::HasEnoughFreeSpace` | verified | the save drive's queries pending (XAPI replaced) |

### MAMenuTitle, MAMenuTitle2

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAMenuTitle::MAMenuTitle`, `create`, `~MAMenuTitle` | `0x0008ffe0`, `0x00090130`, `0x000901a0`, `0x00090210` | verified | not kept on the back stack; the movie stopped and destroyed |
| `runtimeClass`, `description` | `0x0008ffd0`, `0x00090000` | verified | |
| `open` | `0x00090010 MAMenuTitle::Open` | verified | MovieManager::Get(0) and its descriptor load (unit E06), Play(0) (slot 3) |
| `close`, `update`, `renderUnderlay` | `0x00090080`, `0x000900b0`, `0x00090100` | verified | the movie's slots 2 (Unload) and 0, 20, 11, 6 (Stop), 12 and 22 (`engine::Movie`) |
| `MAMenuTitle2::MAMenuTitle2`, `create`, `~MAMenuTitle2` | `0x000879b0`, `0x00087ab0`, `0x00087a50`, `0x00087b10` | verified | the timeout 0x3c23d70a; locked; no attract; not kept |
| `runtimeClass`, `description` | `0x000879a0`, `0x00087a40` | verified | |
| `open` | `0x00087b30 MAMenuTitle2::Open` (assembly) | verified | tabs 5 and 4 (in the data a MAComponentHealth and a MAComponentColorOverlay); the bar's +0xb0 1000 and +0xb4 ftol(progress * 10.0f); the start time as a float |
| `update` | `0x00087c10 MAMenuTitle2::Update` (assembly) | verified | the clock as a float; `now - start > timeout` ordered; tail to 0x00086ba0 |

### MAMenuMissionBriefing

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAMenuMissionBriefing::MAMenuMissionBriefing`, `create`, `~MAMenuMissionBriefing` | `0x000872f0`, `0x000874d0`, `0x00087250`, `0x00087350` | deviation | the description's slot (+0x6c) starts null (the original leaves it) |
| `runtimeClass`, `description` | `0x00087240`, `0x000872b0` | verified | "MechAssault Mission Briefing Menu" |
| `onGameStart` | `0x000872c0` | verified | |
| `setTexts`, `classify`, `classifyTree` | `0x00087370`, `0x000873e0`, `0x00087530` | verified | ids base, base + 2i for tabs 2-5 (hidden), base + 1; the sibling's subtree first, then down the children |
| `objectiveDone` | `0x00087450` (assembly) | verified | `hold - frameDt` stored as a float, done at or below 0 ordered |
| `close`, `playVoice`, `showObjective`, `showCurrent`, `open`, `finishCurrent`, `onAccept` | `0x00087560`, `0x000875a0`, `0x000875f0`, `0x000876a0`, `0x00087710`, `0x000877b0`, `0x00087830` | verified | `%.2d` paths; GameOptions +0x94, +0x98, +0xa0 (G03); the texts' SetText, RestartTyping and their bytes +0xc0 (done) and +0xc1 (skipped, which G32 had called "started" and "enabled"), the image's SetTexture (G34) and the voice's SetIndex, Play and Stop (G36's MAComponentMsnSound slots 22, 24, 25) called directly; a missing text does nothing (the original calls through it) |
| `update` | `0x00087860 MAMenuMissionBriefing::Update` (assembly) | verified | the B latch; the typing or the pick; B/Back released with 0x00383a74: notify 2, RequestPop, 0x00383c88 and "mission_sel" (one byte 1), 2 |
| `text` | | deviation | tabs past 6 give null (the original reads on into +0x70) |

### MAMenuEndMission

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAMenuEndMission::MAMenuEndMission`, `create` | `0x00086c50`, `0x00086d10` | verified | watches the controllers |
| `~MAMenuEndMission` | `0x00086c90`, `0x00086d90` | deviation | the original destroys the result text and the list again after the form that owns them (a double free in a network game); OpenMA destroys the form only |
| `runtimeClass`, `description`, `onAccept` | `0x00086c40`, `0x00086c80`, `0x00086db0` | verified | options +0x86 |
| `buildResultText`, `buildScoreboard`, `buildNetworkPopup` | `0x00086dc0`, `0x00086f60`, `0x00087100` | verified | |
| `open` | `0x00087160 MAMenuEndMission::Open` | deviation | the leftover components are forgotten, not destroyed (none exist without a form) |

### MASingleHUDScreen

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MASingleHUDScreen::MASingleHUDScreen`, `create` | `0x00083290`, `0x000837e0` | verified | +0x68 -1, +0x9c 1; START and A of any pad; locked; watching |
| `~MASingleHUDScreen` | `0x000833e0`, `0x00083840`, `0x000833d0` | deviation | as the original, and the World's hook cleared when it is still this screen |
| `runtimeClass`, `description` | `0x00082c20`, `0x000833c0` | verified | |
| `HudHook::HudHook`, `~HudHook` (`src/game/world/World.h`) | `0x00082e50`, `0x00082e60` (Class_2f0744) | verified | the interface's vtable 0x2f0744: the deleting destructor and two pure slots, which the HUD's 0x2f0768 fills |
| `setVisible`, `isVisible`, `holdsPause` | `0x00082d90`, `0x00083010`, `0x00082e20` | verified | |
| `setTimerText` | `0x00082da0` (assembly) | verified | |
| `queueMessage`, `setMessageForm`, `close` | `0x00083860`, `0x00083140`, `0x000831d0` | verified | Close does not call MAGoGuiDispatch::Close |
| `open` | `0x000839b0 MASingleHUDScreen::Open` | verified | the Live icon (renderer slot 16); single/multi HUD by the local count; the clock (0, 40, 640, 400) centred, white at 0x80; Objectives (initialised, enabled, shown; the first text among the root's children, hidden); a network game's scoreboard popup and wait form (ref id 100, column 200); the status popup; the hook; the pause request |
| `updateObjectiveText` | `0x000834e0` (assembly) | verified | MissionObjectives (unit G27): the current one (0x00387ec8) and its record's enabled (+0x0c), complete (+0x58) and description text (+0x14; G32's stub called the three +0x00, +0x4c, +0x08 from 0x0038869c) read directly; the text's SetText, SetTextW, alphas and typing byte (G34) |
| `update` | `0x00084510 MASingleHUDScreen::Update` (assembly) | verified | the scoreboard and wait list; the message form's update; the status timeout (GetTickCount replaced); the clock and the time-limit voice-overs; the forms; the objective text; a modal message's dismissal, else START on a local player's port answers MAMenuPause |
| `renderUnderlay` | `0x00083020` (assembly) | verified | |
| `buildScoreboard`, `updateScoreboard`, `updateWaitList` | `0x00082c30`, `0x000840e0`, `0x00082fb0` | verified | |
| (same) | `0x000840e0` with `0x00083df0` | deviation | CRT qsort is replaced by a stable sort: rows that compare equal keep their order |
| `addScoreRow`, `addWaitingPlayer`, `compareRows`, `compareTeams` | `0x00082ed0`, `0x00082f60`, `0x00083df0` (assembly) | verified | descending by the first statistics, ascending by statistic 5, then the team index or the names (wcscmp) |
| `pausingPort`, `pauseRequest` | 0x003841a4, 0x0038385c | openma | the globals |

### OpenMA: the mouse in the menus

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `activatePressed`, `requestBack` | `0x000869f0 MAGoGuiDispatch::ProcessButtons` | verified | `activatePressed`: ProcessButtons' A/Start release block as a helper, in the original's order, called from processButtons and by the pointer's click. `requestBack`: the pointer's back, as the B/Back release block; processButtons keeps that block inline, since the original returns 0 there when CanGoBack refuses and so takes no A or Start released in the same frame (decompilation re-read; `DispatchTest.RefusedBackEndsTheFramesButtons`) |
| `processPointer`, `navigatePointer`, `pointerFocusAt`, `takesPointer`, the pointer's game frame in `process` and `update` | none | openma | after the pads' buttons and navigation (no command from them): hovering focuses a button (FE_MoveHighlight), or what the screen maps the point to (OpenMA's option screens: a row's label focuses its row; a click there only focuses), a left click presses it and its release over it activates it (the activating port: the keyboard and mouse's), a user slider takes the value under the pointer, a horizontal barrel its next item, an arrow steps its barrel or slider, the A / B legends and the right button act as A / B, the wheel steps the barrel or slider under the pointer or moves the focus. The HUD (`MASingleHUDScreen`) takes no pointer. Nothing while the input is locked or the controller-removed overlay is up |

### Registration

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `registerG32` | `0x002346a0`, `0x002346e0`, `0x00234700`, `0x00234720`, `0x00234740`, `0x00234760`, `0x00234820` StaticInit_Register_* | verified | the factories of the seven classes |

### Not functions

`0x000812df`, `0x0008527e`, `0x0009000f`, `0x0009007f`, `0x000900af`,
`0x000900ff`, `0x0009012f`, `0x0009019f` and the bodies `0x00090007`,
`0x00090009`, `0x0009000b`, `0x000900f7`, `0x000900fb`, `0x0009012b` are
NOP (0x90) padding between functions (read as bytes).

### Small setters among the helpers

The original keeps these with the front end's code although their `this`
is another unit's object; other units' screens and components call them.

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `frontend::setFormEnabled` | `0x00082e80` (named maybe_MASingleHUDScreen::Helper_82e80) | verified | a form's flag 2 set or cleared (called by unit G39's screens) |
| `frontend::listRowCount` | `0x00082ea0` (named maybe_MASingleHUDScreen::Helper_82ea0) | verified | a MAComponentList's (+0x98 - +0x94) / 0x14 (the field read pending, unit G35) |
| `frontend::setTextColour` | `0x00084e60` (named maybe_MAFrontEnd::Helper_84e60) | verified | a MAComponentDebugText's colour of a state (+0xde + 4s .. +0xe1 + 4s) and alpha (+0xf8 + 4s) (`setStateColour`, unit G34); nothing for another class |
| `frontend::setOverlayColour` | `0x00084eb0` (named maybe_MAFrontEnd::Helper_84eb0) | verified | ported by unit G34 as MAComponentColorOverlay::SetOverlayColor (its record's "Reassigned"); this calls it; nothing for another class |

### Not ported

| MA | Name | Why |
| --- | --- | --- |
| `0x00082e40` | (an ICF-folded STL helper) | stores the low byte of its pointer argument through that pointer; called only by unit G35's lists and barrels, whose ports use std containers |
| `0x00083920` | std::wstring(const wchar_t*) | the STL's; std::u16string |

## Missing

Nothing of the unit is missing. Its calls into units not ported yet go
through `src/game/frontend/G32Pending.cpp` (G33, G35, G40, G41, the
launch data's type and title menu, and the XAPI replacements: the
dashboard, the save drive's queries). Since the stub sweep after wave 3 the
text, fonts, writers, 2D layer and movies (E06), the front-end music and the
launch store and relaunch (G01), GameOptions and the players (G03), the game
types and objectives (G27), the winning nation (G29's MAActionNationWin
0x00388b18), the components and controller monitor (G34) and the briefing
voice (G36's MAComponentMsnSound slots 22, 24 and 25) are called directly;
so, since G40 ported CD1Net's object and the local game's session, are the
network game's type, mode, slots, play mask and time limit and the wait
list's player iteration (MA 0x001ab570 with AddWaitingPlayer as its
callback, the records' fields and MA 0x001adbe0's player by network key).

## Summary

Rows: 94. Verified 75, fixed 2, deviation 12, open 1, openma 4.
