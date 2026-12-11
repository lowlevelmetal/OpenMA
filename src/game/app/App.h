#pragma once

// The App (MA 0x00351298, the only instance; local/re/maps/boot.md 2-4, 6.4,
// 13; vtables.md 7.10): the game's application object. Its constructor runs
// in static initialiser slot 3 (MA 0x00234170 StaticInit_App), main (MA
// 0x00011520) calls Init, Run and Shutdown, and Run holds the game's top-level
// loops: the front end (menus until a game is chosen), the game session (the
// level load, the game frames, the end-of-game menus), then the relaunch of
// the executable that every session ends with.
//
// Three vtables: the App's own (0x002e846c, 8 slots, AppBase's 5 first), the
// network listener at +0x4 (0x002e8460, base 0x002e8364) that CD1Net reports
// to, and the frame callback at +0x8 (0x002e8458, base 0x002e8394) that the
// modal dialogs run game frames through.
//
// OpenMA (frame rate, PLAN 4.11; docs/architecture.md "Frame rate"): the
// original's loops call Present at the end of each pass and block; here the
// application drives the App one game frame at a time (gameFrame, fed the
// GameClock's reading) and draws at its own rate (drawFrame). Each loop of
// the original is a phase: a game frame runs one pass of the current loop
// without its drawing, in the original order, and the phase changes run the
// blocking work between the loops (the level load) inside that game frame.
// A drawn frame draws what the last pass drew. Nothing drawn feeds back.

#include "engine/moe/AppBase.h"
#include "game/app/AppHost.h"
#include "game/frontend/FrontEnd.h"
#include "input/Channels.h"

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ma::engine {
class GoGuiDispatch;
class GoGuiForm;
class GoGuiManager;
class MoeEntity;
class MoeEntityLibrary;
class SoundMgr;
class SoundStream;
class mgD3DCamera;
} // namespace ma::engine

namespace ma::game {

class LoadingScreen;
class MAGame;

// The message HandleMessage(2, message) carries (HandleMessage2): a popup for
// the HUD screen.
struct AppPopupMessage {
    std::uint32_t id = 0;     // +0x0
    std::uint32_t textId = 0; // +0x4
    bool pause = false;       // +0x8
};

// The network listener interface (vtable 0x002e8460 at App+0x4, base
// 0x002e8364 with three pure slots): what CD1Net reports through its pointer
// +0x5f8. The front end points it at a static listener (0x0033d064).
class AppNetListener {
public:
    // slot 0: a network status to report.
    virtual void reportStatus(std::int32_t status) = 0;
    // slot 1: a message for the HUD screen: a wide text and a value the
    // HUD does not read (MAActionBroadcast's seconds through
    // App::HandleMessage's message 0, 10 from ReportNetStatus).
    virtual void forwardEvent(const char16_t* text, std::uint32_t value) = 0;
    // slot 2: a fatal network error.
    virtual void onFatalError(std::int32_t hr) = 0;

protected:
    AppNetListener() = default;
    ~AppNetListener() = default;
};

// The frame callback (vtable 0x002e8458 at App+0x8) is unit G32's modal
// frame hook (game/frontend/FrontEnd.h, base 0x002e8394 with two pure
// slots): modal dialogs shown during a session (MA 0x00085d20) keep the game
// running through it, registered with MA 0x00084e40.

// The front end's network listener (0x0033d064, vtable 0x002e83c0): slots 0
// and 1 are the shared no-ops MA 0x00011b30 and 0x00011b40; a fatal error
// goes to MA 0x00012ec0 App::OnFatalNetError.
class FrontEndNetListener final : public AppNetListener {
public:
    void reportStatus(std::int32_t) override {}
    void forwardEvent(const char16_t*, std::uint32_t) override {}
    void onFatalError(std::int32_t hr) override;
    static FrontEndNetListener& instance();
};

// App+0x24 (MA 0x00011010, named App::InitInputBindings): five channel
// bindings of device 0 (input map: the snapshot entries the game reads) and
// two words, published at 0x00351264. Nothing reads them in retail.
struct AppInputBindings {
    const input::ChannelState* black = nullptr;     // +0x00 channel 12
    const input::ChannelState* dpadUp = nullptr;    // +0x04 channel 0
    const input::ChannelState* dpadDown = nullptr;  // +0x08 channel 1
    const input::ChannelState* dpadRight = nullptr; // +0x0c channel 3
    const input::ChannelState* dpadLeft = nullptr;  // +0x10 channel 2
    std::uint32_t word14 = 0;                       // +0x14
    std::uint32_t word18 = 0;                       // +0x18

