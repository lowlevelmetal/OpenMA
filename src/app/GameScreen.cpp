// The game screen: where the ported original runs (unit G01's GameMain:
// main, the App and its loops; local/re/maps/boot.md).
//
// OpenMA's frame and the original's are apart (docs/architecture.md, "Frame
// rate"): each frame of the application the GameClock is told the real time
// that passed and the game frames due run one by one, each fed the clock's
// reading as the original's FrameClock(); the picture is then drawn at the
// clock's alpha. In the Original mode ([Display] FrameCap 30, the default)
// the last game frame before a picture draws it itself, at the original's
// places in its frame: the console's picture exactly.
//
// The game's file layer maps the game source's root as D: (its archives are
// mounted from there by the game) and a folder of the user's data as T: (the
// title's saves and settings); the profiles' save games (the Xbox's U:) live
// in the user data's U folder.
//
// OpenMA's pointer lock (docs/controls.md, "Pointer lock"): after the game
// frames the screen tells the input module's PointerLock what the game shows
// and turns SDL's relative mouse mode on while a mission is played, off for
// the menus, the pause, message boxes, the loading screen, cut-scenes and
// whenever the window is in the background.
#include "app/FrameTiming.h"
#include "app/Screens.h"
#include "core/Log.h"
#include "core/Paths.h"
#include "core/Random.h"
#include "core/StringUtil.h"
#include "engine/core/GameClock.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/movie/Movie.h"
#include "game/app/App.h"
#include "game/app/AppHost.h"
#include "game/app/FrameLog.h"
#include "game/app/GameMain.h"
#include "game/app/Launch.h"
#include "game/frontend/PlayerProfile.h"
#include "game/frontend/SaveGames.h"
#include "game/player/MAPlayer.h"
#include "game/player/MouseAim.h"
#include "game/world/EntityAccess.h"
#include "game/world/GameRandom.h"
#include "game/world/World.h"
#include "input/Recorder.h"
#include "platform/Input.h"
#include "platform/Platform.h"
#include "platform/Window.h"
#include "render/Device.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"

#include <imgui.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <optional>
#include <string_view>
#include <utility>

namespace ma::app {
namespace {

// Development aid: OPENMA_DEBUG_GAME_TRACE=<file> writes a line per game
// frame: the application frame it ran in (OPENMA_DEBUG_SHOT_FRAMES's numbers
// when the game screen is the first), the game frame, the frame clock
// Timer::Tick read, the game time and step, the C runtime's rand() state, the
// game RNG's draws and last output, and player 1's vehicle position. Two runs
// of an input recording (on two backends, say) played the same game when their
// traces are the same.
class GameTrace {
public:
    GameTrace() {
        if (const char* path = std::getenv("OPENMA_DEBUG_GAME_TRACE"); path != nullptr && *path != '\0') {
            m_out.open(str::toPath(path), std::ios::trunc);
            if (!m_out)
                log::warn("game: cannot write the game trace {}", path);
        }
    }

