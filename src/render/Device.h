// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
#pragma once

#include "render/DisplaySettings.h"
#include "render/Types.h"

#include <filesystem>
#include <memory>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace ma::platform {
class Window;
}

namespace ma::render {

struct FrameStats {
    std::uint32_t drawCalls = 0;
    std::uint32_t pipelineBinds = 0;
    std::uint64_t primitives = 0;
    std::uint64_t transientBytes = 0;
    std::uint32_t apiErrors = 0; // cumulative validation-layer / GL debug errors since creation
};

struct DeviceCreateInfo {
    platform::Window* window = nullptr; // must outlive the device
    DisplaySettings settings;
    // Vulkan pipeline cache file (loaded at startup, saved on destruction).
    std::filesystem::path pipelineCachePath;
};

// OPENMA_DEBUG_NO_BC=1: decode DXT textures on the CPU even where the GPU
// samples BCn (exercises the fallback path).
bool debugForceCpuBlockDecode();

// A rendering device bound to one window.
//
// Frame structure:
//
//   if (device.beginFrame()) {           // false while minimised
//       device.beginRenderTarget(...);    // optional: passes into textures
//       device.endRenderTarget();
//       device.beginScene(clear);         // 3D: offscreen, MSAA, render scale
//       device.setFrameConstants(camera); device.draw(...); ...
//       device.endScene();
//       device.beginOverlay(clearColor);  // composites the scene to the window
//       device.setFrameConstants(overlayConstants(device.outputExtent()));
//       device.draw(...);                 // UI/HUD/ImGui at native resolution
//       device.endOverlay();
//       device.endFrame();                // present
//   }
//
// The scene pass is optional (menus can draw only the overlay). Inside a
// pass, setViewport()/setScissor()/clear() work on sub-rectangles (split
// screen, picture-in-picture). Render target passes may come before or
// after the scene pass; a scene pass begun again with nothing to clear
// continues the scene target's contents, as Direct3D's SetRenderTarget back
// to the back buffer does. Resources may be created at any time and are
// usable by the next draw. Updating a texture or buffer that was already
// drawn with earlier in the same frame is undefined (Vulkan applies uploads
// before the frame's draws, OpenGL in call order): update first, then draw,
// or use uploadTransient() for per-frame data.
class Device {
public:
    virtual ~Device() = default;

    virtual const DeviceInfo& info() const = 0;
    Backend backend() const { return info().backend; }

    // --- Resources ---
    // `mips` holds one entry per level (per face and level for cube maps,
    // face-major); missing or null entries leave the level undefined.
    // Returns a null handle for descriptions the device cannot make.
    virtual TextureHandle createTexture(const TextureDesc& desc, std::span<const TextureData> mips = {}) = 0;
    // Replaces a rectangle of one mip level (of one cube face) with data in
    // the texture's format; rowPitch 0 = tightly packed. Block-compressed
    // regions are whole 4x4 blocks (x and y multiples of 4).
    virtual void updateTexture(TextureHandle texture, std::uint32_t mip, const Rect& region, const void* data,
                               std::uint32_t rowPitch = 0, std::uint32_t face = 0,
                               const std::uint32_t* palette = nullptr) = 0;
    virtual void destroyTexture(TextureHandle texture) = 0;

    // Compiles a shader program (see ShaderDesc). Returns a null handle and
    // fills `error` with the compiler's log on failure. Identical
    // descriptions share one program; every handle returned is destroyed
    // once.
    virtual ShaderHandle createShader(const ShaderDesc& desc, std::string* error = nullptr) = 0;
    virtual void destroyShader(ShaderHandle shader) = 0;

    // GPU-resident buffer for geometry that persists across frames.
    virtual BufferHandle createBuffer(BufferKind kind, std::size_t size, const void* data = nullptr) = 0;
    virtual void updateBuffer(BufferHandle buffer, std::size_t offset, std::span<const std::byte> data) = 0;
    virtual void destroyBuffer(BufferHandle buffer) = 0;

    // Copies data into per-frame memory (UI, particles, debug lines). The
    // slice is valid until endFrame(). Only call between beginFrame/endFrame.
    virtual BufferSlice uploadTransient(BufferKind kind, std::span<const std::byte> data) = 0;
    template <class T>
    BufferSlice uploadTransient(BufferKind kind, std::span<const T> items) {
        return uploadTransient(kind, std::as_bytes(items));
    }