    // MA 0x00011010 (named App::InitInputBindings): the bindings made.
    void init();
};

class App : public engine::AppBase, public AppNetListener, public ModalFrameHook {
public:
    // Results of a screen's command (GoGuiDispatch::process) the loops act on.
    static constexpr std::uint32_t kCommandReject = 2;
    static constexpr std::uint32_t kCommandStartGame = 4;
    static constexpr std::uint32_t kCommandEndSession = 5;
    static constexpr std::uint32_t kCommandCloseForm = 6;
    // A screen's request to run EnterFrontEnd (then the main menu opens).
    static constexpr std::uint32_t kCommandEnterFrontEnd = 0x1570a642;

    // The loops of Run, as phases (OpenMA: the original nests blocking loops).
    enum class Phase : std::uint8_t {
        NotStarted,   // Init done, Run not entered
        Start,        // Run entered: its start and FrontEnd's run in the next game frame
        FrontEnd,     // MA 0x00014570 App::FrontEnd's menu loop
        FrontEndDone, // its loop left: what follows it, then the session
        Session,      // MA 0x00015420 App::GameSession's loop of GameSession::Frame
        EndOfGame,    // MA 0x00012fe0 App::EndOfGameLoop, inside the session's last frame
        EndOfGameDone,
        SessionDone, // the session's loop left: its end, then Run's
        Finished,    // Run returned (the relaunch requested)
    };
    // How a pass of a loop ended (OpenMA).
    enum class Pass : std::uint8_t {
        Continue, // the pass ran; the loop goes on
        Ended,    // the pass ran; the loop ends after it
        Broke,    // the loop broke before the pass's drawing (no screen)
    };
    // How GameSession::Frame ended (OpenMA).
    enum class SessionResult : std::uint8_t {
        Continue,  // true: the next frame
        EndOfGame, // false after EndOfGameLoop (which runs as its own phase)
        EndNow,    // false at once (the end-mission screen could not open)
    };
    // What the last game frame's pass draws (OpenMA).
    enum class DrawKind : std::uint8_t { None, FrontEnd, Session, EndOfGame };

    // MA 0x00012aa0 App::App: AppBase's constructor (the application pointer),
    // the menu manager null, the input bindings (+0x24), vsync and the HUD
    // flag (+0x48) on, no timed overlay, a new MAGame (+0x10, also
    // GameOptions+0x124), +0x1d on and the other flags off, +0x18 64 MiB, no
    // load memory, no debug camera.
    App();
    // slot 0 MA 0x00012b80 (scalar deleting), MA 0x00011eb0 App::~App: the
    // timed overlay, the game (its slot 2) and the menu manager deleted, then
    // AppBase's.
    ~App() override;

    // The App constructed last (0x00351298 is the only one).
    static App* instance();
    // MA 0x00234170 StaticInit_App (slot 3): the App constructed (again, at a
    // soft relaunch). OpenMA: the host is set before.
    static void constructInstance();
    // OpenMA: the App deleted (the end of the run, the soft relaunch).
    static void destroyInstance();
    // OpenMA: the application around the App (set before the App is made).
    static void setHost(AppHost* host);
    static AppHost* host();
    // OpenMA: MA 0x0001c5f0 FrameClock::Now as Timer::Tick (MA 0x0001f280)
    // reads it for blocking work in the middle of a game frame (EnterFrontEnd,
    // a modal dialog's own frames, the entity error screen): the host's
    // GameClock reading plus the real time since the game frame began (the
    // real clock without a host), through the input recorder, which replaces
    // it with the recording's clock while one plays back. The game frames'
    // clock and this one are one time base, so the timer never sees a step
    // between two clocks; the host's clock goes on from the latest reading
    // taken (GameClock::resumeAt).
    static double midFrameClock();

