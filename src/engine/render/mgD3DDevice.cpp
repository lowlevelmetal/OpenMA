#include "engine/render/mgD3DDevice.h"

#include "core/X87.h"
#include "engine/core/Memory.h"
#include "engine/render/D3D.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/RenderTargetStack.h"
#include "engine/render/VertexBufferPool.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "xgfx/Device.h"

namespace ma::engine {

// MA 0x000371e0 CompareFuncToD3DCMP
std::uint32_t compareFuncToD3DCMP(std::int32_t func) {
    switch (func) {
    case 0:
        return xgfx::D3DCMP_ALWAYS;
    case 1:
        return xgfx::D3DCMP_NEVER;
    case 2:
        return xgfx::D3DCMP_LESS;
    case 3:
        return xgfx::D3DCMP_LESSEQUAL;
    case 4:
        return xgfx::D3DCMP_GREATER;
    case 5:
        return xgfx::D3DCMP_GREATEREQUAL;
    case 6:
        return xgfx::D3DCMP_NOTEQUAL;
    default:
        return 0;
    }
}

namespace {

// The engine's stencil operations (SetStencilOps).
std::uint32_t stencilOp(std::int32_t op) {
    switch (op) {
    case 0:
        return xgfx::D3DSTENCILOP_KEEP;
    case 1:
        return xgfx::D3DSTENCILOP_REPLACE;
    case 2:
        return xgfx::D3DSTENCILOP_INCR;
    case 3:
        return xgfx::D3DSTENCILOP_DECR;
    default:
        return 0;
    }
}

} // namespace

// MA 0x00037050 mgD3DDevice::mgD3DDevice (DisplaySettings MA 0x000336b0)
mgD3DDevice::mgD3DDevice(std::uint32_t direct3d) : m_direct3d(direct3d) {
    mem::createHeap(0x7fffffff, "GraphRend\\Buffers", &m_heap);
}

mgD3DDevice::~mgD3DDevice() {
    if (d3dDevice() == m_device.get())
        setD3DDevice(nullptr);
}

// MA 0x000370b0 mgD3DDevice::BuildPresentParameters. The windowed path asks
// the adapter's display mode (Direct3D_GetAdapterDisplayMode); the Xbox's is
// X8R8G8B8 (inferred: the game never runs windowed, DisplaySettings' default).
bool mgD3DDevice::buildPresentParameters(const DisplaySettings& settings, xgfx::D3DPRESENT_PARAMETERS& pp) {
    pp = {};
    pp.BackBufferWidth = static_cast<std::uint32_t>(settings.width);
    pp.BackBufferHeight = static_cast<std::uint32_t>(settings.height);
    pp.BackBufferFormat = 0;
    pp.BackBufferCount = 1;
    pp.MultiSampleType = 0;
    pp.SwapEffect = 0;
    pp.EnableAutoDepthStencil = true;
    pp.AutoDepthStencilFormat = 0;
    pp.Flags = 0;
    pp.FullScreen_RefreshRateInHz = 0;
    pp.FullScreen_PresentationInterval = 0;
    switch (settings.multisample) {
    case 0:
        pp.MultiSampleType = xgfx::D3DMULTISAMPLE_NONE;
        break;
    case 1:
        pp.MultiSampleType = xgfx::D3DMULTISAMPLE_2_SAMPLES_MULTISAMPLE_LINEAR;
        break;
    case 2:
        pp.MultiSampleType = xgfx::D3DMULTISAMPLE_2_SAMPLES_MULTISAMPLE_QUINCUNX;
        break;
    case 3:
        pp.MultiSampleType = xgfx::D3DMULTISAMPLE_2_SAMPLES_SUPERSAMPLE_HORIZONTAL_LINEAR;
        break;
    case 4:
        pp.MultiSampleType = xgfx::D3DMULTISAMPLE_2_SAMPLES_SUPERSAMPLE_VERTICAL_LINEAR;
        break;
    default:
        break;
    }
    bool depth24 = false;
    if (!settings.windowed) {
        if (settings.depthMode != 1) {
            pp.BackBufferFormat = xgfx::D3DFMT_X8R8G8B8;
            depth24 = true;
        } else {
            pp.BackBufferFormat = xgfx::D3DFMT_R5G6B5;
        }
    } else {
        pp.BackBufferFormat = xgfx::D3DFMT_X8R8G8B8; // the adapter's mode
        if (pp.BackBufferFormat == xgfx::D3DFMT_A8R8G8B8 || pp.BackBufferFormat == xgfx::D3DFMT_X8R8G8B8) {
            if (settings.depthMode == 1)
                return false;
            depth24 = true;
        } else if (settings.depthMode == 2) {
            return false;
        }
    }
    pp.AutoDepthStencilFormat = depth24 ? xgfx::D3DFMT_D24S8 : xgfx::D3DFMT_D16;
    pp.SwapEffect = 1; // DISCARD
    if (!settings.windowed) {
        pp.FullScreen_PresentationInterval =
            settings.vsync ? xgfx::D3DPRESENT_INTERVAL_TWO_OR_IMMEDIATE : xgfx::D3DPRESENT_INTERVAL_IMMEDIATE;
    }
    pp.FullScreen_RefreshRateInHz =
        settings.refreshRate < 1 ? 0u : static_cast<std::uint32_t>(settings.refreshRate);
    return true;
}

// MA 0x00037280 mgD3DDevice::Create. The Xbox's Direct3D_CreateDevice takes
// a focus window; the port's device takes the RHI device instead.
bool mgD3DDevice::create(render::Device* window, const DisplaySettings& settings) {
    const std::uint32_t os = mem::bytesInUse(mem::osHeap());
    const std::uint32_t slack = mem::bytesInUse(mem::osSlackHeap());
    xgfx::D3DPRESENT_PARAMETERS pp;
    buildPresentParameters(settings, pp);
    if (window == nullptr) // OpenMA: no RHI device, no Direct3D device
        return false;
    m_device = std::make_unique<xgfx::Device>(*window, pp);
    setD3DDevice(m_device.get());
    m_settings = settings;
    const std::uint32_t osAfter = mem::bytesInUse(mem::osHeap());
    const std::uint32_t slackAfter = mem::bytesInUse(mem::osSlackHeap());
    mem::removeUsage(mem::osHeap(), osAfter - os);
    mem::removeUsage(mem::osSlackHeap(), slackAfter - slack);
    mem::addUsage(m_heap, (slackAfter - slack) + (osAfter - os));
    return true;
}

// MA 0x00037350 mgD3DDevice::Release, MA 0x00037810 (its thunk)
bool mgD3DDevice::release() {
    const std::uint32_t os = mem::bytesInUse(mem::osHeap());
    const std::uint32_t slack = mem::bytesInUse(mem::osSlackHeap());
    if (m_device != nullptr) {
        if (d3dDevice() == m_device.get())
            setD3DDevice(nullptr);
        // OpenMA: the vertex buffer pool's xgfx objects let go of while the
        // device's RHI exists (the Xbox's buffers are memory the pool owns).
        VertexBufferPool::releaseDeviceObjects();
        m_device.reset();
    }
    const std::uint32_t osAfter = mem::bytesInUse(mem::osHeap());
    const std::uint32_t slackAfter = mem::bytesInUse(mem::osSlackHeap());
    mem::addUsage(mem::osHeap(), os - osAfter);
    mem::addUsage(mem::osSlackHeap(), slack - slackAfter);
    mem::removeUsage(m_heap, (slack - slackAfter) + (os - osAfter));
    return true;
}

// MA 0x000373d0 mgD3DDevice::Reset
bool mgD3DDevice::reset(const DisplaySettings& settings) {
    xgfx::D3DPRESENT_PARAMETERS pp;
    buildPresentParameters(settings, pp);
    if (m_device == nullptr || !m_device->Reset(pp))
        return false;
    m_settings = settings;
    return true;
}

// MA 0x00037490 mgD3DDevice::Present. The window the renderer gives (its
// slot 6) is asked for and not used.
bool mgD3DDevice::present() {
    RenderStateCache& cache = RenderStateCache::instance();
    if (mgD3DRenderer* renderer = mgD3DRenderer::get()) {
        RenderWindow window;
        renderer->getWindow(&window);
    }
    cache.setRenderState(xgfx::D3DRS_ALPHATESTENABLE, 0);
    cache.setRenderState(xgfx::D3DRS_ALPHABLENDENABLE, 0);
    cache.setRenderState(xgfx::D3DRS_ZWRITEENABLE, 0);
    cache.setRenderState(xgfx::D3DRS_ZENABLE, 0);
    cache.setRenderState(xgfx::D3DRS_LIGHTING, 0);
    if (m_device != nullptr) {
        if (m_settings.vsync && m_fence != 0)
            m_device->BlockOnFence(m_fence);
        m_device->Present(); // D3DDevice_Swap(0)
        if (m_settings.vsync)
            m_fence = m_device->InsertFence();
    }
    cache.setRenderState(xgfx::D3DRS_ZWRITEENABLE, 1);
    cache.setRenderState(xgfx::D3DRS_ZENABLE, 1);
    cache.setRenderState(xgfx::D3DRS_ALPHATESTENABLE, 1);
    return true;
}

// MA 0x00037540 mgD3DDevice::PersistDisplay (D3DDevice_PersistDisplay, MA
// 0x002653e0, keeps the frame buffer on screen across XLaunchNewImage)
bool mgD3DDevice::persistDisplay() {
    return true;
}

// MA 0x00037550 mgD3DDevice::SetRenderMode
bool mgD3DDevice::setRenderMode(std::int32_t mode, bool on) {
    RenderStateCache& cache = RenderStateCache::instance();
    switch (mode) {
    case kColor:
        if (on) {
            cache.setRenderState(xgfx::D3DRS_ALPHABLENDENABLE, 0);
            cache.setRenderState(xgfx::D3DRS_SRCBLEND, xgfx::D3DBLEND_ONE);
        } else {
            cache.setRenderState(xgfx::D3DRS_ALPHABLENDENABLE, 1);
            cache.setRenderState(xgfx::D3DRS_SRCBLEND, xgfx::D3DBLEND_ZERO);
        }
        cache.setRenderState(xgfx::D3DRS_DESTBLEND, on ? xgfx::D3DBLEND_ZERO : xgfx::D3DBLEND_ONE);
        m_colorMode = on;
        return true;
    case kZWrite:
        cache.setRenderState(xgfx::D3DRS_ZWRITEENABLE, on ? 1u : 0u);
        m_zWriteMode = on;
        return true;
    case kStencil:
        cache.setRenderState(xgfx::D3DRS_STENCILENABLE, on ? 1u : 0u);
        m_stencilMode = on;
        return true;
    case kMultisample:
        cache.setRenderState(xgfx::D3DRS_MULTISAMPLEANTIALIAS, on ? 1u : 0u);
        return true;
    default:
        return false;
    }
}

// MA 0x00037250 mgD3DDevice::GetRenderMode
bool mgD3DDevice::renderMode(std::int32_t mode) const {
    if (mode == kColor)
        return m_colorMode;
    if (mode == kZWrite)
        return m_zWriteMode;
    if (mode == kStencil)
        return m_stencilMode;
    return false;
}

// MA 0x00037640 mgD3DDevice::EnableTest
bool mgD3DDevice::enableTest(std::int32_t kind, bool on) {
    RenderStateCache& cache = RenderStateCache::instance();
    const std::uint32_t value = on ? 1u : 0u;
    if (kind == 1) {
        cache.setRenderState(xgfx::D3DRS_ALPHATESTENABLE, value);
        return true;
    }
    if (kind == 2) {
        cache.setRenderState(xgfx::D3DRS_ZENABLE, value);
        return true;
    }
    if (kind == 3) {
        cache.setRenderState(xgfx::D3DRS_STENCILENABLE, value);
        return true;
    }
    return false;
}

// MA 0x000376a0 mgD3DDevice::SetCompareFunc
bool mgD3DDevice::setCompareFunc(std::int32_t kind, std::int32_t func) {
    RenderStateCache& cache = RenderStateCache::instance();
    const std::uint32_t cmp = compareFuncToD3DCMP(func);
    if (kind == 1) {
        cache.setRenderState(xgfx::D3DRS_ALPHAFUNC, cmp);
        return true;
    }
    if (kind == 2) {
        cache.setRenderState(xgfx::D3DRS_ZFUNC, cmp);
        return true;
    }
    if (kind == 3) {
        cache.setRenderState(xgfx::D3DRS_STENCILFUNC, cmp);
        return true;
    }
    return false;
}

// MA 0x00037700 mgD3DDevice::SetStencilOps
bool mgD3DDevice::setStencilOps(std::int32_t pass, std::int32_t fail, std::uint32_t ref) {
    RenderStateCache& cache = RenderStateCache::instance();
    cache.setRenderState(xgfx::D3DRS_STENCILPASS, stencilOp(pass));
    cache.setRenderState(xgfx::D3DRS_STENCILFAIL, stencilOp(fail));
    cache.setRenderState(xgfx::D3DRS_STENCILREF, ref);
    return true;
}

// MA 0x000377c0 mgD3DDevice::SetAlphaTest
bool mgD3DDevice::setAlphaTest(bool on, float ref) {
    RenderStateCache& cache = RenderStateCache::instance();
    if (on) {
        cache.setRenderState(xgfx::D3DRS_ALPHATESTENABLE, 1);
        cache.setRenderState(xgfx::D3DRS_ALPHAREF, ftolU32(static_cast<X87>(ref) * 255.0f)); // MA 0x2e8518
    }
    cache.lockRenderState(xgfx::D3DRS_ALPHATESTENABLE, on);
    cache.lockRenderState(xgfx::D3DRS_ALPHAREF, on);
    return true;
}

// MA 0x00037410
void mgD3DDevice::targetSize(std::int32_t* width, std::int32_t* height) {
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    RenderTargetStack* stack = renderer->renderTargets();
    DisplaySettings settings;
    renderer->getDisplaySettings(&settings);
    mgTexture* target = nullptr;
    if (stack == nullptr || !stack->top(&target)) {
        *width = settings.width;
        *height = settings.height;
        return;
    }
    target->getSize(width, height);
    target->release();
}

// MA 0x00037820 mgD3DDevice::Clear
bool mgD3DDevice::clear(std::uint32_t flags, std::uint32_t color, float z, std::uint32_t stencil) {
    std::uint32_t d3dFlags = 0;
    if ((flags & 1) != 0)
        d3dFlags = xgfx::D3DCLEAR_TARGET;
    if ((flags & 2) != 0)
        d3dFlags |= xgfx::D3DCLEAR_ZBUFFER;
    if ((flags & 4) != 0)
        d3dFlags |= xgfx::D3DCLEAR_STENCIL;
    const bool whole = (flags & 0x10) != 0;
    xgfx::D3DVIEWPORT8 saved;
    if (whole) {
        std::int32_t width = 0;
        std::int32_t height = 0;
        targetSize(&width, &height);
        if (m_device != nullptr)
            m_device->GetViewport(saved);
        xgfx::D3DVIEWPORT8 full;
        full.X = 0;
        full.Y = 0;
        full.Width = static_cast<std::uint32_t>(width);
        full.Height = static_cast<std::uint32_t>(height);
        full.MinZ = saved.MinZ;
        full.MaxZ = saved.MaxZ;
        if (m_device != nullptr)
            m_device->SetViewport(full);
    }
    if (m_device != nullptr)
        m_device->Clear(0, nullptr, d3dFlags, color, z, stencil);
    if (whole && m_device != nullptr)
        m_device->SetViewport(saved);
    return true;
}

} // namespace ma::engine
