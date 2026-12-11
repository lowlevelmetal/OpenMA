# G01: the App, its loops and the game's process

Unit G01 of the port plan (wave 3): main, the App object (Init, Run, Shutdown, its eight slots and two
secondary interfaces), the front end's loop, the game session (the level load, GameSession::Frame, the
end-of-game loop), the loading screen, the debug overlays and the debug camera's toggle, the relaunch,
the debug options menu's two classes and the controller picture. Sources: `src/game/app/` (namespace
`ma::game`); the host is `src/app/GameScreen.cpp` (OpenMA); tests: `tests/game/app/`.

Original ranges: 0x11000-0x115d2, 0x116c0-0x117d5, 0x117f0-0x1181b, 0x11890-0x1196a, 0x119a0-0x11a06,
0x11b50-0x128bb, 0x12a80-0x15fc5, 0x120240-0x120261, 0x234130-0x2341a6, 0x2341d0-0x2341e6,
0x2356f0-0x235706. Classes: App (vtables 0x2e846c, 0x2e8460 at +0x4, 0x2e8458 at +0x8; bases 0x2e8364
and 0x2e8394), LoadingScreen (0x2e867c, 0x78 bytes), DebugOptMenu (0x2e7ff4, 0x2e7ff0 at +0x4, 0x94
bytes) and DebugOptOption (0x2e8004, 0x2e8000 at +0x4, 0x98 bytes), the controller picture 0x352434.
Maps: boot.md 2-6, 12-14; gameobj.md 5, 11, 12; files.md 7; vtables.md 7.10.

## How the loops run in OpenMA

The original's Run holds nested blocking loops (the front end's, GameSession's loop of Frame, the
end-of-game loop), each pass ending with Present, and every session ends with XLaunchNewImage, which
boots the executable again. OpenMA's application owns the frame (docs/architecture.md, "Frame rate"):

* **Phases.** Each loop is a phase of the App (`App::Phase`). A game frame (`App::gameFrame`, fed the
  GameClock's reading as the original's FrameClock()) runs one pass of the current loop, in the
  original's order, and runs the blocking work between the loops (FrontEnd's end, GameSession's start
  with LoadLevel, its end, Run's end) inside that game frame. A pass that ends its loop consumes the
  game frame; a loop that breaks before its drawing (no screen) goes on to what follows at once, as the
  original does.
