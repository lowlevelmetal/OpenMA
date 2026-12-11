#include "engine/render/materials/DetailBlendedMaterial.h"

#include "core/Log.h"
#include "core/X87.h"
#include "engine/render/EmbeddedPrograms.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/mgD3DDevice.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "fmt/IniFile.h"
#include "xgfx/Device.h"
#include "xgfx/EmbeddedShaders.h"

#include <map>
#include <optional>
#include <string>

namespace ma::engine {

namespace {

namespace x = xgfx;

// The four register-combiner programs (render map 7).
constexpr std::uint32_t kShaderOption = 0x00346048;
constexpr std::uint32_t kShaderOptionFourth = 0x00345f58;
constexpr std::uint32_t kShaderFourth = 0x00345d78;
constexpr std::uint32_t kShaderDefault = 0x00345e68;

// OpenMA: the D3DPIXELSHADERDEF the original points at, read once from the
// user's executable; null without one.
const x::D3DPIXELSHADERDEF* embeddedPixelShader(std::uint32_t address) {
    static const x::XbeImage* source = nullptr;
    static std::map<std::uint32_t, std::optional<x::D3DPIXELSHADERDEF>> cache;
    const x::XbeImage* xbe = gameExecutable();
    if (xbe != source) {
        cache.clear();
        source = xbe;
    }
    if (xbe == nullptr) {
        // OpenMA: said once; the material then draws with no pixel shader.
        static bool warned = false;
        if (!warned) {
            warned = true;
            log::warn("render: no game executable to read the DETAIL_BLENDED pixel shader at {:#010x} from",
                      address);
        }
        return nullptr;
    }
    auto it = cache.find(address);
    if (it == cache.end()) {
        std::string error;
        it = cache.emplace(address, x::loadEmbeddedPixelShader(*xbe, address, &error)).first;
        if (!it->second)
            log::warn("render: no pixel shader at {:#010x}: {}", address, error);
    }
    return it->second ? &*it->second : nullptr;
}

// MA 0x000370a0 on the renderer's device wrapper. OpenMA: before the
// renderer's Init, the wrapper's constructor's answer (supported).
bool pixelShadersSupported() {
    const mgD3DDevice* wrapper = mgD3DRenderer::instance()->deviceWrapper();
    return wrapper == nullptr || wrapper->supportsPixelShaders();
}

void createShader(std::uint32_t address, std::uint32_t* handle) {
    x::Device* d3d = d3dDevice();
    const x::D3DPIXELSHADERDEF* definition = embeddedPixelShader(address);
    if (d3d != nullptr && definition != nullptr)
        d3d->CreatePixelShader(definition, handle);
}

void deleteShader(std::uint32_t handle) {
    if (x::Device* d3d = d3dDevice())
        d3d->DeletePixelShader(handle);
}

// The texture references of a parameter block: a new one replaces the old.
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

// MA 0x000444b0 (the double 255.0 at 0x002eb7d0)
std::uint32_t detailLevelFactor(float level) {
    const std::uint32_t v = ftolU32(static_cast<X87>(level) * 255.0);
    const std::uint32_t b = v & 0xff;
    return ((v << 8 | b) << 8 | b) << 8 | b;
}

// MA 0x000448a0 DetailBlendedMaterial::DetailBlendedMaterial
DetailBlendedMaterial::DetailBlendedMaterial(MaterialManager* owner) : mgMaterial(owner) {
    m_passCount = 1;
    if (!pixelShadersSupported()) {
        m_passCount = 4;
        return;
    }
    if (pixelShadersSupported()) {
        if (m_pixelShader != 0)
            deleteShader(m_pixelShader);
        createShader(m_option ? kShaderOption : kShaderDefault, &m_pixelShader);
    }
    m_passCount = 1;
    m_hasPixelShader = true;
}

// MA 0x000444f0 DetailBlendedMaterial::~DetailBlendedMaterial
DetailBlendedMaterial::~DetailBlendedMaterial() {
    if (m_base != nullptr)
        m_base->release();
    if (m_detail1 != nullptr)
        m_detail1->release();
    if (m_detail2 != nullptr)
        m_detail2->release();
    if (m_hasPixelShader)
        deleteShader(m_pixelShader);
}

// MA 0x00044820 DetailBlendedMaterial::CreatePixelShader
void DetailBlendedMaterial::createPixelShader(bool fourth) {
    if (!pixelShadersSupported())
        return;
    if (m_pixelShader != 0)
        deleteShader(m_pixelShader);
    if (m_option)
        createShader(fourth ? kShaderOptionFourth : kShaderOption, &m_pixelShader);
    else
        createShader(fourth ? kShaderFourth : kShaderDefault, &m_pixelShader);
}

void DetailBlendedMaterial::updateLevelFactor() {
    m_levelFactor = detailLevelFactor(m_level);
}

// MA 0x00044420
bool DetailBlendedMaterial::copyFrom(const mgMaterialBase& other) {
    mgMaterial::copyFrom(other);
    return false;
}

// MA 0x00044430
bool DetailBlendedMaterial::texture(std::int32_t index, mgTexture** out) {
    if (textureCount() <= index) // slot 10
        return false;
    mgTexture* texture = nullptr;
    if (index == 0)
        texture = m_base;
    else if (index == 1)
        texture = m_detail1;
    else if (index == 2)
        texture = m_detail2;
    else
        texture = *out; // the original references what `out` held
    *out = texture;
    if (texture != nullptr) // OpenMA: the original references it unchecked
        texture->addRef();
    return true;
}

// MA 0x000449c0
bool DetailBlendedMaterial::setParams(const void* params) {
    const auto& p = *static_cast<const Params*>(params);
    replace(m_base, p.base);
    replace(m_detail1, p.detail1);
    replace(m_detail2, p.detail2);
    m_option = p.option;
    m_level = p.level;
    createPixelShader(m_fourth);
    updateLevelFactor();
    return true;
}

// MA 0x000446f0
bool DetailBlendedMaterial::endPass(std::int32_t stage, xgfx::Device* device) {
    (void)stage;
    (void)device;
    RenderStateCache& cache = RenderStateCache::instance();
    cache.setTexture(1, nullptr);
    cache.setTexture(2, nullptr);
    cache.setTexture(3, nullptr);
    for (std::uint32_t s = 1; s <= 3; ++s) {
        cache.setTextureStageState(s, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
        cache.setTextureStageState(s, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    }
    if (!m_hasPixelShader) {
        cache.setTextureStageState(4, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
        cache.setTextureStageState(4, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    }
    cache.setTextureStageState(2, x::D3DTSS_TEXCOORDINDEX, 2);
    cache.setTextureStageState(3, x::D3DTSS_TEXCOORDINDEX, 3);
    cache.setTextureStageState(0, x::D3DTSS_RESULTARG, x::D3DTA_CURRENT);
    cache.setRenderState(x::D3DRS_ALPHATESTENABLE, 1);
    if (m_hasPixelShader) {
        if (x::Device* d3d = d3dDevice())
            d3d->SetPixelShader(0);
    }
    if (m_passCount != 1)
        cache.setRenderState(x::D3DRS_FOGCOLOR, rendererFogColor());
    return true;
}

// MA 0x000445a0 DetailBlendedMaterial::ParseParams
bool DetailBlendedMaterial::parseParams(fmt::IniFile& ini) {
    std::string name;
    if (ini.scan("base", " \"%[^\"]", &name) == 0)
        return false;
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    mgTexture* base = nullptr;
    if (!renderer->findTexture(name.c_str(), &base)) // slot 16
        return false;
    if (m_base != nullptr)
        m_base->release();
    if (ini.scan("detail_1", " \"%[^\"]", &name) != 0) {
        mgTexture* detail1 = nullptr;
        if (!renderer->findTexture(name.c_str(), &detail1))
            return false;
        if (m_detail1 != nullptr)
            m_detail1->release();
        if (ini.scan("detail_2", " \"%[^\"]", &name) != 0) {
            mgTexture* detail2 = nullptr;
            if (!renderer->findTexture(name.c_str(), &detail2))
                return false;
            if (m_detail2 != nullptr)
                m_detail2->release();
            float level = 0.0f;
            if (ini.scan("detail_blend_level", " %f", &level) != 0)
                m_level = level;
            m_detail2 = detail2;
            m_base = base;
            m_detail1 = detail1;
            updateLevelFactor(); // MA 0x000444b0
            return true;
        }
    }
    return false;
}

// MA 0x000444a0
void DetailBlendedMaterial::postLoad() {
    m_state.bits |= MaterialRenderState::kZWrite;
    m_state.mask |= MaterialRenderState::kZWriteSet;
}

// MA 0x00044cd0, MA 0x00044aa0
bool DetailBlendedMaterial::setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) {
    (void)pass;
    (void)stage;
    (void)device;
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    RenderStateCache& cache = RenderStateCache::instance();
    mgMaterialBase* overlay = renderer->overlayMaterial(); // slot 46, a new reference
    if (overlay == nullptr) {
        if (m_fourth) {
            m_fourth = false;
            createPixelShader(false);
        }
    } else {
        if (!m_fourth) {
            m_fourth = true;
            createPixelShader(true);
        }
        overlay->release(); // slot 14
    }
    if (cache.setTexture(0, d3dTextureOf(m_base)) < 0 || cache.setTexture(1, d3dTextureOf(m_detail1)) < 0 ||
        cache.setTexture(2, d3dTextureOf(m_detail2)) < 0)
        return false;
    if (m_fourth) {
        mgTexture* target = nullptr;
        overlay->texture(2, &target); // slot 11: the overlay's render target
        if (target != nullptr)
            target->release();
        if (cache.setTexture(3, d3dTextureOf(target)) < 0)
            return false;
    }
    cache.setRenderState(x::D3DRS_ALPHATESTENABLE, 0);
    for (std::uint32_t s = 0; s < 4; ++s)
        cache.setTextureStageState(s, x::D3DTSS_MAGFILTER, x::D3DTEXF_LINEAR);
    for (std::uint32_t s = 0; s < 4; ++s)
        cache.setTextureStageState(s, x::D3DTSS_MINFILTER, x::D3DTEXF_LINEAR);
    for (std::uint32_t s = 0; s < 4; ++s)
        cache.setTextureStageState(s, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    cache.setTextureStageState(0, x::D3DTSS_TEXCOORDINDEX, 0);
    cache.setTextureStageState(1, x::D3DTSS_TEXCOORDINDEX, 1);
    cache.setTextureStageState(2, x::D3DTSS_TEXCOORDINDEX, 1);
    cache.setTextureStageState(3, x::D3DTSS_TEXCOORDINDEX, 0);
    const float constant[4] = {m_level, m_level, m_level, m_level};
    if (x::Device* d3d = d3dDevice()) {
        if (d3d->GetPixelShader() != m_pixelShader)
            d3d->SetPixelShader(m_pixelShader);
        d3d->SetPixelShaderConstant(0, constant, 1);
    }
    return true;
}

} // namespace ma::engine
