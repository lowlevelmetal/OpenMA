#include "game/app/GameMain.h"

#include "core/Log.h"
#include "core/Random.h"
#include "engine/core/FrameHashTable.h"
#include "engine/core/GameTimer.h"
#include "engine/core/Memory.h"
#include "engine/moe/MoeMsg.h"
#include "engine/moe/MoeSystem.h"
#include "engine/movie/MovieManager.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/LightGlow.h"
#include "engine/scene/Object3D.h"
#include "game/app/App.h"
#include "game/app/AppSingletons.h"
#include "game/app/Launch.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/camera/CameraManager.h"
#include "game/entity/MACorporal.h"
#include "game/frontend/FrontEnd.h"
#include "game/frontend/MAFrontEndManager.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/fx/DecalMgr.h"
#include "game/gui/ControllerMonitor.h"
#include "game/mech/MAMech.h"
#include "game/mission/actions/MAActionNationWin.h"
#include "game/mission/actions/MAActionSound.h"
#include "game/mission/triggers/MATriggerTimer.h"
#include "game/net/CD1Net.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/weapons/MABarrel.h"
#include "game/world/Game.h"
#include "game/world/GameRandom.h"
#include "game/world/MAGameState.h"
#include "game/world/World.h"
#include "game/world/environment/MAEnvironment.h"

namespace ma::game {

GameMain::GameMain(AppHost& host) : m_host(host) {}

GameMain::~GameMain() {
    if (m_booted)
        teardown();
    App::setHost(nullptr);
}

// MA 0x00011380 App::AccountModuleMemory
void GameMain::accountModuleMemory() {
    const engine::mem::MemoryStatus status = engine::mem::memoryStatus(); // GlobalMemoryStatus
    auto used = static_cast<std::int32_t>(status.totalPhysical - status.availablePhysical);
    if (0x4000000 < used)
        used -= 0x4000000;
    const std::uint32_t inHeap = engine::mem::heapTotal(engine::mem::currentHeap());
    engine::mem::Heap* modules = nullptr;
    engine::mem::createHeap(0x7fffffff, "Modules", &modules);
    engine::mem::addUsage(modules, static_cast<std::uint32_t>(used) - inHeap);
}

// The process's start: MA 0x0001b6be _cinit's static initialisers
// (game::registerAll, which constructs the App), then MA 0x00011520 main up to
// Run. MA 0x00011490 App::HookContiguousMemory, which patches the kernel's
// MmAllocateContiguousMemoryEx and MmFreeContiguousMemory thunks to charge
// those blocks to the "OS" heaps (MA 0x000113e0, 0x00011440), is not ported:
// there is no contiguous memory to count.
void GameMain::boot() {
    m_booted = true;
    App::setHost(&m_host);
    registerAll();
    accountModuleMemory();
    App* app = App::instance();
    if (app == nullptr || !app->init()) { // slot 1
        log::error("game: App::Init failed");
        m_initFailed = true;
        return;
    }
    app->run(); // slot 3
}

void GameMain::gameFrame(double frameClock, bool draw) {
    if (!m_booted)
        boot();
    if (m_initFailed) {
        if (draw)
            drawFailedInitScreen();
        return;
    }
    if (App* app = App::instance())
        app->gameFrame(frameClock, draw);
    if (launch::relaunchRequested())
        relaunch(launch::takeRelaunch());
}

void GameMain::drawFrame(float alpha) {
    if (m_initFailed) {
        drawFailedInitScreen();
        return;
    }
    if (App* app = App::instance())
        app->drawFrame(alpha);
}

// main's answer to a failed App::Init: Clear(0x17, 0xff0000ff, 1.0, 0) and
// Present on the device (MA 0x00033670 Renderer::GetChecked, slots 21 and 22).
// The original then calls Run anyway, which cannot work without the menus;
// OpenMA stays on that screen (deviation). The colour is the D3DCOLOR
// 0xff0000ff, opaque blue (boot.md 2.3 calls it red).
void GameMain::drawFailedInitScreen() {
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer);
    renderer->clear(0x17, 0xff0000ff, 1.0f, 0);
    renderer->present();
}

// OpenMA: the soft relaunch replacing XLaunchNewImage("d:\default.xbe").
void GameMain::relaunch(std::optional<std::vector<std::byte>> launchData) {
    log::info("game: relaunch ({} bytes of launch data)", launchData ? launchData->size() : 0);
    teardown();
    // MA 0x000225c0: the next boot's store is the launch data (none: empty).
    LaunchData& store = launch::store();
    store.clear();
    if (launchData) {
        std::string error;
        if (!store.deserialize(*launchData, &error))
            log::warn("game: the relaunch's launch data: {}", error);
    }
    ++m_relaunches;
    m_initFailed = false;
    m_host.processRestarting();
    boot();
}

