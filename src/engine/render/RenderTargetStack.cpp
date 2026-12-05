#include "engine/render/RenderTargetStack.h"

#include "engine/render/D3D.h"
#include "engine/render/E03Pending.h"
#include "engine/render/mgTexture.h"
#include "xgfx/Device.h"
#include "xgfx/Resources.h"
#include "xgfx/XboxD3D.h"

namespace ma::engine {

// MA 0x00037000 RenderTargetStack::RenderTargetStack
// MA 0x00036bb0, 0x00036ab0 and the unwind MA 0x00036c92: the deque's map and
// first node (std::vector needs none).
RenderTargetStack::RenderTargetStack(xgfx::Device* device, TextureManager* textures)
    : m_textures(textures), m_device(device) {}

// MA 0x00036cc0; MA 0x00036b30 and 0x00036a80 free the deque's nodes.
RenderTargetStack::~RenderTargetStack() = default;

// MA 0x00036960 RenderTargetStack::CaptureBackBuffer
bool RenderTargetStack::captureBackBuffer() {
    if (xgfx::Device* d3d = d3dDevice()) {
        m_backDepth = d3d->GetDepthStencilSurface();
        m_backBuffer = d3d->GetRenderTarget();
    }
    // D3DResource_Release of both: xgfx counts no references.
    return true;
}

// MA 0x00036990 RenderTargetStack::CreateDepthSurface
bool RenderTargetStack::createDepthSurface(std::uint32_t width, std::uint32_t height) {
    xgfx::Device* d3d = d3dDevice();
    // OpenMA: the original's Release leaves a bound surface alive inside D3D;
    // xgfx counts no references, so a bound one is unbound first.
    if (d3d != nullptr && m_depthSurface != nullptr && d3d->GetDepthStencilSurface() == m_depthSurface.get())
        d3d->SetRenderTarget(d3d->GetRenderTarget(), nullptr);
    m_depthSurface.reset();
    m_unknown0C = 0;
    if (d3d != nullptr)
        m_depthSurface = d3d->CreateImageSurface(width, height, xgfx::D3DFMT_LIN_D24S8);
    return m_depthSurface != nullptr;
}

// MA 0x00036df0 RenderTargetStack::Push
bool RenderTargetStack::push(mgTexture* texture, bool useDepth, bool scaleViewport) {
    if (texture == nullptr)
        return false;
    bool pushed = false;
    xgfx::Device* d3d = d3dDevice();
    xgfx::Texture* d3dTexture = e03pending::textureD3D(texture);
    xgfx::Surface* surface = d3dTexture != nullptr ? d3dTexture->GetSurfaceLevel(0) : nullptr;
    // OpenMA: without a device or a texture surface the original's calls would fault; the
    // port binds nothing.
    if (d3d != nullptr && surface != nullptr) {
        if (!useDepth) {
            d3d->SetRenderTarget(surface, nullptr);
            pushed = true;
        } else {
            const xgfx::D3DSURFACE_DESC textureDesc = surface->GetDesc();
            const xgfx::D3DSURFACE_DESC backDesc =
                m_backDepth != nullptr ? m_backDepth->GetDesc() : xgfx::D3DSURFACE_DESC{};
            xgfx::Surface* depth = nullptr;
            bool bind = true;
            if (textureDesc.Width <= backDesc.Width && textureDesc.Height <= backDesc.Height) {
                // Bound with the back buffer's depth, but not pushed.
                d3d->SetRenderTarget(surface, m_backDepth);
                bind = false;
            } else if (m_depthSurface == nullptr) {
                if (createDepthSurface(textureDesc.Width, textureDesc.Height))
                    depth = m_depthSurface.get();
                else
                    bind = false;
            } else {
                const xgfx::D3DSURFACE_DESC depthDesc = m_depthSurface->GetDesc();
                if (textureDesc.Width > depthDesc.Width || textureDesc.Height > depthDesc.Height) {
                    if (createDepthSurface(textureDesc.Width, textureDesc.Height))
                        depth = m_depthSurface.get();
                    else
                        bind = false;
                } else {
                    depth = m_depthSurface.get();
                }
            }
            if (bind) {
                d3d->SetRenderTarget(surface, depth);
                pushed = true;
            }
        }
    }
    // D3DResource_Release(surface): xgfx counts no references.
    if (pushed) {
        texture->addRef();
        m_entries.push_back({texture, useDepth, scaleViewport});
    }
    return pushed;
}

// MA 0x00036f30 RenderTargetStack::Pop (MA 0x00036ce0 is the deque's
// pop_back)
bool RenderTargetStack::pop() {
    if (m_entries.empty())
        return false;
    m_entries.back().texture->release();
    m_entries.pop_back();
    if (m_entries.empty()) {
        if (xgfx::Device* d3d = d3dDevice())
            d3d->SetRenderTarget(m_backBuffer, m_backDepth);
        m_depthSurface.reset();
        m_unknown0C = 0;
        return true;
    }
    const Entry entry = m_entries.back();
    return push(entry.texture, entry.useDepth, entry.scaleViewport);
}

// MA 0x00036d30 RenderTargetStack::Reset
bool RenderTargetStack::reset() {
    if (xgfx::Device* d3d = d3dDevice())
        d3d->SetRenderTarget(m_backBuffer, m_backDepth);
    m_depthSurface.reset();
    m_unknown0C = 0;
    while (!m_entries.empty()) {
        m_entries.back().texture->release();
        m_entries.pop_back();
    }
    return true;
}

// MA 0x000369e0
bool RenderTargetStack::top(mgTexture** out) const {
    if (m_entries.empty()) {
        *out = nullptr;
        return false;
    }
    mgTexture* texture = m_entries.back().texture;
    texture->addRef();
    *out = texture;
    return true;
}

// MA 0x00036a40
bool RenderTargetStack::topScalesViewport() const {
    if (m_entries.empty())
        return false;
    return m_entries.back().scaleViewport;
}

} // namespace ma::engine
