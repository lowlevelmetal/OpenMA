// The front end (MA 0x00014570 App::FrontEnd, MA 0x000143d0
// App::TryDirectMissionLaunch; local/re/maps/boot.md 4.1, files.md 7).
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/core/Memory.h"
#include "engine/gogui/GoGuiDispatch.h"
#include "engine/gogui/GoGuiManager.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/sound/SoundMgr.h"
#include "engine/sound/SoundStream.h"
#include "game/app/App.h"
#include "game/app/G01Pending.h"
#include "game/app/Launch.h"
#include "game/world/MAGame.h"
#include "game/world/World.h"
#include "input/InputLayer.h"
#include "vfs/FileCache.h"
#include "vfs/FileManager.h"

#include <cstring>
#include <string>

namespace ma::game {

namespace pending = g01_pending;

namespace {

constexpr const char* kCommonArchive = "D:\\Common.mgf"; // 0x0033ced0 -> 0x002e8354

// _splitpath(path, 0, 0, fname, 0): the file name without its directory and
// extension (the C runtime's rule: after the last '\' or '/', or after a
// drive's ':'; up to the last '.').
std::string splitFileName(std::string_view path) {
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

std::byte bytesOf(std::uint32_t v, int b) {
    return static_cast<std::byte>((v >> (8 * b)) & 0xff);
}

// The front end's waits on the cache of D:\Common.mgf (Sleep(100) between
// the polls; OpenMA's cache has every archive at once).
void waitForCommonArchive(vfs::FileCache* cache) {
    if (cache == nullptr)
        return;
    cache->request(kCommonArchive, true, false); // MA 0x00021bc0
    while (!cache->isCached(kCommonArchive)) {   // MA 0x000217b0
        if (AppHost* host = App::host())
            host->sleepMs(100);
    }
}

} // namespace

// MA 0x000143d0 App::TryDirectMissionLaunch
bool App::tryDirectMissionLaunch() {
    char mission[256] = {};
    // The original's pattern is m:"%[^"] (0x002e8618), unbounded into its
    // 256-byte buffer; OpenMA bounds the conversion to the buffer.
    if (launch::commandLine().get(false, false, "m:\"%255[^\"]", mission) != 2)
        return false;
    input::InputLayer* in = World::inputLayer();
    const input::ChannelState* left = in != nullptr ? in->channels().get(input::kChLeftTrigger, 0) : nullptr;
    const input::ChannelState* right =
        in != nullptr ? in->channels().get(input::kChRightTrigger, 0) : nullptr;
    if (in != nullptr)
        in->update(false); // MA 0x0001cf20 Input::Update(0)
    if (AppHost* host = App::host())
        host->sleepMs(500);
    if (in != nullptr)
        in->update(false);
    if (left != nullptr && right != nullptr && left->value != 0.0f && right->value != 0.0f)
        return false;
    World& world = World::get();
    waitForCommonArchive(world.fileCache());
    enterFrontEnd(); // slot 5
    const std::string name = splitFileName(mission);
    std::string path = "\\Missions\\" + name + ".wdf";
    vfs::FileManager* files = world.fileManager();
    if (files == nullptr || !files->exists(path)) { // MA 0x00024920 File::Exists
        path = "\\Multiplay\\" + name + ".wdf";
        if (files == nullptr || !files->exists(path))
            return false;
        pending::GameOptions_SetMultiplayer(true);
    }
    pending::GameOptions_SetMissionToLoad(path);
    return true;
}

// MA 0x00014570 App::FrontEnd, before its loop.
bool App::frontEndBegin() {
    if (tryDirectMissionLaunch())
        return false;
    engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::get(); // MA 0x00033620
    if (launch::store().has("menu_start")) {
        waitForCommonArchive(World::get().fileCache());
        m_menus->switchTo(engine::classId("MAMenuTitle2")); // 0x00383918
        engine::GoGuiDispatch* screen = m_menus->current();
        renderer->clear(0x17, 0, 1.0f, 0);
        renderer->beginScene();
        if (screen != nullptr) // OpenMA: the original draws it unchecked
            screen->render();
        renderer->endScene();
        renderer->present();
        if (AppHost* host = App::host())
            host->pictureOutsideDrawFrame();
        enterFrontEnd(); // slot 5
    }
    m_menus->start(); // slot 1
    app_state::setPaused(false);
    pending::CD1Net_Get();
    pending::CD1Net_SetListener(&FrontEndNetListener::instance()); // +0x5f8 = 0x0033d064
    return true;
}

// One pass of MA 0x00014570 App::FrontEnd's loop.
App::Pass App::frontEndPass(bool draw) {
    app_trace::note("Timer::Tick");
    engine::gameTimer().tick(app_state::paused(), tickClock()); // MA 0x0001f280 Timer::Tick
    app_trace::note("Mem::NewFrame");
    engine::mem::newFrame(); // MA 0x0001e860 Mem::NewFrame
    app_trace::note("Input::Update");
    if (input::InputLayer* in = World::inputLayer())
        in->update(true);
    app_trace::note("ChatterBox::Update");
    pending::ChatterBox_Get();
    pending::ChatterBox_Update();
    app_trace::note("SoundMgr::Update");
    if (engine::SoundMgr* sound = World::get().soundMgr())
        sound->update(); // MA 0x0002e2e0
    engine::GoGuiDispatch* screen = m_menus != nullptr ? m_menus->current() : nullptr;
    if (screen == nullptr)
        return Pass::Broke;
    app_trace::note("Screen::Process");
    std::uint32_t command = screen->process(); // slot 4 (+0x10)
    if (command == kCommandEnterFrontEnd) {
        enterFrontEnd();                         // slot 5
        command = engine::classId("MAMenuMain"); // 0x00383874
    }
    m_drawKind = DrawKind::FrontEnd;
    m_drawScreen = screen;
    if (draw) {
        app_trace::note("FrontEndDraw");
        engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::get();
        renderer->clear(0x17, 0, 1.0f, 0);
        renderer->beginScene();
        screen->render(); // slot 6 (+0x18)
        versionOverlay(true, true);
        fpsOverlay(true, true);
        renderer->endScene();
        pending::Sprite2DMgr_FlushAll(pending::SpriteBatch_Get());
        present();
    } else {
        versionOverlay(true, false);
        fpsOverlay(true, false);
    }
    app_trace::note("Command");
    bool started = false;
    if (command == kCommandStartGame) {
        const std::int32_t port = pending::MAGoGuiDispatch_CampaignPort(screen); // +0x38
        started = true;
        if (port != 0 && !pending::GameOptions_IsMultiplayer()) {
            LaunchData& store = launch::store();
            if (store.has("CampaignPortNumber"))
                store.remove("CampaignPortNumber");
            const auto v = static_cast<std::uint32_t>(port);
            const std::byte bytes[4] = {bytesOf(v, 0), bytesOf(v, 1), bytesOf(v, 2), bytesOf(v, 3)};
            store.set("CampaignPortNumber", bytes);
        }
        pending::MAMenuMissionBriefing_OnGameStart(); // MA 0x000872c0
    } else if (command == kCommandReject || command == kCommandCloseForm) {
        m_menus->popBackStack(); // MA 0x00068690
    } else {
        m_menus->handleCommand(command); // MA 0x00068710
    }
    m_menus->processPendingPop(); // MA 0x00068750
    return started ? Pass::Ended : Pass::Continue;
}

// MA 0x00014570 App::FrontEnd, after its loop.
bool App::frontEndEnd() {
    if (engine::SoundStream* music = app_state::frontEndMusic()) {
        music->stop(); // slot 7 (+0x1c)
        delete music;  // slot 0 (1)
        app_state::setFrontEndMusic(nullptr);
    }
    if (m_menus != nullptr)
        m_menus->destroyAllDispatches(); // MA 0x00068210
    m_drawScreen = nullptr;
    m_drawKind = DrawKind::None;
    pending::GameOptions_Get();
    // The players' mech choices (+0xa8, MA 0x000e57e0) are kept across the
    // level file's load, and the multiplayer flag (+0x84) with them.
    std::uint32_t mechs[4] = {};
    for (int i = 0; i < 4; ++i)
        mechs[i] = pending::GameOptions_GetPlayerMechUid(i);
    const bool multiplayer = pending::GameOptions_IsMultiplayer();
    char path[0x104] = {};
    std::strncpy(path, pending::GameOptions_MissionToLoad().c_str(), sizeof path);
    path[sizeof path - 1] = '\0'; // OpenMA: strncpy leaves a 260-character path unterminated
    if (m_game == nullptr || !m_game->loadLevelFile(path)) // MA 0x000ce460
        return false;
    for (int i = 0; i < 4; ++i)
        pending::GameOptions_SetPlayerMechUid(i, mechs[i]); // MA 0x000e57c0
    pending::GameOptions_SetMultiplayer(multiplayer);
    if (!pending::GameOptions_IsMultiplayer()) {
        std::int32_t port = 1;
        LaunchData& store = launch::store();
        if (store.has("CampaignPortNumber")) {
            const std::vector<std::byte>& data = *store.get("CampaignPortNumber");
            if (data.size() >= 4) // OpenMA: the entry's size is checked
                port = static_cast<std::int32_t>(
                    static_cast<std::uint32_t>(data[0]) | static_cast<std::uint32_t>(data[1]) << 8 |
                    static_cast<std::uint32_t>(data[2]) << 16 | static_cast<std::uint32_t>(data[3]) << 24);
        }
        if (engine::MoeEntity* player = pending::PlayerList_GetPlayer(0, World::get().levelLibrary()))
            pending::MAPlayer_SetCampaignPort(player, port - 1); // +0xcc
    }
    return true;
}

} // namespace ma::game