    void frame(std::uint64_t appFrame, std::uint64_t gameFrame) {
        if (!m_out.is_open())
            return;
        Vec3 at;
        if (engine::MoeEntity* player = game::PlayerList::getPlayer(0, nullptr);
            player != nullptr && player->library() != nullptr) {
            const std::uint32_t uid = static_cast<game::MAPlayer*>(player)->vehicleUid();
            if (engine::MoeEntity* vehicle = player->library()->findInUidMap(uid))
                at = game::entity_access::position(vehicle);
        }
        const game::GameRandom* rng = game::GameRandom::instance();
        const Timer& timer = engine::gameTimer();
        m_out << std::format(
            "app {} game {} clock {:.6f} time {} dt {} crt {:08x} rng {} {:08x} player {} {} {}\n", appFrame,
            gameFrame, timer.lastNow(), timer.gameTimeMs(), timer.frameDtMs(), crtRand().state(),
            rng != nullptr ? rng->calls() : 0u, rng != nullptr ? rng->lastOutput() : 0u, at.x, at.y, at.z);
        m_out.flush();
    }

private:
    std::ofstream m_out;
};

// Development aid: OPENMA_DEBUG_POINTER_LOCK=0 never captures the mouse (to
// keep the cursor while debugging a mission).
bool pointerLockAllowed() {
    static const bool allowed = [] {
        const char* v = std::getenv("OPENMA_DEBUG_POINTER_LOCK");
        return v == nullptr || std::string_view(v) != "0";
    }();
    return allowed;
}

class GameScreen final : public Screen, public game::AppHost {
public:
    explicit GameScreen(Context& ctx) : m_ctx(ctx) {
        std::string error;
        if (ctx.gameSource)
            m_files = vfs::mountPackages(*ctx.gameSource, {}, false, &error);
        if (!m_files) {
            log::error("game: the game data cannot be mounted: {}", error);
            return;
        }
        std::error_code ec;
        const auto titleData = paths::userDataDir() / "T";
        std::filesystem::create_directories(titleData, ec);
        m_files->mapHostDrive('T', titleData);
        // The profiles' save games (the Xbox's U:), and what a new profile
        // starts with ([Game], the Advanced options' New profiles, the
        // original's values by default).
        const auto saves = paths::userDataDir() / "U";
        std::filesystem::create_directories(saves, ec);
        game::savegames::setFolder(saves);
        game::profiles::setNewProfileDefaults(ctx.game);
        game::World::setFileManager(m_files.get());
        game::World::setInputLayer(&ctx.pads.layer());
        game::World::setGameLanguage(ctx.audio.language);
        game::World::setSoundOutput(ctx.mixer);
        // A recording playing back is the movies' clock too (Bink's,
        // engine::BinkMovie::setClockOverride), as it is GetTickCount's.
        engine::BinkMovie::setClockOverride([&layer = ctx.pads.layer()]() -> std::optional<double> {
            const input::InputRecorder& recorder = layer.recorder();
            if (recorder.playbackActive())
                return recorder.frameTime();
            return std::nullopt;
        });
        // The command line the original reads from its launch data's "cmd".
        game::launch::store().setString("cmd", ctx.commandLine.gameArguments());
        m_clock.setMode(ctx.display.frameCap == 30 ? engine::GameClock::Mode::Original
                                                   : engine::GameClock::Mode::Blended);
        m_main = std::make_unique<game::GameMain>(*this);
    }

    ~GameScreen() override {
        releasePointer();
        m_main.reset();
        engine::BinkMovie::setClockOverride({});
        game::World::setFileManager(nullptr);
        game::World::setInputLayer(nullptr);
    }

    void update(Context& ctx, double dt) override {
        const std::uint64_t appFrame = m_appFrames++;
        if (!m_main)
            return;
        m_frame = true;
        m_clock.setMode(ctx.display.frameCap == 30 ? engine::GameClock::Mode::Original
                                                   : engine::GameClock::Mode::Blended);
        m_clock.setPaused(ctx.gamePaused);
        // A recording playing back (OPENMA_DEBUG_INPUT_PLAYBACK, the original's
        // /Si) is the game's clock: one game frame per drawn frame (lockstep),
        // from the first drawn frame on (timing::playbackLockstep).
        const input::InputRecorder& recorder = ctx.pads.layer().recorder();
        const bool scheduled = timing::DisplaySchedule::fromEnvironment().has_value();
        m_clock.setLockstep(timing::playbackLockstep(recorder, scheduled));
        // Blocking work in the last game frames (a modal dialog's own frames,
        // the loading screen's) ran the real time it took on frames of its
        // own: it is not run again as game frames.
        if (std::exchange(m_blocked, false))
            dt = std::min(dt, engine::GameClock::kFrameSeconds);
        m_clock.advance(dt);
        if (!m_clock.paused())
            m_simTime += dt;
        const bool original = m_clock.mode() == engine::GameClock::Mode::Original;
        while (m_clock.pendingFrames() > 0) {
            const bool last = m_clock.pendingFrames() == 1;
            m_frameStart = platform::nowSeconds();
            m_lastReading = 0.0;
            m_main->gameFrame(m_clock.beginGameFrame(), original && last);
            m_clock.resumeAt(m_lastReading);
            m_trace.frame(appFrame, m_clock.gameFrames());
            game::frame_log::gameFrame(m_clock.gameFrames()); // OPENMA_DEBUG_FRAME_LOG
            // A playback that starts in a game frame without a file read
            // beforehand (one held in memory) drops the other frames due.
            if (!m_clock.lockstep() && timing::playbackLockstep(recorder, scheduled))
                m_clock.setLockstep(true);
        }
        updatePointer(ctx, dt, !m_blocked && game::gameTakesPointer(ctx.pads.settings().keyboardPort),
                      game::menuHasScreen());
    }

