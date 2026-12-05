// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// The settings page's Video tab: the window, picture and smoothing rows of OpenMM2's F2 panel's Display tab
// (RaceScreen::drawDisplayTab, drawMsaa), with the renderer and the original's defaults added.
#include "platform/Window.h"
#include "render/Device.h"
#include "render/Renderer.h"
#include "ui/OptionModel.h"
#include "ui/SettingsPage.h"
#include "ui/SettingsTabs.h"

#include <imgui.h>

#include <algorithm>
#include <cmath>
#include <format>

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

} // namespace

void drawVideoTab(TabContext& t, VideoTabState& state) {
    SettingsContext& s = t.settings;
    SettingsPage& page = t.page;
    render::Device* dev = s.renderer.device.get();
    platform::Window* window = s.renderer.window.get();
    const DisplaySettings defaults; // the original's where it had one
    if (t.appeared || state.displays.empty())
        state.displays = platform::enumerateDisplays();

    // A window resized by hand: the settings follow it, so that a size picked below always applies and the
    // size is kept for the next start.
    if (window && s.display.windowMode == platform::WindowMode::Windowed &&
        window->mode() == platform::WindowMode::Windowed && !window->minimized()) {
        const platform::Extent now = window->size();
        if (!now.empty() && (now.width != s.display.windowWidth || now.height != s.display.windowHeight)) {
            s.display.windowWidth = now.width;
            s.display.windowHeight = now.height;
            t.changed();
        }
    }

    OptionList list;
    list.custom([dev](Rows& r) {
        r.text("Graphics",
               dev ? std::format("{}   {}", dev->info().deviceName, dev->info().apiVersion) : "none");
        return false;
    });

    list.section("Renderer");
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
                return static_cast<int>(std::ranges::find(backends, s.display.backend) - backends.begin());
            },
            [&t, backends](int i) {
                const render::Backend b = backends[static_cast<std::size_t>(i)];
                t.changeDisplay([b](DisplaySettings& d) { d.backend = b; });
            },
            0,
            "Vulkan, or OpenGL where Vulkan is missing or fails. Automatic tries Vulkan first. The change is "
            "made at once when the game lets go of the device, else at the next start.");
        list.custom([&page, &s, dev](Rows& r) {
            if (!page.rendererNote().empty()) {
                r.note(page.rendererNote(), page.rendererChangeWaits() ? &kWarn : &kGood);
            } else if (dev && s.display.backend != render::Backend::Auto &&
                       s.display.backend != dev->backend()) {
                r.note(std::format("{} could not start; drawing with {}.",
                                   render::backendName(s.display.backend),
                                   render::backendName(dev->backend())),
                       &kWarn);
            }
            return false;
        });
    }

    list.section("Display");
    list.choice(
        "windowmode", "Window mode", {"Windowed", "Borderless", "Fullscreen"},
        [&s] { return static_cast<int>(s.display.windowMode); },
        [&t](int i) {
            t.changeDisplay([i](DisplaySettings& d) { d.windowMode = static_cast<platform::WindowMode>(i); });
        },
        static_cast<int>(defaults.windowMode),
        "Borderless covers the screen at the desktop's resolution; Fullscreen takes a display mode of its "
        "own. "
        "F11 switches between a window and Borderless.");
    if (!state.displays.empty()) {
        std::vector<std::string> names;
        for (std::size_t i = 0; i < state.displays.size(); ++i) {
            const platform::DisplayInfo& d = state.displays[i];
            names.push_back(std::format("{}: {} ({} x {})", i + 1, d.name, d.width, d.height));
        }
        list.choice(
                "monitor", "Monitor", names, [&s] { return s.display.display; },
                [&t](int i) { t.changeDisplay([i](DisplaySettings& d) { d.display = i; }); },
                defaults.display, "The screen the game is shown on.")
            .dropDown = true;
    }
    const platform::DisplayInfo* screen =
        state.displays.empty() ? nullptr
                               : &state.displays[static_cast<std::size_t>(std::clamp(
                                     s.display.display, 0, static_cast<int>(state.displays.size()) - 1))];
    switch (s.display.windowMode) {
    case platform::WindowMode::Windowed: {
        std::vector<Size> sizes;
        for (const Size& z : kWindowSizes)
            if (!screen || (z.width <= screen->width && z.height <= screen->height) ||
                (z.width == defaults.windowWidth && z.height == defaults.windowHeight) || z.width == 640)
                sizes.push_back(z);
        std::vector<std::string> names;
        for (const Size& z : sizes)
            names.push_back(sizeName(z.width, z.height));
        // The size in use: one of the list, else its own entry at the end (a window resized by hand).
        const int current =
            static_cast<int>(std::ranges::find_if(sizes,
                                                  [&s](const Size& z) {
                                                      return z.width == s.display.windowWidth &&
                                                             z.height == s.display.windowHeight;
                                                  }) -
                             sizes.begin());
        if (current == static_cast<int>(sizes.size()))
            names.push_back(sizeName(s.display.windowWidth, s.display.windowHeight) + " (yours)");
        const int fallback =
            static_cast<int>(std::ranges::find_if(sizes,
                                                  [&defaults](const Size& z) {
                                                      return z.width == defaults.windowWidth &&
                                                             z.height == defaults.windowHeight;
                                                  }) -
                             sizes.begin());
        list.choice(
                "windowsize", "Window size", names, [current] { return current; },
                [&t, sizes](int i) {
                    if (i >= static_cast<int>(sizes.size()))
                        return;
                    const Size z = sizes[static_cast<std::size_t>(i)];
                    t.changeDisplay([z](DisplaySettings& d) {
                        d.windowWidth = z.width;
                        d.windowHeight = z.height;
                    });
                },
                fallback,
                "The window's size. 640 x 480 is the original's screen; its multiples show it sharpest.")
            .dropDown = true;
        break;
    }
    case platform::WindowMode::Borderless:
        list.custom([screen](Rows& r) {
            r.text(
                "Resolution",
                screen ? std::format("{} x {} (the desktop's)", screen->width, screen->height)
                       : "the desktop's",
                "A borderless window has the desktop's resolution. Render scale below sets the 3D view's.");
            return false;
        });
        break;
    case platform::WindowMode::Fullscreen: {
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
                [&t, modes](int i) {
                    const platform::DisplayMode m = modes[static_cast<std::size_t>(i)];
                    t.changeDisplay([m](DisplaySettings& d) { d.fullscreenMode = m; });
                },
                0, "The resolution and refresh rate of the screen while the game has it.")
            .dropDown = true;
        break;
    }
    }
    list.choice(
        "vsync", "VSync", {"Off", "On", "Adaptive", "Mailbox"},
        [&s] { return static_cast<int>(s.display.vsync); },
        [&t](int i) {
            t.changeDisplay([i](DisplaySettings& d) { d.vsync = static_cast<render::VsyncMode>(i); });
        },
        static_cast<int>(defaults.vsync),
        "Waits for the screen's refresh: no tearing. Adaptive tears instead of waiting when a frame is late; "
        "Mailbox never tears and waits the least.");
    {
        std::vector<std::string> names{"Original (30 Hz)", "60", "120", "144", "Unlimited"};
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
            [&t, caps](int i) {
                const int cap = caps[static_cast<std::size_t>(i)];
                t.changeDisplay([cap](DisplaySettings& d) { d.frameCap = cap; });
            },
            0,
            // The original steps its game by each frame's time in whole milliseconds (MA 0x0001f280
            // Timer::Tick), so it keeps its speed at other rates but not every detail (particle emission and,
            // through the random stream it shares, some AI choices depend on the frame time).
            "The most pictures a second. The original shows one every second refresh of a 60 Hz television "
            "(30 a second); the others are OpenMA's. The game keeps its speed at any rate, but only 30 "
            "matches the original's timing exactly.");
    }
    list.toggle(
        "showfps", "Frame rate counter", [&s] { return s.showFps; },
        [&s, &t](bool v) {
            s.showFps = v;
            t.changed();
        },
        false, "The frame rate in the top right corner. F10 switches it.");

    list.section("Picture");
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
            [&t, modes](int i) {
                const render::FovMode m = modes[static_cast<std::size_t>(i)];
                t.changeDisplay([m](DisplaySettings& d) { d.fovMode = m; });
            },
            0,
            "Original: the 640 x 480 picture with the original's field of view, bars at the sides of a wider "
            "window. Widescreen (OpenMA): the view keeps its height and widens to fill the window; the menus "
            "and HUD stay 4:3.");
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
            [&t, scales](int i) {
                const float v = scales[static_cast<std::size_t>(i)];
                t.changeDisplay([v](DisplaySettings& d) { d.renderScale = v; });
            },
            3,
            "The 3D view's resolution against the window's. Below 100% it is upscaled: faster and softer. "
            "Above, it is drawn larger and shrunk (supersampling).");
    }
    {
        // Multisampling: the device's sample counts up to 8. Lit: the count the device draws with (the most
        // it has up to the setting, as both backends pick it), so a setting it lacks does not light Off.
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
            [&t, samples](int i) {
                const std::uint32_t c = samples[static_cast<std::size_t>(i)];
                t.changeDisplay([c](DisplaySettings& d) { d.msaa = c; });
            },
            0,
            "Multisampling smooths polygon edges (OpenMA). Off is the original's picture; 2x and 4x cost "
            "little on a recent GPU.");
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
            [&t, levels](int i) {
                const std::uint32_t a = levels[static_cast<std::size_t>(i)];
                t.changeDisplay([a](DisplaySettings& d) { d.anisotropy = a; });
            },
            0,
            "Original: each texture filtered as the game asks. Anisotropic (OpenMA): the ground and walls "
            "seen "
            "at a slant stay sharp into the distance.");
    }
    list.slider(
        "gamma", "Gamma", 0.5f, 2.0f, 0.01f, "%.2f", [&s] { return s.display.gamma; },
        [&t](float v) { t.changeDisplay([v](DisplaySettings& d) { d.gamma = v; }); }, defaults.gamma,
        "Brightens (above 1) or darkens the mid-tones of the whole picture (OpenMA). 1.00 is the picture as "
        "the "
        "game draws it. Applied once the renderer's output pass has its gamma ramp.");
    list.choice(
        "uiscale", "Menus and HUD", {"Fit 4:3", "Stretch", "Whole pixels"},
        [&s] { return static_cast<int>(s.display.uiScale); },
        [&t](int i) {
            t.changeDisplay([i](DisplaySettings& d) { d.uiScale = static_cast<render::UiScaleMode>(i); });
        },
        static_cast<int>(defaults.uiScale),
        "How the 640 x 480 menus and HUD fit the window: as large as fits, stretched to fill it, or at the "
        "largest whole multiple (pixel-exact).");

    if (t.reset)
        list.resetAll();
    if (list.draw(t.rows))
        t.changed();
}

} // namespace ma::ui
