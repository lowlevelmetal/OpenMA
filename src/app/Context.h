// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "app/CommandLine.h"
#include "app/GameData.h"
#include "app/Settings.h"
#include "audio/AudioDevice.h"
#include "audio/Mixer.h"
#include "core/GameSettings.h"
#include "input/Pads.h"
#include "platform/Input.h"
#include "render/DisplaySettings.h"
#include "render/ImGuiRenderer.h"
#include "render/Overlay2D.h"
#include "render/Renderer.h"
#include "ui/DebugOverlays.h"
#include "ui/SettingsModel.h"
#include "vfs/Vfs.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

namespace ma::app {

class Screen;

// Long-lived state shared by all screens. Modules that land later add their
// long-lived objects here (the virtual Xbox pads, the mixer and audio device,
// the network session), each created in app::run.
struct Context {
    CommandLine commandLine;
    Settings settings;
    std::filesystem::path settingsPath;
    render::DisplaySettings display;
    // [Audio], [Game] and [Advanced] (core/GameSettings.h): OpenMA's option
    // screens change them while the game runs; the modules read them from here.
    settings::Audio audio;
    settings::Game game;
    settings::Advanced advanced;

    render::Renderer renderer;
    platform::Input input;
    // The four virtual Xbox controllers and the original's input layer reading them ([Controls] settings,
    // sampled from `input` every frame).
    input::Pads pads;
    std::unique_ptr<render::Overlay2D> overlay;
    std::unique_ptr<render::ImGuiRenderer> imgui;

    // The sound: the mixer with the Xbox DirectSound's semantics that the ported sound code plays through,
    // and the output device playing it, opened by app::run from [Audio] (the speakers and the device) and
    // opened again when they change. The Advanced options' master volume is the device's gain; the Sound,
    // Music and Speech volumes (audio.channel(type)) are the ported SoundMgr's master volumes.
    std::shared_ptr<audio::Mixer> mixer = std::make_shared<audio::Mixer>();
    audio::AudioDevice audioOut;

    // The game data source in use: set once a usable source was chosen
    // (configured, --source or the setup screen) by useGameSource.
    std::optional<GameSource> gameSource;
    // The disc's files, the game source's root (the original's D:), mounted
    // by useGameSource; empty until then. The game's file layer maps the
    // same root as its D: drive (vfs::FileManager::mapDrive('D',
    // gameSource->files)) and mounts the packages from there.
    vfs::Vfs disc;

    // Takes `source` (accepted by checkGameSource, which opened its files)
    // for this run, mounts its root as `disc` and gives the engine the
    // executable the source was identified by (engine::setGameExecutable),
    // which the original's embedded shaders are read from.
    void useGameSource(GameSource source);

    render::Device& device() { return *renderer.device; }
    platform::Window& window() { return *renderer.window; }

    // Work to run after the current frame is presented (e.g. applying new
    // display settings outside of any render pass).
    std::vector<std::function<void()>> afterFrame;

    // Screen switching: set `nextScreen` to change screens at the end of the
    // frame; set `quit` to leave the game.
    std::unique_ptr<Screen> nextScreen;
    bool quit = false;
    // OpenMA: F10's frame rate counter ([Display] ShowFps, read at start).
    bool showFps = false;

    // OpenMA's settings, which the game's Options and pause menus show
    // (game/frontend/OpenMAMenus.h), and the debug overlays the Advanced
    // page switches on.
    std::unique_ptr<ui::SettingsModel> settingsModel;
    ui::DebugOverlays debugOverlays;
    // The game must not advance this frame: ([Game] PauseInBackground)
    // another window has the focus. Set by app::run before Screen::update;
    // the game screen skips the original's frame while it is set.
    bool gamePaused = false;

    // Writes settings (including [Display]) to disk.
    void saveSettings();
};

// One full-window state of the application: the setup screen, the game.
// Per frame the app calls update() (inside an ImGui frame, so screens may use
// ImGui), then drawScene() if usesScene(), then drawOverlay().
class Screen {
public:
    virtual ~Screen() = default;
    virtual void update(Context& ctx, double dt) = 0;
    virtual bool usesScene() const { return false; }
    virtual void drawScene(Context&) {}
    virtual void drawOverlay(Context&) {}
    // The window was activated again after another application had it.
    virtual void activated(Context&) {}
    // The screen binds the key itself (app::run then leaves F10-F12 to it).
    virtual bool bindsKey(platform::Key) const { return false; }
    // OpenMA: the renderer is about to be replaced (another backend chosen in
    // the Video options). Release every device resource and return true, or
    // return false to keep the renderer (the change then waits for the next
    // start).
    virtual bool releaseRenderer(Context&) { return true; }
    // The new renderer is in place: make the device resources again.
    virtual void rendererReplaced(Context&) {}
};

} // namespace ma::app
