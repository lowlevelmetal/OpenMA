# G02: the World and the game objects

Unit G02 of the port plan (wave 2): the World singleton, Game and MAGame, the level load, activation and
reshaping, the gameplay frame's Update and PostUpdate halves, respawns, level changes and restarts,
MAGameState's work budget, MAEntityLibrary, the multiplayer mission table, GlobalSettings, the game RNG and
the blob shadows. Sources: `src/game/world/` (namespace `ma::game`); tests: `tests/game/world/`.

Original ranges: 0x115e0-0x1168f, 0x116a0-0x116be, 0xc6cb0-0xcc05d, 0xcc0d0-0xcec45, 0xd2b30-0xd2bb3,
0xddca0-0xde1d4, 0xe9820-0xe98d2, 0x120660-0x1206b4, 0x1818d0-0x18225e, 0x235240-0x23527b; classes Game
(vtable 0x2f9d30), MAGame (0x2e8024), MAEntityLibrary (0x311014, 0x311004 at +4), MAGameState (0x311058).
Maps: gameobj.md 1-6, 9-12, 14, 16; boot.md 3.1, 4.2, 4.3, 6.5; files.md 8.2; numerics.md 8.

The engine and game systems the World and the Game drive are mostly not ported yet (sound, renderer, text,
fonts, effects, terrain, cameras, players, corporals, triggers, sound events). Their calls, and the reads
and writes of their objects' fields, go through the pending stubs of `G02Pending.h`, which return neutral
values: until E06 lands Game::Init stops at the text manager's step (then at the font manager's until
E06's SetLanguage answers), as the original stops when a subsystem cannot be made. Since wave 2's merge the
sound manager (E02), the renderer (E03), the physics body (E16), the corporal classes (G04) and the
sub-object modifiers (G22) are called directly; the World reaches G04's members on entities it holds as
MoeEntity through `EntityAccess.h` (each helper the class's own member; OpenMA: a stand-in of a subclass
not ported yet, or a corporal without a body before its activation, answers a neutral value). The level load, activation, reshaping, frame passes, deletes and unload run on the ported Moe
runtime with the classes not ported standing in as MoeEntity (retail test on Mission01).

## Functions

