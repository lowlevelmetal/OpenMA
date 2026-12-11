// The game session (MA 0x00015420 App::GameSession, MA 0x00015190
// App::LoadLevel, MA 0x000148f0 GameSession::Frame, MA 0x00012fe0
// App::EndOfGameLoop; local/re/maps/boot.md 4.2-4.5, gameobj.md 5, 11, 12;
// files.md 7).
#include "core/LaunchData.h"
#include "core/StringUtil.h"
#include "core/X87.h"
#include "engine/bootstrap/Registry.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/FrameHashTable.h"
#include "engine/core/GameTimer.h"
#include "engine/core/Memory.h"
#include "engine/gogui/GoGuiDispatch.h"
#include "engine/gogui/GoGuiManager.h"
#include "engine/moe/MoeEntity.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/moe/MoeSystem.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/SceneNode.h"
#include "engine/sound/SoundMgr.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "game/app/App.h"
#include "game/app/AppSingletons.h"
#include "game/app/G01Pending.h"
#include "game/app/Launch.h"
#include "game/app/LoadingScreen.h"
#include "game/audio/ChatterBox.h"
#include "game/camera/CameraManager.h"
#include "game/camera/LoadLog.h"
#include "game/frontend/FrontEnd.h"
#include "game/frontend/MACampaignManager.h"
#include "game/frontend/MAFrontEndManager.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/frontend/MASingleHUDScreen.h"
#include "game/mech/MAMech.h"
#include "game/mission/ArtTestEntity.h"
#include "game/mission/MARoot.h"
#include "game/mission/MissionState.h"
#include "game/mission/ResourceCache.h"
#include "game/net/CD1Net.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/weapons/MAWeaponLoadout.h"
#include "game/world/EntityAccess.h"
#include "game/world/Game.h"
#include "game/world/MAGame.h"
#include "game/world/World.h"
#include "input/InputLayer.h"
#include "vfs/FileCache.h"
#include "vfs/FileManager.h"

#include <format>
#include <string>
#include <utility>