    // --- vtable 0x002e846c --------------------------------------------------------
    // slot 1 (+0x04) MA 0x00012ba0 App::Init: the verify hook, the relaunch
    // path, the game options and their ini, AppBase's Init, the renderer, the
    // game's Init (World, sound, text, fonts), ChatterBox, the menu screens,
    // the menu manager and the menus queued by the launch data, one input
    // update. False when a step fails.
    bool init() override;
    // slot 2 (+0x08) MA 0x00011720 App::Shutdown: the camera, the controller
    // picture, AppBase's Shutdown, the menu manager, ChatterBox, the
    // power-ups (MA 0x000cf630), then the game's Shutdown.
    bool shutdown() override;
    // slot 3 (+0x0c) MA 0x00015690 App::Run: the mission state reset, the
    // default profile, the front end, the game session when one was chosen,
    // PersistDisplay, the relaunch. OpenMA: it starts the front end's phase;
    // gameFrame runs the rest.
    std::uint32_t run() override;
    // slot 4 (+0x10) MA 0x00015140 App::HandleMessage(message, a, b): 0 to
    // the network listener's slot 1, 1 PlayMovieInComponent, 2
    // HandleMessage2. Returns 1.
    std::uint32_t handleMessage(int message, std::uintptr_t a, std::uintptr_t b) override;
    // slot 5 (+0x14) MA 0x00011f40 App::EnterFrontEnd: once per boot
    // (0x00352490): D:\Common.mgf mounted, the game's common data, the
    // network game hook, the multiplayer mission table, a timer tick and the
    // front end's music. False when it ran before or a step failed.
    virtual bool enterFrontEnd();
    // slot 6 (+0x18) MA 0x000117f0 App::SetFlag48: the HUD flag (+0x48) set,
    // the old value returned.
    virtual bool setDrawHud(bool on);
    // slot 7 (+0x1c) MA 0x00011800 App::GetFlag48
    virtual bool drawHud() const { return m_drawHud; }

    // --- +0x4: the network listener (vtable 0x002e8460) -------------------------------
    // slot 0 MA 0x00011790 (named App::ReportNetStatus): the status's text
    // (MA 0x001ac330) to the player's HUDs (MA 0x000d3030).
    void reportStatus(std::int32_t status) override;
    // slot 1 MA 0x000124e0 (named App::ForwardToHudScreen): the text queued
    // on the HUD screen (MA 0x00083860, which takes the value too and does
    // not read it) when it is the current screen.
    void forwardEvent(const char16_t* text, std::uint32_t value) override;
    // slot 2 MA 0x00012ec0 App::OnFatalNetError (and the jump MA
    // 0x00012ebd): ReturnToMenusAndRelaunch.
    void onFatalError(std::int32_t hr) override;

    // --- +0x8: the frame callback (vtable 0x002e8458) --------------------------------
    // slot 1 MA 0x00014da0 App::FrameCallbackThunk: GameSession::Frame with
    // the dialog's form. OpenMA: a whole original frame, drawn and presented
    // outside the application's drawn frames, on the real clock.
    // ModalFrameHook slot 0: MA 0x000117e0 (a no-op).
    void runFrame() override {}
    // ModalFrameHook slot 1: MA 0x00014da0 App::FrameCallbackThunk, a session
    // frame with the dialog's form drawn over the rest.
    void renderFrame(engine::GoGuiForm* form) override { frame(form); }
    // The session frame the hook runs; false ends the session.
    bool frame(engine::GoGuiForm* form);

    // MA 0x00012ed0 (named App::ErrorDialogCallback): the network error box's
    // callback (context, phase, the App).
    static std::uint32_t errorDialogCallback(engine::GoGuiForm* form, int phase, std::uintptr_t app);

