#include "engine/render/materials/InternalMaterial.h"

#include "engine/render/RenderStateCache.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "engine/sprite/Sprite2DMgr.h"

namespace ma::engine {

namespace {

namespace x = xgfx;

std::int32_t g_internalMaterials = 0; // 0x3678f8
// 0x3678f4: a debug switch (0 in retail, nothing sets it) that dumps the
// textures as SHIT.bmp and SHIT1.bmp on the next pass.
bool g_dumpTextures = false;

} // namespace

std::int32_t InternalMaterial::count() {
    return g_internalMaterials;
}

// MA 0x0003a090 InternalMaterial::InternalMaterial
InternalMaterial::InternalMaterial(MaterialManager* owner) : mgMaterial(owner) {
    ++g_internalMaterials;
}

// MA 0x0003a0d0
InternalMaterial::~InternalMaterial() {
    if (m_source != nullptr)
        m_source->release(); // slot 10
    if (m_target != nullptr) {
        m_target->refCount(); // slot 8 (its result is not used)
        m_target->release();
    }
    g_internalMaterials = 0;
}

// MA 0x0021cca0
bool InternalMaterial::copyFrom(const mgMaterialBase& other) {
    (void)other;
    return false;
}

// MA 0x0003a180
bool InternalMaterial::texture(std::int32_t index, mgTexture** out) {
    mgTexture* texture = nullptr;
    if (index == 0)
        texture = m_source;
    else if (index == 1)
        texture = m_unused;
    else if (index == 2)
        texture = m_target;
    else
        return true;
    // OpenMA: the original references the texture unchecked.
    if (texture != nullptr)
        texture->addRef(); // slot 9
    *out = texture;
    return true;
}

// MA 0x00071750
bool InternalMaterial::setParams(const void* params) {
    (void)params;
    return true;
}

// MA 0x0003a460
bool InternalMaterial::endPass(std::int32_t stage, xgfx::Device* device) {
    (void)stage;
    (void)device;
    RenderStateCache& cache = RenderStateCache::instance();
    cache.setTextureStageState(0, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
    cache.setTextureStageState(0, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    cache.setTexture(1, nullptr);
    cache.setTextureStageState(1, x::D3DTSS_TEXCOORDINDEX, 1);
    cache.setRenderState(x::D3DRS_FOGCOLOR, rendererFogColor());
    return true;
}

// MA 0x0003a300
bool InternalMaterial::setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) {
    (void)pass;
    (void)stage;
    (void)device;
    RenderStateCache& cache = RenderStateCache::instance();
    if (m_target == nullptr)
        return false;
    x::Texture* target = d3dTextureOf(m_target);
    if (target == nullptr || cache.setTexture(0, target) < 0)
        return false;
    if (g_dumpTextures) {
        mgD3DRenderer* renderer = mgD3DRenderer::instance();
        renderer->saveTextureToBmp(m_unused, "SHIT.bmp"); // slot 65
        renderer->saveTextureToBmp(m_target, "SHIT1.bmp");
        g_dumpTextures = false;
    }
    cache.setTextureStageState(0, x::D3DTSS_COLOROP, x::D3DTOP_SELECTARG1);
    cache.setTextureStageState(0, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
    cache.setTextureStageState(0, x::D3DTSS_ALPHAOP, x::D3DTOP_SELECTARG1);
    cache.setTextureStageState(0, x::D3DTSS_ALPHAARG1, x::D3DTA_TEXTURE);
    cache.setTextureStageState(0, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    cache.setTextureStageState(0, x::D3DTSS_ADDRESSU, x::D3DTADDRESS_CLAMP);
    cache.setTextureStageState(0, x::D3DTSS_ADDRESSV, x::D3DTADDRESS_CLAMP);
    cache.setRenderState(x::D3DRS_ALPHABLENDENABLE, 1);
    cache.setRenderState(x::D3DRS_SRCBLEND, x::D3DBLEND_DESTCOLOR);
    cache.setRenderState(x::D3DRS_DESTBLEND, x::D3DBLEND_SRCCOLOR);
    cache.setRenderState(x::D3DRS_FOGCOLOR, 0x80808080u);
    cache.setTextureStageState(1, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
    cache.setTextureStageState(1, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    cache.setTexture(1, nullptr);
    cache.setTexture(2, nullptr);
    cache.setTexture(3, nullptr);
    return true;
}

// MA 0x0003a4e0 InternalMaterial::SetTexture
bool InternalMaterial::setSourceTexture(mgTexture* texture) {
    texture->isLinear(); // slot 4 (its result is not used)
    if (m_source != nullptr)
        m_source->release();
    texture->addRef();
    m_source = texture;
    std::int32_t width = 0;
    std::int32_t height = 0;
    texture->getSize(&width, &height);                                                      // slot 3
    m_target = mgD3DRenderer::instance()->createRenderTargetTexture(width, height != 0, 0); // slot 61
    return true;
}

// MA 0x0003a240
bool InternalMaterial::renderSourceToTarget() {
    if (m_source == nullptr)
        return false;
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    renderer->pushRenderTarget(m_target, false, false); // slot 62
    Sprite2DMgr* batch = Sprite2DMgr::get();            // MA 0x000111d0 SpriteBatch::Get
    std::int32_t width = 0;
    std::int32_t height = 0;
    m_source->getSize(&width, &height); // slot 3; the square uses the width only
    const std::int32_t source[4] = {0, 0, width, width};
    const std::int32_t target[4] = {0, 0, width, width};
    batch->drawTexture(m_source, source, target, 0xff808080u, 1); // MA 0x00048d00
    renderer->popRenderTarget();                                  // slot 63
    return true;
}

} // namespace ma::engine
