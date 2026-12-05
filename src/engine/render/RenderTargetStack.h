#pragma once

// The renderer's render-target stack (0x44 bytes at mgD3DRenderer +0x30; MA
// 0x00036960-0x00037000, render map 13): textures pushed as colour targets
// for render-to-texture effects (menu screen captures, the lens filter), with
// the back buffer and its depth buffer captured at Init to go back to.
//
// Each entry is the texture (one reference held), whether it wants a depth
// buffer and whether the cameras should scale their viewports to it
// (mgD3DCamera::GetViewportRect reads the top entry's flag).

#include <cstdint>
#include <memory>
#include <vector>

namespace ma::xgfx {
class Device;
class Surface;
} // namespace ma::xgfx

namespace ma::engine {

class TextureManager;
class mgTexture;

class RenderTargetStack {
public:
    struct Entry {
        mgTexture* texture = nullptr; // +0 (one reference)
        bool useDepth = false;        // +4
        bool scaleViewport = false;   // +5
    };

    // MA 0x00037000 RenderTargetStack::RenderTargetStack(device, textures):
    // empty (MA 0x00036bb0 makes the deque's map).
    RenderTargetStack(xgfx::Device* device, TextureManager* textures);
    // MA 0x00036cc0: the private depth surface released, then the deque
    // (MA 0x00036b30; the entries' references are not released).
    ~RenderTargetStack();
    RenderTargetStack(const RenderTargetStack&) = delete;
    RenderTargetStack& operator=(const RenderTargetStack&) = delete;

    // MA 0x00036960 RenderTargetStack::CaptureBackBuffer: the device's
    // current depth surface and render target (their references dropped
    // again at once).
    bool captureBackBuffer();
    // MA 0x00036990 RenderTargetStack::CreateDepthSurface(w, h): the private
    // depth surface replaced by a new LIN_D24S8 image surface of that size;
    // false when it cannot be made.
    bool createDepthSurface(std::uint32_t width, std::uint32_t height);
    // MA 0x00036df0 RenderTargetStack::Push(texture, useDepth, scaleViewport):
    // level 0 of the texture becomes the render target, without depth, or
    // with the private depth surface (made or grown to the texture's size).
    // A texture no larger than the back buffer that wants depth is bound
    // with the back buffer's depth buffer but neither pushed nor reported
    // (false): the original does exactly that. Otherwise the texture gets a
    // reference and is pushed; true.
    bool push(mgTexture* texture, bool useDepth, bool scaleViewport);
    // MA 0x00036f30 RenderTargetStack::Pop: the top entry dropped (its
    // reference released); empty again, the back buffer is the target and
    // the private depth surface goes; otherwise the new top is pushed again
    // (Push, so it is on the stack twice from then on, as in the original).
    // False when the stack was empty.
    bool pop();
    // MA 0x00036d30 RenderTargetStack::Reset: the back buffer is the target,
    // the private depth surface goes, every entry is released and dropped.
    bool reset();
    // MA 0x000369e0: the top entry's texture with a new reference; false (and
    // null) when empty.
    bool top(mgTexture** out) const;
    // MA 0x00036a40: the top entry's viewport flag; false when empty.
    bool topScalesViewport() const;

    std::size_t size() const { return m_entries.size(); }
    xgfx::Surface* depthSurface() const { return m_depthSurface.get(); }
    TextureManager* textureManager() const { return m_textures; }
    xgfx::Device* device() const { return m_device; }

private:
    TextureManager* m_textures = nullptr;          // +0x00
    xgfx::Surface* m_backDepth = nullptr;          // +0x04
    xgfx::Surface* m_backBuffer = nullptr;         // +0x08
    std::uint32_t m_unknown0C = 0;                 // +0x0c (cleared with +0x10)
    std::unique_ptr<xgfx::Surface> m_depthSurface; // +0x10
    std::vector<Entry> m_entries;                  // +0x18 (an STLport deque; MA 0x00036a80, 0x00036ab0,
                                                   // 0x00036b30, 0x00036bb0, 0x00036c92, 0x00036ce0)
    xgfx::Device* m_device = nullptr;              // +0x40
};

} // namespace ma::engine
