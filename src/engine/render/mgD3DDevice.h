#pragma once

// The renderer's device wrapper (0x30 bytes, MA 0x00037050-0x00037820;
// render map 3.2): the display settings it was made with, the Direct3D
// device, the presentation (with the vsync fence) and the renderer's state
// switches that map to render states.
//
// The port's Direct3D device is an xgfx::Device drawing with the RHI device
// the application made; mgD3DDevice owns it and publishes it as d3dDevice()
// (D3D.h), the Xbox's global device.

#include "xgfx/XboxD3D.h"

#include <cstdint>
#include <memory>

namespace ma::render {
class Device;
}

namespace ma::xgfx {
class Device;
}

namespace ma::engine {

namespace mem {
struct Heap;
}

// The display settings (6 words; MA 0x000336b0, named RenderParams before).
struct DisplaySettings {
    std::int32_t width = 640;     // +0x00
    std::int32_t height = 480;    // +0x04
    std::int32_t depthMode = 0;   // +0x08: 0 32-bit colour and D24S8, 1 16-bit and D16, 2 (windowed only)
    std::int32_t multisample = 0; // +0x0c: 0 none, 1-4 the 2-sample modes
    bool windowed = false;        // +0x10
    bool flag11 = true;           // +0x11 (not read by the renderer)
    bool flag12 = false;          // +0x12 (not read by the renderer)
    bool vsync = false;           // +0x13
    std::int32_t refreshRate = 0; // +0x14

    // MA 0x000336b0 DisplaySettings::DisplaySettings: 640x480, everything
    // else 0 but +0x11.
    DisplaySettings() = default;
};

// The window the renderer is made for (two words; Init reads +4, the window
// handle Direct3D_CreateDevice takes as the focus window). OpenMA: the port
// passes the RHI device the Direct3D device draws with instead of a window.
struct RenderWindow {
    std::uint32_t reserved = 0;    // +0x0
    render::Device* rhi = nullptr; // +0x4
};

// MA 0x000371e0 CompareFuncToD3DCMP: the engine's compare functions (0
// always, 1 never, 2 less, 3 less-equal, 4 greater, 5 greater-equal, 6
// not-equal) to D3DCMP; 0 for anything else (there is no "equal").
std::uint32_t compareFuncToD3DCMP(std::int32_t func);

class mgD3DDevice {
public:
    // The switches of setRenderMode / renderMode.
    enum Mode : std::int32_t { kColor = 1, kZWrite = 2, kStencil = 3, kMultisample = 4 };

    // MA 0x00037050 mgD3DDevice::mgD3DDevice(direct3d): default settings,
    // colour and z-write modes on, stencil off, pixel shaders supported, no
    // device, no fence, the heap "GraphRend\Buffers" (made by every
    // construction: a second one fails with kErrorExists and keeps null).
    explicit mgD3DDevice(std::uint32_t direct3d);
    ~mgD3DDevice();
    mgD3DDevice(const mgD3DDevice&) = delete;
    mgD3DDevice& operator=(const mgD3DDevice&) = delete;

    // MA 0x000370b0 mgD3DDevice::BuildPresentParameters: false when the
    // depth mode does not suit the (windowed) display format.
    static bool buildPresentParameters(const DisplaySettings& settings, xgfx::D3DPRESENT_PARAMETERS& pp);

    // MA 0x00037280 mgD3DDevice::Create(window, settings): the device for the
    // settings; the system memory Direct3D took moves from the "OS" heaps to
    // this one. False (settings unchanged) when the device cannot be made.
    bool create(render::Device* window, const DisplaySettings& settings);
    // MA 0x00037350 mgD3DDevice::Release (and its thunk MA 0x00037810):
    // releases the device and moves its memory back to the "OS" heaps.
    // Returns true.
    bool release();
    // MA 0x000373d0 mgD3DDevice::Reset(settings): D3DDevice_Reset with the
    // settings' parameters; they become the current ones.
    bool reset(const DisplaySettings& settings);
    // MA 0x00037490 mgD3DDevice::Present: alpha test, blend, z write, z
    // test and lighting off; with vsync the CPU first waits on the fence of
    // the previous present; D3DDevice_Swap(0); with vsync a new fence; then
    // z write, z test and alpha test back on. Returns true.
    bool present();
    // MA 0x00037540 mgD3DDevice::PersistDisplay: D3DDevice_PersistDisplay
    // (keeps the picture on screen across the relaunch of the executable)
    // succeeded. OpenMA: nothing to keep (inferred replacement), true.
    bool persistDisplay();

    // MA 0x00037550 mgD3DDevice::SetRenderMode(mode, on): colour (blend
    // writes over or keeps the target), z write, stencil, multisampling.
    // False for another mode.
    bool setRenderMode(std::int32_t mode, bool on);
    // MA 0x00037250 mgD3DDevice::GetRenderMode: colour, z write or stencil;
    // false for another mode.
    bool renderMode(std::int32_t mode) const;
    // MA 0x00037640 mgD3DDevice::EnableTest(kind, on): 1 alpha test, 2 z
    // test, 3 stencil; false for another kind.
    bool enableTest(std::int32_t kind, bool on);
    // MA 0x000376a0 mgD3DDevice::SetCompareFunc(kind, func): 1 alpha, 2 z,
    // 3 stencil (compareFuncToD3DCMP of func).
    bool setCompareFunc(std::int32_t kind, std::int32_t func);
    // MA 0x00037700 mgD3DDevice::SetStencilOps(pass, fail, ref): ops 0 keep,
    // 1 replace, 2 incr, 3 decr (0 for another); STENCILPASS, STENCILFAIL,
    // STENCILREF.
    bool setStencilOps(std::int32_t pass, std::int32_t fail, std::uint32_t ref);
    // MA 0x000377c0 mgD3DDevice::SetAlphaTest(on, ref): on sets ALPHATESTENABLE
    // and ALPHAREF = ftol(ref * 255.0f); either way both states are locked
    // (on) or unlocked (off).
    bool setAlphaTest(bool on, float ref);
    // MA 0x00037820 mgD3DDevice::Clear(flags, colour, z, stencil): flags 1
    // colour, 2 z, 4 stencil; 0x10 clears the whole current target (the
    // viewport set to it for the clear, then restored).
    bool clear(std::uint32_t flags, std::uint32_t color, float z, std::uint32_t stencil);
    // MA 0x00037410: the size of the current target: the top of the
    // renderer's render-target stack, else the display settings' size.
    static void targetSize(std::int32_t* width, std::int32_t* height);

    // MA 0x000370a0: +0x28, true (the materials' pixel-shader path).
    bool supportsPixelShaders() const { return m_pixelShaders; }
    const DisplaySettings& settings() const { return m_settings; }
    xgfx::Device* device() const { return m_device.get(); }
    std::uint32_t direct3d() const { return m_direct3d; }
    bool flag27() const { return m_flag27; }

private:
    DisplaySettings m_settings;             // +0x00
    std::uint32_t m_direct3d = 0;           // +0x18 (Direct3DCreate8's, 1 on the Xbox)
    std::unique_ptr<xgfx::Device> m_device; // +0x1c
    std::uint32_t m_fence = 0;              // +0x20
    bool m_colorMode = true;                // +0x24
    bool m_zWriteMode = true;               // +0x25
    bool m_stencilMode = false;             // +0x26
    bool m_flag27 = false;                  // +0x27 (only cleared)
    bool m_pixelShaders = true;             // +0x28
    mem::Heap* m_heap = nullptr;            // +0x2c "GraphRend\Buffers"
};

} // namespace ma::engine