    bool usesScene() const override { return true; }

    // The game's renderer holds its device resources for the whole run (as
    // the original's did): another backend chosen in the Video options waits
    // for the next start.
    bool releaseRenderer(Context&) override { return !m_main; }

    void drawScene(Context&) override {
        if (!m_main)
            return;
        m_main->drawFrame(static_cast<float>(m_clock.alpha()));
        if (game::frame_log::enabled()) // OPENMA_DEBUG_FRAME_LOG
            game::frame_log::drawnFrame(++m_drawnFrames, platform::nowSeconds(), m_simTime,
                                        m_clock.gameFrames(), m_clock.alpha());
    }

    // --- game::AppHost -------------------------------------------------------------------
    render::Device* rhi() override { return &m_ctx.device(); }

    double frameClockNow() override {
        const double reading = m_clock.now() + (platform::nowSeconds() - m_frameStart);
        m_lastReading = std::max(m_lastReading, reading);
        return reading;
    }

    // The RHI frame is ended (the game's Present closed its pass) and the
    // next begun, the window's events handled in between (a request to quit
    // is kept for the application's loop). Such pictures come at most at the
    // original's rate (a modal dialog's frames each run input, menus and
    // sound, as the console's did once per picture; the loading screen's
    // come every tenth of a second).
    void pictureOutsideDrawFrame() override {
        if (!m_frame)
            return;
        m_blocked = true;
        // The loading screen and a modal dialog's own frames have the screen:
        // the mouse is free.
        if (m_ctx.pads.pointerLock().captured())
            updatePointer(m_ctx, 0.0, false, m_ctx.pads.pointerLock().menu());
        render::Device& dev = m_ctx.device();
        dev.beginOverlay({0, 0, 0, 1});
        dev.endOverlay();
        if (const double since = platform::nowSeconds() - m_lastOutsidePicture;
            since >= 0.0 && since < engine::GameClock::kFrameSeconds)
            platform::sleepPrecise(engine::GameClock::kFrameSeconds - since);
        m_lastOutsidePicture = platform::nowSeconds();
        dev.endFrame();
        // The next frame must begin (the application's loop goes on drawing in
        // it): while the window is minimised the events are waited for, as the
        // original's load would have gone on blocking.
        for (;;) {
            const auto ev = platform::pollEvents(nullptr);
            if (ev.quitRequested)
                m_ctx.quit = true;
            if (ev.resized)
                dev.notifyResized();
            if (dev.beginFrame())
                break;
            platform::waitForEvents(0.05);
        }
    }

    void sleepMs(std::uint32_t ms) override { platform::sleepPrecise(static_cast<double>(ms) / 1000.0); }

