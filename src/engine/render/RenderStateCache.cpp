#include "engine/render/RenderStateCache.h"

#include "engine/render/D3D.h"
#include "xgfx/Device.h"
#include "xgfx/XboxD3D.h"

namespace ma::engine {

namespace {
RenderStateCache* g_instance = nullptr; // 0x367628
}

// MA 0x0003c0c0 RenderStateCache::RenderStateCache
// MA 0x0003bea0 (each stage vector made empty; the body is the /OPT:ICF
// vector constructor MA 0x000fd5b0)
RenderStateCache::RenderStateCache() {
    g_instance = this;
}

// MA 0x0003beb0 (the vectors' storage freed by std::vector; MA 0x0005d8a0 is
// STLport's vector destructor)
RenderStateCache::~RenderStateCache() {
    g_instance = nullptr;
}

// MA 0x00034130 RenderStateCache::GetInstance
RenderStateCache& RenderStateCache::instance() {
    if (g_instance == nullptr)
        new RenderStateCache(); // the constructor sets g_instance
    return *g_instance;
}

RenderStateCache* RenderStateCache::current() {
    return g_instance;
}

void RenderStateCache::destroyInstance() {
    delete g_instance;
}

// MA 0x0003bdd0 RenderStateCache::Reset
// MA 0x0003bd10 RenderStateCache::ReserveSlots, MA 0x0003bc60 and its unwind
// MA 0x0003bcec: STLport's vector::reserve, replaced by std::vector::resize
// (the slots beyond the old size start at zero; their values are never read
// before a write because every slot is dirty).
void RenderStateCache::reset(xgfx::Device* device) {
    m_device = device;
    m_renderStateCount = kRenderStateCount;
    m_stageStateCount = kStageStateCount;
    if (m_renderStates.size() < static_cast<std::size_t>(m_renderStateCount))
        m_renderStates.resize(static_cast<std::size_t>(m_renderStateCount));
    for (int i = 0; i < m_renderStateCount; ++i)
        m_renderStates[static_cast<std::size_t>(i)].flags = kDirty;
    for (std::vector<Slot>& stage : m_stageStates) {
        if (stage.size() < static_cast<std::size_t>(m_stageStateCount))
            stage.resize(static_cast<std::size_t>(m_stageStateCount));
        for (int i = 0; i < m_stageStateCount; ++i)
            stage[static_cast<std::size_t>(i)].flags = kDirty;
    }
    for (TextureSlot& slot : m_textures)
        slot.flags = kDirty;
    m_unknownB8 = 0;
    m_unknownBC = 0;
    xgfx::Device* d3d = d3dDevice();
    for (std::uint32_t stage = 0; stage < 4; ++stage) {
        if (d3d != nullptr)
            d3d->SetTexture(stage, nullptr);
    }
    if (d3d != nullptr) {
        d3d->SetStreamSource(0, nullptr, 0x20);
        d3d->SetVertexShader(0x12);
    }
}

// MA 0x0003bb70 RenderStateCache::SetTexture
int RenderStateCache::setTexture(std::uint32_t stage, xgfx::Texture* texture) {
    if (stage < 4) {
        if (xgfx::Device* d3d = d3dDevice())
            d3d->SetTexture(stage, texture);
        ++m_deviceWrites;
        m_textures[stage].texture = texture;
        m_textures[stage].flags &= ~kDirty;
    }
    return 0;
}

// MA 0x0003bba0 RenderStateCache::SetTextureStageState
int RenderStateCache::setTextureStageState(std::uint32_t stage, std::uint32_t type, std::uint32_t value) {
    // OpenMA: the original indexes without a check.
    if (stage >= m_stageStates.size() || type >= m_stageStates[stage].size())
        return 0;
    Slot& slot = m_stageStates[stage][type];
    if ((slot.value != value || (slot.flags & kDirty) != 0) && (slot.flags & kLocked) == 0) {
        if (xgfx::Device* d3d = d3dDevice())
            d3d->SetTextureStageState(stage, type, value);
        ++m_deviceWrites;
        slot.value = value;
        slot.flags &= ~kDirty;
    }
    return 0;
}

// MA 0x0003bbf0 RenderStateCache::SetRenderState
int RenderStateCache::setRenderState(std::uint32_t state, std::uint32_t value) {
    if (state >= m_renderStates.size()) // OpenMA: the original indexes without a check
        return 0;
    Slot& slot = m_renderStates[state];
    if ((slot.value != value || (slot.flags & kDirty) != 0) && (slot.flags & kLocked) == 0) {
        if (xgfx::Device* d3d = d3dDevice())
            d3d->SetRenderState(state, value);
        ++m_deviceWrites;
        slot.value = value;
        slot.flags &= ~kDirty;
    }
    return 0;
}

// MA 0x0003bc30 RenderStateCache::LockRenderState
void RenderStateCache::lockRenderState(std::uint32_t state, bool lock) {
    if (state >= m_renderStates.size()) // OpenMA: the original indexes without a check
        return;
    Slot& slot = m_renderStates[state];
    if (!lock)
        slot.flags &= ~kLocked;
    else
        slot.flags |= kLocked;
}

} // namespace ma::engine
