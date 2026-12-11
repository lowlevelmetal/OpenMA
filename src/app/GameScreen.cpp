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
#include "app/Screens.h"
#include "core/Log.h"
#include "core/Paths.h"
#include "core/StringUtil.h"
#include "engine/core/GameClock.h"
#include "game/app/App.h"
#include "game/app/AppHost.h"
#include "game/app/FrameLog.h"
#include "game/app/GameMain.h"
#include "game/app/Launch.h"
#include "game/frontend/PlayerProfile.h"
#include "game/frontend/SaveGames.h"
#include "game/world/World.h"
#include "platform/Platform.h"
#include "render/Device.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"

#include <algorithm>
#include <filesystem>
#include <memory>
#include <utility>

namespace ma::app {
namespace {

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
        // starts with (the settings page's [Game], the original's values by
        // default).
        const auto saves = paths::userDataDir() / "U";
        std::filesystem::create_directories(saves, ec);
        game::savegames::setFolder(saves);
        game::profiles::setNewProfileDefaults(ctx.game);
        game::World::setFileManager(m_files.get());
        game::World::setInputLayer(&ctx.pads.layer());
        game::World::setGameLanguage(ctx.audio.language);
        game::World::setSoundOutput(ctx.mixer);
        // The command line the original reads from its launch data's "cmd".
        game::launch::store().setString("cmd", ctx.commandLine.gameArguments());
        m_clock.setMode(ctx.display.frameCap == 30 ? engine::GameClock::Mode::Original
                                                   : engine::GameClock::Mode::Blended);
        m_main = std::make_unique<game::GameMain>(*this);
    }

    ~GameScreen() override {
        m_main.reset();
        game::World::setFileManager(nullptr);
        game::World::setInputLayer(nullptr);
    }

    void update(Context& ctx, double dt) override {
        if (!m_main)
            return;
        m_frame = true;
        m_clock.setMode(ctx.display.frameCap == 30 ? engine::GameClock::Mode::Original
                                                   : engine::GameClock::Mode::Blended);
        m_clock.setPaused(ctx.gamePaused);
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
            game::frame_log::gameFrame(m_clock.gameFrames()); // OPENMA_DEBUG_FRAME_LOG
        }
    }

    bool usesScene() const override { return true; }

    // The game's renderer holds its device resources for the whole run (as
    // the original's did): another backend chosen on the settings page waits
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
    Context& m_ctx;
    std::unique_ptr<vfs::FileManager> m_files;
    engine::GameClock m_clock;
    std::unique_ptr<game::GameMain> m_main;
    double m_frameStart = 0.0;
    double m_lastReading = 0.0;        // the latest frameClockNow() of the game frame
    double m_lastOutsidePicture = 0.0; // when the last picture outside the drawn frames was presented
    bool m_blocked = false;            // pictures were presented outside the drawn frames
    bool m_frame = false;              // an RHI frame is open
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