// What the end of the original's process releases: main's App::Shutdown (the
// World with the game's), the App, the renderer, and the process state the
// next boot starts without. Every step is OpenMA's: the original's process
// ends at XLaunchNewImage, and the new one finds its globals as the
// executable's image has them (null pointers, zero counts). A global left
// holding an object of the destroyed World, its renderer or its entities is
// used by the next boot (the steps below name what went wrong).
void GameMain::teardown() {
    releaseWhileRendererExists();
    if (App* app = App::instance())
        app->shutdown(); // slot 2
    // The Game's shutdown destroyed the World and with it the renderer's
    // textures (TextureManager::DeleteAll), the blob shadows' spot texture
    // (0x387acc) among them; the Game's destructor (MA 0x000cba90), which the
    // original never runs, must not release it again.
    game_state::setBlobShadows(nullptr, false);
    App::destroyInstance();
    World::destroy();
    engine::mgD3DRenderer::destroy();
    game_state::reset();
    GameRandom::destroy();
    CD1Net::destroy();
    engine::MoeMsgQueue::get().clear();
    engine::MoeProfiler::destroy();
    engine::FrameHashTable::destroy();
    resetMissionTextFile();
    app_state::reset();
    engine::gameTimer() = Timer();
    forgetProcessState();
    m_booted = false;
}

// The objects that hold meshes, materials and shaders of the renderer, given
// back while it exists: MeshManager::DeleteAllMeshes (MA 0x00039dc0), which
// the renderer's shutdown runs inside ~World, frees every mesh still listed,
// whoever holds it.
void GameMain::releaseWhileRendererExists() {
    // The decals of a session still running (the pause menu's restart and
    // quit, a mission's end: the original relaunches without
    // Game::UnloadLevel, MA 0x000ccec0, which deletes the manager): each holds
    // a mesh and observes a scene node, and the manager's pool holds more. As
    // UnloadLevel does: MA 0x00182520 when there is one (0x00387c30).
    delete DecalMgr::instance();
    // App::InitRenderer's attaches: the sprite batcher (0x0035128c) kept its
    // pools' meshes and the destroyed renderer, so the next boot's attach only
    // counted and the loading screen drew with freed meshes; the debug-shape
    // helper (0x00352488) likewise.
    if (App* app = App::instance())
        app->detachRenderer();
    // The light glows' quad (0x003683e4) and the Object3Ds' lightmap-pass
    // shader (0x003683d0) hold a reference of their own for the process.
    engine::LightGlow::releaseSharedQuad();
    engine::Object3D::releaseSharedResources();
}

// The process's globals that still name something of the destroyed World or
// carry the last session's state, as a new process finds them. Runs once the
// World, the App and the renderer are gone (removing the entities can make
// some of them again).
void GameMain::forgetProcessState() {
    // The light glows' shared quad and shader (0x003683e4, 0x003683e8: the
    // next level's first LightNode::LoadExtra AddRef'd the freed shader) and
    // the Object3Ds' (0x003683cc-0x003683d8).
    engine::LightGlow::forgetShared();
    engine::Object3D::forgetSharedResources();
    // GameOptions (0x00387d68) cached the destroyed World's MechAssaultSettings
    // entity (PlayerList::ResetLives read it at the next session's start) and
    // kept the session's choices; the launch data carries what the next boot
    // is given.
    GameOptions::destroy();
    // The movie manager (0x00517bf4) kept the sound manager its first Get was
    // given (Game::Init's Get finds the old manager and the destroyed sound
    // manager).
    engine::MovieManager::destroy();
    // MAGameState (0x00387c2c, deleted by UnloadLevel), the cameras' manager
    // (0x00352480: the session's cameras and slots), the controller monitor
    // (0x00383900: the controller-removed form of a destroyed screen) and its
    // network check (0x0038495d), the modal dialogs' frame hook (0x00383880:
    // the destroyed App) and own-frames byte (0x00383894), the player list
    // (0x00387cf4, the detached vehicles 0x00387c88, the input block
    // 0x00387cf0) and the multiplayer preload's byte (0x00387ec4).
    delete MAGameState::instance();
    CameraManager::destroy();
    delete ControllerMonitor::instance();
    ControllerMonitor::setNetworkCheck(false);
    frontend::setModalFrameHook(nullptr);
    frontend::setModalOwnFrames(false);
    PlayerList::clear();
    MAMech::forgetSpecialMechPreload();
    // The front end's first start (0x00383855: the next boot went straight
    // to the main menu, past the title and the launch data's "menu_start"),
    // the menus' device (0x003838f8) and the attract timer's last input
    // (0x003838f4, game ms).
    MAFrontEndManager::setStartedOnce(false);
    MAGoGuiDispatch::setMenuDevice(0);
    MAGoGuiDispatch::setLastInputTime(0);
    // The session's game-ms times and the destroyed ChatterBox's event
    // handles, which the next session (its game time and the new ChatterBox's
    // handles start again) would compare with its own: "Bld-Metal Hits"
    // (0x00387e30, 0x00387e34), the interruptible sounds (0x00389168); the
    // HUD's timer (0x0034c3e4, kept while the next timer had more time left),
    // the winning nation (0x00388b18), the players' weapon charge
    // (0x00388b38) and the environment's rain (0x00387d0c-0x00387d10,
    // 0x0034c338).
    MACorporal::forgetHitSoundTimes();
    MAActionSound::forgetInterruptibleSounds();
    MATriggerTimer::setHudTimeLeft(MATriggerTimer::kNoHudTime);
    MAActionNationWin::setWinningNation(0);
    MABarrel::resetPlayerCharges();
    MAEnvironment::resetGlobals();
    // The C runtime's rand() (MA 0x001d2934): a new process's holdrand is 1,
    // and the relaunched session's AI choices and particles draw from it.
    crtRand().seed(1);
}

} // namespace ma::game