namespace ma::game {

namespace pending = g01_pending;

namespace {

constexpr const char* kAllMissions = "D:\\AllMissions.mgf";

// _splitpath(path, 0, 0, fname, 0) (see AppFrontEnd.cpp).
std::string fileNameOf(std::string_view path) {
    std::size_t start = 0;
    if (path.size() >= 2 && path[1] == ':')
        start = 2;
    for (std::size_t i = start; i < path.size(); ++i)
        if (path[i] == '\\' || path[i] == '/')
            start = i + 1;
    std::string_view name = path.substr(start);
    const std::size_t dot = name.rfind('.');
    if (dot != std::string_view::npos)
        name = name.substr(0, dot);
    return std::string(name);
}

bool isClass(const engine::GoGuiDispatch* screen, const char* name) {
    return screen != nullptr && screen->classId() == engine::classId(name);
}

// The -loadorder logger (MA 0x00013c20, which the plan files with the STL
// code): it records the files opened, by name hash, into the list 0x352468
// and the map 0x35246c (static initialiser slots 5 and 6) that nothing reads
// in retail. Not ported: OpenMA installs no logger (the stream layer has no
// open log yet, docs/parity/files.md).
void loadOrderLogger(std::uint32_t /*mode*/, const char* /*path*/) {}

} // namespace

// --- GameSession --------------------------------------------------------------------------------

// MA 0x00015420 App::GameSession, before its loop.
bool App::sessionBegin() {
    CD1Net& net = CD1Net::get();
    const std::uint32_t before = engine::mem::heapTotal(engine::mem::currentHeap()); // MA 0x0001ddf0
    if (m_sessionStartHook)
        ArtTestEntity::buildArtList();        // MA 0x000fda40 // MA 0x000fda40
    m_sessionSound = World::get().soundMgr(); // +0x10 (MA 0x00071680)
    // OpenMA (development aid, off unless OPENMA_DEBUG_NET_LOCAL is set): a
    // direct launch of a multiplayer level is set up as the split-screen
    // menus set up a local game of the variable's pads. The original's direct
    // launch leaves the session as CD1Net's constructor made it (mode 0, no
    // lobby), whose player iteration finds nobody: the level gets no player.
    if (std::exchange(m_directMultiplayer, false) && GameOptions::get().isMultiplayer()) {
        if (const std::uint32_t pads = CD1Net::debugLocalGameMask(); pads != 0)
            net.setUpLocalGame(pads, GameOptions::get().string00());
    }
    if (GameOptions::get().isMultiplayer()) {
        pending::CLobby_SetLoading(true);
        net.createPlayers(); // MA 0x001b3090
    }
    if (!loadLevel())
        return false;
    engine::FrameHashTable::get();
    if (GameOptions::get().isMultiplayer()) {
        net.placeStartingMechs(); // MA 0x001b2a90
        net.startSession();       // MA 0x001b27b0
    }
    static_cast<MAFrontEndManager*>((m_menus.get()))->openHud(); // MA 0x00081330
    if (m_menus != nullptr)
        m_menus->clearBackStack(); // MA 0x00013700 on +0x18
    engine::FrameHashTable::get();
    app_state::setPaused(false);
    const double startSeconds = engine::bootStopwatchSeconds(); // 0x00352418: the boot stopwatch 0x33d8d8
    CameraManager::get().initPlayerCameras();                   // MA 0x00011820, 0x000dd6c0
    GameOptions::get();                                         // MA 0x000e5620
    GameOptions::get().setMissionEndRequest(0); // +0x11c, MA 0x00216f80 // +0x11c = 0 (MA 0x00216f80)
    PlayerList::resetLives();                   // MA 0x000d2cd0            // MA 0x000d2cd0
    if (input::InputLayer* in = World::inputLayer())
        in->rumble().clearEffects(); // MA 0x0001c680
    m_loadMemory = static_cast<std::int32_t>(engine::mem::heapTotal(engine::mem::currentHeap()) - before);
    pending::StreamIO_EnableOpenLog(true);
    app_state::setSessionStarted(); // 0x00352420 = 1
    if (GameOptions::get().isMultiplayer()) {
        net.setListener(this);    // +0x5f8 = App+0x4
        if (net.hasTimeLimit())   // MA 0x001a9ce0
            net.startTimeLimit(); // MA 0x001aaca0
        pending::CLobby_SetLoading(false);
        net.resetVoice();       // MA 0x001ac2b0
        net.startVoice();       // MA 0x001ac290
        net.sendPlayerLoaded(); // MA 0x001af190
    }
    float limit = 0.0f;
    if (launch::commandLine().get(false, false, "timelimit:%f", &limit) == 0)
        limit = 0.0f; // 0x002e83ac
    app_state::setSessionTimes(startSeconds, static_cast<float>(engine::gameTimer().gameTime()), limit);
    frontend::setModalFrameHook(this); // MA 0x00084e40 // MA 0x00084e40(App+0x8)
    return true;
}

// MA 0x00015420 App::GameSession, after its loop.
void App::sessionEnd() {
    frontend::setModalFrameHook(nullptr);      // MA 0x00084e40
    if (campaign::active())                    // 0x00383a74
        MACampaignManager::onMissionEnd(true); // MA 0x00089d60
    if (input::InputLayer* in = World::inputLayer())
        in->rumble().stopAll(); // MA 0x0001c6c0
    pending::StreamIO_EnableOpenLog(false);
    ChatterBox::get();              // MA 0x000d2220
    ChatterBox::get()->stopAll();   // MA 0x000d15d0
    if (m_sessionSound != nullptr)  // OpenMA: the original calls it unchecked
        m_sessionSound->shutdown(); // MA 0x0002f230
    m_sessionSound = nullptr;
    if (GameOptions::get().isMultiplayer())
        pending::CD1Net_KeepAlive(false);
    LaunchData& store = launch::store();
    if (GameOptions::get().isMultiplayer() && CD1Net::get().mode() == CD1Net::kXboxLive) {
        const std::vector<std::byte> blob = pending::XOnline_SessionBlob(); // 500 bytes
        store.set("net_xonline", blob);
    } else {
        store.remove("net_xonline");
    }
    pending::CD1Net_Shutdown();
    endSessionFlags();
}

// MA 0x00011000 (unnamed): 0x0035126c (nothing else reads it) and the
// loadouts' flag 0x00384970 cleared.
void App::endSessionFlags() {
    app_state::clearWord35126c();
    MAWeaponLoadout::setRefreshAll(false); // 0x00384970 (MA 0x000c62a0 reads it)
}

// --- LoadLevel ----------------------------------------------------------------------------------

// MA 0x00015190 App::LoadLevel
bool App::loadLevel() {
    // MA 0x00026790 FileManager::Get: the result is not used.
    if (m_game == nullptr)
        return false;
    engine::gameTimer().reset(0.0); // MA 0x0001f0e0 Timer::Reset(0.0)
    engine::FrameHashTable::get();
    auto screen = std::make_unique<LoadingScreen>("menus\\load\\load.ggf", false); // 0x78 bytes
    engine::FrameHashTable::get();
    engine::FrameHashTable::get();
    for (Stopwatch& s : engine::statics::loadLevelStopwatches())
        s.reset(); // MA 0x00024060 on 0x3663a8 .. 0x3664c8
    Stopwatch timer(false, engine::statics::stopwatchTicks());
    timer.start(false);
    if (launch::commandLine().get(false, false, "loadorder") != 0) {
        pending::StreamIO_SetOpenLogCallback(&loadOrderLogger, 0); // MA 0x00013c20
        pending::StreamIO_EnableOpenLog(true);
        World::get().setLoadOrderMode(true); // World+0x00
    }
    LoadLog* log = missionTextFile();                                                        // MA 0x00011890
    GameOptions::get();                                                                      // MA 0x000e5620
    const std::string logPath = "t:\\" + fileNameOf(GameOptions::get().string00()) + ".txt"; // _makepath
    mountMissionArchive();
    log->open(logPath);                                     // MA 0x000dd910
    PlayerList::detachVehicles((m_game->library()), false); // MA 0x000d2ef0
    engine::FrameHashTable::get();
    waitForMissionArchive();
    engine::FrameHashTable::get();
    bool loaded = m_game->initLevel(); // MA 0x000cccd0
    engine::FrameHashTable::get();
    if (LoadingScreen::forceLoadFailure())
        loaded = false;
    PlayerList::detachVehicles((m_game->library()), true); // MA 0x000d2ef0
    if (World::get().loadOrderMode())
        preloadAllowableMechs(World::get().levelLibrary());
    else
        loadSinglePlayerLoadouts();
    m_game->postLoadLevel(); // MA 0x000cbbc0
    engine::FrameHashTable::get();
    timer.stop();
    if (m_showInitErrors)
        World::showEntityInitErrors(log->records(), log->fileName()); // MA 0x000ddca0
    log->close();                                                     // MA 0x000dd9f0
    (void)timer.lastSeconds();
    (void)timer.totalSeconds();
    screen.reset(); // slot 0 (1)
    engine::FrameHashTable::get();
    return loaded;
}

// MA 0x000140e0 App::MountMissionArchive: D:\<mission>.mgf, or (a
// development fallback; not on the retail disc) D:\AllMissions.mgf mounted
// directly when the mission's archive does not exist. The path chosen is
// kept (GameOptions+0xc); the mission's is requested from the cache.
void App::mountMissionArchive() {
    World& world = World::get();
    vfs::FileCache* cache = world.fileCache();     // +0x20
    vfs::FileManager* files = world.fileManager(); // +0x24
    const std::string& mission = GameOptions::get().string00();
    const std::string archive = std::format("D:\\{}.mgf", fileNameOf(mission));
    if (files == nullptr) // OpenMA: the original has its file manager
        return;
    (void)files->getTime(mission); // MA 0x00024320 File::GetTime: the result is not used
    files->setPackagesEnabled(false);
    const std::uint32_t time = files->getTime(archive);
    (void)files->getTime(kAllMissions);
    files->setPackagesEnabled(true);
    if (time == 0) {
        GameOptions::get().setString0c(kAllMissions); // +0x0c
        files->addPackage(kAllMissions);
        return;
    }
    GameOptions::get().setString0c(archive); // +0x0c
    if (cache != nullptr)
        cache->request(archive, false, false); // MA 0x00021bc0
}

// MA 0x00012df0 App::WaitForMissionArchive: unless the archive is
// d:\allmissions.mgf (compared without case), the loading screen's reveal
// and a total (the level library's count, see LoadingScreen::countLibraryTree,
// + 1000) while the cache copies it, the progress (ftol(percent * 10)) drawn
// every 80 ms; then it is mounted.
void App::waitForMissionArchive() {
    GameOptions::get(); // MA 0x000e5620
    const std::string& archive = GameOptions::get().string0c();
    if (str::iequals(archive, "d:\\allmissions.mgf"))
        return;
    World& world = World::get();
    vfs::FileCache* cache = world.fileCache();
    if (cache == nullptr) // OpenMA: the original has its cache
        return;
    if (!cache->isCached(archive)) {
        LoadingScreen::setStaggered(true);
        LoadingScreen::setTotal(LoadingScreen::countLibraryTree(world.levelLibrary()) + 1000);
        while (!cache->isCached(archive)) {
            const X87 progress = static_cast<X87>(cache->getProgress(archive)) * static_cast<X87>(10.0f);
            LoadingScreen::setProgress(static_cast<std::int32_t>(ma::ftol(progress)));
            if (AppHost* host = App::host())
                host->sleepMs(80);
        }
    }
    if (vfs::FileManager* files = world.fileManager())
        files->addPackage(cache->getCachedPath(archive));
}

// MA 0x000141f0 App::PreloadMechTemplate
void App::preloadMechTemplate(engine::MoeEntityLibrary* library, std::uint32_t templateUid, int skinIndex,
                              const std::string& skin) {
    pending::ContentCache_Clear(); // MA 0x00025d30
    World& world = World::get();
    engine::MoeEntity* mech = world.spawnTemplate(library, templateUid, true, false, false);
    if (mech == nullptr) // OpenMA: the original goes on with it
        return;
    (void)mech->isExactly(engine::classId("MAMech")); // the answer is not used
    if (MAMech* m = asMech(mech)) {                   // OpenMA: the original treats any template as a mech
        if (skinIndex >= 0)
            m->setMultiplayerSkin(skinIndex); // MA 0x000f4eb0
        else
            m->setSkin(skin); // +0x9ac
    }
    World::loadMTBsInTree(*mech);           // MA 0x000c7f80
    world.attachWeaponLoadoutsTree(*mech);  // MA 0x000cb6a0
    entity_access::clonePowerupDrops(mech); // MA 0x000e8570
    engine::traversePreOrder(*mech, [](engine::MoeEntity& e) { return activateEntityCB(e); });
    library->destroyEntityTree(*mech); // MA 0x0006c840
}

// MA 0x000142a0 App::LoadSinglePlayerLoadouts: each of the (up to 12)
// players with a mech gets its vehicle again from its mech template, its
// skin kept, activated, its camera controller dropped.
void App::loadSinglePlayerLoadouts() {
    engine::MoeEntityLibrary* library = m_game->library();
    for (int i = 0; i < Game::kMaxPlayers; ++i) {
        engine::MoeEntity* player = PlayerList::getPlayer(i, library);
        if (player == nullptr)
            break;
        const std::uint32_t vehicleUid = static_cast<MAPlayer*>(player)->vehicleUid();
        engine::MoeEntity* vehicle = library->findInUidMap(vehicleUid);
        if (vehicle == nullptr || !vehicle->isKindOf(engine::classId("MAMech")))
            continue;
        const std::string skin = asMech(vehicle)->skin(); // +0x9ac
        const std::uint32_t templateUid = playerMechTemplate(i);
        m_game->spawnPlayerVehicle(i, false, templateUid, true); // MA 0x000cd6b0
        engine::MoeEntity* spawned = library->findInUidMap(vehicleUid);
        if (spawned != nullptr) {            // OpenMA: the original uses it unchecked
            if (MAMech* m = asMech(spawned)) // OpenMA: the original assumes a mech
                m->setSkin(skin);            // +0x9ac
            engine::traversePreOrder(*spawned, [](engine::MoeEntity& e) { return activateEntityCB(e); });
        }
        player_access::destroyHUD(player); // MA 0x000d24e0 MAPlayer::DestroyHUD // MA 0x000d24e0
    }
}

// MA 0x00014e30 App::PreloadAllowableMechs: every mech the level allows
// spawned once and destroyed (single player: with the player's skin;
// network: once per player skin, 0-11), the World's resource cache and the
// map MA 0x00027510 clears (0x366d34, which nothing fills) emptied first.
void App::preloadAllowableMechs(engine::MoeEntityLibrary* library) {
    if (library == nullptr)
        return;
    engine::MoeEntity* root = library->root(); // +0x08 (MA 0x00071640)
    std::string skin;
    if (!GameOptions::get().isMultiplayer()) {
        engine::MoeEntity* player = PlayerList::getPlayer(0, library);
        engine::MoeEntity* vehicle =
            player != nullptr ? library->findInUidMap(static_cast<MAPlayer*>(player)->vehicleUid()) : nullptr;
        if (vehicle != nullptr && vehicle->isKindOf(engine::classId("MAMech")))
            skin = asMech(vehicle)->skin(); // +0x9ac
    }
    World& world = World::get();
    const std::vector<std::uint32_t> allowed = MARoot::headerOf(root).allowedMechs; // MARoot +0x98
    for (std::uint32_t templateUid : allowed) {
        if (world.resourceCache() != nullptr) // OpenMA: a World without one (tests)
            world.resourceCache()->clear();   // MA 0x000fcb10
        if (!GameOptions::get().isMultiplayer()) {
            preloadMechTemplate(library, templateUid, -1, skin);
        } else {
            for (int i = 0; i < Game::kMaxPlayers; ++i)
                preloadMechTemplate(library, templateUid, i, std::string());
        }
    }
}

// MA 0x00013940 (named App::GetPlayerLoadoutName)
std::uint32_t App::playerMechTemplate(int player) {
    GameOptions::get(); // MA 0x000e5620
    std::uint32_t uid = GameOptions::get().playerMechUid(player);
    if (uid != 0)
        return uid;
    engine::MoeEntityLibrary* library = m_game->library();
    if (!GameOptions::get().isMultiplayer()) {
        const std::vector<std::uint32_t> allowed = MARoot::headerOf(library->root()).allowedMechs; // +0x98
        if (!allowed.empty()) {
            uid = allowed.front();
            GameOptions::get().setPlayerMechUid(player, uid); // MA 0x000e57c0
            return uid;
        }
    }
    engine::MoeEntity* entity = PlayerList::getPlayer(player, library);
    const std::uint32_t vehicleUid = entity != nullptr ? static_cast<MAPlayer*>(entity)->vehicleUid() : 0;
    engine::MoeEntity* vehicle = library->findInUidMap(vehicleUid);
    return vehicle != nullptr ? vehicle->templateId() : 0; // MA 0x0006d530 (+0x2c); OpenMA: null checked
}

// --- GameSession::Frame -----------------------------------------------------------------------

// MA 0x000148f0 GameSession::Frame
App::SessionResult App::sessionFrame(engine::GoGuiForm* form, bool draw) {
    bool end = false;
    CD1Net::get();
    World& world = World::get();
    ChatterBox::get();                          // MA 0x000d2220
    engine::SoundMgr* sound = world.soundMgr(); // +0x10
    GameOptions::get();                         // MA 0x000e5620
    updateDebugCameraToggle();
    app_trace::note("PauseRequest");
    switch (MASingleHUDScreen::pauseRequest()) { // 0x0038385c
    case 0:
        if (GameOptions::get().isMultiplayer())
            pending::CD1Net_KeepAlive(true); // MA 0x001ad0d0(1)
        break;
    case 1:
        app_state::setPaused(true);
        break;
    case 2:
        app_state::setPaused(false);
        MASingleHUDScreen::setPauseRequest(0); // 0x0038385c
        if (GameOptions::get().isMultiplayer())
            pending::CD1Net_KeepAlive(true);
        break;
    default:
        break;
    }
    // The time limit: FCOMP and test ah,0x41 (strictly greater) twice.
    app_trace::note("TimeLimit");
    const float limit = app_state::timeLimitSeconds();
    if (static_cast<X87>(limit) > 0.0) {
        const X87 played =
            engine::gameTimer().gameTime() - static_cast<X87>(app_state::sessionStartGameTime());
        if (played > static_cast<X87>(limit))
            end = true;
    }
    world.setFrameByte41(false); // World+0x41
    app_trace::note("FrameHashTable::Clear");
    engine::FrameHashTable::get()->clear(); // MA 0x00014020 (STLport's hashtable::clear)
    if (!m_debugCamera) {
        app_trace::note("Timer::Tick");
        engine::gameTimer().tick(app_state::paused(), tickClock()); // MA 0x0001f280
    } else {
        app_trace::note("Timer::Step");
        engine::gameTimer().step(0.2, tickClock()); // MA 0x0001f1b0 Timer::Step(0.2)
    }
    app_trace::note("Mem::NewFrame");
    engine::mem::newFrame();
    engine::FrameHashTable::get();
    if ((game_state::passMask() & Game::kPassSkipChatter) == 0) {
        app_trace::note("ChatterBox::Update");
        ChatterBox::get()->update(); // MA 0x000d13a0
    }
    engine::FrameHashTable::get();
    engine::MoeProfiler::get(); // MA 0x0006ef70; its marker MA 0x000117e0 is a no-op
    app_trace::note("Input::Update");
    if (input::InputLayer* in = World::inputLayer())
        in->update(true); // MA 0x0001cf20 Input::Update(1)
    const std::uint32_t dtMs = engine::gameTimer().frameDtMs();
    const std::uint32_t timeMs = engine::gameTimer().gameTimeMs();
    // The frame cap (0x00351278, 0x00351260): nothing sets it in retail; not
    // ported.
    engine::FrameHashTable::get();
    const std::uint32_t sceneFrame = engine::SceneNode::gameFrame();
    if (!app_state::paused() && m_game != nullptr) {
        app_trace::note("Game::Update");
        if (!m_game->update(dtMs, timeMs)) // slot 5
            end = true;
    }
    // OpenMA (frame rate): a game frame in which the scene did not update
    // (paused, or no level) ends the scene's game frame here, so that its
    // last moves are not blended again.
    if (engine::SceneNode::gameFrame() == sceneFrame)
        engine::SceneNode::finishGameFrame();
    engine::FrameHashTable::get();
    engine::FrameHashTable::get();
    m_drawDebugCamera = m_debugCamera;
    if (draw && !m_debugCamera)
        renderScene(false); // MA 0x00012540 (always true)
    else if (!m_debugCamera)
        prepareScene(); // OpenMA (frame rate): RenderScene's game half
    engine::FrameHashTable::get();
    engine::FrameHashTable::get();
    if (m_game != nullptr) {
        app_trace::note("Game::PostUpdate");
        if (!m_game->postUpdate(dtMs, timeMs, app_state::paused(), 0)) // slot 10
            end = true;
    }
    engine::FrameHashTable::get();
    app_trace::note("SoundMgr::Update");
    if (sound != nullptr) // OpenMA: the original calls it unchecked
        sound->update();  // MA 0x0002e2e0
    engine::FrameHashTable::get();
    engine::FrameHashTable::get();
    engine::FrameHashTable::get();
    m_drawKind = DrawKind::Session;
    m_drawForm = form;
    if (!m_debugCamera) {
        if (drawOverlayAndUpdatePause(form, draw) == kCommandEndSession)
            end = true;
        if (draw) {
            engine::Sprite2DMgr::get()->flushAll(); // MA 0x00048960
            present();
        }
    }
    engine::FrameHashTable::get();
    engine::MoeProfiler::get();
    engine::MoeEntity* player = PlayerList::getPlayer(0, (m_game != nullptr ? m_game->library() : nullptr));
    bool rumblePaused = app_state::paused();
    if ((player == nullptr || player_access::cameraUid(player) == 0) && !GameOptions::get().isMultiplayer())
        rumblePaused = true; // OpenMA: no player counts as none
    app_trace::note("Rumble::Update");
    if (input::InputLayer* in = World::inputLayer())
        in->rumble().update(rumblePaused, engine::gameTimer().gameTimeMs()); // MA 0x0001c920
    app_trace::note("SoundMgr::EndFrameStats");
    if (sound != nullptr)
        sound->endFrameStats(); // MA 0x0002d880
    app_trace::note("MissionObjectives::Update");
    MissionState::get().updateObjectives(); // MA 0x000fc210 // MA 0x000fc210
    if (GameOptions::get().isMultiplayer()) {
        app_trace::note("Network");
        pending::CD1Net_NetGameSlot13();
        pending::CD1Net_Pump1b2380();
        pending::CD1Net_Pump1ad3f0();
        pending::CD1Net_Update();
        const std::int32_t status = pending::CD1Net_PollStatus();
        pending::MANetGame_CheckWinConditions();
        PopupStyle box; // MA 0x00084f00
        box.width = 0x140;
        box.height = 0xf0;
        box.panelColour = {0, 0, 0, 0xc8};
        bool fail = false;
        if (status < 0) {
            if (!app_state::sessionEnding()) {
                frontend::setModalFrameHook(nullptr); // MA 0x00084e40
                app_state::setSessionEnding(true);
                frontend::setModalOwnFrames(1 != 0); // MA 0x00084e50
                const std::u16string text = pending::CD1Net_ErrorText(status);
                const std::u16string title = u"ERROR"; // 0x002e862c
                frontend::runModalMessageBox(nullptr, text, title, kPopupOk, &box, &App::errorDialogCallback,
                                             reinterpret_cast<std::uintptr_t>(this), false,
                                             0); // MA 0x00085d20
            }
            fail = true;
        } else if (!pending::CD1Net_SessionAlive()) {
            if (!app_state::sessionEnding()) {
                frontend::setModalFrameHook(nullptr); // MA 0x00084e40
                app_state::setSessionEnding(true);
                frontend::setModalOwnFrames(1 != 0); // MA 0x00084e50
                const std::u16string text = world.getText(0x7d1e);
                frontend::runModalMessageBox(
                    nullptr, text, std::nullopt, kPopupOk, &box, &App::errorDialogCallback,
                    reinterpret_cast<std::uintptr_t>(this), false, 0); // MA 0x00085d20
            }
            fail = true;
        }
        if (fail)
            end = true;
    }
    app_trace::note("MissionEnd");
    if (GameOptions::get().missionEndRequest() != 0) { // +0x11c
        if (!launch::store().has("mretry")) {
            if (m_menus == nullptr || !m_menus->handleCommand(engine::classId("MAMenuEndMission")))
                return SessionResult::EndNow;
            app_state::setSessionEnding(true);
            frontend::setModalFrameHook(nullptr); // MA 0x00084e40
        }
        end = true;
    }
    // 0x00352430: a development switch (nothing sets it) that marks player
    // 0x003524e4's vehicle (+0x94, indestructible); not ported.
    if (!end)
        return SessionResult::Continue;
    engine::GoGuiDispatch* screen = m_menus != nullptr ? m_menus->current() : nullptr;
    if (!isClass(screen, "MAMenuEndMission")) {
        while (m_menus != nullptr && m_menus->popBackStack()) {
        }
    }
    frontend::setModalFrameHook(nullptr); // MA 0x00084e40
    app_trace::note("EndOfGameLoop");
    endOfGameBegin();
    m_phase = Phase::EndOfGame;
    return SessionResult::EndOfGame;
}

// --- EndOfGameLoop --------------------------------------------------------------------------------

// MA 0x00012fe0 App::EndOfGameLoop, before its loop.
void App::endOfGameBegin() {
    frontend::setModalFrameHook(nullptr); // MA 0x00084e40
    app_state::setSessionEnding(true);
    ChatterBox::get();            // MA 0x000d2220
    ChatterBox::get()->stopAll(); // MA 0x000d15d0
    if (input::InputLayer* in = World::inputLayer())
        in->rumble().stopAll();
    m_endFade = 0;
    m_endFadeStarted = false;
    m_endFadeDone = false;
    m_drawFadeOn = false;
}

// One pass of MA 0x00012fe0 App::EndOfGameLoop's loop.
App::Pass App::endOfGamePass(bool draw) {
    engine::gameTimer().tick(true, tickClock()); // Timer::Tick(1): the game time stands still
    engine::mem::newFrame();
    if (input::InputLayer* in = World::inputLayer())
        in->update(true);
    ChatterBox::get();           // MA 0x000d2220
    ChatterBox::get()->update(); // MA 0x000d13a0
    if (engine::SoundMgr* sound = World::get().soundMgr()) {
        sound->update();
        sound->endFrameStats();
    }
    if (GameOptions::get().isMultiplayer()) {
        CD1Net::get();
        pending::CD1Net_Update();
        pending::CD1Net_PollStatus();
    }
    engine::GoGuiDispatch* screen = m_menus != nullptr ? m_menus->current() : nullptr;
    if (screen == nullptr)
        return Pass::Broke;
    m_drawKind = DrawKind::EndOfGame;
    if (draw)
        renderScene(false); // the same steps inline
    else
        prepareScene(); // OpenMA (frame rate): RenderScene's game half
    const std::uint32_t result = drawOverlayAndUpdatePause(nullptr, draw);
    if (isClass(screen, "MAMenuEndMission") && result != 0 &&
        (!screen->isKindOf(engine::classId("MAGoGuiDispatch")) ||
         !static_cast<MAGoGuiDispatch*>(screen)->controllerRemovedShown())) { // MA 0x00086320
        m_menus->popBackStack();
        m_endFadeStarted = true;
    }
    bool fade = false;
    if (!isClass(screen, "MAMenuEndMission")) {
        m_endFadeStarted = true;
        fade = true;
    } else if (m_endFadeStarted) {
        fade = true;
    }
    m_drawFadeOn = fade;
    if (fade) {
        m_drawFade = m_endFade;
        if (draw)
            drawEndOfGameFade();
        ++m_endFade;
        if (m_endFade > 20)
            m_endFadeDone = true;
    }
    if (draw) {
        engine::Sprite2DMgr::get()->flushAll(); // MA 0x00048960
        present();
    }
    m_menus->processPendingPop(); // MA 0x00068750
    return m_endFadeDone ? Pass::Ended : Pass::Continue;
}

// The fade of EndOfGameLoop: a black rectangle over the 640x480 screen whose
// alpha is ftol(step * 0.05f * 255.0f) (MA 0x002e854c, 0x002e8518).
void App::drawEndOfGameFade() {
    if (!m_drawFadeOn)
        return;
    const X87 alpha = static_cast<X87>(static_cast<std::int32_t>(m_drawFade)) * static_cast<X87>(0.05f) *
                      static_cast<X87>(255.0f);
    const engine::ColorBytes color = {0, 0, 0, static_cast<std::uint8_t>(ma::ftol(alpha))};
    const std::int32_t rect[4] = {0, 0, 640, 480};
    engine::Sprite2DMgr::get()->drawRect(rect, color, nullptr); // MA 0x00047a20
}

// MA 0x00012fe0 App::EndOfGameLoop, after its loop.
void App::endOfGameEnd() {
    CD1Net::get();
    pending::CD1Net_EndOfGame(true); // MA 0x001aa6a0(1)
}

} // namespace ma::game
