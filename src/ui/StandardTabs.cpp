// The settings page's Audio, Controls (placeholder), Game, Game data and Advanced tabs, and their
// registration.
#include "core/GameSettings.h"
#include "core/Log.h"
#include "core/StringUtil.h"
#include "platform/Input.h"
#include "ui/OptionModel.h"
#include "ui/SettingsPage.h"
#include "ui/SettingsTabs.h"

#include <SDL3/SDL_audio.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_stdinc.h>
#include <imgui.h>

#include <chrono>
#include <cstdlib>
#include <format>
#include <memory>

namespace ma::ui {
namespace {

// A volume row: the engine's 0..0xffff value shown as a percentage. A drag sets any value, Left/Right step
// by whole percentages; the value is kept exactly as set (openma.ini stores it as the shortest percentage
// that reads back to it), so the original's defaults, which are no whole percentages, survive a reset and a
// save.
void volumeRow(OptionList& list, TabContext& t, std::string id, std::string label, int& volume, int fallback,
               std::string help) {
    list.slider(
        std::move(id), std::move(label), 0.0f, 100.0f, 0.0f, "%.0f%%",
        [&volume] { return static_cast<float>(settings::volumePercent(volume)); },
        [&volume, &t](float v) {
            volume = settings::volumeFromPercent(v);
            t.changed();
        },
        static_cast<float>(settings::volumePercent(fallback)), std::move(help));
}

} // namespace

std::vector<std::string> audioOutputDevices() {
    std::vector<std::string> out;
    if (!SDL_WasInit(SDL_INIT_AUDIO) && !SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        log::warn("settings: cannot list the audio devices: {}", SDL_GetError());
        return out;
    }
    int count = 0;
    SDL_AudioDeviceID* ids = SDL_GetAudioPlaybackDevices(&count);
    for (int i = 0; ids && i < count; ++i)
        if (const char* name = SDL_GetAudioDeviceName(ids[i]))
            out.emplace_back(name);
    SDL_free(ids);
    return out;
}

void drawAudioTab(TabContext& t, AudioTabState& state) {
    settings::Audio& a = t.settings.audio;
    const settings::Audio defaults;
    OptionList list;

    list.section("Volume");
    volumeRow(
        list, t, "master", "Master", a.masterVolume, defaults.masterVolume,
        "All of the game's sound together (OpenMA: the Xbox left the overall level to the television).");
    // The original's Volume menu, in its order: SOUND, MUSIC and SPEECH (its form's sliders 1, 2, 3, which
    // set the master volume types 0, 2, 1; MA 0x000a2f40 MAMenuVolume::Update).
    volumeRow(list, t, "sfx", "Sound", a.volume[0], defaults.volume[0],
              "Weapons, explosions, footsteps and the other sound effects. The original starts at 81% (the "
              "Volume menu's SOUND).");
    volumeRow(
        list, t, "music", "Music", a.volume[2], defaults.volume[2],
        "The front end's and the missions' music. The original starts at 90% (the Volume menu's MUSIC).");
    volumeRow(
        list, t, "speech", "Speech", a.volume[1], defaults.volume[1],
        "The radio voices and Betty's warnings. The original starts at 81% (the Volume menu's SPEECH).");

    list.section("Output");
    list.choiceOf("speakers", "Speakers", {"Stereo", "5.1 surround", "Headphones"}, a.speakers,
                  defaults.speakers,
                  "What the sound is mixed for. The game's music is 5.1; stereo and headphones fold it down "
                  "(headphones with the positions of 3D sounds kept apart).");
    // The devices are read each time the tab appears (SDL's audio starts then if nothing started it yet).
    if (t.appeared)
        state.devices = t.settings.audioDevices ? t.settings.audioDevices() : std::vector<std::string>{};
    list.custom([&a, &t, &state](Rows& r) {
        std::vector<std::string> names{"System default"};
        names.insert(names.end(), state.devices.begin(), state.devices.end());
        int at = 0;
        for (std::size_t i = 1; i < names.size(); ++i)
            if (names[i] == a.device)
                at = static_cast<int>(i);
        const std::string preview = a.device.empty() ? names[0] : a.device;
        if (!r.combo("Output device", "##devices", at, names,
                     "Where the sound plays. System default follows the system's choice as it changes.",
                     preview.c_str()))
            return false;
        a.device = at == 0 ? std::string() : names[static_cast<std::size_t>(at)];
        t.changed();
        return true;
    });

    list.section("Language");
    list.choiceOf(
            "language", "Language", {"English", "French", "German"}, a.language, defaults.language,
            "The voice-over and the text. The original follows the console's language; it is read at the "
            "start, so a change takes effect at the next start.")
        .nextStart = true;
    list.custom([&a, &t](Rows& r) {
        if (a.language != t.page.startAudio().language)
            r.note("The language changes at the next start.", &kWarn);
        return false;
    });

    if (t.reset)
        list.resetAll();
    if (list.draw(t.rows))
        t.changed();
}

void drawControlsPlaceholderTab(TabContext& t) {
    Rows& r = t.rows;
    r.section("Controls");
    r.note("The controls page (the keyboard, the mouse and gamepads for each player, laid out as the Xbox "
           "controller) is the input module's; this host has not added it.");
    if (const platform::Input* in = t.settings.input) {
        r.section("Gamepads");
        if (in->gamepads().empty())
            r.note("No gamepad connected.");
        for (const platform::GamepadState& p : in->gamepads())
            r.text("Gamepad", p.name);
    }
}

void drawGameTab(TabContext& t) {
    settings::Game& g = t.settings.game;
    const settings::Game defaults;
    OptionList list;
    list.custom([](Rows& r) {
        r.note(
            "MechAssault keeps these in each player profile (its save game), set in its Controller Options, "
            "Controller Configuration and Difficulty menus. Here they are what a new profile starts with; "
            "the "
            "defaults are the original's.");
        return false;
    });

    list.section("New profiles");
    list.toggleOf(
        "inverty", "Invert Y axis", g.invertY, defaults.invertY,
        "The Controller Options menu's invert barrel: which way the aiming thumbstick tilts the view up "
        "and down. A new profile of the original starts with Yes.",
        "No", "Yes");
    list.toggleOf(
        "vibration", "Vibration", g.vibration, defaults.vibration,
        "The Controller Options menu's ENABLE VIBRATION: the controller rumbles with footsteps, hits and "
        "explosions. Yes in a new profile.",
        "No", "Yes");
    list.choiceOf(
        "thumbsticks", "Thumbsticks", {"Normal", "Southpaw"}, g.thumbsticks, defaults.thumbsticks,
        "THUMBSTICK SETTINGS. Normal: the left thumbstick walks and turns the 'Mech, the right one aims "
        "the torso and the view. Southpaw swaps them.");
    list.choiceOf(
        "buttons", "Buttons", {"Normal", "Alternate", "Wacky"}, g.buttons, defaults.buttons,
        "BUTTON SETTINGS. Normal: jump jets on the left thumbstick's click, the defensive weapon on the "
        "right one's, LT cycles the weapon groups. Alternate: the defensive weapon on LT, cycling on the "
        "right click. Wacky: jump jets on LT, the defensive weapon on A, and only RT fires.");
    list.choiceOf("difficulty", "Difficulty", {"Green", "Regular", "Veteran", "Elite"}, g.difficulty,
                  defaults.difficulty, "How hard the campaign is. A new profile of the original is Regular.");

    list.section("OpenMA");
    list.toggleOf("skipintro", "Skip intro movies", g.skipIntroMovies, defaults.skipIntroMovies,
                  "Starts at the title screen without the logo movies (OpenMA).");
    list.toggleOf("pausebackground", "Pause in the background", g.pauseInBackground,
                  defaults.pauseInBackground,
                  "The game stands still while another window has the focus (OpenMA; the Xbox had no other "
                  "window).");

    if (t.reset)
        list.resetAll();
    if (list.draw(t.rows))
        t.changed();
}

void drawGameDataTab(TabContext& t, GameDataTabState& state) {
    const GameDataHooks& hooks = t.settings.gameData;
    Rows& r = t.rows;
    r.note("OpenMA plays MechAssault with the files of your own copy of the game: the Xbox disc image or a "
           "folder "
           "holding the disc's files. It only reads them.");
    r.section("Source");
    const std::string current = hooks.current ? hooks.current() : std::string();
    r.text("In use", current.empty() ? "none yet" : current, "The game data this run reads.");
    const std::string configured = hooks.configured ? hooks.configured() : std::string();
    r.text("Saved", configured.empty() ? "not set" : configured,
           "The game data source saved in openma.ini ([GameData] Source); --source chooses another for one "
           "run.");

    if (state.checking.valid() &&
        state.checking.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        state.result = state.checking.get();
    const bool busy = state.checking.valid();
    const std::string checked = !configured.empty() ? configured
                                : hooks.currentPath ? hooks.currentPath()
                                                    : "";
    if (r.action("Check", busy ? "Checking..." : "Check the game data",
                 "Checks that the saved source (else the one in use) still holds the game's files.",
                 hooks.check && !busy && !checked.empty()))
        state.checking = std::async(std::launch::async, hooks.check, checked);
    if (state.result)
        r.note(state.result->message, state.result->ok ? &kGood : &kBad);
    if (hooks.runSetup &&
        r.action(
            "Change", "Choose other game data...",
            "Leaves for the setup screen, which finds or asks for the disc image or the folder. A game in "
            "progress ends.")) {
        t.page.close();
        hooks.runSetup();
    }
}

void drawAdvancedTab(TabContext& t) {
    SettingsContext& s = t.settings;
    settings::Advanced& a = s.advanced;
    const settings::Advanced defaults;
    OptionList list;

    list.section("Log");
    list.choice(
        "loglevel", "Log level", {"Trace", "Debug", "Info", "Warnings", "Errors"},
        [&a] { return static_cast<int>(a.logLevel); },
        [&a, &t](int i) {
            a.logLevel = static_cast<log::Level>(i);
            log::setLevel(a.logLevel);
            t.changed();
        },
        static_cast<int>(defaults.logLevel),
        "How much OpenMA writes to its log: Info and above by default. --log-level chooses for one run.");
    if (s.logLevelFromCommandLine)
        list.custom([](Rows& r) {
            r.note("This run's level came from --log-level; a level chosen here applies from now on.");
            return false;
        });

    list.section("Graphics debugging");
    list.toggle(
            "validation", "API validation", [&s] { return s.display.validation; },
            [&t](bool v) { t.changeDisplay([v](render::DisplaySettings& d) { d.validation = v; }); }, false,
            "Vulkan's validation layer (when installed) or OpenGL's debug output report misuse of the "
            "graphics "
            "API in the log. Slow. Takes effect at the next start.")
        .nextStart = true;
    list.custom([&s, &t](Rows& r) {
        if (s.display.validation != t.page.startDisplay().validation)
            r.note("Validation changes at the next start.", &kWarn);
        if (const char* env = std::getenv("OPENMA_VK_VALIDATION"); env && *env && *env != '0')
            r.note("OPENMA_VK_VALIDATION is set: Vulkan validation is on whatever this says.");
        return false;
    });

    list.section("Debug overlays");
    list.toggleOf("overlaytimes", "Frame times", a.overlayFrameTimes, defaults.overlayFrameTimes,
                  "A graph of the last frames' times, with their average and the worst.");
    list.toggleOf("overlayrenderer", "Renderer", a.overlayRenderer, defaults.overlayRenderer,
                  "The device, the window and 3D sizes, and the last frame's draw calls.");
    list.toggleOf("overlayinput", "Gamepads", a.overlayInput, defaults.overlayInput,
                  "The connected gamepads, their sticks and the buttons held.");

    list.section("Files");
    list.custom([&s](Rows& r) {
        r.text("Settings", s.settingsPath.empty() ? "-" : str::fromPath(s.settingsPath),
               "openma.ini: every setting of this page, kept between runs.");
        r.text("Log", s.logPath.empty() ? "-" : str::fromPath(s.logPath), "This run's log.");
        return false;
    });

    if (t.reset)
        list.resetAll();
    if (list.draw(t.rows))
        t.changed();
}

void addStandardTabs(SettingsPage& page) {
    auto video = std::make_shared<VideoTabState>();
    page.addTab("Video", kVideoTabOrder, [video](TabContext& t) { drawVideoTab(t, *video); });
    auto audio = std::make_shared<AudioTabState>();
    page.addTab("Audio", kAudioTabOrder, [audio](TabContext& t) { drawAudioTab(t, *audio); });
    // app::run puts the input module's page (ma::input::drawControlsPage) in this place with
    // page.addTab("Controls", kControlsTabOrder, ...); the placeholder serves hosts without it.
    page.addTab("Controls", kControlsTabOrder, drawControlsPlaceholderTab, false);
    page.addTab("Game", kGameTabOrder, drawGameTab);
    auto data = std::make_shared<GameDataTabState>();
    page.addTab("Game data", kGameDataTabOrder, [data](TabContext& t) { drawGameDataTab(t, *data); }, false);
    page.addTab("Advanced", kAdvancedTabOrder, drawAdvancedTab);
}

} // namespace ma::ui