    // The relaunch boots a game whose file layer has no archives yet.
    void processRestarting() override {
        if (m_files)
            m_files->unmountAll();
    }

private:
    // OpenMA's pointer lock: the policy's state for this frame (`gameplay`:
    // the game wants the mouse; `menu`: a menu has the screen, for the
    // keyboard's Escape), applied to the window. Relative mode is set again
    // whenever SDL's state differs from the policy's; ImGui leaves the
    // hidden cursor alone meanwhile.
    void updatePointer(Context& ctx, double dt, bool gameplay, bool menu) {
        input::Pads& pads = ctx.pads;
        platform::Window& window = ctx.window();
        const input::MouseSettings& mouse = pads.settings().mouse;
        if (!m_rawInputSet || m_rawInput != mouse.rawInput) {
            platform::Input::setMouseRawInput(mouse.rawInput);
            m_rawInput = mouse.rawInput;
            m_rawInputSet = true;
        }
        input::PointerLock::Inputs in;
        in.enabled = pads.settings().keyboardPort >= 0 && !pads.layer().recorder().playbackActive() &&
                     pointerLockAllowed();
        in.gameplay = gameplay;
        in.menu = menu;
        in.focused = window.focused();
        in.overlay = ctx.gamePaused;
        for (int b = 1; b <= 5; ++b)
            if (ctx.input.mouseDown(static_cast<platform::MouseButton>(b)))
                in.buttons |= 1u << b;
        in.dt = dt;
        input::PointerLock& lock = pads.pointerLock();
        const bool was = lock.captured();
        if (gameplay != lock.gameplay())
            log::debug("input: the game {} the mouse (frame {})", gameplay ? "wants" : "lets go of",
                       m_appFrames);
        lock.update(in);
        const bool captured = lock.captured();
        if (captured != was)
            log::info("input: mouse {}", captured ? "captured" : "released");
        // Let go for a menu: the cursor appears in the middle of the window.
        if (was && !captured && in.focused)
            ctx.input.centerMouse(window);
        if (platform::Input::relativeMouse(window) != captured)
            platform::Input::setRelativeMouse(window, captured);
        ImGuiIO& io = ImGui::GetIO();
        constexpr ImGuiConfigFlags kCaptured =
            ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoMouseCursorChange;
        if (captured)
            io.ConfigFlags |= kCaptured;
        else
            io.ConfigFlags &= ~kCaptured;
        const platform::Extent pixels = window.pixelSize();
        pads.setPointerArea({static_cast<float>(pixels.width), static_cast<float>(pixels.height)});
    }

    void releasePointer() {
        if (!m_ctx.pads.pointerLock().captured())
            return;
        m_ctx.pads.pointerLock().reset();
        if (m_ctx.renderer.window)
            platform::Input::setRelativeMouse(m_ctx.window(), false);
        if (ImGui::GetCurrentContext() != nullptr)
            ImGui::GetIO().ConfigFlags &= ~(ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoMouseCursorChange);
    }

    Context& m_ctx;
    std::unique_ptr<vfs::FileManager> m_files;
    engine::GameClock m_clock;
    std::unique_ptr<game::GameMain> m_main;
    double m_frameStart = 0.0;
    double m_lastReading = 0.0;        // the latest frameClockNow() of the game frame
    double m_lastOutsidePicture = 0.0; // when the last picture outside the drawn frames was presented
    bool m_blocked = false;            // pictures were presented outside the drawn frames
    bool m_frame = false;              // an RHI frame is open
    std::uint64_t m_appFrames = 0;
    GameTrace m_trace;
    bool m_rawInput = true;     // the [Controls] MouseRawInput last given to SDL
    bool m_rawInputSet = false; // ... once given
    // The frame-rate log's (OPENMA_DEBUG_FRAME_LOG): the real time told to the
    // clock while it ran, the frames drawn.
    double m_simTime = 0.0;
    std::uint64_t m_drawnFrames = 0;
};

} // namespace

std::unique_ptr<Screen> makeGameScreen(Context& ctx) {
    return std::make_unique<GameScreen>(ctx);
}

} // namespace ma::app