    // --- OpenMA: the frames ---------------------------------------------------------------
    // One game frame: `frameClock` is the GameClock's reading, which the
    // original's FrameClock() gives the timer. Runs a pass of the current
    // loop (and the work between loops). With `draw` the pass draws and
    // presents at the original's places, exactly the original's frame (the
    // GameClock's Original mode, the last game frame before a picture);
    // without it the drawing is left to drawFrame. It ends the blending's
    // game frame (SceneNode::finishGameFrame): what any part of it moved is
    // drawn blended from where it was until the next one.
    void gameFrame(double frameClock, bool draw);
    // One drawn frame: unless the last game frame drew it already, what the
    // last pass draws, blended by `alpha` between the previous game frame and
    // the last (RenderItem::setDrawAlpha), then presented.
    void drawFrame(float alpha);
    Phase phase() const { return m_phase; }
    DrawKind drawKind() const { return m_drawKind; }

    // --- the loops ---------------------------------------------------------------
    // MA 0x00014570 App::FrontEnd, the part before its loop: a direct
    // mission launch (TryDirectMissionLaunch) skips the menus; otherwise the
    // menu queued by the launch data is shown, the menu manager started (its
    // slot 1), the pause cleared and the front end's network listener set.
    // True when the menus run (the FrontEnd phase).
    bool frontEndBegin();
    // One pass of FrontEnd's loop without its drawing: the timer, the memory
    // frame, the input, ChatterBox, the sound, the current screen's command
    // (EnterFrontEnd on its request), the overlays' toggles, then the
    // command: 4 starts the game (the campaign port into the launch data),
    // 2 and 6 go back, any other opens a screen. False when the loop ends
    // (no screen, or a game was started).
    Pass frontEndPass(bool draw);
    // The part after FrontEnd's loop: the music stopped and deleted, every
    // screen destroyed, the players' mech choices kept across the level
    // file's load, the campaign port given to player 0. False when the level
    // file does not load.
    bool frontEndEnd();
    // MA 0x000143d0 App::TryDirectMissionLaunch: with -m:"<name>", unless
    // both triggers (channels 14 and 15 of device 0) are held over two input
    // updates 500 ms apart: Common.mgf mounted, EnterFrontEnd, then
    // \Missions\<name>.wdf or \Multiplay\<name>.wdf (multiplayer) as the
    // mission to load. False when there is no such switch or mission.
    bool tryDirectMissionLaunch();

    // MA 0x00015420 App::GameSession, the part before its loop: the network
    // pre-load, LoadLevel, the start of play (the HUD, the pause cleared, the
    // session's start time, the cameras, the rumble, the load's memory, the
    // time limit) and the frame callback. False when the level does not load
    // (the session ends at once).
    bool sessionBegin();
    // The part after its loop: the frame callback removed, the campaign told,
    // the rumble, the sounds and the network stopped, the Xbox Live session
    // kept in the launch data or removed, MA 0x00011000.
    void sessionEnd();
    // MA 0x00015190 App::LoadLevel: the loading screen, the mission archive,
    // the load log, the vehicles detached, Game::InitLevel, the vehicles
    // reattached, the players' loadouts (every allowed mech with -loadorder),
    // Game::PostLoadLevel, the load log's report. Returns InitLevel's result
    // (false when 0x003524ec forces a failure).
    bool loadLevel();
    // MA 0x000148f0 GameSession::Frame(form) without the drawing: the debug
    // camera, the start-of-match wait, the time limit, the timer, the input,
    // Game::Update, Game::PostUpdate, the sound, the menus and the pause, the
    // rumble, the objectives, the network, the mission end. False when the
    // session ends (EndOfGameLoop then begins).
    SessionResult sessionFrame(engine::GoGuiForm* form, bool draw);
    // MA 0x00012fe0 App::EndOfGameLoop, the part before its loop: the frame
    // callback removed, the error latch set, the chatter and the rumble
    // stopped.
    void endOfGameBegin();
    // One pass of its loop without the drawing (the timer paused, the input,
    // ChatterBox, the sound, the network, the menus; the fade's next step).
    // Broke when there is no screen, Ended when the fade is done.
    Pass endOfGamePass(bool draw);
    // After it: MA 0x001aa6a0 on the network.
    void endOfGameEnd();
    // MA 0x00011000 (unnamed): 0x0035126c (nothing else reads it) and the
    // loadouts' flag 0x00384970 cleared, at GameSession's end.
    void endSessionFlags();

