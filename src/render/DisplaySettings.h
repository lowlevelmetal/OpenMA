// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "platform/Window.h"
#include "render/Types.h"

#include <string_view>

namespace ma {
class IniFile;
}

namespace ma::render {

enum class VsyncMode : std::uint8_t {
    Off,      // present immediately (may tear)
    On,       // wait for vertical blank (FIFO)
    Adaptive, // vsync, but tear instead of stalling when a frame is late
    Mailbox,  // no tearing, lowest latency; falls back to On if unsupported
};

// How the original 640x480 user interface is fitted to the window.
enum class UiScaleMode : std::uint8_t {
    Fit,     // uniform scale, centred, letterbox/pillarbox bars
    Stretch, // fill the window (distorts on non-4:3 screens)
    Integer, // largest whole-number scale that fits (pixel-exact)
};

// How the field of view adapts to aspect ratios other than the original 4:3.
enum class FovMode : std::uint8_t {
    HorPlus,   // OpenMA: keep the 4:3 vertical FOV, widen horizontally
    VertMinus, // keep the original horizontal FOV, crop vertically
    Stretch,   // render 4:3 and stretch to the window
    Original,  // the original's 4:3 picture (the 640x480 screen fitted to the window), pillarboxed (default)
};

// Every display option the game persists. Stored in the [Display] section
// of the user configuration.
struct DisplaySettings {
    Backend backend = Backend::Auto;
    platform::WindowMode windowMode = platform::WindowMode::Windowed;
    int display = 0;                     // index into platform::enumerateDisplays()
    int windowWidth = 1280;              // windowed size in points
    int windowHeight = 960;
    platform::DisplayMode fullscreenMode; // exclusive fullscreen mode; 0x0 = desktop
    VsyncMode vsync = VsyncMode::On;
    // fps limit, 0 = unlimited. The default is the original's rate: with its
    // vsync on (set in MA 0x00012aa0 App::App, read by 0x00012060
    // App::InitRenderer) it presents with the interval 0x80000002 (0x000370b0
    // mgD3DDevice::BuildPresentParameters), every second vertical blank of a
    // 60 Hz television: 30 pictures a second (inferred from the XDK's
    // meaning of the interval; 25 on a 50 Hz PAL television).
    int frameCap = 30;
    // 1, 2, 4, 8. 1 is the original's: no multisampling unless started with
    // its development switch -aa (App::InitRenderer).
    std::uint32_t msaa = 1;
    // 1 = the original's texture filtering (each stage as the game sets it);
    // 2..16 = anisotropic filtering at that level on every texture (OpenMA).
    std::uint32_t anisotropy = 1;
    float renderScale = 1.0f;             // 3D resolution relative to the window (0.25 .. 2)
    UiScaleMode uiScale = UiScaleMode::Fit;
    FovMode fovMode = FovMode::Original;
    float maxAspect = 0.0f;               // Hor+ limit for ultrawide (e.g. 2.4); 0 = none
    // OpenMA: the output's gamma (0.5 .. 2), 1 = the picture as the game draws
    // it (the analysis finds no gamma ramp set by the original).
    float gamma = 1.0f;
    int gpu = -1;                         // Vulkan physical device index, -1 = automatic
    bool validation = false;              // graphics API debug layers

    void load(const IniFile& ini, std::string_view section = "Display");
    void save(IniFile& ini, std::string_view section = "Display") const;
    // Clamps values into supported ranges.
    void sanitize();
};

const char* vsyncModeName(VsyncMode m);
const char* uiScaleModeName(UiScaleMode m);
const char* fovModeName(FovMode m);
bool parseBackend(std::string_view text, Backend& out);
bool parseVsyncMode(std::string_view text, VsyncMode& out);
bool parseUiScaleMode(std::string_view text, UiScaleMode& out);
bool parseFovMode(std::string_view text, FovMode& out);

} // namespace ma::render
