#include "engine/render/materials/EnvMaterial.h"

#include "core/Matrix.h"
#include "core/StringUtil.h"
#include "core/X87.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/materials/E05Pending.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "fmt/IniFile.h"
#include "xgfx/Device.h"

#include <string>

namespace ma::engine {

namespace {

namespace x = xgfx;

// The ALPHAREF of the masked passes (0x002e9cbc).
constexpr std::uint32_t kAlphaRefMasked = 0xe0;

// The view matrix without its translation, transposed: the texture
// transform that turns the camera-space reflection vector back into world
// space for the cube map. Identity without a device (OpenMA).
Mat44 reflectionTransform() {
    Mat44 m;
    if (x::Device* d3d = d3dDevice())
        d3d->GetTransform(x::D3DTS_VIEW, m);
    m.m[3][0] = 0.0f;
    m.m[3][1] = 0.0f;
    m.m[3][2] = 0.0f;
    m.transpose(); // MA 0x001f6520
    return m;
}

void setTextureTransform(const Mat44& m) {
    if (x::Device* d3d = d3dDevice())
        d3d->SetTransform(x::D3DTS_TEXTURE0 + 1, m);
}

} // namespace

// MA 0x000432b0 EnvMaterial::EnvMaterial
EnvMaterial::EnvMaterial(MaterialManager* owner) : mgMaterial(owner) {
    m_passCount = 1;
}

// MA 0x00043310
EnvMaterial::~EnvMaterial() {
    if (m_base != nullptr)
        m_base->release();
}

// MA 0x00044420
bool EnvMaterial::copyFrom(const mgMaterialBase& other) {
    mgMaterial::copyFrom(other);
    return false;
}

// MA 0x0003fb70
bool EnvMaterial::texture(std::int32_t index, mgTexture** out) {
    if (index >= textureCount()) // slot 10
        return false;
    *out = m_base;
    if (m_base != nullptr) // OpenMA: the original references it unchecked
        m_base->addRef();
    return true;
}

// MA 0x00043370
bool EnvMaterial::setParams(const void* params) {
    const auto& p = *static_cast<const Params*>(params);
    if (p.base != nullptr) {
        if (m_base != nullptr)
            m_base->release();
        m_base = p.base;
        m_base->addRef();
    }
    if (p.environment != nullptr) {
        if (m_environment != nullptr)
            m_environment->release();
        m_environment = p.environment;
        m_environment->addRef();
    }
    m_reflectivity = p.reflectivity;
    return false;
}

// MA 0x000436b0
bool EnvMaterial::endPass(std::int32_t stage, xgfx::Device* device) {
    (void)device;
    RenderStateCache& cache = RenderStateCache::instance();
    const auto s = static_cast<std::uint32_t>(stage + 1);
    cache.setTextureStageState(0, x::D3DTSS_ADDRESSU, x::D3DTADDRESS_WRAP);
    cache.setTextureStageState(0, x::D3DTSS_ADDRESSV, x::D3DTADDRESS_WRAP);
    cache.setTexture(s, nullptr);
    cache.setTextureStageState(s, x::D3DTSS_TEXCOORDINDEX, s);
    cache.setTextureStageState(s, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
    cache.setTextureStageState(s, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    cache.setTextureStageState(1, x::D3DTSS_TEXTURETRANSFORMFLAGS, x::D3DTTFF_DISABLE);
    cache.setRenderState(x::D3DRS_ALPHATESTENABLE, 1);
    cache.setRenderState(x::D3DRS_ALPHAFUNC, x::D3DCMP_GREATER);
    cache.setRenderState(x::D3DRS_ALPHAREF, 0);
    return true;
}

// MA 0x00043510
bool EnvMaterial::parseParams(fmt::IniFile& ini) {
    std::string name;
    if (ini.scan("base", " \"%[^\"]", &name) == 0)
        return false;
    mgTexture* found = nullptr;
    if (!mgD3DRenderer::instance()->findTexture(name.c_str(), &found)) // slot 16
        return false;
    if (m_base != nullptr)
        m_base->release();
    parseTiling(ini, &m_addressU, &m_addressV); // MA 0x000433d0
    ini.scan("reflectivity", "%f", &m_reflectivity);
    std::string kind;
    if (ini.scan("EnvMapType", " %s", &kind) == 0 || str::iequals(kind, "uniform")) {
        m_envMapType = 0;
        m_passCount = 1;
    } else if (str::iequals(kind, "masked")) {
        m_envMapType = 1;
        m_passCount = 2;
    } else if (str::iequals(kind, "modulated")) {
        m_envMapType = 2;
        m_passCount = 1;
    } else {
        m_envMapType = 0;
        m_passCount = 1;
    }
    m_base = found;
    return true;
}

// MA 0x00043640
void EnvMaterial::postLoad() {
    if (m_envMapType != 2 && m_base != nullptr && e05pending::textureAlphaBits(m_base) > 1 &&
        (m_state.blend() == 0 || m_state.blend() == 1))
        switchToAlphaBlending();
}

// MA 0x00043750 EnvMaterial::SetupPass (the scales 510.0f at 0x002eb728 and
// 255.0f at 0x002e8518)
bool EnvMaterial::setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) {
    (void)stage;
    (void)device;
    RenderStateCache& cache = RenderStateCache::instance();
    x::Texture* environment =
        m_environment != nullptr ? d3dTextureOf(m_environment) : mgD3DRenderer::instance()->environmentMap();
    if (!m_base->isLinear()) { // slot 4
        cache.setTextureStageState(0, x::D3DTSS_ADDRESSU, m_addressU);
        cache.setTextureStageState(0, x::D3DTSS_ADDRESSV, m_addressV);
    } else {
        cache.setTextureStageState(0, x::D3DTSS_ADDRESSU, x::D3DTADDRESS_CLAMP);
        cache.setTextureStageState(0, x::D3DTSS_ADDRESSV, x::D3DTADDRESS_CLAMP);
    }
    cache.setTextureStageState(0, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    cache.setTextureStageState(1, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    if (pass == 0) {
        if (m_envMapType == 2) {
            cache.setTexture(0, d3dTextureOf(m_base));
            cache.setTexture(1, environment);
            cache.setTextureStageState(0, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE2X);
            cache.setTextureStageState(0, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
            cache.setTextureStageState(0, x::D3DTSS_COLORARG2, x::D3DTA_DIFFUSE);
            const std::uint32_t factor = ftolU32(static_cast<X87>(m_reflectivity) * static_cast<X87>(510.0f))
                                         << 24;
            cache.setRenderState(x::D3DRS_TEXTUREFACTOR, factor);
            cache.setTextureStageState(0, x::D3DTSS_ALPHAOP, x::D3DTOP_MODULATE);
            cache.setTextureStageState(0, x::D3DTSS_ALPHAARG1, x::D3DTA_TEXTURE);
            cache.setTextureStageState(0, x::D3DTSS_ALPHAARG2, x::D3DTA_TFACTOR);
            setTextureTransform(reflectionTransform());
            cache.setTextureStageState(1, x::D3DTSS_COLOROP, x::D3DTOP_BLENDCURRENTALPHA);
            cache.setTextureStageState(1, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
            cache.setTextureStageState(1, x::D3DTSS_COLORARG2, x::D3DTA_CURRENT);
            cache.setTextureStageState(1, x::D3DTSS_TEXCOORDINDEX, x::D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR);
            cache.setTextureStageState(1, x::D3DTSS_TEXTURETRANSFORMFLAGS, x::D3DTTFF_COUNT3);
            cache.setTextureStageState(1, x::D3DTSS_ALPHAOP, x::D3DTOP_MODULATE4X);
            cache.setTextureStageState(1, x::D3DTSS_ALPHAARG1, x::D3DTA_DIFFUSE);
            cache.setTextureStageState(1, x::D3DTSS_ALPHAARG2, x::D3DTA_DIFFUSE);
            cache.setTextureStageState(2, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
            cache.setTextureStageState(2, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
            return true;
        }
        cache.setTexture(0, d3dTextureOf(m_base));
        cache.setTexture(1, environment);
        cache.setTextureStageState(0, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE2X);
        cache.setTextureStageState(0, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
        cache.setTextureStageState(0, x::D3DTSS_COLORARG2, x::D3DTA_DIFFUSE);
        const Mat44 transform = reflectionTransform();
        const std::uint32_t factor = ftolU32(static_cast<X87>(m_reflectivity) * static_cast<X87>(255.0f))
                                     << 24;
        cache.setRenderState(x::D3DRS_TEXTUREFACTOR, factor);
        cache.setTextureStageState(1, x::D3DTSS_COLOROP, x::D3DTOP_BLENDFACTORALPHA);
        cache.setTextureStageState(1, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
        cache.setTextureStageState(1, x::D3DTSS_COLORARG2, x::D3DTA_CURRENT);
        setTextureTransform(transform);
        cache.setTextureStageState(1, x::D3DTSS_TEXCOORDINDEX, x::D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR);
        cache.setTextureStageState(1, x::D3DTSS_TEXTURETRANSFORMFLAGS, x::D3DTTFF_COUNT3);
        cache.setTextureStageState(0, x::D3DTSS_ALPHAOP, x::D3DTOP_MODULATE2X);
        cache.setTextureStageState(0, x::D3DTSS_ALPHAARG2, x::D3DTA_TEXTURE);
        cache.setTextureStageState(0, x::D3DTSS_ALPHAARG1, x::D3DTA_DIFFUSE);
        cache.setTextureStageState(1, x::D3DTSS_ALPHAOP, x::D3DTOP_SELECTARG1);
        cache.setTextureStageState(1, x::D3DTSS_ALPHAARG1, x::D3DTA_CURRENT);
        cache.setTextureStageState(2, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
        if (m_envMapType != 1) {
            cache.setRenderState(x::D3DRS_ALPHATESTENABLE, 0);
            return true;
        }
        cache.setRenderState(x::D3DRS_ALPHATESTENABLE, 1);
        cache.setRenderState(x::D3DRS_ALPHAFUNC, x::D3DCMP_LESSEQUAL);
        cache.setRenderState(x::D3DRS_ALPHAREF, kAlphaRefMasked);
        return true;
    }
    if (pass != 1 || m_envMapType != 1)
        return true;
    // The masked map's second pass: the base alone where its alpha is high.
    cache.setTexture(0, d3dTextureOf(m_base));
    cache.setTexture(1, nullptr);
    cache.setTextureStageState(0, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE2X);
    cache.setTextureStageState(0, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
    cache.setTextureStageState(0, x::D3DTSS_COLORARG2, x::D3DTA_DIFFUSE);
    cache.setTextureStageState(1, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
    cache.setRenderState(x::D3DRS_ALPHATESTENABLE, 1);
    cache.setRenderState(x::D3DRS_ALPHAFUNC, x::D3DCMP_GREATEREQUAL);
    cache.setRenderState(x::D3DRS_ALPHAREF, kAlphaRefMasked);
    return true;
}

} // namespace ma::engine
