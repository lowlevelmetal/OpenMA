#include "game/app/GameMain.h"

#include "core/Log.h"
#include "engine/core/FrameHashTable.h"
#include "engine/core/GameTimer.h"
#include "engine/core/Memory.h"
#include "engine/moe/MoeMsg.h"
#include "engine/moe/MoeSystem.h"
#include "engine/render/mgD3DRenderer.h"
#include "game/app/App.h"
#include "game/app/AppSingletons.h"
#include "game/app/Launch.h"
#include "game/bootstrap/RegisterAll.h"
#include "game/net/CD1Net.h"
#include "game/world/Game.h"
#include "game/world/GameRandom.h"
#include "game/world/World.h"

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
// next boot starts without.
void GameMain::teardown() {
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
    m_booted = false;
}

} // namespace ma::game
