// The App object: construction, Init, Shutdown, its slots and secondary
// interfaces, the renderer's set-up, the scene and overlay drawing, the debug
// text, the relaunch after a network error (local/re/maps/boot.md 2-4, 6.4).
// The loops are in AppFrontEnd.cpp and AppSession.cpp.
#include "game/app/App.h"

#include "core/LaunchData.h"
#include "core/StringUtil.h"
#include "core/Timer.h"
#include "engine/bootstrap/Registry.h"
#include "engine/bootstrap/StaticObjects.h"
#include "engine/core/DBNode.h"
#include "engine/core/Debug.h"
#include "engine/core/FrameHashTable.h"
#include "engine/core/GameTimer.h"
#include "engine/core/Memory.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiDispatch.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiManager.h"
#include "engine/moe/MoeEntity.h"
#include "engine/render/mgD3DCamera.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/scene/RenderItem.h"
#include "engine/scene/SceneMgr.h"
#include "engine/sound/SoundMgr.h"
#include "engine/sound/SoundStream.h"
#include "engine/sprite/RenderHelper.h"
#include "engine/sprite/Sprite2DMgr.h"
#include "engine/terrain/Terrain.h"
#include "engine/text/TextWriter.h"
#include "game/app/AppSingletons.h"
#include "game/app/G01Pending.h"
#include "game/app/Launch.h"
#include "game/audio/ChatterBox.h"
#include "game/camera/CameraManager.h"
#include "game/camera/MACameraFirst.h"
#include "game/camera/MACameraSpiral.h"
#include "game/camera/MACameraThird.h"
#include "game/frontend/FrontEnd.h"
#include "game/frontend/MAFrontEndManager.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/frontend/MASingleHUDScreen.h"
#include "game/gui/MAComponentMovie.h"
#include "game/net/CD1Net.h"
#include "game/pickups/MAPowerUp.h"
#include "game/player/GameOptions.h"
#include "game/player/MAPlayer.h"
#include "game/player/PlayerAccess.h"
#include "game/world/BlobShadow.h"
#include "game/world/MAGame.h"
#include "game/world/World.h"
#include "game/world/terrain/MATerrain.h"
#include "input/InputLayer.h"
#include "vfs/FileCache.h"
#include "vfs/FileManager.h"

#include <cstdarg>
#include <cstdio>
#include <format>
#include <utility>