    // --- Configuration ---
    // Applies vsync, MSAA, anisotropy and render scale (recreating targets if
    // needed). Window mode/size changes are handled by the window; call
    // notifyResized() afterwards (resizes are also detected automatically).
    virtual void applySettings(const DisplaySettings& settings) = 0;
    virtual void notifyResized() = 0;

    // --- Frame ---
    virtual bool beginFrame() = 0;
    virtual Extent2D outputExtent() const = 0; // window drawable, pixels
    virtual Extent2D sceneExtent() const = 0;  // 3D target (render scale applied)

    // The scene target: colour, as Direct3D's X8R8G8B8 back buffer (alpha
    // is not kept: it reads 1 in blending and copies), and a D24S8-style
    // depth-stencil buffer.
    virtual void beginScene(const ClearValues& clear) = 0;
    virtual void endScene() = 0;
    // A pass into textures (between other passes, inside a frame). Returns
    // false (and draws nothing until endRenderTarget) if the textures cannot
    // be rendered to.
    virtual bool beginRenderTarget(const RenderTargetDesc& target, const ClearValues& clear) = 0;
    virtual void endRenderTarget() = 0;
    virtual void beginOverlay(const Vec4& clearColor) = 0;
    virtual void endOverlay() = 0;
    virtual void endFrame() = 0;

    // --- Pass commands (pixel coordinates of the current pass target) ---
    virtual void setViewport(const Viewport& viewport) = 0;
    virtual void setScissor(const Rect* rect) = 0; // nullptr disables
    // Clears inside the current viewport: colour, depth and stencil each
    // only when asked (a stencil-only clear leaves colour and depth alone).
    // Write masks do not apply.
    virtual void clear(const ClearValues& values) = 0;
    virtual void setFrameConstants(const FrameConstants& constants) = 0;
    // Draws inside the current pass. Quad lists become triangle lists here.
    void draw(const DrawCall& call);
    // Copies `source` (pixels) of the scene target, or of the current render
    // target pass's colour texture, into `dest` of a texture level (cube
    // face), filtering bilinearly when the sizes differ (Direct3D's
    // CopyRects from the back buffer). A pass in progress is interrupted and
    // resumed with its contents. The texture must be uncompressed, made with
    // TextureUsage::RenderTarget, and not the source.
    virtual void copyToTexture(const Rect& source, TextureHandle texture, std::uint32_t mip, const Rect& dest,
                               std::uint32_t face = 0) = 0;
    // Swaps every following draw's front-face winding (a view through a
    // mirrored camera frame) until turned off again.
    void setFrontFaceFlipped(bool flipped) { m_frontFaceFlipped = flipped; }
    bool frontFaceFlipped() const { return m_frontFaceFlipped; }

    // --- Readback ---
    // Captures the window image at the end of the current frame (or the next
    // one if called outside a frame). readCapture() waits for the GPU and
    // returns the RGBA8 image (top row first).
    virtual void requestCapture() = 0;
    virtual bool readCapture(Image& out) = 0;

    virtual void waitIdle() = 0;
    virtual const FrameStats& stats() const = 0;

protected:
    // Draws a call whose topology is not QuadList.
    virtual void submit(const DrawCall& call) = 0;

    // The state a backend draws with: the call's, with the winding swapped
    // while setFrontFaceFlipped(true) is in force.
    PipelineState effectiveState(const PipelineState& state) const {
        PipelineState s = state;
        if (m_frontFaceFlipped)
            s.frontFace =
                s.frontFace == FrontFace::CounterClockwise ? FrontFace::Clockwise : FrontFace::CounterClockwise;
        return s;
    }

    // Index data written to a buffer (persistent or transient), kept so that
    // indexed quad lists can be converted. Backends call these.
    void noteIndexData(std::uint32_t bufferId, std::size_t offset, std::span<const std::byte> data);
    void forgetIndexData(std::uint32_t bufferId);

private:
    bool m_frontFaceFlipped = false;
    std::unordered_map<std::uint32_t, std::vector<std::byte>> m_indexShadow;
    BufferHandle m_quadPattern; // triangle-list indices for kQuadPatternQuads quads
};

// Frame constants for overlay drawing in output pixels (origin top-left).
FrameConstants overlayConstants(Extent2D output);

#ifdef OPENMA_HAS_VULKAN
std::unique_ptr<Device> createVulkanDevice(const DeviceCreateInfo& info, std::string* error);
#endif
#ifdef OPENMA_HAS_OPENGL
std::unique_ptr<Device> createOpenGLDevice(const DeviceCreateInfo& info, std::string* error);
#endif

} // namespace ma::render
