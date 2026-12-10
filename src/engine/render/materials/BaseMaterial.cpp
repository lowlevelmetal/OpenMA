#include "engine/render/materials/BaseMaterial.h"

#include "core/X87.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/materials/E05Pending.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "fmt/IniFile.h"

#include <bit>
#include <string>

namespace ma::engine {

namespace x = xgfx;

// MA 0x0003fa60 BaseMaterial::BaseMaterial
BaseMaterial::BaseMaterial(MaterialManager* owner) : mgMaterial(owner) {}

// MA 0x0003fab0
BaseMaterial::~BaseMaterial() {
    if (m_texture != nullptr)
        m_texture->release();
}

// MA 0x0003fb10
bool BaseMaterial::copyFrom(const mgMaterialBase& other) {
    if (!mgMaterial::copyFrom(other))
        return false;
    const auto& from = static_cast<const BaseMaterial&>(other);
    m_texture = from.m_texture;
    if (m_texture != nullptr) // OpenMA: the original references it unchecked
        m_texture->addRef();
    m_mipmapping = from.m_mipmapping;
    m_mipmapBias = from.m_mipmapBias;
    m_addressU = from.m_addressU;
    m_addressV = from.m_addressV;
    return true;
}

// MA 0x0003fb70
bool BaseMaterial::texture(std::int32_t index, mgTexture** out) {
    if (index >= textureCount()) // slot 10
        return false;
    *out = m_texture;
    if (m_texture != nullptr) // OpenMA: the original references it unchecked
        m_texture->addRef();
    return true;
}

// MA 0x0003fba0
bool BaseMaterial::setParams(const void* params) {
    const auto& binding = *static_cast<const Params*>(params);
    if (m_texture != binding.texture) {
        if (m_texture != nullptr)
            m_texture->release();
        m_texture = binding.texture;
        if (m_texture != nullptr)
            m_texture->addRef();
    }
    m_flag = binding.flag;
    return true;
}

// MA 0x0003ffe0 BaseMaterial::EndPass
bool BaseMaterial::endPass(std::int32_t stage, xgfx::Device* device) {
    (void)device;
    RenderStateCache& cache = RenderStateCache::instance();
    const auto s = static_cast<std::uint32_t>(stage);
    if (m_texture == nullptr) {
        cache.setTextureStageState(s, x::D3DTSS_ADDRESSU, x::D3DTADDRESS_WRAP);
        cache.setTextureStageState(s, x::D3DTSS_ADDRESSV, x::D3DTADDRESS_WRAP);
    } else {
        const std::uint32_t mode = m_texture->isLinear() ? x::D3DTADDRESS_CLAMP : x::D3DTADDRESS_WRAP;
        cache.setTextureStageState(s, x::D3DTSS_ADDRESSU, mode);
        cache.setTextureStageState(s, x::D3DTSS_ADDRESSV, mode);
        cache.setTextureStageState(s, x::D3DTSS_MIPMAPLODBIAS, 0);
    }
    if (stage != 0)
        cache.setTexture(s, nullptr);
    return true;
}

// MA 0x00040070
bool BaseMaterial::parseParams(fmt::IniFile& ini) {
    std::string name;
    if (ini.scan("base", " \"%[^\"]", &name) == 0)
        return false;
    parseTiling(ini, &m_addressU, &m_addressV); // MA 0x0003fbe0
    std::string word;
    if (ini.scan("base_mipmapping", " %s", &word) != 0 && word.starts_with("no"))
        m_mipmapping = false;
    ini.scan("base_mipmap_bias", " %f", &m_mipmapBias);
    mgTexture* found = nullptr;
    if (!mgD3DRenderer::instance()->findTexture(name.c_str(), &found)) // slot 16
        return false;
    if (m_texture != nullptr)
        m_texture->release();
    m_texture = found;
    return true;
}

// MA 0x0003fd20
void BaseMaterial::postLoad() {
    if (m_texture != nullptr && e05pending::textureAlphaBits(m_texture) > 1 &&
        (m_state.blend() == 0 || m_state.blend() == 1))
        switchToAlphaBlending();
}

// MA 0x0003fd90 (the scale 255.0f at 0x002e8518)
bool BaseMaterial::setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) {
    (void)pass;
    (void)device;
    RenderStateCache& cache = RenderStateCache::instance();
    if (m_texture == nullptr)
        return false;
    x::Texture* d3d = d3dTextureOf(m_texture);
    if (d3d == nullptr)
        return false;
    const auto s = static_cast<std::uint32_t>(stage);
    if (cache.setTexture(s, d3d) < 0)
        return false;
    std::uint32_t argument = x::D3DTA_DIFFUSE;
    if (m_correctShading && m_instance.shading() == 1) {
        // An unlit material that corrects its shading: the base colour, and
        // the opacity (times the instance's for the blended modes), as
        // TFACTOR.
        X87 alpha = static_cast<X87>(m_baseDiffuse.a) * static_cast<X87>(255.0f);
        const std::uint32_t blend = m_instance.blend();
        argument = x::D3DTA_TFACTOR;
        if (blend == 3 || blend == 2 || blend == 4)
            alpha = alpha * static_cast<X87>(m_instance.alpha);
        const std::uint32_t red =
            ftolU32(static_cast<X87>(m_baseDiffuse.r) * static_cast<X87>(255.0f)) & 0xff;
        const std::uint32_t a = ftolU32(alpha) & 0xff;
        const std::uint32_t green =
            ftolU32(static_cast<X87>(m_baseDiffuse.g) * static_cast<X87>(255.0f)) & 0xff;
        const std::uint32_t blue =
            ftolU32(static_cast<X87>(m_baseDiffuse.b) * static_cast<X87>(255.0f)) & 0xff;
        cache.setRenderState(x::D3DRS_TEXTUREFACTOR, a << 24 | red << 16 | green << 8 | blue);
    }
    cache.setTextureStageState(s, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE2X);
    cache.setTextureStageState(s, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
    cache.setTextureStageState(s, x::D3DTSS_COLORARG2, argument);
    cache.setTextureStageState(s, x::D3DTSS_ALPHAOP, x::D3DTOP_MODULATE);
    cache.setTextureStageState(s, x::D3DTSS_ALPHAOP, m_flag ? x::D3DTOP_MODULATE2X : x::D3DTOP_MODULATE);
    cache.setTextureStageState(s, x::D3DTSS_ALPHAARG1, x::D3DTA_TEXTURE);
    cache.setTextureStageState(s, x::D3DTSS_ALPHAARG2, argument);
    if (m_mipmapping) {
        cache.setTextureStageState(s, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
        cache.setTextureStageState(s, x::D3DTSS_MIPMAPLODBIAS, std::bit_cast<std::uint32_t>(m_mipmapBias));
    } else {
        cache.setTextureStageState(s, x::D3DTSS_MIPFILTER, x::D3DTEXF_NONE);
    }
    if (!m_texture->isLinear()) { // slot 4
        cache.setTextureStageState(s, x::D3DTSS_ADDRESSU, m_addressU);
        cache.setTextureStageState(s, x::D3DTSS_ADDRESSV, m_addressV);
    } else {
        cache.setTextureStageState(s, x::D3DTSS_ADDRESSU, x::D3DTADDRESS_CLAMP);
        cache.setTextureStageState(s, x::D3DTSS_ADDRESSV, x::D3DTADDRESS_CLAMP);
    }
    cache.setRenderState(x::D3DRS_YUVENABLE, m_texture->format() == 0x12 ? 1u : 0u); // slot 5
    if (stage < 3) {
        cache.setTextureStageState(s + 1, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
        cache.setTextureStageState(s + 1, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
        cache.setTexture(s + 1, nullptr);
        cache.setTexture(s + 2, nullptr);
        cache.setTexture(s + 3, nullptr);
        return true;
    }
    for (std::int32_t i = 0; i < stage; ++i)
        cache.setTexture(static_cast<std::uint32_t>(i), nullptr);
    return true;
}

} // namespace ma::engine
