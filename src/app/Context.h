// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "app/CommandLine.h"
#include "app/GameData.h"
#include "app/Settings.h"
#include "input/Pads.h"
#include "platform/Input.h"
#include "render/DisplaySettings.h"
#include "render/ImGuiRenderer.h"
#include "render/Overlay2D.h"
#include "render/Renderer.h"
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

    render::Renderer renderer;
    platform::Input input;
    // The four virtual Xbox controllers and the original's input layer reading them ([Controls] settings,
    // sampled from `input` every frame).
    input::Pads pads;
    std::unique_ptr<render::Overlay2D> overlay;
    std::unique_ptr<render::ImGuiRenderer> imgui;

    // The game data source in use: set once a usable source was chosen
    // (configured, --source or the setup screen) by useGameSource.
    std::optional<GameSource> gameSource;
    // The disc's files, the game source's root (the original's D:), mounted
    // by useGameSource; empty until then. The game's file layer maps the
    // same root as its D: drive (vfs::FileManager::mapDrive('D',
    // gameSource->files)) and mounts the packages from there.
    vfs::Vfs disc;

    // Takes `source` (accepted by checkGameSource, which opened its files)
    // for this run and mounts its root as `disc`.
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
};

} // namespace ma::app