| OpenMA | MA | Verdict | Notes |
| --- | --- | --- | --- |
| `MAGame::MAGame` | `0x000115e0 MAGame::MAGame` | verified | Game's constructor, no transition screen (+0xc8). |
| `MAGame::~MAGame` | `0x00011600 MAGame::~MAGame`, `0x000116a0 MAGame::scalar deleting destructor` | verified | Game's destructor; the screen is not deleted here (it never outlives EndLevelTransition). |
| `MAGame::beginLevelTransition` | `0x00011610 MAGame::BeginLevelTransition` | verified | slot 11: a LoadingScreen of `menus\transition\transition.ggf` with flag 1 (G01's, which installs the activation pass's hooks). |
| `MAGame::endLevelTransition` | `0x00011670 MAGame::EndLevelTransition` | verified | slot 12: the screen's deleting destructor, +0xc8 cleared. |
| `World::World` | `0x000c8b90 World::World` | verified | every handle null, the "it" player -1, the ResourceCache at +0x58 (G27's, owned through a pointer); then one object of each of the 149 classes of the original's list constructed and destroyed at once, through the registry's factories (classes without a port are skipped). The ChatterBox heap the inlined operator new creates is the ChatterObj classes' (G30). |
| `World::~World` | `0x000cadc0 World::~World` | deviation | releases in the original's order; the file manager is the app's and is only let go (FileManager::Destroy, MA 0x00026840, has no singleton in vfs); the path solver 0x384984 is deleted through E17's MoeAStar::destroyInstance (the port left it alive until the review); the slip that clears bit 1 instead of bit 6 after the file cache is kept (no effect); the ResourceCache's scene trees are destroyed first (MA 0x000fcb10), while their scene (an effect node's destruction adds a holder node to it) and the renderer (whose shutdown deletes their meshes) exist, where the original destroys its embedded cache after the body (a use of freed objects that retail never reaches, since App::Run relaunches the XBE; OpenMA's relaunch and exit do). A level scene still up (OpenMA quits or relaunches during a session, so Game::UnloadLevel never ran) ends as UnloadLevel (MA 0x000ccec0) ends it: with the particle module's teardown byte (0x5253e0, E12's `NodeParticleEmitter::setTeardown`) set while the World has particles, kept until the particle module is deleted and then cleared, because the scene deletes the node-per-particle emitters' nodes itself; without it an effect node the scene deleted after its particles made its emitter destroy the freed nodes again (the crash at exit with `--frames` during Mission01). Retail test (G02Retail.WorldEndsALevelSceneWithParticleNodes, with a hidden window). |
| `World::tickCount` | `0x00016876 GetTickCount` (XAPI, replaced) | deviation | the game's one GetTickCount (App's timed overlay, MASingleHUDScreen's status, MABuilding's flicker, GameRandom's seed, CD1Net's local seed): the steady clock's milliseconds; while an input recording plays back (the original's /Si, `OPENMA_DEBUG_INPUT_PLAYBACK`), the recording's frame clock (FrameClock::Now, also seconds since boot) in milliseconds, so that a playback seeds the game RNG and flickers the same way at every run (the original's playback replaced only FrameClock). Test (WorldClock). |
| `World::get`, `World::instance` | `0x000cb000 World::Get` | verified | lazy singleton 0x384978. |
| `World::destroy` | `0x000cb420 World::Destroy` | verified |  |
| `World::initFileCache` | `0x000c6d90 World::InitFileCache` | deviation | the given cache, or a `vfs::FileCache` (the original's cache-disabled case: packed archives are read in place), bit 6. |
| `World::mountCoreArchives` | `0x000c7710 World::MountCoreArchives` | deviation | the given file manager, or the app's (`World::setFileManager`, standing in for FileManager::Get/Create); `D:\Movies.mgf` then `D:\Text.mgf` added; bit 1. SetFlag4(0) and InitPools(0, "\") are the vfs FileManager's defaults. |
| `World::initTextManager` | `0x000c6ef0 maybe_World::InitStep3` (renamed InitTextManager) | fixed | assembly read: the language first (GetGameLanguage when 0), the text manager (+0x50, E06 pending) made when missing, then TextManager::SetLanguage (MA 0x0021ca10: true for a language 1..4), whose answer is returned (the port answered whether a text manager existed until the review). |
| `World::initRenderLink` | `0x000c6cb0 maybe_World::InitRenderLink` | verified | the given renderer or Renderer::GetChecked (bit 2). OpenMA: the renderer is given the World's file manager (its texture, material and mesh managers read through it; the original's file layer is a singleton). |
| `World::initScene` | `0x000c7e50 maybe_World::InitScene` | verified | an LQTSDS at the origin, side 4096 (0x45800000), 8 levels (+0x18, E18) and a SceneMgr on the renderer (+0x14, E07), bit 3; shut down, the level-scene byte cleared, BeginLevelScene. |
| `World::initFX` | `0x000c7510 World::InitFX` | verified | the "mgFX" heap (0x3683f4) and the mgFX manager (+0x1c, unit E11, given the World's file manager: OpenMA), ParticleModule (+0x94) and StdCtrlModule (+0x90, unit E12's) registered as kinds 1 and 0; bit 0. |
| `World::initSound` | `0x000c7790 Game::InitSound` (ECX is the World: renamed World::InitSound) | verified | a SoundMgr, Init(0), Doppler factor 0.33f (0x3ea8f5c3), bit 4; deleted when Init fails. OpenMA: the SoundMgr is first given what the original's Init asked the system for (unit E02's `setMixer`, `setFileManager`, `setXboxAudioConfig`, from `World::setSoundOutput` and the World's file manager); without a mixer Init fails as DirectSoundCreate would. |
| `World::initFontManager` | `0x000c6e20 maybe_World::InitStep8` (renamed InitFontManager) | fixed | assembly read: the given font manager or a new one (+0x30, bit 5), then MA 0x0021ca10 SetLanguage on it, whose answer is returned and ends Game::Init when false (the port ignored it until the review). |
| `World::initFonts` | `0x000c7930 World::InitFonts` | verified | assembly read: `\fonts\ArialReg20.mgfont` and a text writer (+0x54) with the font, the colour table 0x34fff0 (four 1.0f: white), 0x7b490(1), scale {1, 0, 0, 0.01}, 0x7b450(1, 2); the font released (its slot 3). |
| `World::loadStringTables` | `0x000c7a70 World::LoadStringTables` | verified | tables 0-3 (`frontend.mgtext`, `persistent.mgtext`, `level%02d.mgtext`, `mplevel%02d.mgtext`) loaded once or released; 4 or no text manager fails. |
| `World::beginLevelScene` | `0x000c76a0 maybe_World::BeginLevelScene` | verified | SceneMgr::Init on the SDS, the byte +0x40, fog 0xff3c3c50 from 30 to 200, fog and shadows on. |
| `World::endLevelScene` | `0x000c6cf0` (unnamed; OpenMA: EndLevelScene) | verified | SceneMgr::Shutdown, +0x40 cleared. |
| `World::loadGlobalLibraries` | `0x000c8100 World::LoadGlobalLibraries` | verified | `\Templates\GlobalEntities.wdf` (+0x04) and `\Templates\WindowTable.sdf` (+0x08) with UID-map lookups on; the ChatterBox database (unit G30's ChatterBox): `\Sound\SFX.cbx` as root with Music, MusicB, MusicC appended, wav paths localised, event map built; with a sound manager the wave banks SFX, SFX_<language>, Music, MusicB, MusicC. |
| `World::preloadShardMesh` | `0x000c7870 World::PreloadShardMesh` | verified | the renderer's mesh loader (slot +0x24) on Shard01.mesh into +0x2c (E03's FindMesh, slot 9; the mesh manager E04; FindOrLoadByCrc finds it by content CRC; OpenMA: a World without a renderer loads none). |
| `World::installSceneRendererHelper` | `0x000c6d10` (unnamed; OpenMA: InstallSceneRendererHelper) | verified | a 0xc-byte helper (MA 0x00116990, unit G30's BlobShadowHandler) given to SceneMgr::SetSceneRendererHelper. |
| `World::loadMpMissionTable` | `0x000cb830 MPMissionTable::Load` (ECX is the World: renamed World::LoadMpMissionTable), `0x000cb6c0 maybe_MAMultiplayMissionTable::MakeEntry` | verified | the table (+0x34) emptied and refilled from `Multiplay\MissionEntryTable.ini` (rows by fmt::readMissionEntryTable, the same sscanf rule): path `\Multiplay\` + file, title and description texts (" " without a description), game type 1-12 or 0. Retail test. |
| `std::vector<MpMissionEntry>` | `0x000c80b0`, `0x000c8720`, `0x000c88e0`, `0x000c8910`, `0x000c8990`, `0x000cb200`, `0x000cb338` (its unwind funclet), `0x000cb370`, `0x000cb7e0` | verified | STLport's vector of the 0x28-byte entries (copy, fill, insert, erase, free); std::vector. |
| `World::hasMpMissionOfType` | `0x000c7d80` (unnamed) | verified | any entry with the game type (the network menus). |
| `World::loadMTBCB` | `0x000c7890 World::LoadMTBCB` | verified | a corporal not directly under a spawner loads its MTB (MACorporal::LoadMTB(0, 0), G04's). |
| `World::loadAllMTBs`, `World::loadMTBsInTree` | `0x000c7f60 World::LoadAllMTBs`, `0x000c7f80 World::LoadMTBsInTree` | verified | post-order. |
| `World::attachWeaponLoadoutCB` | `0x000cb070 World::AttachWeaponLoadoutCB` | verified | assembly read: through the entity's own library; the loadout from the template (+0xb8) unless an MAWeaponLoadout child exists; each MAWpnGrpRef's group (+0x74) with +0x7c, +0x80, +0x78 copied to +0xa8, +0xb0, +0xac, appended; its barrel (+0xa0) appended, or the group unlinked; MTBs of the loadout; the loadout appended. |
| `World::attachWeaponLoadouts`, `World::attachWeaponLoadoutsTree` | `0x000cb680 World::AttachWeaponLoadouts`, `0x000cb6a0 World::AttachWeaponLoadoutsTree` | verified | post-order. |
| `World::spawnTemplate` | `0x000cb450 World::SpawnTemplate` | deviation | InstantiateByUID, scene nodes, loadouts, activation (ActivateEntityCB pre-order) and sub-object binding, with the nesting count 0x3849b8 as the original moves it; the development profiling (stopwatch, the 2 ms breakpoint, the class-name print) and the reset of ActivateEntityCB's timing totals (read only by that profiling) are not ported. |
| `World::bindSubObjectCB` | `0x000c7fa0 maybe_World::BindSubObjectCB` | deviation | assembly read: a MoeSubObject binds its first child's slot-29 node (G22's MAModSubObject::node; OpenMA: a stand-in of a modifier class not ported yet has none) when the node has no owner; otherwise the child's description or (without one) its slot 21 is read and dropped: the port calls slot 21 only on modifiers. |
| `World::bindSubObjects` | `0x000c8090 World::BindSubObjects` | verified | post-order. |
| `World::postLoadLevel`, `Game::postLoadLevel` | `0x000cbbc0 World::PostLoadLevel` (ECX is the Game: renamed Game::PostLoadLevel) | verified | RemoveRedundantEntities, FlattenGroups, BuildNoIterationList on the level library. |
| `World::removeRedundantEntityCB` | `0x000c7b50 World::RemoveRedundantEntityCB` | verified | an MAModSubObjectEffect with +0xf1 goes when an MAEnvironment exists and the environment flag 0x387d0c is clear; under an exact MASpawner, the references and loadouts of its corporal templates go. |
| `World::removeRedundantEntities` | `0x000c8030 World::RemoveRedundantEntities` | verified | pre-order. |
| `World::flattenGroup` | `0x000c7c20 World::FlattenGroup` | verified | assembly read: the group marked; for each child: flatten it, then read its next sibling, then append it to the group's parent. Test. |
| `World::flattenGroupCB`, `World::flattenGroups` | `0x000c7c80 World::FlattenGroupCB`, `0x000c8060 World::FlattenGroups` | verified | pre-order. |
| `World::noIterationCB` | `0x000c6fc0 World::NoIterationCB` | verified | roads, road groups and group sets move under the list; corporals per gameobj.md 4.5 (MACloud and qualifying strict subclasses stay; not collidable, no bit 30, neither powerup nor building: the node kept static (flag bit 19 cleared, owner cleared) and the entity deleted; else moved). Test, retail test. |
| `World::noIterationFilter` | `0x000c6f70 World::NoIterationFilter` | deviation | not into MASeldomIterate, MAModifierHolder, MANoIteration; OpenMA also treats a stand-in for these classes as the class (until G20 lands the list World creates is a stand-in, and descending into it would move its children to its end forever). |
| `World::buildNoIterationList` | `0x000c8350 World::BuildNoIterationList` | verified | the first MANoIteration of the tree, or a new one ("No Iteration list", a new UID, appended to the root, entered in the UID map); then the pre-order walk. |
| `World::attachModifierTree`, `bindModifierTargetCallback`, `resetModifierCallback` | `0x000c7cb0 World::AttachModifierTree`, `0x000c6ec0 World::BindModifierTargetCallback`, `0x000c7190 World::ResetModifierCallback` | verified | the reference names the corporal (+0xc0 of the corporal names it) and is appended; sub-modifiers target the corporal; optional activation stopping at the first failure (0x384974). |
| `World::removeModifiersUnderNode`, `removeModifierUnderNodeCB` | `0x000c8010` (unnamed), `0x000c78d0` (unnamed) | verified | assembly read: post-order over the first argument (MechArmor::DestroyArmLocation's mech; ECX, the World, is unused), nothing without a node; a sub-modifier whose bound node (+0xb4) is the node or below it (scene-node parents, +4) is deleted. |
| `World::reportError` | `0x000c71b0 World::ReportError` | deviation | the callback (+0x9c) gets the text; the caller formats it (the original vsnprintf-s into 2048 bytes). |
| `World::getText` | `0x000cb1e0 World::GetText` | verified | TextManager::GetString (E06 pending). |
| `World::postAppMessage` | `0x000c7e30` (unnamed) | verified | AppBase::instance()->handleMessage(0, a, b) when there is an application. |
| `World::playYouAreIt` | `0x000c73c0 MPGame::PlayYouAreIt` (ECX is the World: renamed World::PlayYouAreIt) | verified | +0x44 = player; a local player hears "MPVO-youareit" unless the last one plays (0x38497c); with refill, state 3 and an MAMech's six armour locations to maximum, the arm bytes cleared when arms 3 and 2 live. |
| `World::clearItPlayer` | `0x000c73b0` (unnamed) | verified | +0x44 = -1. |
| `World::trackItPlayerStats` | `0x000c8790` (unnamed) | verified | the "it" player's vehicle becomes objective 0 of the mission state (G27's `MissionState::trackItVehicle`). |
| `World::pickRandomPlayer` | `0x000c7db0 maybe_MAGame::PickRandomPlayer` (ECX is the World: renamed World::PickRandomPlayer) | verified | network host only; `crtRand() % players` until a player that can be "it" (+0xc3), then the net hook's slot 11. The shared CRT stream (PLAN 4.3). OpenMA returns on an empty player table (the original divides by zero). |
| `World::net*` wrappers | `0x000c7210`, `0x000c7240`, `0x000c7260`, `0x000c7270`, `0x000c7290`, `0x000c72a0`, `0x000c72b0`, `0x000c72d0`, `0x000c72f0`, `0x000c7310`, `0x000c7330`, `0x000c7350`, `0x000c7370`, `0x000c73a0` (unnamed) | verified | without the net hook (+0x48) false/0/nothing (and without an entity for slots 2, 3); otherwise the CD1Net interface's slots 2, 3, 1, 14, 16, 15, 10, 12, 9, 8, 6, 5, 4, 18. The hook's argument lists follow the implementations' (G40 confirms them). |
| `World::setHudVisible` | `0x000c7390 Game::SetHUDVisible` (ECX is the World: renamed World::SetHudVisible) | verified | the +0x4c hook's slot 1, its argument passed on (a tail jump): the HUD screen's SetVisible (MA 0x00082d90, unit G32, which also gave the hook its real slots). |
| `World::firstAllowedMech` | `0x000c8440` (unnamed) | deviation | the header root's allowed mechs (+0x98), the two locked mechs 0x6e2e and 0x7b92 removed unless the profile unlocked them (+0x95); the first. OpenMA answers 0 for an empty list (the original reads past it). |
| `World::adjacentAllowedMech`, `adjacent` | `0x000c8560` (unnamed), `0x000c7d30` (unnamed) | verified | the entry after or before the current one, 0 at the ends or when absent. |
| `World::showEntityInitErrors` | `0x000ddca0 World::ShowEntityInitErrors` (ECX is the load log, MA 0x000ddc10's object) | deviation | assembly read: pages of the failed entities with the original's texts, colours, line spacing (the options line 1.5 lines lower: 0xbfc00000; records from half a line below, up to y 0x186) and keys (Start 4, Back 5, A 8, pressed this frame); Back returns false instead of closing the log and exit(2); without an input layer it returns at once. Its Timer::Tick(0) reads the mid-frame clock (`App::midFrameClock`: FrameClock::Now through the input recorder), as the original's reads FrameClock::Now: the game frames' clock and the real time since, not a second clock (docs/framerate.md 3.7). |
| `GameRandom::get`, `GameRandom::instance`, `GameRandom::destroy` | `0x000c74a0 GameRandom::Get` | verified | lazy singleton 0x384980. |
| `GameRandom::GameRandom` | `0x00120660 GameRandom::GameRandom` | deviation | MTRandom seeded 4357, then Seed(GetTickCount()): OpenMA seeds from `World::tickCount` (the steady clock's milliseconds, or an input recording's clock while one plays back), or from `OPENMA_DEBUG_SEED` / a test override. |
| `GameRandom::~GameRandom` | `0x001206c0` (filed under G13 by the plan; GameRandom's destructor) | verified | the singleton cleared. |
| `Game::Game` | `0x000cc0d0 Game::Game` | verified | MoeSystem, the header library (+0x08), the music controller (+0x88, unit G30's MusicController, embedded), CreateLevelLibrary, mask |= 0x3f, divisor 0x387ae0, +0x78, path DB, allocation serial and blob-shadow state cleared, 0x387ad4 = this. Test. |
| `Game::~Game` | `0x000cba90 Game::~Game`, `0x000cc170 Game::ScalarDeletingDtor` | fixed | the shadow texture released (its slot 10 through E03's abstract mgTexture, MA 0x0003c500 mgD3DTexture's Release (E04); the port only forgot it until the review), music controller (its destructor is the shared no-op MA 0x000117e0), header library, MoeSystem. |
| `Game::createLibrary` | `0x000cbb20 Game::CreateLevelLibrary` | verified | slot 8: a new MAEntityLibrary, also World+0x98. |
| `Game::init` | `0x000cc190 Game::Init` | fixed | slot 3: the World's steps in order, the first failure ending it (InitFontManager's answer included: the port ignored it until the review); the saved volumes (defaults 0xcf3c, 0xe79d, 0xcf3c written back when missing) to channels 0, 2, 1; fonts; MovieManager::Get; string tables 1 then 0 (load). |
| `Game::shutdown` | `0x000cbba0 Game::Shutdown` | verified | slot 4. |
| `Game::loadCommonData` | `0x000cc2d0 Game::LoadCommonData` | verified | slot 9. |
| `Game::updateEntityTree` | `0x000cc380 Game::UpdateEntityTree` | verified | x87 review: no float operation; the "simd" tag is three PREFETCH hints (decoded as hint NOPs) on the next sibling at +0, +0x20, +0x40, with no effect. Pre-order, +0x35 prune, next sibling read first. Test. |
| `Game::execute` (`Game::update`) | `0x000cc3f0 Game::Update` | verified | slot 5: false without a root; music, MAGameState BeginFrame, frame counter and the dead stagger flags, the default camera's position, the Update pass (bit 4), SceneMgr::Update(timeMs) (bit 8 clear), RefreshTrackedNodeFlags, particles (bit 10 clear: mgFX::Manager::Update, unit E11; OpenMA skips it without a manager), the profiler marks and FrameHashTable calls in place. The Execute-callback counters 0x3685cc/0x3685d0 and MoeClassInfo::ResetCounters (both profiling only) are not reproduced. Test, retail test. |
| `Game::executePassFilter` | `0x000cc300 Game::ExecutePassFilter` | verified | Test. |
| `Game::postUpdate` | `0x000ceb30 Game::PostUpdate` | verified | slot 10: Execute pass (bit 5; ExecutePassFilter with bit 0), dispatch, the two limiters (G21 pending), then FlushPendingDeletes, RestartLevel(-1, 0) on a level change, ProcessRespawnRequests; the pause skips the first and last parts. Test, retail test. |
| `Game::reset` (UnloadLevel) | `0x000ccec0 Game::UnloadLevel` | fixed | slot 6: unloading flag, camera reset, the unload walk, MoeSystem::Reset, path DB, decals deleted and the DecalMgr destroyed, MAGameState deleted, the resource cache cleared, the level scene ended (with E12's emitter teardown byte 0x5253e0, NodeParticleEmitter::setTeardown, set around it when the World has particles: the port left it out until the review), the leak report when more than one block survives since InitLevel. Retail test. |
| `Game::beginLevelTransition` (InstallInitHooks) | `0x000ccda0 Game::InstallInitHooks` | verified | slot 11. |
| `Game::endLevelTransition` (RemoveInitHooks) | `0x000cc580 Game::RemoveInitHooks` | verified | slot 12. |
| `Game::initProgressPreHook` | `0x000cc840 Game::InitProgressPreHook` | fixed | the total counted once, by CountTree (MA 0x0006bbe0) on the entity's library (+0x68) read as an entity, as the assembly shows (LoadingScreen::countLibraryTree; the port first counted the entity's own tree; found in G01's review, test); Clear(0x17, 0, 1.0, 0), BeginScene, the bar, EndScene, 2D flush, Present (the renderer is E03's; the 2D flush E06, pending). |
| `Game::initProgressPostHook` | `0x000cbc20 Game::InitProgressPostHook` | verified | done + 1 clamped to [0, total]; percentage, -1 without a total. Test. |
| `Game::drawInitProgressBar` | `0x000cc750 Game::DrawInitProgressBar` | verified | red 640x480, green (220, 240, 2 * percent, 16), white frame 200x16. |
| `Game::loadLevelFile` | `0x000ce460 Game::LoadLevelFile` | verified | template library = the global one, Clear(false), LoadRoot; MARoot's mission fields (G27's `MARoot::headerOf`) to GameOptions (its setters, the briefing and title texts' MA 0x000e50e0 and 0x000e50f0 among them) and the path. Retail test. |
| `Game::loadMissionHeader` | `0x000ce2c0 Game::LoadMissionHeader` | verified | the header library with the first-entity-only flag; the root kept (+0x78); the same copies plus 0xe5290 and the allowed mechs (twice, as the original). Retail test. |
| `Game::initLevel` | `0x000cccd0 Game::InitLevel` | verified | content cache on (vfs has none: pending), BeginLevelScene, MTBs, loadouts, the activation pass (InitEntityCB phase 1 with ExecuteEnabledFilter, 0x387aed around it), sub-objects, the roads joined (`linkRoads`, G13), the three requests cleared, BlobShadow::Init, the allocation serial, content cache off and cleared. Retail test. |
| `Game::restartLevel` | `0x000ce5d0 Game::RestartLevel` | verified | gameobj.md 10 as the code has it: a failed reload ends without the camera re-init. OpenMA skips the carried entity's reinsertion when the new level's player has no vehicle (the original faults). Retail test (level change). |
| `Game::requestLevelChange` | `0x000ce8f0 Game::RequestLevelChange` | verified |  |
| `Game::spawnPlayerVehicle` | `0x000cd6b0 Game::SpawnPlayerVehicle` | verified | gameobj.md 4.5; the rumble stop through the app's input layer. OpenMA returns null when the spawn fails (the original faults). |
| `Game::applyPlayerWeaponLoadout` | `0x000cc590 Game::ApplyPlayerWeaponLoadout` | verified |  |
| `Game::consumePlayerLife` | `0x000cbc70 Game::ConsumePlayerLife` | verified | multiplayer clears RespawnSpot and ReloadMsn; single player copies the level's settings entity and spends a life (out at < 1). |
| `Game::requestRespawn` | `0x000ccaa0 Game::RequestRespawn` | verified | out of lives: GameOptions +0x11c = 1; else the bit and the record (modes 0, 2, or ComputeRespawnPoint). |
| `Game::computeRespawnPoint` | `0x000cc8f0 Game::ComputeRespawnPoint` | verified | x87 review (assembly): radius = (float)(RandomDistance * 0.5f); angle = (float)((double)index / players * 6.2831855f) as SinCos's argument; x = (float)(pos.x + (r*sin + cos*0)), z = (float)(pos.z + (r*cos - sin*0)) with r, sin, cos as floats and the sums unrounded; offsets added with a store each; heading (float)(orientation * 57.295776f). SinCos is ulp-level (FSINCOS). |
| `Game::processRespawnRequests` | `0x000ce930 Game::ProcessRespawnRequests` | verified | respawn time (float)gameTime, death position; mode 0 at the death place, 1 at the record (body positions +0x04, +0xd0, heading +0x30, +0xfc, node position and Euler rotation heading * 0.017453292f, transforms updated), 2 reloads and returns without clearing the mask. |
| `Game::getSpawnPoint` | `0x000cc8c0 Game::GetSpawnPoint` | verified |  |
| `Game::isSpawnPointOccupied` | `0x000cd950 Game::IsSpawnPointOccupied` | verified | radius at least 10 (ordered); the World's SDS sphere query; an owner that is an MAMech with +0x88. |
| `Game::pickTeamSpawnPoint` | `0x000cdac0 Game::PickTeamSpawnPoint` | verified | team 0 or the mech's team; free ones first (radius RandomDistance * 0.5f), then any; the game RNG's `next() % count`. OpenMA skips a spawn point that no longer resolves (the original faults). |
| `Game::replaceSetMemberCB` | `0x000cbbf0 Game::ReplaceSetMemberCB` | verified |  |
| `Game::preserveEntityCB` | `0x000cc630 Game::PreserveEntityCB` | verified | flag 0x8000, out of the UID map, file UID = UID. |
| `Game::reinsertEntityCB` | `0x000cc650 Game::ReinsertEntityCB` | verified |  |
| `Game::unloadEntityCB` | `0x000cc6b0 Game::UnloadEntityCB` | verified | assembly read: the trigger test is of the reference's parent; a precipitation's node is detached and added to the scene root. |
| `Game::unloadContinueFilter` | `0x000cbc10 Game::UnloadContinueFilter` | verified |  |
| `Game::musicController` | `0x000cbdc0` (unnamed; OpenMA: GetMusicController) | verified | Game+0x88. |
| `Game::renderPlayerHUDs` | `0x000d2b30 Game::RenderPlayerHUDs` | verified | local players' HUDs draw (MAPlayer +0xf4, MAPlayerHUD slot 7, unit G14: called directly since G14 landed) while the first corporal child has HP; 0x34bd5c is 1. |
| `Game::refreshTrackedNodeFlags` | `0x000e9820 maybe_Game::RefreshTrackedNodeFlags` | verified | the list 0x387e08/0x387e0c lives here (`game_state::trackNode`); MACorporal (G04, MA 0x000e9e50) fills it. |
| `BlobShadow::init` | `0x000ccc00 BlobShadow::Init` | verified |  |
| `BlobShadow::setShadowTypeCB` | `0x000cbd30` (unnamed) | verified |  |
| `BlobShadow::setReceiveTypeCB` | `0x000cbcd0` (unnamed) | verified |  |
| `BlobShadow::findShadowLight` | `0x000ccba0` (unnamed) | verified | the first active child of the root that is a visible light of kind 2. |
| `BlobShadow::render` | `0x000ce220` (unnamed) | verified | drawing only. |
| `BlobShadow::render(alpha)`, `drawSpots`, `buildRecords` (the alpha) | (OpenMA, PLAN 4.11) | openma | a drawn frame between game frames passes its blend alpha and the spots follow the casters' blended world positions (SceneNode::drawWorld); alpha 1, the default and the Original 30 Hz mode, is the original's drawing. The SDS gathering uses the current state. Added in review; untested until E13 lands (the terrain stubs give no records; the light and camera nodes are E10's, read directly since it landed). |
| `BlobShadow::gatherCasters` | `0x000cde00` (unnamed) | verified | assembly read (float stores and the half-distance centre, radius 0.625f * distance). |
| `BlobShadow::collectCasters` | `0x000cdd60` (unnamed) | verified |  |
| `BlobShadow::drawSpots` | `0x000ce1a0` (unnamed) | verified |  |
| `BlobShadow::buildRecords` | `0x000cdf20` (unnamed) | fixed | assembly read: the inverse sizes as floats, the height test on the unrounded difference then the rounded one, the fade t in x87, sizes stored as floats, colours by `_ftol2` of `(to - from) * t + from`, alpha `_ftol2((1 - t) * 96)`, near alpha 0x60. The near look is taken when the height is at most the minimum, ordered (`test ah,0x41; jp`): a NaN takes the blend; the port had the opposite NaN polarity until the review. |
| `BlobShadow::constructQueryScratch` | `0x00235240 StaticInit_Object_387c08`, `0x000cd1e0` | verified | slot 139: 512 null entries. |
| `BlobShadow::constructRecords` | `0x00235260 StaticInit_Object_387c14`, `0x000cd290` | verified | slot 140: 512 zero records. |
| `std::vector<BlobShadowRecord>` | `0x000ccdd0`, `0x000cce20`, `0x000ccfc0`, `0x000cd040`, `0x000cd0c0`, `0x000cd100`, `0x000cd190`, `0x000cd500`, `0x000cd691` (its unwind funclet) | verified | STLport's vector of the 0x1c-byte records and of pointers; std::vector. |
| `GlobalSettings::read` | `0x000cbdd0 GlobalSettings::Read` | deviation | the layout of files.md 8.2 (signature, 0x24, payload); the console-keyed signature (XCalculateSignature, flag 1) cannot be made, so OpenMA signs with its own checksum; the storage is the app's (settings.md: openma.ini [Audio]). Test. |
| `GlobalSettings::write` | `0x000cbeb0 GlobalSettings::Write` | deviation | as Read. Test. |
| `GlobalSettings::getVolumes` | `0x000cbf60 GlobalSettings::GetVolumes` | verified | cache 0x387aec / 0x3849c8. Test. |
| `GlobalSettings::setVolumes` | `0x000cbfb0 GlobalSettings::SetVolumes` | verified | Test. |
| `MAEntityLibrary::MAEntityLibrary` | `0x001818d0 MAEntityLibrary::MAEntityLibrary` | verified | +0x70 = MoeHash::HashName("CSubObjectNode"). |
| `MAEntityLibrary::~MAEntityLibrary` | `0x00181940 MAEntityLibrary::~MAEntityLibrary`, `0x00181990 MAEntityLibrary::ScalarDeletingDtor` | verified |  |
| `MAEntityLibrary::onEntityRemoved` | `0x00181960 MAEntityLibrary::OnEntityRemoved` | verified | the same code as MoeEntityLibrary's (MA 0x0006c170): calls it. |
| `MAEntityLibrary::onEntityLoaded` | `0x001819b0 MAEntityLibrary::OnEntityLoaded` | verified | an exact MoeSubObject takes a non-empty "SceneNode" string (E16's MoeSubObject::setName). |
| `MAEntityLibrary::remapClassId` | `0x00181970 MAEntityLibrary::RemapClassId` | verified | CSubObjectNode becomes MoeSubObject. |
| `MAGameState::get` | `0x000cbff0 MAGameState::Get` | verified |  |
| `MAGameState::MAGameState` | `0x00182030 MAGameState::MAGameState` | verified | radius 500, MTRandom 4357, 10000 at +0x9f0, the AI stopwatch reset, 0x389398/0x389399 set, the difficulty table. Test. |
| `MAGameState::~MAGameState` | `0x001821b0 MAGameState::~MAGameState`, `0x00182240` (scalar deleting) | verified |  |
| `MAGameState::clearInstance` | `0x00181b40 MAGameState::ClearInstance` | verified |  |
| `MAGameState::beginFrame` | `0x00181ac0 MAGameState::BeginFrame` | verified | the AI and Execute stopwatches (B01) reset, the counters cleared. Test. |
| `MADifficulty::getScale` | `0x00181b00 MADifficulty::GetScale` | verified | Test. |
| `MAGameState::rescheduleCollision` | `0x00181ba0 MAGameState::RescheduleCollision` | verified | assembly read: base = (float)(gameTime + interval) (spilled); RandMod(5) as unsigned (FILD + 2^32 when negative); (u * interval * 0.1f + base) rounded once. |
| `MAGameState::rescheduleAI` | `0x00181b50 MAGameState::RescheduleAI` | verified | assembly read (review): the same instructions as 0x00181ba0 on +0x178/+0x17c (base spilled as a float, RandMod(5) unsigned, one rounding at the store). Test. |
| `MAGameState::isNearActiveCamera` | `0x00181bf0 MAGameState::IsNearActiveCamera` | verified | assembly read: a mover's slot-42 range replaces the radius only when greater; d2 = (dz*dz + dy*dy) + dx*dx unrounded; max(range, radius) with the radius only when strictly greater; d2 < m*m ordered. |
| `MAGameState::shouldUpdateAI` | `0x00181d30 MAGameState::ShouldUpdateAI` | deviation | assembly read (now as a float, the stagger (float)(slot * 0.0333f + now), `_ftol2(interval * 30.030029f)` (0x311050 is 0x41f03d80; the port had the literal 30.03f, 0x41f03d71, which gives one slot fewer for intervals such as 0.09990001f: fixed in review, test), the due test !(now >= next)); takes a view of the brain's fields (MAAIBrain, G11) instead of the brain. |
| `MAGameState::isCollisionDue` | `0x00181e70 MAGameState::IsCollisionDue` | verified | assembly read: +0x11c zero, bits 13 and 8, the 500 radius, MAMech slot 58, then next <= gameTime ordered. |
| `MAGameState::shouldProcessCollision` | `0x00181ef0 MAGameState::ShouldProcessCollision` | fixed | assembly read: the stagger (float)(slot * 0.0333f + gameTime) when +0x118 is 0.0f (ordered equality), slot reset at `_ftol2(interval * 30.030029f)` (0x41f03d80; the port had 30.03f, 0x41f03d71, until the review). |
| `MAGameState::shouldSyncVisual` | `0x00181f80 maybe_MAGameState::ShouldSyncVisual` | verified |  |
| `MAGameState::forgetEntity` | `0x00181fe0 maybe_MAGameState::ForgetEntity` | fixed | Fixed with unit G29: the tracked vector (+0x9e4) holds UIDs, not pointers: 0x107430 (from MAMover::Activate) appends +0x28, 0x1682d0 (unit G29) forgets by +0x28 and MAAIBrain::GatherTargets (0x18c0d0) looks each entry up with FindByUID. Test. |
| `MACorporal::setFlag12` | `0x000cec00` (unnamed; OpenMA: MACorporal::SetFlag12) | verified | assembly read: bit 12 of the corporal's flags (+0x9c) set to the argument's low bit; called by MAModSubObjectMoeEFX::Update (G23) and MAPowerupDrop::SpawnPowerups (G21). A MACorporal method emitted among the Game's code: ported here (G04's port did not take it), MACorporal's member since G04 landed (defined in `CorporalFlags.cpp`). Added in review. |
| `registerG02` | (the static initialisers of slots 139 and 140) | openma | G02.regunit. |

## Reassigned or not a function

| MA | Owner | Notes |
| --- | --- | --- |
| `0x000cec20` | unit G04 (MACorporal) | MACorporal's slot 5 SetCollidable (MoeEntity::SetCollidable, then the scene node's, both levels): shared by 20+ MACorporal-derived vtables; G04 declares the class's virtuals and ports it (its MACorporal::setCollidable cites this address). |
| `0x000cbd2e` | not a function | NOP padding between 0x000cbcd0 and 0x000cbd30 (bytes 0x90). |

## Foundation and other units' functions this unit touches

E15's MoeSystem, MoeEntityLibrary, the traversals, MoeMsgQueue; E07's SceneMgr and SceneNode; E18's
LQTSDS; E01's FrameHashTable, the heaps' block counts and DBNodeDB; B01's stopwatches; core's MTRandom,
crtRand, Timer, Transform, sinCos and ftol; vfs's FileManager, FileCache and StreamIO; fmt's
readMissionEntryTable; input's InputLayer and Rumble.

## Missing

| Original | Owner | What porting it needs |
| --- | --- | --- |
| Everything behind the pending stubs (`G02Pending.h`) | E06, E13, G03, G05, G08, G09, G13, G15, G18, G21, G40 | the units that port the classes: each stub cites the target's address (or the class constructor for a field), so `MA_PENDING(0x<address>` finds the callers. |
| `0x00024590 FileManager::SetContentCacheEnabled`, `0x00025d30 ContentCache::Clear` | vfs (files.md Missing: the content cache) | stubs in G02Pending.cpp until vfs has a content cache. |

Summary: 134 rows: 111 verified, 8 fixed, 13 deviation, 0 inferred, 0 open, 2 openma; 2 missing.