* **Drawing.** With `draw` (the GameClock's Original mode, the last game frame due before a picture)
  a pass draws and presents at the original's places: the console's frame exactly. Otherwise the pass
  records what it draws (`App::DrawKind`, the screen, the dialog's form, the fade step) and the drawn
  frame (`App::drawFrame`) draws it at the blend `alpha` (RenderItem::setDrawAlpha). In that case the
  scene is drawn after PostUpdate rather than between Update and PostUpdate (an entity deleted in a
  frame's PostUpdate is not drawn in that frame) and a screen is drawn after its command was acted on
  (deviation of the blended mode only).
* **Pictures outside drawn frames** (the loading screen's progress, the front end's first picture of
  a queued menu, a modal dialog's frames through the frame callback) are presented and then handed to
  the host (`AppHost::pictureOutsideDrawFrame`), which ends the RHI frame, handles the window's events
  and begins the next.
* **Mid-frame clock reads** (EnterFrontEnd's Timer::Tick, a modal dialog's frames, the entity error
  screen's loop) read the GameClock's reading plus the real time since the game frame began
  (`AppHost::frameClockNow`, through `App::midFrameClock`), so a long load ahead of them is a hitch as
  on the console. Every Timer::Tick of the original reads FrameClock::Now itself (MA 0x0001f280), so
  every one goes through the input recorder, which replaces the clock with a recording's while one
  plays back. (Until the drift review the modal dialog's own frames, MA 0x00085d20, and the error
  screen, MA 0x000ddca0, ticked on the steady clock: a playback read the real time there, and live,
  the next game frame's reading of the GameClock came before it by the machine's uptime.)
* **Input playback** (`OPENMA_DEBUG_INPUT_PLAYBACK`, the original's /Si) runs the GameClock in
  lockstep: one game frame per drawn frame whatever real time passed, as the original ran one
  recorded frame per presented picture. Before, real time decided how many game frames a drawn frame
  ran even during a playback, so the same drawn frame showed different game frames on a slower
  backend or while screenshots were being saved (the 'Mech walking at drawn frame 1200 on Vulkan and
  standing on OpenGL). The game itself did not differ: given the same game RNG seed (which
  GetTickCount gave, now the recording's clock: `World::tickCount`, G02), both backends' states per
  game frame (the player's position, the C runtime's rand() stream, the game RNG) were the same;
  nothing drawn feeds back into the game.
* **The relaunch** (XLaunchNewImage) is requested (`launch::requestRelaunch`, the first request of a
  frame wins) and done by GameMain at the end of the game frame: App::Shutdown, the App deleted, the
  World, the renderer and the process state released, the host's archives unmounted, the launch-data
  store replaced by the blob the relaunch carried (MA 0x000225c0's boot reading), then the static
  initialisers (game::registerAll) and main again. The new process of the original finds every global
  as the executable's image has it; OpenMA's teardown has to leave them so. Process globals that held
  objects of the destroyed World and renderer made the relaunched boot crash (the loading screen drew
  with the sprite batcher's freed meshes; the next level's first light glow AddRef'd a freed shader;
  PlayerList::ResetLives read the destroyed World's settings entity through GameOptions), and globals
  that kept the session's state made the relaunched session differ from a first boot (the front end
  went to MAMenuMain past the launch data's "menu_start"; a "Bld-Metal Hits" time held the first hit
  sound back, and the rand() stream, the AI and the effects drew differently from then on). The
  teardown now releases the renderer's objects while it exists and then empties those globals (the
  relaunch row below); a relaunched session's game frames are a first boot's (every entity, scene
  node and random stream: `RetailRelaunch`, and playbacks across one, two and three relaunches).

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `GameMain::boot`, `GameMain::gameFrame`, `GameMain::~GameMain` | `0x00011520 main` | deviation | the static initialisers (registerAll, whose slot 3 makes the App), AccountModuleMemory, App::Init, App::Run in the first game frame; App::Shutdown at the end of OpenMA's run (unreachable in retail). HookContiguousMemory is not ported (below). After a failed Init the original presents one picture and calls Run anyway (which cannot work without the menus); OpenMA stays on that picture. |
| `GameMain::drawFailedInitScreen` | `0x00011520 main` (its failed-Init branch) | verified | Renderer::GetChecked, Clear(0x17, 0xff0000ff, 1.0, 0), Present. 0xff0000ff is the D3DCOLOR opaque blue (boot.md 2.3 says red; the window run shows blue). |
| `GameMain::accountModuleMemory` | `0x00011380 App::AccountModuleMemory` | verified | GlobalMemoryStatus's total less available (mem::memoryStatus), less 64 MiB when above it (signed), minus the current heap's total, charged to a "Modules" heap (0x7fffffff). Test. |
| `GameMain::relaunch`, `GameMain::teardown` | (XLaunchNewImage at the end of every session) | openma | the soft relaunch (above). The process state is reset after the World is destroyed: the front end's music stream (0x0035242c) went with the World's sound manager (SoundMgr::DestroyAllStreams, `0x0002e5e0`), so only its pointer is forgotten (it was deleted a second time until App::Init first succeeded on the disc). Tests (`RetailRelaunch`, `AppObject.TeardownLeavesTheProcessAsANewOne`). |
| `GameMain::releaseWhileRendererExists` | (the teardown's start) | openma | before App::Shutdown, while the World, its scene and its renderer exist (MeshManager::DeleteAllMeshes, `0x00039dc0`, in the renderer's shutdown inside ~World frees every mesh still listed): the decal manager deleted as Game::UnloadLevel does (`0x00182520` on 0x00387c30; the relaunch skips UnloadLevel, and its decals held meshes and observed scene nodes); `App::detachRenderer` (the sprite batcher 0x0035128c and the debug-shape helper 0x00352488); the light glows' quad reference (0x003683e4, E10) and the lightmap-pass shader's own reference (0x003683d0, E08). |
| `GameMain::forgetProcessState` | (the teardown's end) | openma | once the World, the App and the renderer are gone (removing the entities can make some of these again): the light glows' and the Object3Ds' shared pointers dropped (0x003683cc-0x003683e8); GameOptions destroyed (0x00387d68, G03: it cached the destroyed World's settings entity); the movie manager destroyed (0x00517bf4, E06: it kept the destroyed sound manager); MAGameState deleted (0x00387c2c), the cameras' manager (0x00352480), the controller monitor (0x00383900) and its network check (0x0038495d); the modal dialogs' frame hook (0x00383880, the destroyed App when the session was cut short) and own-frames byte (0x00383894); the player list (0x00387cf4, the detached vehicles, the input block 0x00387cf0); the multiplayer preload byte (0x00387ec4, G05); the front end's first start (0x00383855, G32), the menus' device (0x003838f8) and last input (0x003838f4); the "Bld-Metal Hits" times (0x00387e30, 0x00387e34, G04); the interruptible sounds' handles (0x00389168, G29); the HUD's timer (0x0034c3e4, -1), the winning nation (0x00388b18), the players' weapon charge (0x00388b38); the environment's rain globals (0x00387d0c-0x00387d10, 0x0034c338, G18); the C runtime's rand() back to 1 (`0x001d2934`'s holdrand). Audited and left: the heaps (the table persists, and the heap pointers with it: statistics only), the ChatterBox (App::Shutdown destroys it), the World's, CD1Net's, GameRandom's and the renderer's own singletons (destroyed above), the static initialisers' objects (made again by registerAll: the vertex buffer pool, now made anew since no buffer is left in use, the MT19937 statics, the power-ups' and wrecks' lists, the controller picture), the scratch globals written before they are read (MoeEntityLibrary 0x00368624 and its find result, MAPathDB, MAWpnGrp's bay state, MechArmor's, ObjectDB's, the trigger radius's last hit, the building cutter's state, the renderer's current mesh and material), the settings the host owns (GlobalSettings' storage and cached volumes, the language, the file layer, the mixer), the screens' globals G33 resets at every boot. Left although a new process starts them again (no crash, a small difference at most): the input layer the host owns (the channel table, the pad driver and the rumble mixer: live pads report again at the next poll, so only the change stamps and edges differ; a playback's held channel, recorded only when it changed, is lost when the relaunched boot's direct launch polls the empty pads, MA 0x000143d0's Input::Update(0)), the multiplayer "it" voice's handle (0x0038497c), the HUD's bob (MAPlayerHUD) and the objectives' hold (MASingleHUDScreen 0x00383864, set again whenever the text types), the heaps' statistics. |
| `App::App` | `0x00012aa0 App::App` | verified | AppBase's constructor, the input bindings (+0x24), vsync (+0x40) and the HUD flag (+0x48) on, no timed overlay (+0x50), a new MAGame (+0x10, GameOptions+0x124), +0x1d on and +0x14, +0x15, +0x16, +0x1c, +0x1e, +0x1f, +0x20 off, +0x18 = 0x4000000, +0x4c and +0x58 cleared. Test. |
| `App::~App` | `0x00011eb0 App::~App`, `0x00012b80` (scalar deleting) | verified | the timed overlay, the game (its slot 2) and the menu manager deleted, then AppBase's. |
| `App::constructInstance` | `0x00234170 StaticInit_App` | deviation | slot 3; the App is made only when an application hosts it (GameMain sets the host), so that registerAll in tools and tests makes none. Its atexit routine 0x00237df0 never runs in retail (not ported). Test. |
| `AppInputBindings::init` | `0x00011010` (named App::InitInputBindings) | verified | assembly read: five bindings of device 0 made twice (first all channel 0, the two words cleared in between), then Black (+0x0), D-pad up (+0x4), down (+0x8), right (+0xc), left (+0x10); published at 0x00351264, which nothing reads. OpenMA: null bindings without an input layer. |
| `App::init` | `0x00012ba0 App::Init` | verified | the verify hook (0x000116c0), the relaunch path d:\default.xbe, GameOptions::Get and LoadGameOptIni, a local stopwatch around the steps (its readings dropped), AppBase's Init, InitRenderer, the game's Init (slot 3), ChatterBox::Get, MAFrontEnd::Startup, the menu manager (+0xc), the menus queued by the launch data's "menu_queued" (count then ids) pushed, Input::Update(1). The atexit of MA 0x000116e0 (the C runtime's flushall) and the debugger wait on 0x00352431 (nothing sets it) are not ported. OpenMA checks the blob's bounds. |
| `App::initRenderer` | `0x00012060 App::InitRenderer` | deviation | assembly not needed (no floats): RenderParams' defaults, 640x480, not windowed, -aa (a bare flag) multisampling, -vsynch:on/off, vsync from +0x40, Renderer::Init with the window {+0x60, +0x5c} (OpenMA: the host's RHI device as +0x5c), the debug-shape helper and the sprite batcher given the renderer (E06), the App's camera (slot 34). The refresh is 60 Hz: OpenMA reports an NTSC console (the original takes 50 Hz on PAL without PAL60). |
| `App::detachRenderer` | (none) | openma | the soft relaunch: what InitRenderer attached is detached while the renderer exists (Sprite2DMgr::Detach, `0x00048e50`; OpenMA's RenderHelper::detach), so that the scene's detach is the sprite batcher's last and both singletons go; the original's process ends with both attached. Nothing when InitRenderer did not attach. |
| `App::shutdown` | `0x00011720 App::Shutdown` | deviation | the camera (+0x44) through the renderer's DestroyCamera (the original deletes it directly and leaves the renderer's list holding it; Shutdown never runs in retail), the controller picture's Shutdown and AppBase's (false stops), the menu manager, ChatterBox::DestroyInstance, MA 0x000cf630, the game's Shutdown (slot 4). |
| `App::run` | `0x00015690 App::Run` | deviation | MissionState::Reset, the default profile, FrontEnd, GameSession when a game was chosen, PersistDisplay (slot 23), RelaunchXbe(""): as phases run by gameFrame (above). Test. |
| `App::gameFrame`, `App::drawFrame`, `App::finishRun` | (Run's loops) | openma | the phases and the drawn frames (above); each game frame ends the scene nodes' game frame for the blending (`SceneNode::finishGameFrame`), after all of it, so that the effects' update and the Execute pass after the scene's update blend too (docs/framerate.md 3.10); a drawn frame does not prepare the render items (`SceneRenderer::setPrepareItems(false)`), its game frame did, and gives the flipbook materials the blended game time (`AnimatedMaterial::setDrawnGameTime`). Tests; `RetailFrameRate` (the game frames the same at 29.97 Hz Original and on an irregular uncapped schedule, docs/framerate.md). |
| `App::prepareScene` | (RenderScene's game half) | openma | PLAN 4.11 (added by E10's review, see E10's record "Frame rate"): in a game frame that is not drawn, at RenderScene's place in the session frame and the end-of-game pass, the scene's views culled and their render items prepared (`SceneMgr::prepareViews`: the LOD choice, the animation nodes' wake-up, both read by the game), then the App's camera made active as RenderScene leaves it. Tests (the frame order). |
| `App::handleMessage` | `0x00015140 App::HandleMessage` | verified | 0: the listener's slot 1; 1: PlayMovieInComponent; 2: HandleMessage2; 1 always. Test. |
| `App::enterFrontEnd`, `App::startFrontEndMusic` | `0x00011f40 App::EnterFrontEnd`, `0x00012000` (a Ghidra function inside it: its music start) | verified | once (0x00352490): the cache asked about D:\Common.mgf (answer unused), its cached path mounted, the game's slot 9 (LoadCommonData), the World's network hook (+0x48 = CD1Net+4; none until G40 ports CD1Net's network game interface), MPMissionTable::Load, Timer::Tick(paused) at the mid-frame clock, \Music\Wrapper.wav (volume type 2) made once and faded to 0xffff over 0.5 s (slot 9). The original calls the cache and the sound manager unchecked. |
| `App::setDrawHud`, `App::drawHud` | `0x000117f0 App::SetFlag48`, `0x00011800 App::GetFlag48` | verified | slots 6 and 7 (+0x48). Test. |
| `App::reportStatus` | `0x00011790` (named App::ReportNetStatus) | fixed | assembly read: the status's wide text (MA 0x001ac330 swprintfs into 4 KiB on the stack, pending G40) to the listener's slot 1 with 10, then MA 0x000d3030. The first port formatted a narrow string and passed it as the wide text. |
| `App::forwardEvent` | `0x000124e0` (named App::ForwardToHudScreen) | fixed | assembly read: the text (and the value, which 0x00083860 takes, RET 8, and does not read) queued on the HUD screen (`MASingleHUDScreen::queueMessage`, unit G32) when it is the current screen; App::HandleMessage's message 0 passes MAActionBroadcast's wide text and seconds. The first port's slot took two untyped words and reached the HUD through a pending stub. OpenMA: a null text queues nothing (the original's wcslen faults). |
| `App::onFatalError`, `FrontEndNetListener` | `0x00012ec0 App::OnFatalNetError`, `0x00012ebd` (the same jump, a Ghidra function in the padding) | verified | ReturnToMenusAndRelaunch. The front end's listener 0x0033d064 (vtable 0x002e83c0) has the no-ops 0x00011b30 and 0x00011b40 and this. |
| `App::frame` | `0x00014da0 App::FrameCallbackThunk` | deviation | GameSession::Frame with the dialog's form; OpenMA draws and presents it as a picture outside drawn frames, on the mid-frame clock. |
| `App::returnToMenusAndRelaunch` | `0x000122e0 App::ReturnToMenusAndRelaunch` | deviation | assembly read: once (0x0035240c); unless the error is fatal (MA 0x001b21a0) a box (480x240, word 8 = 1, colour 0,0,0,0xff; buttons 9 for 0x80151001 else 1; title text 0x7ce0, text MA 0x001b21d0); for 0x80151001 with button 1 the dashboard's network settings (XLaunchNewImage(NULL, {6})): OpenMA has no dashboard and goes on; then "menu_queued" (MenuClassList with MAMenuMain, count * 4 + 4 bytes), "menu_start" = MAMenuNetSelect, the store serialised and relaunched (none: no launch data). |
| `App::handleMessage2` | `0x00012830` (named App::HandleMessage2) | verified | a popup (ShowPopup(text, id, 1, 0, 0), its tree initialised) for the HUD screen's slot 27, pausing when asked, not paused already and in single player. Test (null message). |
| `App::playMovieInComponent`, `playMovieInComponentCB` | `0x00015070 App::PlayMovieInComponent`, `0x00014db0 App::PlayMovieInComponentCB` | verified | assembly read (both): the arguments are (path, name) (HandleMessage(1, a, b): a the path, b the name; the callback's context is {name, path, played}); each form of the current screen, post-order over the root's children then the root, the first MAComponentMovie whose name (+0xa4) equals (no case) the name gets the path (+0x98) and is released and initialised again (slots 7, 6). |
| `App::activateEntityCB` | `0x000116f0 App::ActivateEntityCB` | verified | PreActivate (slot 11), Activate (slot 9), SetExecuteEnabled on success (slot 0); true. Test. |
| `App::renderScene` | `0x00012540 App::RenderScene` | verified | assembly read: the scene (World+0x14), the terrain's sizes stored as floats to SetGlobalParams, the blob shadows (0x0033d060 = 1), Clear(0x16, 0, 1.0, 0) and BeginScene unless skipBegin, SceneMgr::Render, the App's camera made active (slot 36), EndScene unless skipBegin; true. OpenMA: the blob shadows follow the draw alpha. |
| `App::errorDialogCallback` | `0x00012ed0` (named App::ErrorDialogCallback) | verified | phase 1: RenderScene's steps without Clear, BeginScene and EndScene. |
| `App::drawOverlayAndUpdatePause`, `App::overlayDrawBegin`, `App::overlayDrawEnd` | `0x00012600 App::DrawOverlayAndUpdatePause` | verified | assembly read: the screen's command (slot 4), the network HUD flag (MA 0x000d2d10: a screen that is not the HUD); drawn: Clear(4, 0, 1.0, 0), BeginScene, the controller picture (0x0035240f), the version as a format and the camera text (0x0035240e), with +0x48 the HUDs (MA 0x000d2b30) and the screen (slot 6), the timed overlay (slot 10; deleted once GetTickCount is above +0x54), the dialog's form (slot 10), the statistics off and on (slot 4) around a no-op, EndScene; then 0/1/3/4 nothing, 2/5/6 back unless the HUD is current, others SwitchTo; the pause: single player paused unless the HUD is current and MA 0x00082e20 says no menu, PauseAll(paused, 3) on a change. OpenMA: the sound manager is checked. |
| `App::versionOverlay` | `0x00012190 App::DrawVersionOverlay` | verified | assembly read: with +0x1c, White pressed this frame toggles 0x0033d06c (1 in the data); "Version " at (0x30, 0x24) and the version string where it ended. Split into the toggle (game frames) and the text. |
| `App::fpsOverlay` | `0x00012220 App::DrawFpsOverlay` | verified | assembly read: with +0x1f, Black pressed this frame counts 0x00352491; bit 0 "FPS = %.2f" of Timer::GetFPS(0) at y 0x1ad (the text passed as the format), then bit 1 "Free Mem = %d kb" (dwAvailPhys >> 10) at 0x19a or 0x1ad. |
| `App::drawDebugText` | `0x00011b50` (named App::DrawDebugText) | verified | _vsnprintf into 512 bytes (0x1ff), widened, the World's text writer (E06, pending). |
| `App::drawDebugCameraInfo` | `0x00011bb0 App::DrawDebugCameraInfo` | verified | assembly read: the default camera with +0xb8 set; third-person: Height +0x148, Pitch +0x154, FOV +0xb4, Focus +0x130..+0x138 at y 0x46..0x79; first-person: Pitch +0x140, FOV +0xb4, Focus +0x12c..+0x134; spiral: Focus, Radius +0x148, Height +0x138, Radius Speed +0x154, Height Speed +0x158, Angular Speed +0x150; 0x11 apart. Development only (0x0035240e). |
| `App::updateDebugCameraToggle` | `0x00012f60 App::UpdateDebugCameraToggle` | verified | assembly read: off when paused or with more than one player (the player table's size in bytes & ~3 > 4); off: A pressed this frame turns it on when player 0 has no camera (+0xac); on: stays while the HUD is current and player 0 has none. |
| `App::playerHasCamera` | `0x00012520` (unnamed) | verified | player 0's +0xac. OpenMA: no player is none. |
| `App::frontEndBegin`, `App::frontEndPass`, `App::frontEndEnd` | `0x00014570 App::FrontEnd` | verified | assembly read: the direct launch skips the loop; with "menu_start", Common.mgf (Request pinned, polled every 100 ms), SwitchTo(MAMenuTitle2), one picture (Clear 0x17, BeginScene, the screen, EndScene, Present: no sprite flush), EnterFrontEnd; the manager's slot 1, unpaused, CD1Net's listener the static one. Each pass: Timer::Tick(paused), Mem::NewFrame, Input::Update(1), ChatterBox, the sound; no screen breaks; the command (0x1570a642: EnterFrontEnd and the main menu); the picture (Clear 0x17, the screen, the two overlays, the sprites, Present); 4: the campaign port (+0x38) into "CampaignPortNumber" (single player, non-zero), MA 0x000872c0, the loop ends; 2/6 back; others HandleCommand; ProcessPendingPop. After: the music stopped and deleted, every screen destroyed, the four players' mech choices and the multiplayer flag kept across Game::LoadLevelFile (a 0x104-byte copy of the path; OpenMA terminates it), player 0's port - 1 (+0xcc, default port 1). Tests. |
| `App::tryDirectMissionLaunch` | `0x000143d0 App::TryDirectMissionLaunch` | deviation | -m:"<name>" (two fields); both triggers held over two Input::Update(0) 500 ms apart cancels it; Common.mgf; EnterFrontEnd (slot 5); \Missions\<fname>.wdf, else \Multiplay\<fname>.wdf (multiplayer), as GameOptions+0x0. OpenMA: the pads are not sampled again during the 500 ms (the application samples them once per frame); the pattern m:"%[^"] (0x002e8618) is bounded to the 256-byte buffer; a multiplayer level is noted for GameSession's development aid (`OPENMA_DEBUG_NET_LOCAL`). Nothing on this path sets the network session up (CD1Net keeps mode 0 and no lobby), so the original makes no player for a multiplayer level. |
| `App::sessionBegin`, `App::sessionEnd`, `App::endSessionFlags` | `0x00015420 App::GameSession`, `0x00011000` | verified | assembly read: the current heap's total before; MA 0x000fda40 with +0x1e; the lobby's loading flag (CLobby+0xfac2) and the session's players (MA 0x001b3090, G40); LoadLevel (failure returns at once, no clean-up); the players placed and the session started (MA 0x001b2a90, 0x001b27b0), OpenHUD, the back stack cleared (MA 0x00013700 on +0x18), unpaused, 0x00352418 = the boot stopwatch, the player cameras, GameOptions+0x11c = 0 (the folded setter MA 0x00216f80), MA 0x000d2cd0, the rumble's effects cleared, +0x4c = the load's memory, the open log on, 0x00352420 = 1; network: the listener App+4, the time limit started when there is one (MA 0x001a9ce0, 0x001aaca0), the lobby's loading flag cleared, the voice and the peers told (MA 0x001ac2b0, 0x001ac290, 0x001af190); -timelimit:%f (0 without) to 0x00352428, (float)gameTime to 0x00352424; the frame callback. After the loop: no callback, the campaign told (0x00383a74), the rumble stopped, the open log off, the chatter stopped, the sound manager read before the load shut down, the network kept alive no more, "net_xonline" (500 bytes in an Xbox Live game) or removed, CD1Net::Shutdown, MA 0x00011000 (0x0035126c and the loadouts' flag 0x00384970). OpenMA (development aid, off unless `OPENMA_DEBUG_NET_LOCAL` is set): before all this, a direct launch of a multiplayer level is set up as the split-screen menus set up a local game of the variable's pads (`CD1Net::setUpLocalGame`, G40-d1net.md); the original's direct launch leaves the session unset and the level without a player. |
| `App::loadLevel` | `0x00015190 App::LoadLevel` | verified | assembly read: FileManager::Get (unused), no game fails; Timer::Reset(0.0); the loading screen (menus\load\load.ggf, flag 0); the seven LoadLevel stopwatches reset (B01) and a local one; -loadorder: the open log's callback MA 0x00013c20 (not ported: no logger in OpenMA), the open log on, World+0x0 = 1; the load log; t:\<fname>.txt (_makepath); MountMissionArchive; the log opened; the vehicles detached (0); WaitForMissionArchive; Game::InitLevel (0x003524ec forces false); reattached (1); with World+0x0 every allowed mech preloaded, else LoadSinglePlayerLoadouts (both for single player and network); Game::PostLoadLevel; with +0x15 the entities that failed (MA 0x000ddca0); the log closed; the screen deleted. |
| `App::mountMissionArchive` | `0x000140e0 App::MountMissionArchive` | verified | D:\<fname>.mgf; the mission's time read, then with the packages off the archive's and D:\AllMissions.mgf's; without the archive AllMissions mounted directly as GameOptions+0xc, else the archive kept and requested from the cache. |
| `App::waitForMissionArchive` | `0x00012df0 App::WaitForMissionArchive` | verified | assembly read: unless d:\allmissions.mgf (no case): while not cached, the reveal on, the total CountTree(level library) + 1000, then every 80 ms the progress ftol(GetProgress * 10.0f) drawn; then mounted. OpenMA's cache has every archive at once. |
| `App::preloadMechTemplate` | `0x000141f0 App::PreloadMechTemplate` | verified | assembly read: ContentCache::Clear (vfs, pending); SpawnTemplate(library, template, 1, 0, 0); IsExactly(MAMech) asked and unused; skin index >= 0: GetMultiplayerSkinName, else the skin (+0x9ac); the MTBs, the loadouts, MA 0x000e8570, ActivateEntityCB pre-order, the tree destroyed. OpenMA: a failed spawn stops. |
| `App::loadSinglePlayerLoadouts` | `0x000142a0 App::LoadSinglePlayerLoadouts` | verified | up to 12 players: a player whose vehicle is an MAMech gets it again from GetPlayerLoadoutName's template (SpawnPlayerVehicle(i, 0, t, 1)), its skin kept, activated, its camera controller destroyed. |
| `App::preloadAllowableMechs` | `0x00014e30 App::PreloadAllowableMechs` | verified | the level root's allowed mechs (+0x98): the World's resource cache cleared and MA 0x00027510 (a map nothing fills: not ported), then preloaded once with player 0's skin (single player) or once per skin 0-11 (network). |
| `App::playerMechTemplate` | `0x00013940` (named App::GetPlayerLoadoutName; renamed GetPlayerMechTemplate) | verified | assembly read: the player's mech choice; else (single player) the level's first allowed mech, which becomes the choice; else the template (+0x2c) of the player's vehicle. It answers a template UID, not a name. |
| `App::sessionFrame` | `0x000148f0 GameSession::Frame` | verified | assembly read: the debug camera's toggle; the start-of-match wait (0: keep the network alive; 1 paused; 2 unpaused, cleared, keep alive); the time limit (limit > 0 and gameTime - start > limit, both strict, test ah 0x41); World+0x41; the frame table cleared; Timer::Tick(paused) or Timer::Step(0.2) with the debug camera; Mem::NewFrame; ChatterBox unless mask bit 9; Input::Update(1); dt and time in ms; Game::Update unless paused (false ends); RenderScene unless the debug camera; Game::PostUpdate (false ends); the sound; unless the debug camera the overlay (5 ends), the sprites, Present; the rumble (paused, or player 0 without camera in single player); the sound statistics; MissionObjectives::Update; network: the pump, the status, an error box once (title "ERROR" for a negative status, text 0x7d1e when the session died; 320x240, colour 0,0,0,0xc8, ErrorDialogCallback) and the end; the mission end (+0x11c): unless "mretry", HandleCommand(MAMenuEndMission), whose failure returns false at once (no end-of-game loop), else the latch; on the end every screen popped unless the end-mission screen is current, no callback, EndOfGameLoop, paused. The frame cap (0x00351278) and the development mark (0x00352430) are set by nothing (not ported). Tests (the order). |
| `App::endOfGameBegin`, `App::endOfGamePass`, `App::drawEndOfGameFade`, `App::endOfGameEnd` | `0x00012fe0 App::EndOfGameLoop` | verified | assembly read: no callback, the latch, the chatter and the rumble stopped; each pass Timer::Tick(1), Mem::NewFrame, Input::Update(1), ChatterBox, the sound and its statistics, the network; no screen ends it; the scene (as RenderScene), the overlay; the end-mission screen with a command and (not an MAGoGuiDispatch or MA 0x00086320 false) is popped and starts the fade, another screen starts it too; the fade: a black 640x480 rectangle of alpha ftol(step * 0.05f * 255.0f) (MA 0x002e854c, 0x002e8518), the step counted after it is drawn, done above 20; the sprites, Present, ProcessPendingPop. After: MA 0x001aa6a0(1). Test (21 passes). |
| `LoadingScreen::LoadingScreen` | `0x00015ea0 LoadingScreen::LoadingScreen` | verified | the counters, the step 1, the flag (+0x18), the stopwatch (+0x28); the hooks 0x003685dc = 0x000159d0 and 0x003685d8 = 0x000156f0; 0x003524ec cleared; current; a GoGuiForm loaded (ObjectDB::LoadFile); without it deleted; else the tree initialised (MA 0x00022c10), the bar found, the backgrounds from the root's child, the reveal off, +0x58 = 0, +0x6c = 0, +0x70 = 3.0f, the stopwatch reset. OpenMA sets those defaults also without a file. Tests. |
| `LoadingScreen::~LoadingScreen` | `0x00015c10`, `0x00015cd0` (deleting) | deviation | the hooks and the current screen cleared (OpenMA: the current one only when it is this one), the form deleted. |
| `LoadingScreen::progressCallback` | `0x000156f0 LoadingScreen::ProgressCallback` | verified | an entity without flag 0x800 recorded in the load log; done += step clamped to [0, total] (min(next, total) < 1 gives 0); the percentage done * 100 / total (signed), -1 without a total; true. Test. |
| `LoadingScreen::drawHook`, `LoadingScreen::countLibraryTree` | `0x000159d0` with its tail `0x00015a10` | verified | assembly read: the stopwatch started; the elapsed time stored as a float and compared unrounded with +0x58 (test ah 5 / jnp: on unless below); the total, when none, CountTree on the entity's library (+0x68), which the original takes as an entity: the library's newest entity (+0x10) with its subtree and its later siblings, plus one (kept; G02's Game::InitProgressPreHook, MA 0x000cc840, does the same and now uses this count too); the network pumped; Render; +0x58 = (float)(elapsedF + 0.1f). Test. |
| `LoadingScreen::render` | `0x000158c0` (named LoadingScreen::Render) | verified | assembly read: the stopwatch started, the reveal, Clear(0x17), BeginScene; with a form the bar's total and done (+0xb0, +0xb4; the IsKindOf answer unused), the form's update (slot 9) and render (slot 10); EndScene, the sprites, Present. OpenMA: the host's picture outside drawn frames. |
| `LoadingScreen::setProgress`, `setTotal`, `setStaggered` | `0x000159b0`, `0x000156d0`, `0x000156e0` | verified |  |
| `LoadingScreen::revealImages` | `0x00015800` (unnamed) | verified | assembly read: with the reveal on and +0x6c >= 0, once elapsed > +0x70 (FCOMP, test ah 0x41) the image +0x6c gets flag 2 (kVisible), +0x70 += 4.0f (MA 0x002e8674, float), the index on, -1 at the objectives' count (+0x98); off: every image up to the count shown. OpenMA checks the index against the list. |
| `LoadingScreen::findProgressBar`, `findProgressBarCB` | `0x00015790`, `0x00015760` (unnamed) | verified | the first MAComponentHealth of kind 7 (+0xa8), post-order over the root's children's subtrees, then the root. |
| `LoadingScreen::loadBackground`, `loadBackgrounds` | `0x00015cf0 LoadingScreen::LoadBackground`, `0x00015e70` (unnamed), `0x00015c90` (the list's push_back) | verified | tab id 7 on an MAComponentImage (exact class): \Sprites\Load\LoadingM%.2d.tif of +0x94, or \Sprites\Title\mp_load.tif in a network game; tab ids 1-6 on an MAComponentDebugText: hidden in a network game, 1 the text +0xa0, 6 +0xa0 + 1, 2-5 hidden and, within the objectives' count, listed with +0xa0 - 2 + 2 * tab (slot 22). The walk: the node, its next sibling's chain recursively, then its child. Test. |
| `missionTextFile` | `0x00011890` (named MissionTextFile::Get) | verified | the load log (0x00352484, G15's class), made on first use. |
| `ControllerPicture::ControllerPicture`, `::construct` | `0x00011260`, `0x00234190 StaticInit_Object_352434` | verified | not loaded, no texture (slot 4). Its atexit routine 0x00237e00 (MA 0x00011270) never runs in retail. Test. |
| `ControllerPicture::load` | `0x00011290` (unnamed) | verified | colours 0x60 and 0x90, the source empty, the destination 640x480, the World's text writer, FindTexture (slot 16), its size (slot 3), loaded. Test (no texture manager yet). |
| `ControllerPicture::draw` | `0x00011330` (unnamed) | verified | assembly read: the sprite batcher's textured quad (MA 0x00048d00) with the colour bytes +0x1..+0x4 and 1; the argument unused; true. |
| `ControllerPicture::release`, `::shutdown` | `0x00011270`, `0x000111b0` (unnamed) | verified | not loaded, the texture's slot 10. |
| `DebugOptMenu::create`, `DebugOptOption::create` | `0x000110f0 DebugOptMenu::Create`, `0x00011130 DebugOptOption::Create` | verified | +0x8, +0xc, +0x10 zero; the rest of 0x94 / 0x98 bytes not initialised (nothing reads it). Test. |
| `DebugOptMenu::runtimeClass`, `DebugOptOption::runtimeClass` | `0x000110b0`, `0x000110c0` | verified | descriptors 0x33cea0, 0x33ceb8. Test. |
| `~DebugOptMenu` | `0x00011170`, `0x000111a0`, `0x000110d0` | verified | the +0x4 destructor interface (Class_2e7fec): C++'s destructor. |
| `registerG01` | `0x00234130 StaticInit_Register_DebugOptMenu`, `0x00234150 StaticInit_Register_DebugOptOption` | verified | the factories (ids 0x00351284, 0x00351280), the App's and the controller picture's initialisers (slots 3, 4). Test. |
| `verifyFailed` | `0x000116c0` (unnamed; the verify hook, also main's exception handler `0x000115b0`) | deviation | PersistDisplay, then RelaunchXbe(""), which requests the relaunch with the serialised store: the relaunch at the end of the game frame (OpenMA raises no structured exceptions). Since the stub sweep RelaunchXbe writes the App's store and asks for the relaunch itself; the App no longer requests a second one with a store the front end had not written. |
| `launch::store`, `launch::commandLine`, `launch::requestRelaunch` | (the singleton MA 0x00022660, XLaunchNewImage) | openma | the process's store and its "cmd" as the command line; the relaunch request. Tests. |
| `app_trace::note` | - | openma | the frames' steps for the order tests. |
| `app::GameScreen` (src/app) | - | openma | the host: the GameClock (Original mode at [Display] FrameCap 30; in lockstep while an input recording plays back, from the first drawn frame on, since the recorder reads its file when it is set (`app::timing::playbackLockstep`; it used to wait for the first game frame's FrameClock::Now, so with the frame cap off a machine-dependent number of drawn frames ran no game frame first), unless `OPENMA_DEBUG_DISPLAY_RATE`'s synthetic schedule gives the drawn frames' times), the file layer (D: the source's root, T: the user's data), the World's statics, the original's switches as the launch data's "cmd", the pictures outside drawn frames (at most 30000/1001 a second; after them the GameClock resumes from the last reading `frameClockNow` gave and the next drawn frame runs at most one game frame's time); the `OPENMA_DEBUG_GAME_TRACE` aid (a line per game frame: the application and game frames, the frame clock, the game time and step, the rand() state, the game RNG, player 1's position) and the frame-rate log (`OPENMA_DEBUG_FRAME_LOG`, game/app/FrameLog). |
| `App::midFrameClock` | `0x0001c5f0 FrameClock::Now` (as Timer::Tick reads it in blocking work) | openma | the host's mid-frame clock, `frameClockNow` (the game frame's reading and the real time since; the real clock without a host), through the input recorder; EnterFrontEnd, the modal dialog's own frames (MA 0x00085d20) and the entity error screen (MA 0x000ddca0) tick on it instead of a second (real) clock, whose readings the game frames' clock would have stepped back from (docs/framerate.md 3.7). |

## Not ported

| MA | Why |
| --- | --- |
| `0x00011490 App::HookContiguousMemory`, `0x000113e0`, `0x00011440` | they patch the kernel's MmAllocateContiguousMemoryEx and MmFreeContiguousMemory thunks to charge those blocks to the "OS" heaps; OpenMA has no contiguous memory (boot.md 2.3: the port drops this). |
| `0x000116e0` | atexit(flushall): the C runtime. |
| `0x00012a80` | the deleting destructor shared by three STLport exception classes (Class_2e851c, 2e8524, 2e852c) and Class_2f30e8: library (std::). |
| `0x000119d0` | STLport's node allocator's lock release (`*this = 0`), called after the free-list pushes: std::. |
| `0x00011240`, `0x00011810`, `0x000119a0`, `0x00011a00` | folded trivial bodies of other units' callers (a 4-byte copy for 0x00063de0 and 0x000648d0, `*this = b`, `return b`, a vector's byte size for 0x00062ff0): the callers' ports write them in place. |
| `0x00013dd0`, `0x002341d0 StaticInit_Object_35246c` | the -loadorder logger's map (0x0035246c, 100 buckets); the logger MA 0x00013c20 (filed with the STL code) is not ported, so nothing is constructed. |
| `0x00120240`, `0x002356f0 StaticInit_Object_388c20` | RoadDef::GetCached's cache (0x00388c20, MA 0x00120270, unit G13): G13's object, constructed with its owner. |
| `0x00011518`, `0x000117d8`, `0x000117eb`, `0x000119a8`, `0x00013936`, `0x000158b5` | not functions: NOP padding (bytes 0x90). |
| `0x0001aa48`, `0x0001ac42` | not G01's: unwind funclets inside XAPI functions (`mov ebx, [ebp-0x1c]` ... LeaveCriticalSection): the XAPI library, replaced. |

## Reassigned

| MA | To | Why |
| --- | --- | --- |
| `0x000111d0 SpriteBatch::Get` | E06 | the lazy Sprite2DMgr singleton (0x0035128c, MA 0x00048a20): E06's class, and the engine (E07, E08) calls it, which cannot call the game module. The game calls `Sprite2DMgr::get` directly. |
| `0x00011900 RenderHelper::Get` | E06 | the debug-shape helper singleton (0x00352488, MA 0x00048fa0), likewise (E08 calls it). |

## Calls into other units (pending stubs, `src/game/app/G01Pending.cpp`)

The file layer (StreamIO's open log,
ContentCache::Clear: missing from vfs), G08 (the loadouts' flag), G15 (the camera
manager, the cameras' debug values, the load log), G21, G33 (the campaign), G40/G41/N03 (the network:
what CD1Net does each frame and in the network modes; its object and the local game's session are G40's
`CD1Net`, called directly).
The terrain global (0x387d38, read by RenderScene and the error dialog's callback for
the terrain's size) is G17's `MATerrain::terrain`, called directly.
Each stub cites its target (or the class's constructor for a field). Since G01 landed, G02's MAGame
makes its transition screen with LoadingScreen directly. After wave 3 the stubs to E06 (the sprite
batch's quads and rectangles), G32 (the modal box, the HUD screen's QueueMessage) and G34 (the loading
bar's values), which nothing called any more or which now have their ports, were removed; the HUD
messages go to `MASingleHUDScreen::queueMessage` directly.

## Missing

| Original | Owner | What porting it needs |
| --- | --- | --- |
| Everything behind the pending stubs | G08, G15, G21, G33, G40, G41, N03 | the units that port the classes; `MA_PENDING(0x<address>` finds the callers. Until E06's text manager lands, App::Init stops at the game's Init (World::InitTextManager) and the game shows main's failed-Init picture. |
| `0x000242f0 StreamIO::EnableOpenLog`, `0x00024300 StreamIO::SetOpenLogCallback`, `0x00025d30 ContentCache::Clear` | vfs | the stream layer's open log and the content cache (files.md Missing). |

## Tests

`tests/game/app/test_app_frame.cpp`: GameSession::Frame's order drawing in place and apart, the paused
frame, the timer on the cadence, the time limit through EndOfGameLoop to the relaunch, the end-of-game
fade, the front end's pass and its break, Run's start. `test_loading_screen.cpp`: the progress, the draw
hook's total and interval, the backgrounds' lines, MAGame's transition screen. `test_app.cpp`: the App's
defaults, the HUD flag, HandleMessage, ActivateEntityCB, the static initialiser, main without a window,
the relaunch request, the command line, the debug options classes, the controller picture, the module
memory. `test_retail_app.cpp` (retail disc): Mission01's level file loaded as the front end's end does,
App::LoadLevel with the loading screen's hooks over the activation, then 30 GameSession::Frame game
frames on the cadence (967 ms of game time, 33 ms steps). `test_app.cpp` also checks that the
teardown leaves the process globals as a new process finds them. `test_retail_relaunch.cpp` (retail disc,
a hidden window): Mission01 booted with -m, relaunched as Restart Mission does and booted again: right
after the relaunch the sprite batcher and the debug-shape helper are attached to the new renderer only,
the glows' and Object3Ds' shared resources, MAGameState, the cameras' manager, the decal manager and the
modal hook are gone and the movie manager has the new sound manager; GameOptions finds each World's
settings entity; the relaunched session's 150 game frames are the first's (every entity, scene node and
random stream); and a relaunched front end opens the launch data's "menu_start" screen and removes it.
`tests/app/test_app.cpp`: the original's
switches on the application's command line. A short
window run with the retail disc (`--frames 120`) boots to main's failed-Init picture (the text manager
is pending) and exits cleanly.

## Review

Read again against the assembly in the unit's review: 0x00011010, 0x00011290, 0x00011380, 0x00011520,
0x00011720, 0x00011f40 with 0x00012000, 0x00012220, 0x00012540, 0x00012600 with its jump table
(0x00012814, 0x0001281c), 0x00012830, 0x00012df0, 0x00012f60, 0x00012fe0, 0x00013940, 0x000141f0,
0x000142a0, 0x000143d0, 0x00014570, 0x000148f0, 0x00014db0, 0x00014e30, 0x00015070, 0x00015140,
0x00015190, 0x00015420, 0x00015690, 0x000156f0, 0x00015800, 0x000159d0 with 0x00015a10, 0x00015ea0;
the pseudocode of 0x00011bb0, 0x00011eb0, 0x000122e0, 0x00012aa0, 0x00012ba0, 0x00012ed0, 0x000140e0
and 0x00015cf0. The float constants (10.0f 0x002e8548, 0.05f 0x002e854c, 255.0f 0x002e8518, 0.0f
0x002e83ac, 4.0f, 0.1f, 3.0f) and the strings the code looks up were read from the image. Two
findings: PlayMovieInComponent's declaration named its arguments the wrong way round (the code was
right), and G02's Game::InitProgressPreHook counted the entity's tree where the original counts its
library (fixed there, with a test).

Summary: 69 rows: 50 verified, 2 fixed, 10 deviation, 0 inferred, 0 open, 7 openma; 2 missing.
