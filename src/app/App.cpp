// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#include "app/App.h"

#include "app/Context.h"
#include "app/FrameTiming.h"
#include "app/GameData.h"
#include "app/Screens.h"
#include "audio/Volume.h"
#include "core/Log.h"
#include "core/Paths.h"
#include "core/StringUtil.h"
#include "core/Trace.h"
#include "core/Version.h"
#include "engine/core/GameClock.h"
#include "engine/gogui/GoGuiPointer.h"
#include "game/frontend/OpenMAMenus.h"
#include "input/VirtualPad.h"
#include "platform/Clock.h"
#include "platform/Dialogs.h"
#include "platform/ImGuiPlatform.h"
#include "platform/Input.h"
#include "platform/Platform.h"
#include "render/ImageUtil.h"
#include "render/Projection.h"

#include <SDL3/SDL_events.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>

#include <algorithm>
#include <cfloat>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <format>
#include <string>
#include <utility>
#include <vector>

namespace ma::app {
namespace {

void applyCommandLine(const CommandLine& cl, render::DisplaySettings& d) {
    if (cl.backend) {
        render::Backend b;
        if (render::parseBackend(*cl.backend, b))
            d.backend = b;
    }
    if (cl.fullscreen)
        d.windowMode = *cl.fullscreen ? platform::WindowMode::Borderless : platform::WindowMode::Windowed;
    if (cl.width)
        d.windowWidth = *cl.width;
    if (cl.height)
        d.windowHeight = *cl.height;
    d.sanitize();
}

// A font shipped with OpenMA (cmake/Fonts.cmake): next to the executable
// (Windows, build tree), in the shared data folder of a Unix install, or one
// level up (multi-config build trees). Empty when missing.
std::filesystem::path bundledFontPath(std::string_view fileName) {
    const auto exe = paths::executableDir();
    std::error_code ec;
    for (const auto& dir : {exe / "fonts", exe.parent_path() / "share" / "openma" / "fonts",
                            exe.parent_path() / "fonts" /* multi-config build trees: bin/<config>/ */}) {
        const auto p = dir / str::toPath(fileName);
        if (std::filesystem::is_regular_file(p, ec))
            return p;
    }
    return {};
}

render::RendererConfig rendererConfig(const render::DisplaySettings& settings) {
    render::RendererConfig rc;
    rc.settings = settings;
    rc.title = "OpenMA";
    rc.pipelineCachePath = paths::userDataDir() / "vk_pipeline_cache.bin";
    return rc;
}

// ImGui's SDL side for the window. OpenMA: every gamepad drives ImGui's navigation (the setup screen), not
// only the first.
void initImGuiPlatform(Context& ctx) {
    platform::imgui::init(ctx.window());
    ImGui_ImplSDL3_SetGamepadMode(ImGui_ImplSDL3_GamepadMode_AutoAll);
}

void setupImGui(Context& ctx) {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
    if (const auto font = bundledFontPath("LiberationSans-Regular.ttf"); !font.empty())
        io.Fonts->AddFontFromFileTTF(str::fromPath(font).c_str(), 17.0f);
    else
        log::warn("ui: LiberationSans-Regular.ttf not found next to the executable; using ImGui's own font");
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 4.0f;
    style.FrameRounding = 3.0f;
    const float scale = ctx.window().displayScale();
    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;
    initImGuiPlatform(ctx);
    ctx.imgui = std::make_unique<render::ImGuiRenderer>(ctx.device());
}

// OpenMA: replaces the renderer with one made from `settings` (another backend chosen in the Video
// options), between frames, as rendertest does: the screen, ImGui's renderer and the 2D overlay let go of the
// device, the window and the device are made again, and they take the new one. False when the screen keeps
// its device resources (the change then waits for the next start).
bool replaceRenderer(Context& ctx, Screen& screen, const render::DisplaySettings& settings) {
    if (!screen.releaseRenderer(ctx))
        return false;
    ctx.device().waitIdle();
    ctx.imgui.reset();
    ctx.overlay.reset();
    platform::imgui::shutdown();
    ctx.renderer.device.reset();
    ctx.renderer.window.reset();
    std::string error;
    auto renderer = render::createRenderer(rendererConfig(settings), &error);
    if (!renderer) {
        log::error("renderer: {}", error);
        platform::showMessage(platform::MessageKind::Error, "OpenMA",
                              "Cannot start Vulkan or OpenGL:\n" + error);
        ctx.quit = true;
        return false;
    }
    ctx.renderer = std::move(*renderer);
    if (!ctx.renderer.fallbackReason.empty())
        log::warn("renderer: {}", ctx.renderer.fallbackReason);
    const auto& info = ctx.device().info();
    log::info("renderer: {} on {}", info.apiVersion, info.deviceName);
    initImGuiPlatform(ctx);
    ctx.imgui = std::make_unique<render::ImGuiRenderer>(ctx.device());
    ctx.overlay = std::make_unique<render::Overlay2D>(ctx.device());
    screen.rendererReplaced(ctx);
    return true;
}

// The settings model's view of the app (ui sits below app, so it gets references and hooks).
ui::SettingsContext settingsContext(Context& ctx, std::unique_ptr<Screen>& screen) {
    ui::SettingsContext s{.renderer = ctx.renderer,
                          .display = ctx.display,
                          .audio = ctx.audio,
                          .game = ctx.game,
                          .advanced = ctx.advanced,
                          .showFps = ctx.showFps,
                          .afterFrame = ctx.afterFrame};
    s.input = &ctx.input;
    s.pads = &ctx.pads;
    s.save = [&ctx] { ctx.saveSettings(); };
    s.replaceRenderer = [&ctx, &screen](const render::DisplaySettings& next) {
        return replaceRenderer(ctx, *screen, next);
    };
    s.gameData.current = [&ctx] { return ctx.gameSource ? ctx.gameSource->describe() : std::string(); };
    s.gameData.configured = [&ctx] { return configuredGameSource(ctx.settings); };
    s.gameData.runSetup = [&ctx] { ctx.nextScreen = makeSetupScreen(ctx); };
    s.audioDevices = ui::audioOutputDevices;
    s.settingsPath = ctx.settingsPath;
    s.logPath = ctx.commandLine.logFile ? str::toPath(*ctx.commandLine.logFile)
                                        : paths::userDataDir() / "openma.log";
    s.logLevelFromCommandLine = ctx.commandLine.logLevel.has_value();
    return s;
}

// Uses the game data source given with --source or configured, when it is
// usable.
void useConfiguredSource(Context& ctx) {
    const CommandLine& cl = ctx.commandLine;
    const std::string path = cl.source ? *cl.source : configuredGameSource(ctx.settings);
    if (path.empty() || cl.forceSetup)
        return;
    auto check = checkGameSource(str::toPath(path));
    if (!check.ok) {
        log::warn("game data: {}", check.message);
        return;
    }
    log::info("game data: {}", check.source->describe());
    ctx.useGameSource(std::move(*check.source));
}

// OpenMA's frame rate counter (F10): frames per second and milliseconds per
// frame on a dark plate in the window's top right corner, above everything.
void drawFpsCounter(double fps, double ms) {
    const ImGuiIO& io = ImGui::GetIO();
    const float size = std::max(16.0f, io.DisplaySize.y / 45.0f);
    const std::string text = std::format("{:.0f} FPS  {:.1f} ms", fps, ms);
    ImFont* font = ImGui::GetFont();
    const ImVec2 extent = font->CalcTextSizeA(size, FLT_MAX, 0.0f, text.c_str());
    const float pad = size * 0.35f;
    const ImVec2 at{io.DisplaySize.x - extent.x - pad * 3.0f, pad * 2.0f};
    // Green when smooth, yellow under 60, red under 30.
    const ImU32 color = fps >= 60.0   ? IM_COL32(120, 255, 120, 255)
                        : fps >= 30.0 ? IM_COL32(255, 220, 90, 255)
                                      : IM_COL32(255, 100, 90, 255);
    ImDrawList* list = ImGui::GetForegroundDrawList();
    list->AddRectFilled({at.x - pad, at.y - pad * 0.6f}, {at.x + extent.x + pad, at.y + extent.y + pad * 0.6f},
                        IM_COL32(0, 0, 0, 150), pad * 0.6f);
    list->AddText(font, size, at, color, text.c_str());
}

// OpenMA: a frame's events go to Dear ImGui as they are read and to the
// game's input (Context::input) once ImGui's frame has begun, in the same
// order, when ImGuiIO::WantTextInput says whether a text box of ImGui's has
// the keyboard (the setup screen's path, a value typed into a slider). The
// keys typed into it are its own: the game sees them neither go down nor as
// text, so neither the game nor F10-F12 act on them. It still sees every key
// go up, so none it saw go down stays down. A text event's string is SDL's
// until the next poll, so it is kept here (the game reads no other event's
// pointers).
class HeldEvents {
public:
    void add(const SDL_Event& e) {
        m_events.push_back({e, e.type == SDL_EVENT_TEXT_INPUT && e.text.text ? e.text.text : ""});
    }
    void forward(platform::Input& input, bool imguiTyping) {
        for (Held& h : m_events) {
            if (imguiTyping && (h.event.type == SDL_EVENT_KEY_DOWN || h.event.type == SDL_EVENT_TEXT_INPUT))
                continue;
            if (h.event.type == SDL_EVENT_TEXT_INPUT)
                h.event.text.text = h.text.c_str();
            input.handleEvent(h.event);
        }
        m_events.clear();
        input.updateDevices(); // as pollEvents does after the events
    }

private:
    struct Held {
        SDL_Event event;
        std::string text;
    };
    std::vector<Held> m_events;
};

// F12's file: openma-<local date>-<local time>.png in `dir` (made if
// missing), with -2, -3 ... added when that name is taken (several in one
// second), so no picture is overwritten.
std::filesystem::path screenshotPath(const std::filesystem::path& dir) {
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    const std::time_t now = std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
    std::tm local{};
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char stamp[32] = {};
    std::strftime(stamp, sizeof stamp, "%Y%m%d-%H%M%S", &local);
    auto path = dir / std::format("openma-{}.png", stamp);
    for (int n = 2; std::filesystem::exists(path, ec) && n < 1000; ++n)
        path = dir / std::format("openma-{}-{}.png", stamp, n);
    return path;
}

void saveCapture(render::Device& dev, const std::filesystem::path& path) {
    render::Image image;
    if (dev.readCapture(image) && render::writePng(path, image))
        log::info("screenshot: {}", str::fromPath(path));
    else
        log::error("screenshot: capture failed");
}

// OpenMA: the mix for the [Audio] speakers. Headphones take the stereo mix (the mixer renders no binaural
// sound).
audio::OutputLayout outputLayout(settings::SpeakerSetup speakers) {
    return speakers == settings::SpeakerSetup::Surround51 ? audio::OutputLayout::Surround51
                                                          : audio::OutputLayout::Stereo;
}

// The frame cap's pacing (FrameLimiter). The Original setting (30) paces at the console's 30000/1001 pictures
// a second, the GameClock's cadence, so that every drawn frame runs one game frame; at exactly 30 a drawn
// frame would run none every 33.4 seconds, the first after 16.7 (a picture shown twice).
double limiterRate(int frameCap) {
    return frameCap == 30 ? engine::GameClock::kOriginalDrawRate : static_cast<double>(frameCap);
}

// Opens the sound output from [Audio]: the speakers' mix on the chosen device (the system's default when
// none is chosen or it is gone). Without one the game runs silent.
void openAudio(Context& ctx) {
    std::string error;
    if (!ctx.audioOut.open(ctx.mixer, outputLayout(ctx.audio.speakers), ctx.audio.device, &error))
        log::warn("audio: no sound output: {}", error);
}

// OpenMA: the mouse in the game's menus (engine/gogui/GoGuiPointer.h): its position in the window's pixels
// mapped to the 640x480 screen the menus are laid out in, as the game's 2D layer is drawn: its back buffer
// fills the window (the composite stretches the scene target over it), so x * 640 / width, y * 480 /
// height. Not while a recording plays back (the menus then see only the recorded pads).
//
// While the game has captured the mouse (input::PointerLock: a mission is played, the cursor hidden and its
// motion aiming) the menus have no pointer. When the game lets it go for a menu the cursor is put in the
// middle of the window (app::GameScreen): the pointer starts there, which is not a move that takes the focus.
// `wasCaptured` is the capture as the last call found it.
void feedPointer(Context& ctx, bool available, bool& wasCaptured, double dt) {
    const platform::Input& in = ctx.input;
    const bool playback = ctx.pads.layer().recorder().playbackActive();
    const platform::Extent px = ctx.window().pixelSize();
    const render::UiLayout layout =
        render::computeUiLayout({static_cast<std::uint32_t>(std::max(px.width, 1)),
                                 static_cast<std::uint32_t>(std::max(px.height, 1))},
                                render::UiScaleMode::Stretch);
    const bool captured = ctx.pads.pointerLock().captured();
    if (wasCaptured && !captured)
        engine::GoGuiPointer::place(layout.toVirtual(in.mousePosition()));
    wasCaptured = captured;
    const int port = ctx.pads.settings().keyboardPort;
    engine::GoGuiPointer::feed(
        available && !playback && !captured, layout.toVirtual(in.mousePosition()),
        in.mouseDown(platform::MouseButton::Left), in.mousePressed(platform::MouseButton::Left),
        in.mouseDown(platform::MouseButton::Right), in.mousePressed(platform::MouseButton::Right),
        in.mouseWheel().y, port >= 0 ? port + 1 : 0, dt);
}

// OpenMA: the master volume as the output's gain, through the game's own volume curve (MA 0x00033570
// VolumeToMillibels, 10 dB per halving) and the hardware's attenuation steps, so that it lowers everything
// as the Sound, Music and Speech volumes lower their own sounds.
float masterGain(int volume) {
    return audio::millibelsToGain(audio::volumeToMillibels(volume));
}

} // namespace

int run(const CommandLine& cl) {
    if (!cl.logFile)
        log::setFile(paths::userDataDir() / "openma.log");
    log::info("{} {} starting", kProjectName, kProjectVersion);
    // OpenMA hitch log (OPENMA_DEBUG_HITCHES): the engine's notes of slow work.
    if (std::getenv("OPENMA_DEBUG_HITCHES"))
        trace::setSink([](std::string_view what) { timing::note(what); });

    Context ctx;
    ctx.commandLine = cl;
    ctx.settingsPath = cl.configPath ? str::toPath(*cl.configPath) : Settings::defaultPath();
    ctx.settings.load(ctx.settingsPath);
    ctx.display.load(ctx.settings.ini);
    ctx.showFps = ctx.settings.ini.getBool("Display", "ShowFps", false);
    ctx.pads.loadSettings(ctx.settings.ini);
    ctx.audio.load(ctx.settings.ini);
    ctx.game.load(ctx.settings.ini);
    ctx.advanced.load(ctx.settings.ini);
    applyCommandLine(cl, ctx.display);
    // The log level: --log-level's for this run (main set it), else [Advanced] LogLevel.
    if (!cl.logLevel)
        log::setLevel(ctx.advanced.logLevel);

    std::string error;
    platform::InitOptions init;
    init.appVersion = kProjectVersion;
    if (!platform::init(init, &error)) {
        log::error("platform: {}", error);
        platform::showMessage(platform::MessageKind::Error, "OpenMA", "Cannot initialise SDL:\n" + error);
        return 1;
    }

    auto renderer = render::createRenderer(rendererConfig(ctx.display), &error);
    if (!renderer) {
        log::error("renderer: {}", error);
        platform::showMessage(platform::MessageKind::Error, "OpenMA",
                              "Cannot start Vulkan or OpenGL:\n" + error +
                                  "\n\nUpdate your graphics driver, or start with --backend opengl.");
        platform::shutdown();
        return 1;
    }
    ctx.renderer = std::move(*renderer);
    if (!ctx.renderer.fallbackReason.empty())
        log::warn("renderer: {}", ctx.renderer.fallbackReason);
    const auto& info = ctx.device().info();
    log::info("renderer: {} on {}", info.apiVersion, info.deviceName);

    setupImGui(ctx);
    ctx.overlay = std::make_unique<render::Overlay2D>(ctx.device());

    useConfiguredSource(ctx);
    // OpenMA's settings: the game's Options and pause menus show them (game/frontend/OpenMAMenus.h).
    std::unique_ptr<Screen> screen;
    ctx.settingsModel = std::make_unique<ui::SettingsModel>(settingsContext(ctx, screen));
    game::openma_menus::setSettings(ctx.settingsModel.get());
    screen = ctx.gameSource ? makeGameScreen(ctx) : makeSetupScreen(ctx);

    openAudio(ctx);
    audio::OutputLayout audioLayout = outputLayout(ctx.audio.speakers);
    std::string audioDevice = ctx.audio.device;

    platform::FrameClock clock;
    platform::VsyncPacer vsyncPacer; // OpenMA (frame rate): see the frame's dt below
    platform::FrameLimiter limiter;
    limiter.setTargetFps(limiterRate(ctx.display.frameCap));
    int frame = 0;
    bool active = true; // the window has the input focus
    double fpsStart = -1.0, fpsShown = 0.0, msShown = 0.0; // the frame rate counter (F10)
    int fpsFrames = 0;
    HeldEvents held; // this frame's events for ctx.input (HeldEvents)
    bool pointerCaptured = false; // the game had captured the mouse when the menus' pointer was last fed
    while (!ctx.quit) {
        ctx.input.beginFrame();
        const auto ev = platform::pollEvents(nullptr, [&held](const SDL_Event& e) {
            platform::imgui::processEvent(e);
            held.add(e);
        });
        if (ev.quitRequested)
            ctx.quit = true;
        if (ev.resized)
            ctx.device().notifyResized();
        if (ev.focusLost || ev.focusGained) {
            const bool wasActive = active;
            active = ctx.window().focused();
            if (active && !wasActive)
                screen->activated(ctx);
        }
        // The Xbox had no other application to switch to: whether the game
        // pauses while OpenMA's window is in the background is an OpenMA
        // option ([Game] PauseInBackground, below). TODO(game): never in a
        // network game.

        double dt = clock.tick();
        // OpenMA (frame rate, docs/framerate.md): while the presentation waits
        // for vertical blanks, the time goes out in whole refresh periods, as
        // the pictures are shown (platform::VsyncPacer); with vsync off it is
        // the clock's.
        {
            const bool vblank = ctx.display.vsync != render::VsyncMode::Off;
            const double hz = vblank ? ctx.window().refreshRate() : 0.0;
            dt = vsyncPacer.frame(dt, hz > 0.0 ? 1.0 / hz : 0.0, vblank);
        }
        // Development aid: OPENMA_DEBUG_FIXED_DT=<seconds> steps every frame
        // by that much whatever the frame took, so runs with different
        // settings reach the same moment on the same frame (comparison shots).
        if (static const double fixedDt = [] {
                const char* v = std::getenv("OPENMA_DEBUG_FIXED_DT");
                return v ? std::atof(v) : 0.0;
            }();
            fixedDt > 0.0)
            dt = fixedDt;
        // Development aid: OPENMA_DEBUG_DISPLAY_RATE=<hz>|unlimited, a
        // synthetic display schedule (timing::DisplaySchedule) for the
        // frame-rate measurements of docs/framerate.md.
        if (auto& schedule = timing::DisplaySchedule::fromEnvironment())
            dt = schedule->next();

        render::Device& dev = ctx.device();
        bool begun = false;
        {
            const timing::Scope t("begin");
            begun = dev.beginFrame();
        }
        if (!begun) {
            held.forward(ctx.input, ImGui::GetIO().WantTextInput);
            ctx.pads.applyRumble(ctx.input, false); // minimised: the pads' motors stop
            platform::sleepPrecise(0.01); // minimised
            fpsStart = -1.0;
            continue;
        }
        platform::imgui::newFrame();
        ImGui::NewFrame();
        held.forward(ctx.input, ImGui::GetIO().WantTextInput);
        // OpenMA: the game stands still (an OpenMA option) while another window has the focus.
        ctx.gamePaused = ctx.settingsModel->pausesGame(active);
        // The capture of a new key binding (the Key Bindings options) takes this frame's devices first; while
        // it waits, and until what it took is let go, the game sees no key, mouse button or gamepad button.
        ui::BindingCapture& capture = ctx.settingsModel->capture();
        capture.poll(ctx.input, clock.elapsed());
        const bool captured = capture.blocksDevices();
        // The virtual Xbox controllers from this frame's devices; the keys and the mouse stay with Dear ImGui
        // while one of OpenMA's own windows has them.
        const input::InputFocus focus{.active = active,
                                      .keyboard = !ImGui::GetIO().WantCaptureKeyboard && !captured,
                                      .mouse = !ImGui::GetIO().WantCaptureMouse && !captured,
                                      .gameRuns = !ctx.gamePaused};
        if (!captured) {
            ctx.pads.sample(ctx.input, dt, focus);
        } else {
            std::vector<platform::GamepadState> idle = ctx.input.gamepads();
            for (platform::GamepadState& p : idle) {
                p.buttons.reset();
                p.pressed.reset();
                p.axes.fill(0.0f);
            }
            ctx.pads.sample(input::KeyboardMouseSample{}, idle, dt, focus);
        }
        feedPointer(ctx, active && !captured && !ImGui::GetIO().WantCaptureMouse, pointerCaptured, dt);
        {
            const timing::Scope t("update");
            screen->update(ctx, dt);
        }
        ctx.debugOverlays.draw(ctx.settingsModel->context());
        // The [Audio] output as the options left it: another mix or device opens the output again.
        if (outputLayout(ctx.audio.speakers) != audioLayout || ctx.audio.device != audioDevice) {
            audioLayout = outputLayout(ctx.audio.speakers);
            audioDevice = ctx.audio.device;
            openAudio(ctx);
        }
        ctx.audioOut.setGain(masterGain(ctx.audio.masterVolume));
        // The pads' motors stop while the game stands still (the window is in the background) and pick up the
        // game's rumble again when it runs.
        ctx.pads.applyRumble(ctx.input, active && !ctx.gamePaused);
        // OpenMA: F10 toggles a frame rate counter in the top right corner ([Display] ShowFps; not in MA),
        // averaged over half a second. F11 switches between a window and full screen (desktop). A screen may
        // bind these keys itself (Screen::bindsKey).
        if (ctx.input.keyPressed(platform::Key::F10) && !screen->bindsKey(platform::Key::F10)) {
            ctx.showFps = !ctx.showFps;
            ctx.saveSettings();
        }
        if (ctx.input.keyPressed(platform::Key::F11) && !screen->bindsKey(platform::Key::F11)) {
            render::DisplaySettings next = ctx.display;
            next.windowMode = next.windowMode == platform::WindowMode::Windowed ? platform::WindowMode::Borderless
                                                                                : platform::WindowMode::Windowed;
            next.sanitize();
            const render::DisplaySettings old = ctx.display;
            ctx.afterFrame.push_back([&ctx, old, next] { render::applyDisplaySettings(ctx.renderer, old, next); });
            ctx.display = next;
            ctx.saveSettings();
        }
        // The counter measures the frames by the clock (not dt, which is clamped and which
        // OPENMA_DEBUG_FIXED_DT replaces), from the first frame drawn after being minimised (the frames
        // counted before it are dropped with the time they took).
        {
            const double now = clock.elapsed();
            if (fpsStart < 0.0) {
                fpsStart = now;
                fpsFrames = 0;
            } else {
                ++fpsFrames;
            }
            if (fpsFrames > 0 && now - fpsStart >= 0.5) {
                fpsShown = fpsFrames / (now - fpsStart);
                msShown = 1000.0 * (now - fpsStart) / fpsFrames;
                fpsStart = now;
                fpsFrames = 0;
            }
        }
        if (fpsShown > 0.0 && ctx.showFps)
            drawFpsCounter(fpsShown, msShown);
        ImGui::Render();

        if (screen->usesScene()) {
            const timing::Scope t("scene");
            screen->drawScene(ctx);
        }
        {
            const timing::Scope t("overlay");
            dev.beginOverlay({0, 0, 0, 1});
            screen->drawOverlay(ctx);
            ctx.imgui->render(ImGui::GetDrawData());
            dev.endOverlay();
        }

        const bool lastFrame = cl.frames && frame + 1 >= *cl.frames;
        // Development aid: OPENMA_DEBUG_SHOT_FRAMES=<first>-<last> saves those
        // frames too, numbered by frame (with --screenshot), to look at what
        // changes from one frame to the next (flicker).
        int tag = -1;
        if (static const auto range = [] {
                std::pair<long long, long long> r{-1, -1};
                if (const char* v = std::getenv("OPENMA_DEBUG_SHOT_FRAMES")) {
                    const auto parts = str::split(v, '-');
                    if (parts.size() == 2)
                        r = {str::parseInt(parts[0]).value_or(-1), str::parseInt(parts[1]).value_or(-1)};
                }
                return r;
            }();
            static_cast<long long>(frame) >= range.first && static_cast<long long>(frame) <= range.second)
            tag = frame;
        // OpenMA: F12 saves a screenshot to <user data>/screenshots (unless the screen binds it).
        const bool userShot = ctx.input.keyPressed(platform::Key::F12) && !screen->bindsKey(platform::Key::F12);
        if (((lastFrame || tag >= 0) && cl.screenshot) || userShot)
            dev.requestCapture();
        // The settings can change the cap while running (a new target restarts the pacing, so only on a
        // change).
        if (limiter.targetFps() != limiterRate(ctx.display.frameCap))
            limiter.setTargetFps(limiterRate(ctx.display.frameCap));
        limiter.wait();
        {
            const timing::Scope t("end");
            dev.endFrame();
        }
        timing::endFrame();
        ++frame;

        if (userShot)
            saveCapture(dev, screenshotPath(paths::userDataDir() / "screenshots"));
        if (tag >= 0 && !lastFrame && cl.screenshot) {
            auto path = str::toPath(*cl.screenshot);
            path.replace_filename(std::format("{}-{}{}", str::fromPath(path.stem()), tag,
                                              str::fromPath(path.extension())));
            saveCapture(dev, path);
        }
        if (lastFrame) {
            if (cl.screenshot)
                saveCapture(dev, str::toPath(*cl.screenshot));
            ctx.quit = true;
        }
        for (auto& fn : std::exchange(ctx.afterFrame, {}))
            if (ctx.renderer.device) // none after a failed renderer replacement (the game then quits)
                fn();
        if (ctx.nextScreen)
            screen = std::move(ctx.nextScreen);
    }

    if (ctx.renderer.device)
        ctx.device().waitIdle();
    screen.reset();
    ctx.saveSettings();
    ctx.audioOut.close();
    game::openma_menus::setSettings(nullptr);
    ctx.settingsModel.reset();
    ctx.imgui.reset();
    ctx.overlay.reset();
    if (ImGui::GetIO().BackendPlatformUserData) // not after a failed renderer replacement
        platform::imgui::shutdown();
    ImGui::DestroyContext();
    ctx.renderer.device.reset();
    ctx.renderer.window.reset();
    platform::shutdown();
    log::info("bye");
    return 0;
}

} // namespace ma::app
