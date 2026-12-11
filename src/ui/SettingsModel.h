#pragma once

// OpenMA's settings, as the game's option screens edit them: the pages of
// rows (ui/SettingsPages.h), the app state they change, and what a change
// does. Display changes are applied after the frame (outside any render
// pass, through the app's afterFrame list), the rest by changing the
// settings structs the other modules read; a change is saved to openma.ini
// when the screen that made it is accepted or left (saveIfChanged), and a
// screen that is cancelled puts back what it found (snapshot / restore), as
// the original's Volume menu puts its volumes back.
//
// OpenMA-only (parity class O): the original has no settings of its own
// beyond its Volume, Controller Options/Configuration and Difficulty menus,
// whose defaults the [Audio] and [Game] rows reproduce
// (docs/parity/settings.md). The screens that show these rows are the game's
// (game/frontend/OpenMAMenus.h), built from its own GoGui components.

#include "core/GameSettings.h"
#include "input/Bindings.h"
#include "render/DisplaySettings.h"
#include "ui/BindingCapture.h"
#include "ui/OptionModel.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace ma::render {
struct Renderer;
}
namespace ma::platform {
class Input;
}
namespace ma::input {
class Pads;
}

namespace ma::ui {

// The game data rows' view of the app's game data source.
struct GameDataHooks {
    std::function<std::string()> current;    // the source in use, one line ("" = none)
    std::function<std::string()> configured; // openma.ini's [GameData] Source
    std::function<void()> runSetup;          // leaves for the setup screen (empty: not offered)
};

// What the settings change: the app's long-lived state, by reference (it
// outlives the model).
struct SettingsContext {
    render::Renderer& renderer;
    render::DisplaySettings& display; // the settings in force (the device's after the frame)
    settings::Audio& audio;
    settings::Game& game;
    settings::Advanced& advanced;
    bool& showFps; // [Display] ShowFps, F10
    // Work run after the frame is presented (app::Context::afterFrame).
    std::vector<std::function<void()>>& afterFrame;
    const platform::Input* input = nullptr; // the connected gamepads
    input::Pads* pads = nullptr;            // [Controls]: the bindings, ports, mouse and vibration
    // Writes every section of openma.ini.
    std::function<void()> save;
    // Replaces the renderer with one made from `settings` (another backend),
    // run after the frame; false when the current screen cannot let go of
    // its device now, and the change waits for the next start. Empty: always
    // at the next start.
    std::function<bool(const render::DisplaySettings& settings)> replaceRenderer;
    GameDataHooks gameData;
    // The audio output devices to offer (ui::audioOutputDevices in the app;
    // empty: none but the system's default).
    std::function<std::vector<std::string>()> audioDevices;
    std::filesystem::path settingsPath;   // openma.ini, shown on the Advanced page
    std::filesystem::path logPath;        // the log file, shown on the Advanced page
    bool logLevelFromCommandLine = false; // --log-level chose this run's level
};

// The pages of OpenMA's options (each a screen of the game's Options and
// pause menus).
enum class SettingsPage : std::uint8_t {
    Video,       // the renderer, the window, the frame rate, the picture
    Controls,    // the keyboard and mouse's port, the mouse, gamepads' ports and vibration
    KeyBindings, // which key, mouse button or gamepad control presses each Xbox control
    Advanced,    // the sound output and language, OpenMA's game options, new profiles, development, files
};
inline constexpr int kSettingsPageCount = 4;
const char* settingsPageName(SettingsPage page);

// Everything a page can change, to put back when its screen is cancelled.
struct SettingsSnapshot {
    render::DisplaySettings display;
    settings::Audio audio;
    settings::Game game;
    settings::Advanced advanced;
    input::ControlSettings controls;
    bool showFps = false;
};

class SettingsModel {
public:
    explicit SettingsModel(SettingsContext context);
    ~SettingsModel();
    SettingsModel(const SettingsModel&) = delete;
    SettingsModel& operator=(const SettingsModel&) = delete;

    SettingsContext& context() { return m_ctx; }

    // A page's rows, built now (the displays, display modes and audio
    // devices are read again). `inGame`: shown from the pause menu, where
    // what would end the game (another game data source) is not offered.
    OptionList page(SettingsPage page, bool inGame);

    // What the settings are now, and putting them back (display changes
    // applied after the frame as any other); the changes are saved.
    SettingsSnapshot snapshot() const;
    void restore(const SettingsSnapshot& snapshot);

    // The game must not advance this frame: ([Game] PauseInBackground, an
    // OpenMA option) the window has lost the focus.
    bool pausesGame(bool windowActive) const { return m_ctx.game.pauseInBackground && !windowActive; }

    // A setting changed: saved by the next saveIfChanged.
    void markChanged() { m_dirty = true; }
    bool dirty() const { return m_dirty; }
    // Saves now if anything changed.
    void saveIfChanged();
    // Changes the display settings now and applies them to the device after
    // the frame (outside any render pass); changes made in one frame are
    // applied together. A renderer change replaces the renderer when the app
    // can, else it waits for the next start.
    void changeDisplay(const std::function<void(render::DisplaySettings&)>& change);

    // The renderer: what the last replacement did ("" before any), and
    // whether a change waits for the next start.
    const std::string& rendererNote() const { return m_rendererNote; }
    bool rendererChangeWaits() const { return m_rendererWaits; }
    // The display settings the model started with (the device's at start).
    const render::DisplaySettings& startDisplay() const { return m_startDisplay; }
    const settings::Audio& startAudio() const { return m_startAudio; }

    // The key bindings' capture (the key bindings page's cells start it; the
    // app polls it every drawn frame and keeps the devices from the game
    // while it holds them).
    BindingCapture& capture() { return m_capture; }

private:
    void applyDisplay(const render::DisplaySettings& old);

    SettingsContext m_ctx;
    bool m_dirty = false;
    bool m_displayQueued = false; // an afterFrame application is pending
    render::DisplaySettings m_startDisplay;
    settings::Audio m_startAudio;
    std::string m_rendererNote;
    bool m_rendererWaits = false;
    BindingCapture m_capture;
};

// The audio output devices SDL lists (initialising its audio subsystem when
// nothing has yet), the system's default not included.
std::vector<std::string> audioOutputDevices();

} // namespace ma::ui
