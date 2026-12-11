// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// The pages' rows: the window, picture and smoothing rows of OpenMM2's F2 panel's Display tab
// (RaceScreen::drawDisplayTab, drawMsaa), with the renderer, the sound, the controls and the original's
// defaults added.
#include "ui/SettingsPages.h"

#include "core/GameSettings.h"
#include "core/Log.h"
#include "core/StringUtil.h"
#include "input/Pads.h"
#include "platform/Input.h"
#include "platform/Window.h"
#include "render/Device.h"
#include "render/Renderer.h"
#include "ui/SettingsModel.h"

#include <algorithm>
#include <cmath>
#include <format>
#include <memory>
#include <optional>

namespace ma::ui {
namespace {

using render::DisplaySettings;

struct Size {
    int width, height;
};
// Window sizes offered in a window: the original's 640 x 480 and its multiples first, then common screens.
constexpr Size kWindowSizes[] = {{640, 480},   {960, 720},   {1280, 960}, {1600, 1200}, {1920, 1440},
                                 {800, 600},   {1024, 768},  {1280, 720}, {1366, 768},  {1600, 900},
                                 {1920, 1080}, {2560, 1440}, {3840, 2160}};
constexpr int kFrameCaps[] = {30, 60, 120, 144, 0};
constexpr float kScales[] = {0.5f, 0.67f, 0.75f, 1.0f, 1.25f, 1.5f, 2.0f};

std::string sizeName(int w, int h) {
    return std::format("{} x {}", w, h);
}

std::string modeName(const platform::DisplayMode& m) {
    if (m.refreshRate > 0.0f)
        return std::format("{} x {} @ {:.0f} Hz", m.width, m.height, static_cast<double>(m.refreshRate));
    return sizeName(m.width, m.height);
}

// The page's reset: every value row of a page built again set to its default.
void addReset(OptionList& list, SettingsModel& model, OptionList (*build)(SettingsModel&), std::string label,
              std::string help) {
    list.action(
        kResetId, std::move(label),
        [&model, build] {
            if (build(model).resetAll())
                model.markChanged();
        },
        std::move(help));
}

OptionList advancedFrontEnd(SettingsModel& model) {
    return advancedPage(model, false);
}

} // namespace

// --- Video --------------------------------------------------------------------------------------

OptionList videoPage(SettingsModel& model) {
    SettingsContext& s = model.context();
    render::Device* dev = s.renderer.device.get();
    platform::Window* window = s.renderer.window.get();
    const DisplaySettings defaults; // the original's where it had one
    const auto displays = std::make_shared<std::vector<platform::DisplayInfo>>(platform::enumerateDisplays());

    // A window resized by hand: the settings follow it, so that a size picked below always applies and the
    // size is kept for the next start.
    if (window && s.display.windowMode == platform::WindowMode::Windowed &&
        window->mode() == platform::WindowMode::Windowed && !window->minimized()) {
        const platform::Extent now = window->size();
        if (!now.empty() && (now.width != s.display.windowWidth || now.height != s.display.windowHeight)) {
            s.display.windowWidth = now.width;
            s.display.windowHeight = now.height;
            model.markChanged();
        }
    }

    OptionList list;
    list.text(
        "graphics", "Graphics",
        [&s] {
            const render::Device* d = s.renderer.device.get();
            return d ? std::format("{}  {}", d->info().deviceName, d->info().apiVersion)
                     : std::string("None");
        },
        "The graphics device OpenMA draws with, and its API.");

    {
        std::vector<std::string> names{"Automatic"};
        std::vector<render::Backend> backends{render::Backend::Auto};
#ifdef OPENMA_HAS_VULKAN
        names.emplace_back("Vulkan");
        backends.push_back(render::Backend::Vulkan);
#endif
#ifdef OPENMA_HAS_OPENGL
        names.emplace_back("OpenGL");
        backends.push_back(render::Backend::OpenGL);
#endif
        list.choice(
                "renderer", "Renderer", names,
                [&s, backends] {
                    return static_cast<int>(std::ranges::find(backends, s.display.backend) -
                                            backends.begin());
                },
                [&model, backends](int i) {
                    const render::Backend b = backends[static_cast<std::size_t>(i)];
                    model.changeDisplay([b](DisplaySettings& d) { d.backend = b; });
                },
                0,
                "Vulkan, or OpenGL where Vulkan fails; Automatic tries Vulkan first. In the game a change "
                "waits "
                "for the next start.")
            .note = [&model, &s] {
            if (!model.rendererNote().empty())
                return model.rendererNote();
            const render::Device* d = s.renderer.device.get();
            if (d && s.display.backend != render::Backend::Auto && s.display.backend != d->backend())
                return std::format("{} could not start; drawing with {}.",
                                   render::backendName(s.display.backend), render::backendName(d->backend()));
            return std::string();
        };
    }

    list.choice(
        "windowmode", "Window mode", {"Windowed", "Borderless", "Fullscreen"},
        [&s] { return static_cast<int>(s.display.windowMode); },
        [&model](int i) {
            model.changeDisplay(
                [i](DisplaySettings& d) { d.windowMode = static_cast<platform::WindowMode>(i); });
        },
        static_cast<int>(defaults.windowMode),
        "Borderless covers the screen at the desktop's resolution; Fullscreen takes its own display mode. "
        "F11 switches.");
    {
        std::vector<std::string> names;
        for (std::size_t i = 0; i < displays->size(); ++i) {
            const platform::DisplayInfo& d = (*displays)[i];
            names.push_back(std::format("{}: {}", i + 1, d.name));
        }
        if (names.empty())
            names.emplace_back("1");
        list.choice(
            "monitor", "Monitor", names, [&s] { return s.display.display; },
            [&model](int i) { model.changeDisplay([i](DisplaySettings& d) { d.display = i; }); },
            defaults.display, "The screen the game is shown on.");
    }
    const platform::DisplayInfo* screen =
        displays->empty() ? nullptr
                          : &(*displays)[static_cast<std::size_t>(
                                std::clamp(s.display.display, 0, static_cast<int>(displays->size()) - 1))];
    {
        std::vector<Size> sizes;
        for (const Size& z : kWindowSizes)
            if (!screen || (z.width <= screen->width && z.height <= screen->height) ||
                (z.width == defaults.windowWidth && z.height == defaults.windowHeight) || z.width == 640)
                sizes.push_back(z);
        // The size in use: one of the list, else its own entry at the end (a window resized by hand).
        if (std::ranges::none_of(sizes, [&s](const Size& z) {
                return z.width == s.display.windowWidth && z.height == s.display.windowHeight;
            }))
            sizes.push_back({s.display.windowWidth, s.display.windowHeight});
        std::vector<std::string> names;
        for (const Size& z : sizes)
            names.push_back(sizeName(z.width, z.height));
        const int fallback =
            static_cast<int>(std::ranges::find_if(sizes,
                                                  [&defaults](const Size& z) {
                                                      return z.width == defaults.windowWidth &&
                                                             z.height == defaults.windowHeight;
                                                  }) -
                             sizes.begin());
        list.choice(
                "windowsize", "Window size", names,
                [&s, sizes] {
                    return static_cast<int>(
                        std::ranges::find_if(sizes,
                                             [&s](const Size& z) {
                                                 return z.width == s.display.windowWidth &&
                                                        z.height == s.display.windowHeight;
                                             }) -
                        sizes.begin());
                },
                [&model, sizes](int i) {
                    const Size z = sizes[static_cast<std::size_t>(i)];
                    model.changeDisplay([z](DisplaySettings& d) {
                        d.windowWidth = z.width;
                        d.windowHeight = z.height;
                    });
                },
                fallback,
                "The window's size. 640 x 480 is the original's screen; its multiples show it sharpest.")
            .enabled = [&s] { return s.display.windowMode == platform::WindowMode::Windowed; };
    }
    {
        std::vector<platform::DisplayMode> modes{platform::DisplayMode{}};
        std::vector<std::string> names{screen ? "Desktop (" + modeName(screen->desktop) + ")" : "Desktop"};
        if (screen)
            for (const platform::DisplayMode& m : screen->modes) {
                modes.push_back(m);
                names.push_back(modeName(m));
            }
        list.choice(
                "fullscreenmode", "Display mode", names,
                [&s, modes] {
                    for (std::size_t i = 1; i < modes.size(); ++i)
                        if (modes[i].width == s.display.fullscreenMode.width &&
                            modes[i].height == s.display.fullscreenMode.height &&
                            std::abs(modes[i].refreshRate - s.display.fullscreenMode.refreshRate) < 0.5f)
                            return static_cast<int>(i);
                    return 0;
                },
                [&model, modes](int i) {
                    const platform::DisplayMode m = modes[static_cast<std::size_t>(i)];
                    model.changeDisplay([m](DisplaySettings& d) { d.fullscreenMode = m; });
                },
                0, "The resolution and refresh rate of the screen while the game has it (Fullscreen).")
            .enabled = [&s] { return s.display.windowMode == platform::WindowMode::Fullscreen; };
    }
    list.choice(
        "vsync", "VSync", {"Off", "On", "Adaptive", "Mailbox"},
        [&s] { return static_cast<int>(s.display.vsync); },
        [&model](int i) {
            model.changeDisplay([i](DisplaySettings& d) { d.vsync = static_cast<render::VsyncMode>(i); });
        },
        static_cast<int>(defaults.vsync),
        "Waits for the screen's refresh (no tearing). Adaptive tears when a frame is late; Mailbox never "
        "tears and waits the least.");
    {
        std::vector<std::string> names{"Original (30)", "60", "120", "144", "Unlimited"};
        std::vector<int> caps(std::begin(kFrameCaps), std::end(kFrameCaps));
        if (std::ranges::find(caps, s.display.frameCap) == caps.end()) { // a value from the settings file
            caps.push_back(s.display.frameCap);
            names.push_back(std::format("{} (yours)", s.display.frameCap));
        }
        list.choice(
            "framecap", "Frame rate limit", names,
            [&s, caps] {
                return static_cast<int>(std::ranges::find(caps, s.display.frameCap) - caps.begin());
            },
            [&model, caps](int i) {
                const int cap = caps[static_cast<std::size_t>(i)];
                model.changeDisplay([cap](DisplaySettings& d) { d.frameCap = cap; });
            },
            0,
            // The original steps its game by each frame's time in whole milliseconds (MA 0x0001f280
            // Timer::Tick); OpenMA runs the game frames at the original's cadence whatever the rate.
            "The most pictures a second. The original showed 30; more are drawn between the game's frames, "
            "which keep the original's timing.");
    }
    list.toggle(
        "showfps", "Frame rate counter", [&s] { return s.showFps; }, [&s](bool v) { s.showFps = v; }, false,
        "The frame rate in the top right corner. F10 switches it.");
    {
        std::vector<std::string> names{"Original 4:3", "Widescreen (Hor+)"};
        std::vector<render::FovMode> modes{render::FovMode::Original, render::FovMode::HorPlus};
        if (s.display.fovMode == render::FovMode::VertMinus ||
            s.display.fovMode == render::FovMode::Stretch) {
            modes.push_back(s.display.fovMode);
            names.emplace_back(s.display.fovMode == render::FovMode::Stretch ? "Stretched 4:3 (yours)"
                                                                             : "Vert- (yours)");
        }
        list.choice(
            "aspect", "Aspect ratio", names,
            [&s, modes] {
                return static_cast<int>(std::ranges::find(modes, s.display.fovMode) - modes.begin());
            },
            [&model, modes](int i) {
                const render::FovMode m = modes[static_cast<std::size_t>(i)];
                model.changeDisplay([m](DisplaySettings& d) { d.fovMode = m; });
            },
            0,
            // OpenMA: kept in [Display] FOV; nothing draws by it yet (the picture is stretched to the window).
            "Original: the original's 4:3 view. Widescreen (OpenMA): the view keeps its height and widens. "
            "Not applied yet.");
    }
    {
        std::vector<std::string> names{"50%", "67%", "75%", "100%", "125%", "150%", "200%"};
        std::vector<float> scales(std::begin(kScales), std::end(kScales));
        // As saved ({:g}) a scale reads back exactly; another one from the settings file is shown as its own.
        if (std::ranges::none_of(scales,
                                 [&s](float v) { return std::abs(v - s.display.renderScale) < 1e-5f; })) {
            scales.push_back(s.display.renderScale);
            names.push_back(
                std::format("{:.0f}% (yours)", static_cast<double>(s.display.renderScale * 100.0f)));
        }
        list.choice(
            "renderscale", "Render scale", names,
            [&s, scales] {
                return static_cast<int>(
                    std::ranges::find_if(
                        scales, [&s](float v) { return std::abs(v - s.display.renderScale) < 1e-5f; }) -
                    scales.begin());
            },
            [&model, scales](int i) {
                const float v = scales[static_cast<std::size_t>(i)];
                model.changeDisplay([v](DisplaySettings& d) { d.renderScale = v; });
            },
            3,
            "The 3D view's resolution against the window's: below 100% faster and softer, above sharper "
            "(supersampling).");
    }
    {
        // Multisampling: the device's sample counts up to 8. Shown: the count the device draws with (the most
        // it has up to the setting, as both backends pick it), so a setting it lacks does not show Off.
        std::vector<std::uint32_t> samples;
        if (dev)
            for (std::uint32_t c : dev->info().msaaSamples)
                if (c <= 8)
                    samples.push_back(c);
        if (samples.empty())
            samples = {1};
        std::vector<std::string> names;
        for (std::uint32_t c : samples)
            names.push_back(c == 1 ? "Off" : std::format("{}x", c));
        list.choice(
            "msaa", "Anti-aliasing", names,
            [&s, samples] {
                int at = 0;
                for (std::size_t i = 0; i < samples.size(); ++i)
                    if (samples[i] <= s.display.msaa)
                        at = static_cast<int>(i);
                return at;
            },
            [&model, samples](int i) {
                const std::uint32_t c = samples[static_cast<std::size_t>(i)];
                model.changeDisplay([c](DisplaySettings& d) { d.msaa = c; });
            },
            0,
            "Multisampling smooths polygon edges (OpenMA). Off is the original's picture; 2x and 4x cost "
            "little "
            "on a recent GPU.");
    }
    {
        std::vector<std::uint32_t> levels{1};
        std::vector<std::string> names{"Original"};
        const float most = dev ? dev->info().maxAnisotropy : 16.0f;
        for (std::uint32_t a = 2; a <= 16 && static_cast<float>(a) <= most; a *= 2) {
            levels.push_back(a);
            names.push_back(std::format("{}x anisotropic", a));
        }
        list.choice(
            "anisotropy", "Texture filtering", names,
            [&s, levels] {
                int at = 0;
                for (std::size_t i = 0; i < levels.size(); ++i)
                    if (levels[i] <= s.display.anisotropy)
                        at = static_cast<int>(i);
                return at;
            },
            [&model, levels](int i) {
                const std::uint32_t a = levels[static_cast<std::size_t>(i)];
                model.changeDisplay([a](DisplaySettings& d) { d.anisotropy = a; });
            },
            0,
            "Original: each texture filtered as the game asks. Anisotropic (OpenMA): slanted ground and "
            "walls "
            "stay sharp.");
    }
    list.slider(
        "gamma", "Gamma", 0.5f, 2.0f, 0.05f, "%.2f", [&s] { return s.display.gamma; },
        [&model](float v) { model.changeDisplay([v](DisplaySettings& d) { d.gamma = v; }); }, defaults.gamma,
        // OpenMA: kept in [Display] Gamma; the renderer's output pass has no gamma ramp yet.
        "Brightens (above 1) or darkens the picture's mid-tones (OpenMA); 1.00 is the game's own picture. "
        "Not applied yet.");
    list.choice(
        "uiscale", "Menus and HUD", {"Fit 4:3", "Stretch", "Whole pixels"},
        [&s] { return static_cast<int>(s.display.uiScale); },
        [&model](int i) {
            model.changeDisplay([i](DisplaySettings& d) { d.uiScale = static_cast<render::UiScaleMode>(i); });
        },
        static_cast<int>(defaults.uiScale),
        "How OpenMA's own 640 x 480 screens fit the window: as large as fits, stretched, or at a whole "
        "multiple.");

    addReset(list, model, &videoPage, "Reset to defaults",
             "Every video setting back to its default (the original's where the original had one).");
    return list;
}

// --- Controls -----------------------------------------------------------------------------------

OptionList controlsPage(SettingsModel& model) {
    SettingsContext& s = model.context();
    OptionList list;
    if (s.pads == nullptr) {
        list.text("nocontrols", "Controls", [] { return std::string("Not available"); });
        return list;
    }
    input::ControlSettings& c = s.pads->settings();
    const input::ControlSettings defaults;

    list.choice(
        "keyboardport", "Keyboard port", {"No port", "Port 1", "Port 2", "Port 3", "Port 4"},
        [&c] { return c.keyboardPort + 1; }, [&c](int i) { c.keyboardPort = i - 1; },
        defaults.keyboardPort + 1,
        "The Xbox controller port the keyboard and the mouse play as (merged with the gamepads on that "
        "port).");
    list.slider(
        "sensitivity", "Mouse sensitivity", 0.25f, 10.0f, 0.25f, "%.2f", [&c] { return c.mouse.sensitivity; },
        [&c](float v) { c.mouse.sensitivity = v; }, defaults.mouse.sensitivity,
        "The mouse aims as the right stick: at 1, moving it 1000 pixels a second deflects the stick fully.");
    list.slider(
        "smoothing", "Mouse smoothing", 0.0f, 0.25f, 0.01f, "%.2f s", [&c] { return c.mouse.smoothing; },
        [&c](float v) { c.mouse.smoothing = v; }, defaults.mouse.smoothing,
        "How long the stick takes to follow the mouse and to come back once it stops (0: at once).");
    list.toggle(
        "invertmouse", "Invert mouse Y", [&c] { return c.mouse.invertY; },
        [&c](bool v) { c.mouse.invertY = v; }, defaults.mouse.invertY,
        "Moving the mouse forward aims down instead of up (the mouse only; the game's own Invert Y applies "
        "on top).",
        "No", "Yes");
    list.toggle(
        "padvibration", "Gamepad vibration", [&c] { return c.vibration; }, [&c](bool v) { c.vibration = v; },
        defaults.vibration,
        "Sends the game's rumble to the gamepads. The game's own Vibration option still decides whether the "
        "game rumbles at all.",
        "No", "Yes");

    list.section("Gamepads");
    const std::vector<platform::GamepadState> pads =
        s.input != nullptr ? s.input->gamepads() : std::vector<platform::GamepadState>{};
    if (pads.empty())
        list.text(
            "nogamepad", "Connected", [] { return std::string("None"); },
            "Gamepads take the free ports in the order they were connected, the first sharing port 1 with "
            "the "
            "keyboard.");
    for (std::size_t i = 0; i < pads.size(); ++i) {
        const std::string key = input::padKey(pads, i);
        list.choice(
            std::format("pad{}", i + 1), std::format("Gamepad {}", i + 1),
            {"Automatic", "No port", "Port 1", "Port 2", "Port 3", "Port 4"},
            [&c, key] {
                const std::optional<int> port = c.assignedPort(key);
                return port ? *port + 2 : 0;
            },
            [&c, key](int v) { c.assignPort(key, v == 0 ? std::nullopt : std::optional<int>(v - 2)); }, 0,
            std::format(
                "{}: the port it plays on. Automatic takes the free ports in the order the gamepads were "
                "connected.",
                pads[i].name));
    }

    list.section("Bindings");
    list.action(kKeyBindingsId, "Key bindings", {},
                "Which key, mouse button or gamepad control presses each control of the Xbox controller.");
    addReset(
        list, model, &controlsPage, "Reset to defaults",
        "The ports, the mouse and the vibration back to their defaults (the bindings have their own reset).");
    return list;
}

// --- Key bindings -------------------------------------------------------------------------------

OptionList keyBindingsPage(SettingsModel& model) {
    SettingsContext& s = model.context();
    OptionList list;
    for (std::size_t i = 0; i < input::kControlCount; ++i) {
        const auto control = static_cast<input::Control>(i);
        list.binding(control, input::controlLabel(control), input::controlAction(control));
    }
    list.action(
        kResetId, "Reset to defaults",
        [&model, &s] {
            if (s.pads == nullptr)
                return;
            s.pads->settings().resetBindings();
            model.markChanged();
        },
        "Every key, mouse and gamepad binding back to OpenMA's defaults.");
    return list;
}

// --- Advanced -----------------------------------------------------------------------------------

OptionList advancedPage(SettingsModel& model, bool inGame) {
    SettingsContext& s = model.context();
    settings::Audio& a = s.audio;
    settings::Game& g = s.game;
    settings::Advanced& adv = s.advanced;
    const settings::Audio audioDefaults;
    const settings::Game gameDefaults;
    const settings::Advanced advancedDefaults;
    OptionList list;

    list.section("Sound");
    // The master volume on the positions of the original's Volume sliders (22, MA 0x000a88a0): 100 / 21
    // apart.
    list.slider(
        "master", "Master volume", 0.0f, 100.0f, 100.0f / 21.0f, "%.0f%%",
        [&a] { return static_cast<float>(settings::volumePercent(a.masterVolume)); },
        [&a](float v) { a.masterVolume = settings::volumeFromPercent(v); },
        static_cast<float>(settings::volumePercent(audioDefaults.masterVolume)),
        "All of the game's sound together (OpenMA). The game's Volume menu sets the sound effects, the music "
        "and the speech.");
    list.choiceOf(
        "speakers", "Speakers", {"Stereo", "5.1 surround", "Headphones"}, a.speakers, audioDefaults.speakers,
        "What the sound is mixed for. The game's music is 5.1; stereo and headphones fold it down.");
    {
        std::vector<std::string> names{"System default"};
        if (s.audioDevices) {
            const std::vector<std::string> devices = s.audioDevices();
            names.insert(names.end(), devices.begin(), devices.end());
        }
        if (!a.device.empty() && std::ranges::find(names, a.device) == names.end())
            names.push_back(a.device); // the one chosen, not connected now
        list.choice(
            "outputdevice", "Output device", names,
            [&a, names] {
                for (std::size_t i = 1; i < names.size(); ++i)
                    if (names[i] == a.device)
                        return static_cast<int>(i);
                return 0;
            },
            [&a, names](int i) { a.device = i == 0 ? std::string() : names[static_cast<std::size_t>(i)]; }, 0,
            "Where the sound plays. System default follows the system's choice as it changes.");
    }
    list.choiceOf("language", "Language", {"English", "French", "German"}, a.language, audioDefaults.language,
                  "The voice-over and the text (the original follows the console's). Read at the start.")
        .note = [&model, &a] {
        return a.language != model.startAudio().language
                   ? std::string("The language changes at the next start.")
                   : std::string();
    };

    list.section("Game");
    list.toggleOf("skipintro", "Skip intro movies", g.skipIntroMovies, gameDefaults.skipIntroMovies,
                  "Starts at the title screen without the logo movies (OpenMA).", "No", "Yes");
    list.toggleOf("pausebackground", "Background pause", g.pauseInBackground, gameDefaults.pauseInBackground,
                  "The game stands still while another window has the focus (OpenMA; the Xbox had no other "
                  "window).",
                  "No", "Yes");

    list.section("New profiles");
    constexpr const char* kProfileNote =
        " What a new player profile starts with (each profile keeps its own).";
    list.toggleOf("inverty", "Invert Y axis", g.invertY, gameDefaults.invertY,
                  std::string("The Controller Options menu's INVERT Y AXIS.") + kProfileNote, "No", "Yes");
    list.toggleOf("vibration", "Vibration", g.vibration, gameDefaults.vibration,
                  std::string("The Controller Options menu's ENABLE VIBRATION.") + kProfileNote, "No", "Yes");
    list.choiceOf("thumbsticks", "Thumbsticks", {"Normal", "Southpaw"}, g.thumbsticks,
                  gameDefaults.thumbsticks,
                  std::string("THUMBSTICK SETTINGS: Southpaw swaps the sticks.") + kProfileNote);
    list.choiceOf("buttons", "Buttons", {"Normal", "Alternate", "Wacky"}, g.buttons, gameDefaults.buttons,
                  std::string("BUTTON SETTINGS.") + kProfileNote);
    list.choiceOf("difficulty", "Difficulty", {"Green", "Regular", "Veteran", "Elite"}, g.difficulty,
                  gameDefaults.difficulty, std::string("How hard the campaign is.") + kProfileNote);

    list.section("Development");
    list.choice(
            "loglevel", "Log level", {"Trace", "Debug", "Info", "Warnings", "Errors"},
            [&adv] { return static_cast<int>(adv.logLevel); },
            [&adv](int i) {
                adv.logLevel = static_cast<log::Level>(i);
                log::setLevel(adv.logLevel);
            },
            static_cast<int>(advancedDefaults.logLevel),
            "How much OpenMA writes to its log: Info and above by default. --log-level chooses for one run.")
        .note = [&s] {
        return s.logLevelFromCommandLine
                   ? std::string(
                         "This run's level came from --log-level; a level chosen here applies from now on.")
                   : std::string();
    };
    {
        Option& o = list.toggle(
            "validation", "API validation", [&s] { return s.display.validation; },
            [&model](bool v) { model.changeDisplay([v](render::DisplaySettings& d) { d.validation = v; }); },
            false,
            "Vulkan's validation layer or OpenGL's debug output report misuse of the graphics API in the "
            "log. "
            "Slow.",
            "Off", "On");
        o.nextStart = true;
        o.note = [&model, &s] {
            return s.display.validation != model.startDisplay().validation
                       ? std::string("Validation changes at the next start.")
                       : std::string();
        };
    }
    list.toggleOf("overlaytimes", "Frame times overlay", adv.overlayFrameTimes,
                  advancedDefaults.overlayFrameTimes,
                  "A graph of the last frames' times, with their average and the worst.");
    list.toggleOf("overlayrenderer", "Renderer overlay", adv.overlayRenderer,
                  advancedDefaults.overlayRenderer,
                  "The device, the window and 3D sizes, and the last frame's draw calls.");
    list.toggleOf("overlayinput", "Gamepads overlay", adv.overlayInput, advancedDefaults.overlayInput,
                  "The connected gamepads, their sticks and the buttons held.");

    list.section("Files");
    list.text(
        "gamedata", "Game data",
        [&s] {
            const std::string current = s.gameData.current ? s.gameData.current() : std::string();
            return current.empty() ? std::string("None") : current;
        },
        "OpenMA plays with your own copy of the game: the Xbox disc image or a folder of the disc's files. "
        "It "
        "only reads them.");
    if (!inGame && s.gameData.runSetup)
        list.action(
            "changegamedata", "Choose other game data", [&s] { s.gameData.runSetup(); },
            "Leaves for the setup screen, which finds or asks for the disc image or the folder.");
    list.text(
        "settingsfile", "Settings file",
        [&s] { return s.settingsPath.empty() ? std::string("-") : str::fromPath(s.settingsPath.filename()); },
        "openma.ini: every setting of these pages, kept between runs: " +
            (s.settingsPath.empty() ? std::string("-") : str::fromPath(s.settingsPath)));
    list.text(
        "logfile", "Log file",
        [&s] { return s.logPath.empty() ? std::string("-") : str::fromPath(s.logPath.filename()); },
        "This run's log: " + (s.logPath.empty() ? std::string("-") : str::fromPath(s.logPath)));

    addReset(list, model, &advancedFrontEnd, "Reset to defaults",
             "Every setting of this page back to its default (the original's where the original had one).");
    return list;
}

} // namespace ma::ui
