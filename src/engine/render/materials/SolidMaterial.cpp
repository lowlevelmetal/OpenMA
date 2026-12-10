#include "engine/render/materials/SolidMaterial.h"

#include "engine/render/RenderStateCache.h"

namespace ma::engine {

namespace x = xgfx;

// MA 0x000458d0 SolidMaterial::SolidMaterial
SolidMaterial::SolidMaterial(MaterialManager* owner) : mgMaterial(owner) {}

// MA 0x000458f0
SolidMaterial::~SolidMaterial() = default;

// MA 0x00045920
bool SolidMaterial::texture(std::int32_t index, mgTexture** out) {
    (void)index;
    *out = nullptr;
    return false;
}

// MA 0x00045910
bool SolidMaterial::setParams(const void* params) {
    setDiffuse(static_cast<const std::uint8_t*>(params)); // slot 6
    return false;
}

// MA 0x00045960
bool SolidMaterial::setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) {
    (void)pass;
    (void)stage;
    (void)device;
    RenderStateCache& cache = RenderStateCache::instance();
    cache.setRenderState(x::D3DRS_TEXTUREFACTOR, 0xffffffffu);
    cache.setTextureStageState(0, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE2X);
    cache.setTextureStageState(0, x::D3DTSS_COLORARG1, x::D3DTA_TFACTOR);
    cache.setTextureStageState(0, x::D3DTSS_COLORARG2, x::D3DTA_DIFFUSE);
    cache.setTextureStageState(0, x::D3DTSS_ALPHAOP, x::D3DTOP_MODULATE2X);
    cache.setTextureStageState(0, x::D3DTSS_ALPHAARG1, x::D3DTA_TFACTOR);
    cache.setTextureStageState(0, x::D3DTSS_ALPHAARG2, x::D3DTA_DIFFUSE);
    cache.setTextureStageState(0, x::D3DTSS_MIPFILTER, x::D3DTEXF_NONE);
    cache.setTexture(0, nullptr);
    cache.setTextureStageState(1, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
    cache.setTextureStageState(1, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    return true;
}

} // namespace ma::engine
