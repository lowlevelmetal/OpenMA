#pragma once

// The game's process: main (MA 0x00011520) and what starts it, as OpenMA runs
// them inside its application (app::GameScreen).
//
// The original boots once per XBE launch: _cinit runs the static
// initialisers (the App's constructor among them), then main: the
// contiguous-memory hooks, the module memory's accounting, App::Init (a blue
// screen when it fails), App::Run, App::Shutdown. Run never returns: every
// game session ends with XLaunchNewImage, which boots the executable again
// with the launch data. OpenMA (boot.md 4.6): the boot runs in the first game
// frame, and a relaunch is a soft one: the App, the World, the menus and the
// renderer are torn down, the launch-data store is replaced by what the
// relaunch carried, and the static initialisers and main run again.

#include "game/app/AppHost.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace ma::game {

class App;

class GameMain {
public:
    explicit GameMain(AppHost& host);
    // OpenMA: main's App::Shutdown (the original never gets there), then the
    // App deleted and the game's process state released.
    ~GameMain();
    GameMain(const GameMain&) = delete;
    GameMain& operator=(const GameMain&) = delete;

    // One game frame (see App::gameFrame); the first boots the process, and
    // a relaunch requested during the frame happens at its end.
    void gameFrame(double frameClock, bool draw);
    // One drawn frame (see App::drawFrame); the blue screen while Init failed.
    void drawFrame(float alpha);

    bool booted() const { return m_booted; }
    bool initFailed() const { return m_initFailed; }
    std::uint32_t relaunches() const { return m_relaunches; }

    // MA 0x00011380 App::AccountModuleMemory: the memory the executable and
    // the kernel use (GlobalMemoryStatus's total less the available, less 64
    // MiB on a 128 MiB development kit) charged to a "Modules" heap, less what
    // the current heap's subtree holds.
    static void accountModuleMemory();

private:
    void boot();
    void relaunch(std::optional<std::vector<std::byte>> launchData);
    void teardown();
    // OpenMA, the two ends of the teardown: the renderer's objects that
    // process globals hold given back while it exists, and the globals that
    // a new process finds empty emptied once the World is gone.
    void releaseWhileRendererExists();
    void forgetProcessState();
    void drawFailedInitScreen();

    AppHost& m_host;
    bool m_booted = false;
    bool m_initFailed = false;
    std::uint32_t m_relaunches = 0;
};

} // namespace ma::game