    // MA 0x00011f40's tail (also the unnamed MA 0x00012000): the front
    // end's music \Music\Wrapper.wav, made once, faded in to 0xffff over 0.5 s.
    void startFrontEndMusic();

    // --- pieces of the loops ------------------------------------------------------
    // MA 0x00012060 App::InitRenderer: the display settings (640x480, -aa,
    // -vsynch:on|off, 60 Hz), Renderer::Init, the debug-shape helper and the
    // sprite batcher given the renderer, the App's camera (+0x44).
    bool initRenderer();
    // OpenMA, the soft relaunch (which stands in for XLaunchNewImage): what
    // InitRenderer attached is detached again while the renderer exists (the
    // original's process ends with both attached): the sprite batcher
    // (Sprite2DMgr::Detach, MA 0x00048e50; the scene's own attach is undone
    // by SceneMgr::Shutdown, MA 0x0004bd00, and the last detach releases the
    // pools' meshes and deletes it) and the debug-shape helper (OpenMA's
    // RenderHelper::detach), so that the next boot's InitRenderer attaches
    // fresh ones to its renderer. Nothing when InitRenderer did not attach.
    void detachRenderer();
    // MA 0x00012540 App::RenderScene(skipBegin): the terrain's size to the
    // scene, the blob shadows, the scene drawn between Clear(0x16) /
    // BeginScene and EndScene (unless skipBegin), the App's camera made the
    // active one again. True. OpenMA: drawing only (drawn frames).
    bool renderScene(bool skipBegin);
    // OpenMA (frame rate, PLAN 4.11): what RenderScene does that the game
    // reads, for a game frame that is not drawn: each view culled and its
    // render items prepared (SceneMgr::prepareViews: the LOD selection, the
    // animation nodes' wake-up), then the App's camera made the active one
    // again, at RenderScene's place in the frame.
    void prepareScene();
    // MA 0x00012600 App::DrawOverlayAndUpdatePause(form): the current
    // screen's command, the network HUD flag; drawn (with `draw`):
    // Clear(stencil), BeginScene, the controller picture, the debug text, the
    // HUDs and the screen (with the HUD flag), the timed overlay (deleted
    // once its time is up), the dialog's form, EndScene; then the command
    // acted on and the pause (single player: paused unless the HUD screen is
    // current and shows no menu; the sounds paused and resumed on a change).
    // Returns the command.
    std::uint32_t drawOverlayAndUpdatePause(engine::GoGuiForm* form, bool draw);
    void overlayDrawBegin(engine::GoGuiDispatch* screen);
    void overlayDrawEnd(engine::GoGuiForm* form);
    // MA 0x00012f60 App::UpdateDebugCameraToggle
    void updateDebugCameraToggle();
    // MA 0x00012190 App::DrawVersionOverlay and MA 0x00012220
    // App::DrawFpsOverlay: the toggles (White, Black pressed this frame) with
    // `toggle` (game frames), the text with `draw`.
    void versionOverlay(bool toggle, bool draw);
    void fpsOverlay(bool toggle, bool draw);
    // MA 0x00011b50 (named App::DrawDebugText): a formatted line (at most
    // 511 characters) with the World's text writer.
    static void drawDebugText(int x, int y, std::uint32_t color, const char* format, ...);
    // MA 0x00011bb0 App::DrawDebugCameraInfo: the default camera's values
    // (third-person, first-person, spiral) when its debug byte is set.
    static void drawDebugCameraInfo();

