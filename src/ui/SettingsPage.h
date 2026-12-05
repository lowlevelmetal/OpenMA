#pragma once

// OpenMA's settings page: an ImGui window of tabs that F2 or a gamepad's
// Guide button opens over any screen (the original's controls never use
// Guide). It works with the mouse, the keyboard and a gamepad (ImGui
// navigation; LB/RB or Ctrl+Page Up/Down change tabs, Escape or B closes).
// While it is open the game is paused (app::Context::gamePaused). Changes
// apply at once: display changes after the frame (outside any render pass,
// through the app's afterFrame list), the rest by changing the settings
// structs the other modules read; every change is saved to openma.ini once
// no control is held. Other modules contribute tabs with addTab.
//
// OpenMA-only (parity class O): the original has no settings of its own
// beyond its Volume, Controller Options/Configuration and Difficulty menus,
// whose defaults the Audio and Game tabs reproduce (docs/parity/settings.md).

#include "core/GameSettings.h"
#include "render/DisplaySettings.h"
#include "ui/SettingsWidgets.h"

#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace ma::render {
struct Renderer;
}
namespace ma::platform {
class Input;
}

namespace ma::ui {

// The Game data tab's view of the app's game data source.
struct GameDataHooks {
    std::function<std::string()> current;     // the source in use, one line ("" = none)
    std::function<std::string()> currentPath; // its path ("" = none)
    std::function<std::string()> configured;  // openma.ini's [GameData] Source
    struct Check {
        bool ok = false;
        std::string message;
    };
    // Checks a source (the saved one, else the one in use); run on another
    // thread, so it must not touch the app's state.
    std::function<Check(const std::string& path)> check;
    std::function<void()> runSetup; // leaves for the setup screen (empty: not offered)
};

// What the page changes: the app's long-lived state, by reference (it
// outlives the page).
struct SettingsContext {
    render::Renderer& renderer;
    render::DisplaySettings& display; // the settings in force (the device's after the frame)
    settings::Audio& audio;
    settings::Game& game;
    settings::Advanced& advanced;
    bool& showFps; // [Display] ShowFps, F10
    // Work run after the frame is presented (app::Context::afterFrame).
    std::vector<std::function<void()>>& afterFrame;
    const platform::Input* input = nullptr; // the gamepads overlay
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
    std::filesystem::path settingsPath;   // openma.ini, shown on the Advanced tab
    std::filesystem::path logPath;        // the log file, shown on the Advanced tab
    bool logLevelFromCommandLine = false; // --log-level chose this run's level
};

class SettingsPage;

// What a tab's draw function gets, each frame it is shown.
struct TabContext {
    SettingsPage& page;
    SettingsContext& settings;
    Rows& rows;
    bool reset = false;    // "Reset this tab" was pressed: set every row to its default
    bool appeared = false; // first frame of the tab since the page opened or the tab was chosen

    // A setting changed: the page saves openma.ini once no control is held.
    void changed();
    // Changes the display settings now and applies them to the device after
    // the frame (outside any render pass); changes made in one frame are
    // applied together. A renderer change replaces the renderer when the
    // app can, else it waits for the next start.
    void changeDisplay(const std::function<void(render::DisplaySettings&)>& change);
};

// The standard tabs' places; another module's tab goes between them.
inline constexpr int kVideoTabOrder = 100;
inline constexpr int kAudioTabOrder = 200;
inline constexpr int kControlsTabOrder = 300;
inline constexpr int kGameTabOrder = 400;
inline constexpr int kGameDataTabOrder = 500;
inline constexpr int kAdvancedTabOrder = 600;

class SettingsPage {
public:
    using DrawTab = std::function<void(TabContext&)>;

    explicit SettingsPage(SettingsContext context);
    ~SettingsPage();
    SettingsPage(const SettingsPage&) = delete;
    SettingsPage& operator=(const SettingsPage&) = delete;

    // Adds a tab, or replaces the tab of the same name (so a module's page
    // takes a placeholder's place). Tabs show by `order`, then in the order
    // they were added. `resettable`: the tab has "Reset this tab" (its draw
    // function honours TabContext::reset).
    void addTab(std::string name, int order, DrawTab draw, bool resettable = true);
    bool removeTab(std::string_view name);
    std::vector<std::string> tabNames() const;

    // Opens the page (on `tab`, a name without regard to case or a 1-based
    // number, when given), closes it, or switches.
    void open(std::string_view tab = {});
    void close();
    void toggle() { isOpen() ? close() : open(); }
    bool isOpen() const { return m_open; }
    // F2 (unless the screen binds it) or any gamepad's Guide button went
    // down this frame: the page opens or closes. The original's controls
    // never use Guide (the Xbox controller had none).
    static bool toggleRequested(const platform::Input& input, bool screenBindsF2);
    // The game must not advance this frame: the page is open, or ([Game]
    // PauseInBackground, an OpenMA option) the window has lost the focus.
    bool pausesGame(bool windowActive) const {
        return m_open || (m_ctx.game.pauseInBackground && !windowActive);
    }
    const std::string& currentTab() const { return m_current; }
    // The help line under the tab in the last frame (the row under the
    // pointer or with the keyboard/gamepad focus).
    const std::string& currentHelp() const { return m_rows.help(); }

    // Per frame, inside the ImGui frame, after the screen's update: the page
    // when it is open, and the debug overlays chosen on the Advanced tab.
    void draw();

    SettingsContext& context() { return m_ctx; }
    void markChanged() { m_dirty = true; }
    void changeDisplay(const std::function<void(render::DisplaySettings&)>& change);
    // Saves now if anything changed.
    void saveIfChanged();

    // The renderer: what the last replacement did ("" before any), and
    // whether a change waits for the next start.
    const std::string& rendererNote() const { return m_rendererNote; }
    bool rendererChangeWaits() const { return m_rendererWaits; }
    // The display settings the page started with (the device's at start).
    const render::DisplaySettings& startDisplay() const { return m_startDisplay; }
    const settings::Audio& startAudio() const { return m_startAudio; }

private:
    struct Tab {
        std::string name;
        int order = 0;
        int added = 0;
        DrawTab draw;
        bool resettable = true;
    };
    void sortTabs();
    void drawWindow();
    void drawOverlays();
    void applyDisplay(const render::DisplaySettings& old);

    SettingsContext m_ctx;
    Rows m_rows;
    std::vector<Tab> m_tabs;
    int m_added = 0;
    bool m_open = false;
    bool m_justOpened = false;
    std::string m_current;       // the shown tab
    std::string m_selectRequest; // a tab to select in the next frame
    std::string m_appearedTab;   // the tab whose first frame is done
    bool m_dirty = false;
    bool m_displayQueued = false;    // an afterFrame application is pending
    bool m_blockedLastFrame = false; // a popup was open or a control held in the last frame
    render::DisplaySettings m_startDisplay;
    settings::Audio m_startAudio;
    std::string m_rendererNote;
    bool m_rendererWaits = false;
    std::vector<float> m_frameTimes; // the frame times overlay's history, milliseconds
};

// Registers the standard tabs: Video, Audio, Controls (a placeholder for the
// input module's page, which replaces it with
// addTab("Controls", kControlsTabOrder, ...)), Game, Game data and Advanced.
void addStandardTabs(SettingsPage& page);

// The audio output devices SDL lists (initialising its audio subsystem when
// nothing has yet), the system's default not included.
std::vector<std::string> audioOutputDevices();

} // namespace ma::ui
