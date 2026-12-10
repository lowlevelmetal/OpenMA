#include "engine/render/materials/DetailMaterial.h"

#include "engine/render/RenderStateCache.h"
#include "engine/render/materials/DetailBlendedMaterial.h"
#include "engine/render/materials/E05Pending.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "fmt/IniFile.h"

#include <string>

namespace ma::engine {

namespace {

namespace x = xgfx;

void stage(RenderStateCache& cache, std::uint32_t s, std::uint32_t type, std::uint32_t value) {
    cache.setTextureStageState(s, type, value);
}

void replace(mgTexture*& slot, mgTexture* texture) {
    if (texture == slot)
        return;
    if (slot != nullptr)
        slot->release();
    slot = texture;
    if (slot != nullptr)
        slot->addRef();
}

} // namespace

// MA 0x00044e00 DetailMaterial::DetailMaterial
DetailMaterial::DetailMaterial(MaterialManager* owner) : mgMaterial(owner) {
    m_passCount = 1;
}

// MA 0x00044ce0
DetailMaterial::~DetailMaterial() {
    if (m_base != nullptr)
        m_base->release();
    if (m_detail != nullptr)
        m_detail->release();
}

// MA 0x00044d50
bool DetailMaterial::copyFrom(const mgMaterialBase& other) {
    if (!mgMaterial::copyFrom(other))
        return false;
    const auto& from = static_cast<const DetailMaterial&>(other);
    m_base = from.m_base;
    if (m_base != nullptr) // OpenMA: the original references them unchecked
        m_base->addRef();
    m_detail = from.m_detail;
    if (m_detail != nullptr)
        m_detail->addRef();
    m_level = from.m_level;
    m_levelFactor = from.m_levelFactor;
    return true;
}

// MA 0x00043c90
bool DetailMaterial::texture(std::int32_t index, mgTexture** out) {
    if (textureCount() <= index) // slot 10
        return false;
    mgTexture* texture = index == 0 ? m_base : m_detail;
    *out = texture;
    if (texture != nullptr) // OpenMA: the original references it unchecked
        texture->addRef();
    return true;
}

// MA 0x00045020
bool DetailMaterial::setParams(const void* params) {
    const auto& p = *static_cast<const Params*>(params);
    replace(m_base, p.base);
    replace(m_detail, p.detail);
    m_level = p.level;
    m_blend = p.blend;
    m_levelFactor = detailLevelFactor(m_level);
    return true;
}

// MA 0x000457e0
bool DetailMaterial::endPass(std::int32_t s, xgfx::Device* device) {
    (void)s;
    (void)device;
    RenderStateCache& cache = RenderStateCache::instance();
    cache.setTexture(1, nullptr);
    stage(cache, 1, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
    stage(cache, 2, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
    stage(cache, 1, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    stage(cache, 2, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    stage(cache, 0, x::D3DTSS_TEXCOORDINDEX, 0);
    stage(cache, 1, x::D3DTSS_TEXCOORDINDEX, 1);
    if (m_passCount == 2)
        cache.setRenderState(x::D3DRS_FOGCOLOR, rendererFogColor());
    return true;
}

// MA 0x00044e80
bool DetailMaterial::parseParams(fmt::IniFile& ini) {
    std::string name;
    if (ini.scan("base", " \"%[^\"]", &name) == 0)
        return false;
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    mgTexture* base = nullptr;
    if (!renderer->findTexture(name.c_str(), &base)) // slot 16
        return false;
    if (m_base != nullptr)
        m_base->release();
    if (ini.scan("detail", " \"%[^\"]", &name) == 0)
        return false;
    mgTexture* detail = nullptr;
    if (!renderer->findTexture(name.c_str(), &detail))
        return false;
    if (m_detail != nullptr)
        m_detail->release();
    std::string mode;
    if (ini.scan("detail_blend", " %s", &mode) != 0) {
        if (mode == "modulate")
            m_blend = 0;
        else if (mode == "alphablend")
            m_blend = 1;
        else if (mode == "colorblend")
            m_blend = 2;
    }
    float level = 0.0f;
    if (ini.scan("detail_blend_level", " %f", &level) != 0)
        m_level = level;
    m_base = base;
    m_detail = detail;
    m_levelFactor = detailLevelFactor(m_level); // MA 0x00044db0
    return true;
}

// MA 0x0003fd20
void DetailMaterial::postLoad() {
    if (m_base != nullptr && e05pending::textureAlphaBits(m_base) > 1 &&
        (m_state.blend() == 0 || m_state.blend() == 1))
        switchToAlphaBlending();
}

// MA 0x00045890
bool DetailMaterial::setupClassPass(std::int32_t pass, std::int32_t s, xgfx::Device* device) {
    (void)s;
    (void)device;
    if (m_base == nullptr || m_detail == nullptr)
        return false;
    if (m_blend == 0)
        return setupModulate(pass);
    if (m_blend == 1)
        return setupAlphaBlend();
    return setupColorBlend();
}

// MA 0x000450c0 DetailMaterial::SetupPassA
bool DetailMaterial::setupColorBlend() {
    RenderStateCache& cache = RenderStateCache::instance();
    if (cache.setTexture(0, d3dTextureOf(m_base)) < 0 || cache.setTexture(1, d3dTextureOf(m_detail)) < 0)
        return false;
    stage(cache, 0, x::D3DTSS_COLOROP, x::D3DTOP_SELECTARG1);
    stage(cache, 0, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
    stage(cache, 0, x::D3DTSS_COLORARG2, x::D3DTA_DIFFUSE);
    stage(cache, 0, x::D3DTSS_TEXCOORDINDEX, 0);
    stage(cache, 0, x::D3DTSS_ALPHAOP, x::D3DTOP_MODULATE2X);
    stage(cache, 0, x::D3DTSS_ALPHAARG1, x::D3DTA_TEXTURE);
    stage(cache, 0, x::D3DTSS_ALPHAARG2, x::D3DTA_DIFFUSE);
    stage(cache, 1, x::D3DTSS_COLOROP, x::D3DTOP_ADDSMOOTH);
    stage(cache, 1, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
    stage(cache, 1, x::D3DTSS_COLORARG2, x::D3DTA_CURRENT);
    stage(cache, 1, x::D3DTSS_TEXCOORDINDEX, 1);
    stage(cache, 1, x::D3DTSS_ALPHAOP, x::D3DTOP_ADDSMOOTH);
    stage(cache, 1, x::D3DTSS_ALPHAARG1, x::D3DTA_TEXTURE);
    stage(cache, 1, x::D3DTSS_ALPHAARG2, x::D3DTA_CURRENT);
    stage(cache, 2, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE2X);
    stage(cache, 2, x::D3DTSS_COLORARG1, x::D3DTA_DIFFUSE);
    stage(cache, 2, x::D3DTSS_COLORARG2, x::D3DTA_CURRENT);
    stage(cache, 2, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    stage(cache, 3, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
    cache.setRenderState(x::D3DRS_TEXTUREFACTOR, m_levelFactor);
    stage(cache, 0, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    stage(cache, 1, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    return true;
}

// MA 0x00045240 DetailMaterial::SetupPassB
bool DetailMaterial::setupModulateTwoPass(std::int32_t pass) {
    RenderStateCache& cache = RenderStateCache::instance();
    if (pass == 0) {
        if (cache.setTexture(1, d3dTextureOf(m_base)) < 0 || cache.setTexture(0, d3dTextureOf(m_detail)) < 0)
            return false;
        cache.setRenderState(x::D3DRS_TEXTUREFACTOR, m_levelFactor);
        stage(cache, 0, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE2X);
        stage(cache, 0, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
        stage(cache, 0, x::D3DTSS_COLORARG2, x::D3DTA_TFACTOR);
        stage(cache, 0, x::D3DTSS_TEXCOORDINDEX, 1);
        stage(cache, 0, x::D3DTSS_ALPHAOP, x::D3DTOP_SELECTARG1);
        stage(cache, 0, x::D3DTSS_ALPHAARG1, x::D3DTA_TEXTURE);
        stage(cache, 1, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE);
        stage(cache, 1, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
        stage(cache, 1, x::D3DTSS_COLORARG2, x::D3DTA_CURRENT);
        stage(cache, 1, x::D3DTSS_TEXCOORDINDEX, 0);
        stage(cache, 1, x::D3DTSS_ALPHAOP, x::D3DTOP_MODULATE);
        stage(cache, 1, x::D3DTSS_ALPHAARG1, x::D3DTA_TEXTURE);
        stage(cache, 1, x::D3DTSS_ALPHAARG2, x::D3DTA_CURRENT);
        stage(cache, 2, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
        stage(cache, 2, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    } else if (pass == 1) {
        // The second pass multiplies the frame by the diffuse colour, twice
        // (SRC ZERO, DST SRCCOLOR of DIFFUSE + DIFFUSE), with white fog.
        cache.setTexture(0, nullptr);
        cache.setTexture(1, nullptr);
        stage(cache, 0, x::D3DTSS_TEXCOORDINDEX, 0);
        stage(cache, 1, x::D3DTSS_TEXCOORDINDEX, 1);
        cache.setRenderState(x::D3DRS_ALPHABLENDENABLE, 1);
        cache.setRenderState(x::D3DRS_SRCBLEND, x::D3DBLEND_ZERO);
        cache.setRenderState(x::D3DRS_DESTBLEND, x::D3DBLEND_SRCCOLOR);
        stage(cache, 0, x::D3DTSS_COLOROP, x::D3DTOP_ADD);
        stage(cache, 0, x::D3DTSS_COLORARG1, x::D3DTA_DIFFUSE);
        stage(cache, 0, x::D3DTSS_COLORARG2, x::D3DTA_DIFFUSE);
        stage(cache, 0, x::D3DTSS_ALPHAOP, x::D3DTOP_SELECTARG1);
        stage(cache, 0, x::D3DTSS_ALPHAARG1, x::D3DTA_TFACTOR);
        cache.setRenderState(x::D3DRS_FOGCOLOR, 0xffffffffu);
        cache.setRenderState(x::D3DRS_TEXTUREFACTOR, 0xffffffffu);
        stage(cache, 1, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
        stage(cache, 1, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    }
    stage(cache, 0, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    stage(cache, 1, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    stage(cache, 2, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    return true;
}

// MA 0x00045470 DetailMaterial::SetupPassC
bool DetailMaterial::setupModulate(std::int32_t pass) {
    if (m_passCount == 2)
        return setupModulateTwoPass(pass);
    RenderStateCache& cache = RenderStateCache::instance();
    if (cache.setTexture(1, d3dTextureOf(m_base)) < 0 || cache.setTexture(0, d3dTextureOf(m_detail)) < 0)
        return false;
    cache.setRenderState(x::D3DRS_TEXTUREFACTOR, m_levelFactor);
    stage(cache, 0, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE2X);
    stage(cache, 0, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
    stage(cache, 0, x::D3DTSS_COLORARG2, x::D3DTA_TFACTOR);
    stage(cache, 0, x::D3DTSS_TEXCOORDINDEX, 1);
    stage(cache, 0, x::D3DTSS_ALPHAOP, x::D3DTOP_SELECTARG1);
    stage(cache, 0, x::D3DTSS_ALPHAARG1, x::D3DTA_TEXTURE);
    stage(cache, 1, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE);
    stage(cache, 1, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
    stage(cache, 1, x::D3DTSS_COLORARG2, x::D3DTA_CURRENT);
    stage(cache, 1, x::D3DTSS_TEXCOORDINDEX, 0);
    stage(cache, 1, x::D3DTSS_ALPHAOP, x::D3DTOP_MODULATE);
    stage(cache, 1, x::D3DTSS_ALPHAARG1, x::D3DTA_TEXTURE);
    stage(cache, 1, x::D3DTSS_ALPHAARG2, x::D3DTA_CURRENT);
    cache.setTexture(2, nullptr);
    stage(cache, 2, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE2X);
    stage(cache, 2, x::D3DTSS_COLORARG1, x::D3DTA_CURRENT);
    stage(cache, 2, x::D3DTSS_COLORARG2, x::D3DTA_DIFFUSE);
    stage(cache, 2, x::D3DTSS_TEXCOORDINDEX, 2);
    stage(cache, 2, x::D3DTSS_ALPHAOP, x::D3DTOP_MODULATE2X);
    stage(cache, 2, x::D3DTSS_ALPHAARG1, x::D3DTA_DIFFUSE);
    stage(cache, 2, x::D3DTSS_ALPHAARG2, x::D3DTA_CURRENT);
    stage(cache, 3, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
    stage(cache, 3, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    stage(cache, 0, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    stage(cache, 1, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    stage(cache, 2, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    return true;
}

// MA 0x00045640 DetailMaterial::SetupPassD
bool DetailMaterial::setupAlphaBlend() {
    RenderStateCache& cache = RenderStateCache::instance();
    if (cache.setTexture(0, d3dTextureOf(m_base)) < 0 || cache.setTexture(1, d3dTextureOf(m_detail)) < 0)
        return false;
    cache.setRenderState(x::D3DRS_TEXTUREFACTOR, m_levelFactor);
    stage(cache, 0, x::D3DTSS_COLOROP, x::D3DTOP_SELECTARG1);
    stage(cache, 0, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
    stage(cache, 0, x::D3DTSS_TEXCOORDINDEX, 0);
    stage(cache, 0, x::D3DTSS_ALPHAOP, x::D3DTOP_SELECTARG1);
    stage(cache, 0, x::D3DTSS_ALPHAARG1, x::D3DTA_TEXTURE);
    stage(cache, 1, x::D3DTSS_COLOROP, x::D3DTOP_BLENDFACTORALPHA);
    stage(cache, 1, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
    stage(cache, 1, x::D3DTSS_COLORARG2, x::D3DTA_CURRENT);
    stage(cache, 1, x::D3DTSS_TEXCOORDINDEX, 1);
    stage(cache, 1, x::D3DTSS_ALPHAOP, x::D3DTOP_MODULATE);
    stage(cache, 1, x::D3DTSS_ALPHAARG1, x::D3DTA_TEXTURE);
    stage(cache, 1, x::D3DTSS_ALPHAARG2, x::D3DTA_CURRENT);
    cache.setTexture(2, nullptr);
    stage(cache, 2, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE2X);
    stage(cache, 2, x::D3DTSS_COLORARG1, x::D3DTA_CURRENT);
    stage(cache, 2, x::D3DTSS_COLORARG2, x::D3DTA_DIFFUSE);
    stage(cache, 2, x::D3DTSS_TEXCOORDINDEX, 2);
    stage(cache, 2, x::D3DTSS_ALPHAOP, x::D3DTOP_MODULATE2X);
    stage(cache, 2, x::D3DTSS_ALPHAARG1, x::D3DTA_CURRENT);
    stage(cache, 2, x::D3DTSS_ALPHAARG2, x::D3DTA_DIFFUSE);
    stage(cache, 3, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
    stage(cache, 3, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    stage(cache, 0, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    stage(cache, 1, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    stage(cache, 2, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    return true;
}

} // namespace ma::engine