    // MA 0x000122e0 App::ReturnToMenusAndRelaunch(hr): once (0x0035240c):
    // a non-fatal error's box (dashboard network settings for 0x80151001
    // when chosen: OpenMA has none), then the menus queued for the next
    // boot (the main menu, the network menu to start) and the relaunch.
    void returnToMenusAndRelaunch(std::int32_t hr);
    // MA 0x00012830 (named App::HandleMessage2): a popup for the HUD screen
    // (paused in single player when asked), with its text.
    std::uint32_t handleMessage2(const void* message);
    // MA 0x00015070 App::PlayMovieInComponent(path, name) and MA 0x00014db0
    // App::PlayMovieInComponentCB: the first movie component of the current
    // screen's forms with that name plays the path. True when one did. The
    // path comes first: HandleMessage(1, a, b) passes a as the path and b as
    // the name (the callback's context is {b, a}; it compares b with the
    // component's name and copies a into its path).
    bool playMovieInComponent(std::uintptr_t path, std::uintptr_t name);

    // MA 0x000140e0 App::MountMissionArchive
    void mountMissionArchive();
    // MA 0x00012df0 App::WaitForMissionArchive
    void waitForMissionArchive();
    // MA 0x000141f0 App::PreloadMechTemplate(library, template, skin, name)
    void preloadMechTemplate(engine::MoeEntityLibrary* library, std::uint32_t templateUid, int skinIndex,
                             const std::string& skin);
    // MA 0x000142a0 App::LoadSinglePlayerLoadouts
    void loadSinglePlayerLoadouts();
    // MA 0x00014e30 App::PreloadAllowableMechs(library)
    void preloadAllowableMechs(engine::MoeEntityLibrary* library);
    // MA 0x00013940 (named App::GetPlayerLoadoutName; OpenMA:
    // App::GetPlayerMechTemplate): the player's mech template: the choice,
    // the level's first allowed mech (single player; becomes the choice), or
    // the template of the player's vehicle.
    std::uint32_t playerMechTemplate(int player);
    // MA 0x00012520 (unnamed): player 0 has a camera (+0xac).
    bool playerHasCamera() const;

    // MA 0x000116f0 App::ActivateEntityCB: PreActivate, then Activate, which
    // enables the entity's Execute when it works. True.
    static bool activateEntityCB(engine::MoeEntity& entity);

    // --- fields ----------------------------------------------------------------------
    engine::GoGuiManager* menus() const { return m_menus.get(); }
    MAGame* game() const { return m_game.get(); }
    bool vsync() const { return m_vsync; }
    void setVsync(bool on) { m_vsync = on; }
    engine::mgD3DCamera* camera() const { return m_camera; }
    bool debugCamera() const { return m_debugCamera; }
    void setDebugCamera(bool on) { m_debugCamera = on; }
    std::int32_t loadMemory() const { return m_loadMemory; }
    void setVersionOverlay(bool on) { m_versionOverlay = on; }
    void setFpsOverlay(bool on) { m_fpsOverlay = on; }
    void setShowInitErrors(bool on) { m_showInitErrors = on; }
    const AppInputBindings& inputBindings() const { return m_bindings; }
    // OpenMA: the screen the last front-end or session pass drew.
    engine::GoGuiDispatch* drawnScreen() const { return m_drawScreen; }
    // OpenMA (tests): the menu manager App::Init makes, and the phase.
    void setMenus(std::unique_ptr<engine::GoGuiManager> menus);
    void setPhase(Phase phase) { m_phase = phase; }
    std::uint32_t endFade() const { return m_endFade; }

private:
    void finishRun();
    void drawFrontEnd(engine::GoGuiDispatch* screen);
    void drawSession(engine::GoGuiForm* form);
    void drawEndOfGame(engine::GoGuiDispatch* screen);
    void drawEndOfGameFade();
    void present();
    double frameClock() const;
    double tickClock() const;