namespace ma::game {

namespace pending = g01_pending;

namespace {

std::unique_ptr<App> g_app; // 0x00351298
AppHost* g_host = nullptr;

// The App's globals (boot.md 13).
struct State {
    bool paused = false;                          // 0x00352411
    bool previousPaused = false;                  // 0x00352410
    bool sessionEnding = false;                   // 0x0035240c
    bool debugCameraText = false;                 // 0x0035240e
    bool controllerPicture = false;               // 0x0035240f
    bool frontEndEntered = false;                 // 0x00352490
    std::uint8_t fpsToggle = 0;                   // 0x00352491
    bool versionToggle = true;                    // 0x0033d06c (1 in the data)
    engine::SoundStream* frontEndMusic = nullptr; // 0x0035242c
    double sessionStart = 0.0;                    // 0x00352418
    std::uint32_t sessionStarted = 0;             // 0x00352420
    std::uint32_t word35126c = 0;                 // 0x0035126c
    float sessionStartGameTime = 0.0f;            // 0x00352424
    float timeLimit = 0.0f;                       // 0x00352428
    std::string relaunchPath;                     // 0x00352308
    bool blobShadows = true;                      // 0x0033d060 (1 in the data)
};

State& state() {
    static State s;
    return s;
}

// The version string 0x0033d0f0, the build's (drawn by the version overlay).
constexpr const char* kVersionString = "0.17.01.1039";

engine::mgD3DRenderer* checkedRenderer() {
    engine::mgD3DRenderer* renderer = nullptr;
    engine::mgD3DRenderer::getChecked(&renderer); // MA 0x00033670
    return renderer;
}

input::InputLayer* inputLayer() {
    return World::inputLayer();
}

// MA 0x000116c0 (unnamed; the verify hook App::Init installs, also main's
// exception handler MA 0x000115b0): PersistDisplay, then the relaunch.
void verifyFailed(const char* /*message*/, const char* /*file*/, int /*line*/) {
    engine::mgD3DRenderer::get()->persistDisplay(); // slot 23 (+0x5c)
    frontend::relaunchXbe((""));                    // MA 0x00081810, which requests the relaunch
}

// GetTickCount (MA 0x00016876, KeTickCount): milliseconds (World::tickCount).
std::uint32_t tickCount() {
    return World::tickCount();
}

// MA 0x0001cfd0 RuntimeObj::IsClass: exactly that class.
bool isClass(const engine::GoGuiDispatch* screen, const char* name) {
    return screen != nullptr && screen->classId() == engine::classId(name);
}

} // namespace

// --- the trace ----------------------------------------------------------------------------------

namespace app_trace {
namespace {
Sink g_sink = nullptr;
} // namespace
void setSink(Sink sink) {
    g_sink = sink;
}
void note(std::string_view step) {
    if (g_sink != nullptr)
        g_sink(step);
}
} // namespace app_trace

// --- the App's state ------------------------------------------------------------------------

namespace app_state {
bool paused() {
    return state().paused;
}
void setPaused(bool paused) {
    state().paused = paused;
}
bool previousPaused() {
    return state().previousPaused;
}
bool sessionEnding() {
    return state().sessionEnding;
}
void setSessionEnding(bool on) {
    state().sessionEnding = on;
}
bool frontEndEntered() {
    return state().frontEndEntered;
}
engine::SoundStream* frontEndMusic() {
    return state().frontEndMusic;
}
void setFrontEndMusic(engine::SoundStream* stream) {
    state().frontEndMusic = stream;
}
double sessionStartSeconds() {
    return state().sessionStart;
}
float sessionStartGameTime() {
    return state().sessionStartGameTime;
}
float timeLimitSeconds() {
    return state().timeLimit;
}
void setSessionTimes(double startSeconds, float startGameTime, float timeLimit) {
    state().sessionStart = startSeconds;
    state().sessionStartGameTime = startGameTime;
    state().timeLimit = timeLimit;
}
bool sessionStarted() {
    return state().sessionStarted != 0;
}
void setSessionStarted() {
    state().sessionStarted = 1;
}
void clearWord35126c() {
    state().word35126c = 0;
}
const std::string& relaunchPath() {
    return state().relaunchPath;
}
bool blobShadows() {
    return state().blobShadows;
}
void setDebugCameraText(bool on) {
    state().debugCameraText = on;
}
void setControllerPicture(bool on) {
    state().controllerPicture = on;
}
void reset() {
    // The front end's music stream is the sound manager's: it went with the
    // World (SoundMgr::DestroyAllStreams, MA 0x0002e5e0), which every
    // teardown destroys first; only the pointer is forgotten here.
    state() = State{};
}
} // namespace app_state

// --- the input bindings -----------------------------------------------------------------------

// MA 0x00011010 (named App::InitInputBindings). The bindings are made twice in
// the original (first all to channel 0, then as below); the words cleared in
// between. OpenMA: without an input layer yet, the bindings stay null.
void AppInputBindings::init() {
    const input::InputLayer* in = inputLayer();
    auto bind = [in](int channel) { return in != nullptr ? in->channels().get(channel, 0) : nullptr; };
    black = dpadUp = dpadDown = dpadRight = dpadLeft = bind(0);
    word14 = 0;
    word18 = 0;
    black = bind(input::kChBlack);
    dpadUp = bind(input::kChDpadUp);
    dpadDown = bind(input::kChDpadDown);
    dpadLeft = bind(input::kChDpadLeft);
    dpadRight = bind(input::kChDpadRight);
}

// --- the front end's listener -----------------------------------------------------------------

void FrontEndNetListener::onFatalError(std::int32_t hr) {
    if (App* app = App::instance())
        app->returnToMenusAndRelaunch(hr); // MA 0x00012ec0
}

FrontEndNetListener& FrontEndNetListener::instance() {
    static FrontEndNetListener listener; // 0x0033d064
    return listener;
}

// --- construction ---------------------------------------------------------------------------

// MA 0x00012aa0 App::App
App::App() {
    m_bindings.init();
    m_game = std::make_unique<MAGame>();        // 0xcc bytes, MA 0x000115e0
    GameOptions::get();                         // MA 0x000e5620
    GameOptions::get().setGame((m_game.get())); // +0x124 // GameOptions+0x124
}

// MA 0x00011eb0 App::~App, MA 0x00012b80 (scalar deleting)
App::~App() {
    delete std::exchange(m_timedOverlay, nullptr); // its slot 0
    m_game.reset();                                // its slot 2
    m_menus.reset();                               // its slot 0
}

App* App::instance() {
    return g_app.get();
}

void App::setMenus(std::unique_ptr<engine::GoGuiManager> menus) {
    m_menus = std::move(menus);
}

// MA 0x00234170 StaticInit_App: App::App on the global, its atexit routine
// (MA 0x00237df0, ~App) registered; it never runs in retail. OpenMA: an App
// still there (a relaunch) is deleted first, and the App is made only when an
// application hosts it (GameMain sets the host): game::registerAll in tools
// and tests makes none.
void App::constructInstance() {
    g_app.reset();
    if (g_host != nullptr)
        g_app = std::make_unique<App>();
}

void App::destroyInstance() {
    g_app.reset();
}

void App::setHost(AppHost* host) {
    g_host = host;
}

AppHost* App::host() {
    return g_host;
}

double App::midFrameClock() {
    const double now = g_host != nullptr ? g_host->frameClockNow() : realClockSeconds();
    input::InputLayer* in = inputLayer();
    return in != nullptr ? in->frameClock(now) : now;
}

double App::frameClock() const {
    return m_frameClock;
}

// --- Init and Shutdown -----------------------------------------------------------------------

// MA 0x00012ba0 App::Init
bool App::init() {
    // atexit(MA 0x000116e0, the C runtime's flushall): nothing to flush (not
    // ported).
    engine::setVerifyHook(&verifyFailed); // MA 0x0001efa0 SetVerifyHook(0x000116c0)
    state().relaunchPath = "d:\\default.xbe";
    // The debugger wait (`while 0x00352431: Sleep(50)`): nothing sets the
    // byte; not ported.
    GameOptions::get();                  // MA 0x000e5620
    GameOptions::get().loadGameOptIni(); // MA 0x000e5100
    // A local stopwatch times each step; the readings are discarded.
    Stopwatch timer(false, engine::statics::stopwatchTicks());
    timer.start(false);
    if (!AppBase::init()) // MA 0x00011690
        return false;
    timer.stop();
    (void)timer.lastSeconds();
    timer.start(false);
    timer.stop();
    (void)timer.lastSeconds();
    timer.start(false);
    if (!initRenderer())
        return false;
    timer.stop();
    (void)timer.lastSeconds();
    timer.start(false);
    if (m_game == nullptr || !m_game->init()) // slot 3
        return false;
    timer.stop();
    (void)timer.lastSeconds();
    ChatterBox::get();                  // MA 0x000d2220
    frontend::constructAllGuiClasses(); // MA 0x000818e0
    m_menus.reset(new MAFrontEndManager());
    LaunchData& store = launch::store();
    if (store.has("menu_queued")) {
        // The blob: a count, then that many class ids (ReturnToMenusAndRelaunch's).
        const std::vector<std::byte>& data = *store.get("menu_queued");
        auto word = [&data](std::size_t i) {
            std::uint32_t v = 0;
            for (std::size_t b = 0; b < 4; ++b)
                v |= static_cast<std::uint32_t>(data[i * 4 + b]) << (8 * b);
            return v;
        };
        const std::size_t words = data.size() / 4; // OpenMA: the blob's bounds are checked
        const std::uint32_t count = words > 0 ? word(0) : 0;
        for (std::uint32_t i = 0; i < count && i + 1 < words; ++i)
            m_menus->pushBackStack(word(i + 1)); // MA 0x00068500
    }
    if (m_debugHook) {
        // MA 0x000117e0 on +0x24: a no-op.
    }
    timer.start(false);
    timer.stop();
    (void)timer.lastSeconds();
    if (input::InputLayer* in = inputLayer())
        in->update(true); // MA 0x0001cf20 Input::Update(1)
    return true;
}

// MA 0x00012060 App::InitRenderer
bool App::initRenderer() {
    engine::DisplaySettings settings; // MA 0x000336b0 RenderParams::RenderParams
    engine::mgD3DRenderer* renderer = checkedRenderer();
    engine::RenderWindow window;
    window.reserved = m_window60;                             // +0x60
    window.rhi = g_host != nullptr ? g_host->rhi() : nullptr; // +0x5c (OpenMA: the RHI device)
    settings.windowed = false;
    settings.width = 640;
    settings.height = 480;
    CmdLine& cmd = launch::commandLine();
    if (cmd.get(false, false, "aa") == 1)
        settings.multisample = 1;
    char value[256] = {};
    if (cmd.get(false, false, "vsynch:%255s", value) != 0) {
        if (str::iequals(value, "on"))
            m_vsync = true;
        else if (str::iequals(value, "off"))
            m_vsync = false;
    }
    settings.vsync = m_vsync;
    // 60 Hz, or 50 on a PAL console without PAL60 (XGetVideoStandard == 3 and
    // no flag 0x40 from XGetVideoFlags). OpenMA: the console is an NTSC one.
    settings.refreshRate = 60;
    if (!renderer->init(window, settings)) // slot 0
        return false;
    (engine::RenderHelper::get())->attach(renderer); // MA 0x0004ae80
    engine::Sprite2DMgr::get()->attach(renderer);    // MA 0x00048bf0
    m_rendererAttached = true;
    return renderer->createCamera(&m_camera); // slot 34 (+0x88)
}

// OpenMA (see the header).
void App::detachRenderer() {
    if (!m_rendererAttached)
        return;
    m_rendererAttached = false;
    if (engine::Sprite2DMgr* batch = engine::Sprite2DMgr::current())
        batch->detach();
    if (engine::RenderHelper* helper = engine::RenderHelper::current())
        helper->detach();
}

// MA 0x00011720 App::Shutdown
bool App::shutdown() {
    if (m_camera != nullptr) {
        // The original deletes the camera through its own destructor (slot
        // 0) and leaves the renderer's list holding it (Shutdown never runs in
        // retail). OpenMA: through the renderer's DestroyCamera, which forgets it.
        if (engine::mgD3DRenderer* renderer = engine::mgD3DRenderer::current())
            renderer->destroyCamera(m_camera);
        m_camera = nullptr;
    }
    if (!ControllerPicture::instance().shutdown() || !AppBase::shutdown()) // MA 0x000111b0, 0x0006bbb0
        return false;
    m_menus.reset();
    // MA 0x000117e0 on +0x24: a no-op.
    ChatterBox::destroyInstance();                  // MA 0x000d1200
    MAPowerUp::releaseHudIcons();                   // MA 0x000cf630
    return m_game == nullptr || m_game->shutdown(); // slot 4
}

// --- slots ------------------------------------------------------------------------------------

// MA 0x00015140 App::HandleMessage
std::uint32_t App::handleMessage(int message, std::uintptr_t a, std::uintptr_t b) {
    if (message == 0) {
        // (+0x4)->slot 1: a is the wide text, b the value.
        forwardEvent(reinterpret_cast<const char16_t*>(a), static_cast<std::uint32_t>(b));
    } else if (message == 1) {
        playMovieInComponent(a, b);
        return 1;
    } else if (message == 2) {
        handleMessage2(reinterpret_cast<const void*>(a));
        return 1;
    }
    return 1;
}

// MA 0x000117f0 App::SetFlag48
bool App::setDrawHud(bool on) {
    return std::exchange(m_drawHud, on);
}

// MA 0x00011790 (named App::ReportNetStatus): the status's text (MA
// 0x001ac330, into 4 KiB) forwarded to the HUD with the listener's slot 1
// (value 10), then the players told (MA 0x000d3030).
void App::reportStatus(std::int32_t status) {
    std::u16string text; // a wide text (swprintf) into 4 KiB on the stack
    pending::CD1Net_FormatStatus(status, &text);
    forwardEvent(text.c_str(), 10);
    PlayerList::removeNetPlayer(status); // MA 0x000d3030
}

// MA 0x000124e0 (named App::ForwardToHudScreen)
void App::forwardEvent(const char16_t* text, std::uint32_t /*value*/) {
    engine::GoGuiDispatch* screen = m_menus != nullptr ? m_menus->current() : nullptr;
    // OpenMA: a null text queues nothing (the original's wcslen faults).
    if (screen != nullptr && isClass(screen, "MASingleHUDScreen") && text != nullptr)
        static_cast<MASingleHUDScreen*>(screen)->queueMessage(text); // MA 0x00083860
}

// MA 0x00012ec0 App::OnFatalNetError (and MA 0x00012ebd, the same jump)
void App::onFatalError(std::int32_t hr) {
    returnToMenusAndRelaunch(hr);
}

// MA 0x00014da0 App::FrameCallbackThunk: GameSession::Frame(form).
bool App::frame(engine::GoGuiForm* form) {
    m_frameClock = g_host != nullptr ? g_host->frameClockNow() : m_frameClock;
    const SessionResult result = sessionFrame(form, true);
    if (g_host != nullptr)
        g_host->pictureOutsideDrawFrame();
    if (result == SessionResult::EndNow)
        m_phase = Phase::SessionDone;
    return result == SessionResult::Continue;
}

// MA 0x00012830 (named App::HandleMessage2)
std::uint32_t App::handleMessage2(const void* message) {
    if (message == nullptr)
        return 0;
    const auto* popup = static_cast<const AppPopupMessage*>(message);
    engine::GoGuiDispatch* hud = m_menus != nullptr ? m_menus->current() : nullptr;
    if (hud == nullptr)
        return 1;
    if (!isClass(hud, "MASingleHUDScreen"))
        return 1;
    bool pause = false;
    if (popup->pause && !state().paused && !GameOptions::get().isMultiplayer())
        pause = true;
    engine::GoGuiForm* form =
        MAGoGuiDispatch::showPopup(popup->textId, popup->id, 1, nullptr, false); // MA 0x00086150
    if (form != nullptr)                              // OpenMA: no popup while its screen is pending
        engine::DBNode::initializeTree(form->root()); // MA 0x00022c10 on +0x2c
    static_cast<MASingleHUDScreen*>(hud)->setMessageForm(form, pause); // slot 27 (+0x6c)
    return 1;
}

namespace {

// MA 0x00014db0 App::PlayMovieInComponentCB's context: the name to match, the
// path to play, whether one played.
struct MovieRequest {
    const char* name;
    const char* path;
    bool played;
};

// MA 0x00014db0 App::PlayMovieInComponentCB
bool playMovieInComponentCB(engine::DBNode* node, std::uintptr_t context) {
    auto* request = reinterpret_cast<MovieRequest*>(context);
    engine::GoGuiComponent* c = engine::GoGuiComponent::fromNode(node);
    if (c == nullptr || !c->isKindOf(engine::classId("MAComponentMovie")))
        return true;
    auto* movie = static_cast<MAComponentMovie*>(c);
    if (!str::iequals(movie->target(), request->name)) // _stricmp(+0xa4, name)
        return true;
    movie->setMoviePath(request->path); // +0x98
    c->release();                       // slot 7 (+0x1c)
    c->initialize();                    // slot 6 (+0x18)
    request->played = true;
    return false;
}

} // namespace

// MA 0x00015070 App::PlayMovieInComponent(path, name)
bool App::playMovieInComponent(std::uintptr_t path, std::uintptr_t name) {
    if (m_menus == nullptr)
        return false;
    engine::GoGuiDispatch* screen = m_menus->current();
    if (screen == nullptr)
        return false;
    for (engine::GoGuiForm* form : screen->forms()) {
        engine::DBNode* root = form != nullptr ? form->root() : nullptr;
        if (root == nullptr)
            continue;
        MovieRequest request{reinterpret_cast<const char*>(name), reinterpret_cast<const char*>(path), false};
        const auto context = reinterpret_cast<std::uintptr_t>(&request);
        engine::DBNode* c = root->child();
        for (; c != nullptr;) {
            engine::DBNode* next = c->sibling();
            if (!engine::DBNode::traversePostOrder(c, context, &playMovieInComponentCB, nullptr))
                break;
            c = next;
        }
        if (c == nullptr)
            playMovieInComponentCB(root, context);
        if (request.played)
            return true;
    }
    return false;
}

// MA 0x000116f0 App::ActivateEntityCB
bool App::activateEntityCB(engine::MoeEntity& entity) {
    entity.preActivate();               // slot 11
    if (entity.activate())              // slot 9
        entity.setExecuteEnabled(true); // slot 0
    return true;
}

// --- EnterFrontEnd -----------------------------------------------------------------------------

// MA 0x00011f40 App::EnterFrontEnd
bool App::enterFrontEnd() {
    State& s = state();
    if (s.frontEndEntered)
        return false;
    engine::FrameHashTable::get();
    s.frontEndEntered = true;
    World& world = World::get();
    vfs::FileCache* cache = world.fileCache(); // +0x20
    if (cache != nullptr)
        (void)cache->isCached("D:\\Common.mgf");   // the answer is not used
    vfs::FileManager* files = world.fileManager(); // +0x24
    if (files != nullptr && cache != nullptr)      // OpenMA: the original calls through them unchecked
        files->addPackage(cache->getCachedPath("D:\\Common.mgf"));
    engine::FrameHashTable::get();
    if (m_game == nullptr)
        return false;
    if (!m_game->loadCommonData()) // slot 9
        return false;
    engine::FrameHashTable::get();
    // The World's network game hook (+0x48): CD1Net+4 (OpenMA: none until
    // unit G40 ports CD1Net's network game interface).
    CD1Net::get();
    world.setNetGame(nullptr);
    engine::FrameHashTable::get();
    world.loadMpMissionTable(); // MA 0x000cb830
    engine::FrameHashTable::get();
    engine::gameTimer().tick(s.paused, g_host != nullptr ? midFrameClock() : tickClock()); // MA 0x0001f280
    startFrontEndMusic();
    return true;
}

// The tail of MA 0x00011f40 (Ghidra also made a function of it at MA
// 0x00012000, which creates the stream without the null test first).
void App::startFrontEndMusic() {
    State& s = state();
    if (s.frontEndMusic == nullptr) {
        if (engine::SoundMgr* sound = World::get().soundMgr())
            sound->createStream("\\Music\\Wrapper.wav", 2, &s.frontEndMusic); // MA 0x0002ede0
        if (s.frontEndMusic == nullptr)
            return;
    }
    s.frontEndMusic->fadeTo(0xffff, 0.5f, false); // slot 9 (+0x24)
}

// --- drawing ------------------------------------------------------------------------------------

// MA 0x00012540 App::RenderScene
bool App::renderScene(bool skipBegin) {
    app_trace::note("RenderScene");
    engine::SceneMgr* scene = World::get().sceneMgr();     // +0x14 (MA 0x0002fba0)
    if (engine::Terrain* terrain = MATerrain::terrain()) { // MA 0x00387d38
        const auto sizeX = static_cast<float>(terrain->worldSizeX());
        const auto sizeZ = static_cast<float>(terrain->worldSizeZ());
        engine::SceneMgr::setGlobalParams(sizeX, sizeZ); // MA 0x0004b7f0
    }
    if (state().blobShadows)
        BlobShadow::render(engine::RenderItem::drawAlpha()); // MA 0x000ce220
    engine::mgD3DRenderer* renderer = checkedRenderer();
    if (!skipBegin) {
        renderer->clear(0x16, 0, 1.0f, 0); // slot 21
        renderer->beginScene();            // slot 19
    }
    if (scene != nullptr)                // OpenMA: the original renders it unchecked
        scene->render();                 // MA 0x0004b840
    renderer->setActiveCamera(m_camera); // slot 36 (+0x90)
    if (!skipBegin)
        renderer->endScene(); // slot 20
    return true;
}

// OpenMA (frame rate): see the header. The terrain's size, the blob shadows
// and the drawing are left to the drawn frame.
void App::prepareScene() {
    app_trace::note("PrepareScene");
    engine::SceneMgr* scene = World::get().sceneMgr();
    if (scene != nullptr)
        scene->prepareViews();
    if (engine::mgD3DRenderer* renderer = checkedRenderer()) // no renderer: tests
        renderer->setActiveCamera(m_camera);                 // slot 36 (+0x90), as RenderScene leaves it
}

// MA 0x00012ed0 (named App::ErrorDialogCallback): while the network error box
// is up (phase 1), the scene is drawn behind it (RenderScene without its
// Clear, BeginScene and EndScene, which the box's loop does). 0.
std::uint32_t App::errorDialogCallback(engine::GoGuiForm* /*form*/, int phase, std::uintptr_t app) {
    if (phase != 1)
        return 0;
    engine::SceneMgr* scene = World::get().sceneMgr();
    if (engine::Terrain* terrain = MATerrain::terrain()) { // MA 0x00387d38
        const auto sizeX = static_cast<float>(terrain->worldSizeX());
        const auto sizeZ = static_cast<float>(terrain->worldSizeZ());
        engine::SceneMgr::setGlobalParams(sizeX, sizeZ);
    }
    if (state().blobShadows)
        BlobShadow::render(engine::RenderItem::drawAlpha());
    engine::mgD3DRenderer* renderer = checkedRenderer();
    if (scene != nullptr)
        scene->render();
    renderer->setActiveCamera(app != 0 ? reinterpret_cast<App*>(app)->m_camera : nullptr);
    return 0;
}

// The drawing part of MA 0x00012600 before the timed overlay: Clear(stencil),
// BeginScene, the controller picture, the debug text, the HUDs and the screen.
void App::overlayDrawBegin(engine::GoGuiDispatch* screen) {
    app_trace::note("OverlayDraw");
    engine::mgD3DRenderer* renderer = checkedRenderer();
    renderer->clear(4, 0, 1.0f, 0);
    renderer->beginScene();
    State& s = state();
    if (s.controllerPicture) {
        ControllerPicture& picture = ControllerPicture::instance();
        if (!picture.loaded()) // MA 0x000240a0 (the folded byte getter)
            picture.load("Sprites\\Load\\controller_config.tif");
        picture.draw(nullptr); // the argument 0x0033ced8 is not read
    }
    if (s.debugCameraText) {
        if (s.paused)
            drawDebugText(0x30, 0x1b4, 0xffffffff, kVersionString); // the version as the format
        drawDebugCameraInfo();
    }
    if (m_drawHud) {
        Game::renderPlayerHUDs(); // MA 0x000d2b30
        if (screen != nullptr)
            screen->render(); // slot 6 (+0x18)
    }
    if (m_timedOverlay != nullptr)
        m_timedOverlay->render(); // slot 10 (+0x28)
}

// The drawing part of MA 0x00012600 after the timed overlay: the dialog's
// form, the statistics off and on around a no-op, EndScene.
void App::overlayDrawEnd(engine::GoGuiForm* form) {
    if (form != nullptr)
        form->render(); // slot 10 (+0x28)
    engine::mgD3DRenderer* renderer = checkedRenderer();
    renderer->setStatsEnabled(false); // slot 4
    // MA 0x000117e0 on +0x24: a no-op.
    renderer->setStatsEnabled(true);
    renderer->endScene();
}

// MA 0x00012600 App::DrawOverlayAndUpdatePause(form). With `draw` the
// drawing runs at its place (one original frame); without it only the logic.
std::uint32_t App::drawOverlayAndUpdatePause(engine::GoGuiForm* form, bool draw) {
    app_trace::note("DrawOverlayAndUpdatePause");
    std::uint32_t result = 0;
    engine::SoundMgr* sound = World::get().soundMgr(); // +0x10 (MA 0x00071680)
    engine::GoGuiDispatch* screen = m_menus != nullptr ? m_menus->current() : nullptr;
    if (screen != nullptr)
        result = screen->process(); // slot 4 (+0x10)
    if (GameOptions::get().isMultiplayer())
        PlayerList::setInputBlocked(
            (screen != nullptr && !isClass(screen, "MASingleHUDScreen"))); // MA 0x000d2d10
    m_drawScreen = screen;
    if (draw)
        overlayDrawBegin(screen);
    if (m_timedOverlay != nullptr && tickCount() > m_timedOverlayExpiry) {
        delete m_timedOverlay; // slot 0 (1)
        m_timedOverlay = nullptr;
    }
    if (draw)
        overlayDrawEnd(form);
    switch (result) {
    case 0:
    case 1:
    case 3:
    case 4:
        break;
    case 2:
    case 5:
    case 6:
        if (screen != nullptr && !isClass(screen, "MASingleHUDScreen"))
            m_menus->popBackStack(); // MA 0x00068690
        break;
    default:
        m_menus->switchTo(result); // MA 0x000685e0
        break;
    }
    engine::GoGuiDispatch* current = m_menus != nullptr ? m_menus->current() : nullptr;
    if (current == nullptr)
        return result;
    State& s = state();
    const bool menu = !isClass(current, "MASingleHUDScreen") ||
                      static_cast<MASingleHUDScreen*>(current)->holdsPause() /* MA 0x00082e20 */;
    if (menu && !GameOptions::get().isMultiplayer()) {
        s.paused = true;
        if (!s.previousPaused && sound != nullptr) // OpenMA: the original calls it unchecked
            sound->pauseAll(true, 3);              // MA 0x0002e420
    } else {
        s.paused = false;
        if (s.previousPaused && sound != nullptr)
            sound->pauseAll(false, 3);
    }
    s.previousPaused = s.paused;
    return result;
}

// MA 0x00011b50 (named App::DrawDebugText)
void App::drawDebugText(int x, int y, std::uint32_t /*color*/, const char* format, ...) {
    char text[512] = {};
    std::va_list args;
    va_start(args, format);
    std::vsnprintf(text, 0x1ff, format, args); // _vsnprintf(text, 0x1ff, ...)
    va_end(args);
    engine::TextWriter* writer = World::get().textWriter(); // +0x54
    engine::drawTextAt(x, y, *writer, std::u16string(engine::widenAscii(std::string(text).c_str())));
}

// MA 0x00011bb0 App::DrawDebugCameraInfo
void App::drawDebugCameraInfo() {
    MACamera* camera = CameraManager::get().findDefaultCamera(); // MA 0x00011820, 0x000dcfe0
    if (camera == nullptr || !camera->holdHeading())             // +0xb8
        return;
    const auto f = [](float v) { return static_cast<double>(v); };
    int y = 0x35;
    if (camera->isKindOf(engine::classId("MACameraThird"))) {
        const auto* third = static_cast<const MACameraThird*>(camera);
        drawDebugText(0x30, 0x46, 0xffffffff, "Height: %.1f", f(third->height()));     // +0x148
        drawDebugText(0x30, 0x57, 0xffffffff, "Pitch: %.1f", f(third->cameraAngle())); // +0x154
        drawDebugText(0x30, 0x68, 0xffffffff, "FOV: %.1f", f(camera->fov()));          // +0xb4
        y = 0x79;
        const Vec3& focus = third->focus(); // +0x130
        drawDebugText(0x30, y, 0xffffffff, "Focus: %.1f %.1f %.1f", f(focus.x), f(focus.y), f(focus.z));
    }
    if (camera->isKindOf(engine::classId("MACameraFirst"))) {
        const auto* first = static_cast<const MACameraFirst*>(camera);
        y += 0x11;
        drawDebugText(0x30, y, 0xffffffff, "Pitch: %.1f", f(first->cameraAngle())); // +0x140
        y += 0x11;
        drawDebugText(0x30, y, 0xffffffff, "FOV: %.1f", f(camera->fov()));
        y += 0x11;
        const Vec3& offset = first->offset(); // +0x12c
        drawDebugText(0x30, y, 0xffffffff, "Focus: %.1f %.1f %.1f", f(offset.x), f(offset.y), f(offset.z));
    }
    if (camera->isKindOf(engine::classId("MACameraSpiral"))) {
        const auto* spiral = static_cast<const MACameraSpiral*>(camera);
        y += 0x11;
        const Vec3& focus = spiral->focus(); // +0x12c
        drawDebugText(0x30, y, 0xffffffff, "Focus: %.1f %.1f %.1f", f(focus.x), f(focus.y), f(focus.z));
        y += 0x11;
        drawDebugText(0x30, y, 0xffffffff, "Radius: %.1f", f(spiral->radius())); // +0x148
        y += 0x11;
        drawDebugText(0x30, y, 0xffffffff, "Height: %.1f", f(spiral->height())); // +0x138
        y += 0x11;
        drawDebugText(0x30, y, 0xffffffff, "Radius Speed: %.1f", f(spiral->radiusSpeed())); // +0x154
        y += 0x11;
        drawDebugText(0x30, y, 0xffffffff, "Height Speed: %.1f", f(spiral->heightSpeed())); // +0x158
        y += 0x11;
        drawDebugText(0x30, y, 0xffffffff, "Angular Speed: %.1f", f(spiral->angularSpeed())); // +0x150
    }
}

// MA 0x00012190 App::DrawVersionOverlay: the toggle (White pressed this frame)
// with `toggle`, the text with `draw`.
void App::versionOverlay(bool toggle, bool draw) {
    if (!m_versionOverlay)
        return;
    State& s = state();
    if (toggle) {
        input::InputLayer* in = inputLayer();
        const input::ChannelState* white = in != nullptr ? in->channels().get(input::kChWhite, 0) : nullptr;
        if (white != nullptr && white->pressStamp > in->channels().previousStamp())
            s.versionToggle = !s.versionToggle;
    }
    if (!draw || !s.versionToggle)
        return;
    engine::TextWriter* writer = World::get().textWriter();
    if (writer == nullptr)
        return;
    engine::drawTextAt(0x30, 0x24, *writer, u"Version ");
    int x = 0;
    int y = 0;
    engine::lastTextPosition(&x, &y); // MA 0x0007abd0
    engine::drawTextAt(x, y, *writer,
                       std::u16string(engine::widenAscii(std::string(kVersionString).c_str())));
}

// MA 0x00012220 App::DrawFpsOverlay: the toggle (Black pressed this frame:
// the next of the four combinations) with `toggle`, the text with `draw`.
void App::fpsOverlay(bool toggle, bool draw) {
    if (!m_fpsOverlay)
        return;
    State& s = state();
    if (toggle) {
        input::InputLayer* in = inputLayer();
        const input::ChannelState* black = in != nullptr ? in->channels().get(input::kChBlack, 0) : nullptr;
        if (black != nullptr && black->pressStamp > in->channels().previousStamp())
            ++s.fpsToggle;
    }
    if (!draw)
        return;
    int y = 0x1ad;
    char text[64] = {};
    if ((s.fpsToggle & 1) != 0) {
        const X87 fps = engine::gameTimer().fps(0); // MA 0x0001eff0 Timer::GetFPS(0)
        std::snprintf(text, sizeof text, "FPS = %.2f", static_cast<double>(fps));
        drawDebugText(0x30, 0x1ad, 0xffffffff, text); // the text as the format
        y = 0x19a;
    }
    if ((s.fpsToggle & 2) != 0) {
        const engine::mem::MemoryStatus status = engine::mem::memoryStatus(); // GlobalMemoryStatus
        std::snprintf(text, sizeof text, "Free Mem = %d kb",
                      static_cast<int>(status.availablePhysical >> 10));
        drawDebugText(0x30, y, 0xffffffff, text);
    }
}

// MA 0x00012f60 App::UpdateDebugCameraToggle
void App::updateDebugCameraToggle() {
    app_trace::note("UpdateDebugCameraToggle");
    if (state().paused || PlayerList::players().size() > 1) {
        m_debugCamera = false;
        return;
    }
    if (!m_debugCamera) {
        input::InputLayer* in = inputLayer();
        const input::ChannelState* a = in != nullptr ? in->channels().get(input::kChA, 0) : nullptr;
        if (a == nullptr || a->pressStamp <= in->channels().previousStamp())
            return;
    } else {
        engine::GoGuiDispatch* screen = m_menus != nullptr ? m_menus->current() : nullptr;
        if (screen == nullptr || !isClass(screen, "MASingleHUDScreen")) {
            m_debugCamera = false;
            return;
        }
    }
    m_debugCamera = !playerHasCamera();
}

// MA 0x00012520 (unnamed)
bool App::playerHasCamera() const {
    engine::MoeEntity* player = PlayerList::getPlayer(0, (m_game != nullptr ? m_game->library() : nullptr));
    return player != nullptr && player_access::cameraUid(player) != 0; // OpenMA: no player, none
}

// --- the relaunch after a network error ---------------------------------------------------------

// MA 0x000122e0 App::ReturnToMenusAndRelaunch
void App::returnToMenusAndRelaunch(std::int32_t hr) {
    State& s = state();
    if (s.sessionEnding)
        return;
    CD1Net::get();
    if (!pending::CD1Net_IsFatal(hr)) {
        PopupStyle box; // MA 0x00084f00
        box.blending = 1;
        box.panelColour = {0, 0, 0, 0xff};
        box.width = 0x1e0;
        box.height = 0xf0;
        const std::uint32_t buttons = hr == static_cast<std::int32_t>(0x80151001u) ? 9 : 1;
        frontend::setModalOwnFrames(1 != 0);                       // MA 0x00084e50
        const std::u16string title = World::get().getText(0x7ce0); // MA 0x000cb1e0
        CD1Net::get();
        const std::u16string error = pending::CD1Net_ErrorText(hr);
        const std::uint32_t chosen = frontend::runModalMessageBox(nullptr, error, title, buttons, &box,
                                                                  nullptr, 0, true, 0); // MA 0x00085d20
        if (chosen == 1 && hr == static_cast<std::int32_t>(0x80151001u)) {
            // XLaunchNewImage(NULL, {6}): the dashboard's network settings.
            // OpenMA has no dashboard (deviation): the relaunch below follows.
        }
    }
    MenuClassList list;
    list.init(10);                            // MA 0x00081340
    list.push(engine::classId("MAMenuMain")); // MA 0x000813b0
    LaunchData& store = launch::store();
    store.set("menu_queued", list.bytes()); // the count, then the ids
    const std::uint32_t start = engine::classId("MAMenuNetSelect");
    std::byte startBytes[4];
    for (int b = 0; b < 4; ++b)
        startBytes[b] = static_cast<std::byte>((start >> (8 * b)) & 0xff);
    store.set("menu_start", startBytes);
    // Serialised into the LAUNCH_DATA (without bytes: no launch data), then
    // XLaunchNewImage(0x00352308, data).
    launch::requestRelaunch(store.serialize());
    list.free(); // MA 0x00081380
}

} // namespace ma::game