    std::unique_ptr<engine::GoGuiManager> m_menus; // +0x0c (MAFrontEndManager)
    std::unique_ptr<MAGame> m_game;                // +0x10
    bool m_debugHook = false;                      // +0x14 (Init calls a no-op when set)
    bool m_showInitErrors = false;                 // +0x15 (LoadLevel shows the entities that failed)
    bool m_flag16 = false;                         // +0x16
    std::uint32_t m_memoryBudget = 0x4000000;      // +0x18 (64 MiB; nothing reads it)
    bool m_versionOverlay = false;                 // +0x1c
    bool m_flag1d = true;                          // +0x1d
    bool m_sessionStartHook = false;               // +0x1e (GameSession calls MA 0x000fda40)
    bool m_fpsOverlay = false;                     // +0x1f
    bool m_flag20 = false;                         // +0x20
    AppInputBindings m_bindings;                   // +0x24
    bool m_vsync = true;                           // +0x40
    engine::mgD3DCamera* m_camera = nullptr;       // +0x44
    bool m_drawHud = true;                         // +0x48
    std::int32_t m_loadMemory = 0;                 // +0x4c
    engine::GoGuiForm* m_timedOverlay = nullptr;   // +0x50 (nothing sets it in retail)
    std::uint32_t m_timedOverlayExpiry = 0;        // +0x54 (GetTickCount)
    bool m_debugCamera = false;                    // +0x58
    std::uint32_t m_window60 = 0;                  // +0x60 (RenderWindow's first word)
    bool m_rendererAttached = false;               // OpenMA: InitRenderer attached the two helpers

    // OpenMA: the loops as phases, and what the last pass draws.
    Phase m_phase = Phase::NotStarted;
    DrawKind m_drawKind = DrawKind::None;
    double m_frameClock = 0.0;
    engine::GoGuiDispatch* m_drawScreen = nullptr;
    std::uint32_t m_endFade = 0;                // EndOfGameLoop's fade step ([esp+0x1c])
    std::uint32_t m_drawFade = 0;               // the step the last pass drew
    bool m_drawFadeOn = false;                  // the last pass drew the fade
    bool m_endFadeStarted = false;              // [esp+0x12]
    bool m_endFadeDone = false;                 // [esp+0x13]
    bool m_drawDebugCamera = false;             // the last session pass ran with the debug camera
    engine::GoGuiForm* m_drawForm = nullptr;    // the dialog's form the last session pass drew
    bool m_drawnSinceDraw = false;              // a game frame drew the picture since the last drawFrame
    engine::SoundMgr* m_sessionSound = nullptr; // GameSession's sound manager (read before the load)
    bool m_directMultiplayer = false; // the direct launch chose a multiplayer level (OPENMA_DEBUG_NET_LOCAL)
};

// OpenMA (tests): the steps of the App's frames as they run, in order, given
// to a sink (none by default: a branch per step).
namespace app_trace {
using Sink = void (*)(std::string_view step);
void setSink(Sink sink);
void note(std::string_view step);
} // namespace app_trace

// The App's process state, globals in the original (boot.md 13).
namespace app_state {
bool paused(); // 0x00352411
void setPaused(bool paused);
bool previousPaused(); // 0x00352410
bool sessionEnding();  // 0x0035240c ("the error box was shown / the session is ending")
void setSessionEnding(bool on);
bool frontEndEntered(); // 0x00352490 (EnterFrontEnd ran)
// The front end's music (0x0035242c; the menus of units G32 and G33 stop and
// start it too).
engine::SoundStream* frontEndMusic();
void setFrontEndMusic(engine::SoundStream* stream);
double sessionStartSeconds(); // 0x00352418 (the boot stopwatch at the session's start)
float sessionStartGameTime(); // 0x00352424
float timeLimitSeconds();     // 0x00352428 (-timelimit:, 0 for none)
void setSessionTimes(double startSeconds, float startGameTime, float timeLimit);
bool sessionStarted(); // 0x00352420 (set by GameSession; nothing reads it)
void setSessionStarted();
void clearWord35126c();            // 0x0035126c (MA 0x00011000)
const std::string& relaunchPath(); // 0x00352308 "d:\default.xbe"
bool blobShadows();                // 0x0033d060 (1 in retail)
// The development switches nothing sets in retail: the debug camera's text
// (0x0035240e), the controller picture (0x0035240f).
void setDebugCameraText(bool on);
void setControllerPicture(bool on);
// Everything back to the state before the first App (tests, the soft relaunch).
void reset();
} // namespace app_state

} // namespace ma::game
