#include "engine/render/materials/BumpMaterial.h"

#include "core/Matrix.h"
#include "core/Scalar.h"
#include "core/X87.h"
#include "engine/render/D3DLightMgr.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/materials/D3DLight.h"
#include "engine/render/materials/E05Pending.h"
#include "engine/render/mgD3DRenderer.h"
#include "engine/render/mgTexture.h"
#include "fmt/IniFile.h"
#include "xgfx/Device.h"

#include <bit>
#include <string>

namespace ma::engine {

namespace {

namespace x = xgfx;

// The luminance weights at 0x00345d68 (red), 0x00345d6c (green) and
// 0x00345d70 (blue).
constexpr float kRedWeight = 0.299f;
constexpr float kGreenWeight = 0.587f;
constexpr float kBlueWeight = 0.114f;
// 0x002eb7c0 .. 0x002eb7cc: the ambient level's offset and scale, the most
// the light's level scales the vector by, and 1/128.
constexpr float kAmbientOffset = 128.0f;
constexpr float kAmbientScale = 0.75f;
constexpr float kMaxScale = 1.33f;
constexpr float kLevelToScale = 0.0078125f;
// -0.15f, the LOD bias of the second pass's base.
const float kLodBias = std::bit_cast<float>(0xbe19999au);

// The luminance of the bytes (blue, green, red) as the pass sums it:
// (blue * w + green * w) + red * w.
X87 luminance(X87 blue, X87 green, X87 red) {
    return (blue * kBlueWeight + green * kGreenWeight) + red * kRedWeight;
}

// The value clamped above at 255 (a NaN becomes 255), then ftol.
std::uint32_t channelOf(X87 v) {
    if (!(v < 255.0f))
        v = 255.0f;
    return ftolU32(v);
}

} // namespace

// MA 0x00043ba0 BumpMaterial::BumpMaterial
BumpMaterial::BumpMaterial(MaterialManager* owner) : mgMaterial(owner) {
    m_passCount = 2;
}

// MA 0x00043be0
BumpMaterial::~BumpMaterial() {
    if (m_base != nullptr)
        m_base->release();
    if (m_bump != nullptr)
        m_bump->release();
}

// MA 0x00043c50
bool BumpMaterial::copyFrom(const mgMaterialBase& other) {
    if (!mgMaterial::copyFrom(other))
        return false;
    const auto& from = static_cast<const BumpMaterial&>(other);
    m_base = from.m_base;
    if (m_base != nullptr) // OpenMA: the original references them unchecked
        m_base->addRef();
    m_bump = from.m_bump;
    if (m_bump != nullptr)
        m_bump->addRef();
    return true;
}

// MA 0x00043c90
bool BumpMaterial::texture(std::int32_t index, mgTexture** out) {
    if (textureCount() <= index) // slot 10
        return false;
    mgTexture* texture = index == 0 ? m_base : m_bump;
    *out = texture;
    if (texture != nullptr) // OpenMA: the original references it unchecked
        texture->addRef();
    return true;
}

// MA 0x00043ce0
bool BumpMaterial::setParams(const void* params) {
    const auto& p = *static_cast<const Params*>(params);
    if (m_base != nullptr)
        m_base->release();
    m_base = p.base;
    if (m_base != nullptr) // OpenMA: the original references it unchecked
        m_base->addRef();
    if (m_bump != nullptr)
        m_bump->release();
    m_bump = p.bump;
    if (m_bump != nullptr)
        m_bump->addRef();
    return false;
}

// MA 0x00043e50
bool BumpMaterial::endPass(std::int32_t stage, xgfx::Device* device) {
    (void)device;
    RenderStateCache& cache = RenderStateCache::instance();
    const auto s = static_cast<std::uint32_t>(stage);
    cache.setTextureStageState(s, x::D3DTSS_MIPMAPLODBIAS, 0);
    cache.setTexture(s + 1, nullptr);
    cache.setTextureStageState(s + 1, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
    cache.setTextureStageState(s, x::D3DTSS_MINFILTER, x::D3DTEXF_LINEAR);
    cache.setTextureStageState(s + 1, x::D3DTSS_MINFILTER, x::D3DTEXF_LINEAR);
    cache.setRenderState(x::D3DRS_FOGCOLOR, rendererFogColor());
    return true;
}

// MA 0x00043d80
bool BumpMaterial::parseParams(fmt::IniFile& ini) {
    std::string name;
    if (ini.scan("base", " \"%[^\"]", &name) == 0)
        return false;
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    mgTexture* base = nullptr;
    if (!renderer->findTexture(name.c_str(), &base)) // slot 16
        return false;
    if (m_base != nullptr)
        m_base->release();
    if (ini.scan("bump", " \"%[^\"]", &name) == 0)
        return false;
    mgTexture* bump = nullptr;
    if (!renderer->findTexture(name.c_str(), &bump))
        return false;
    if (m_bump != nullptr)
        m_bump->release();
    m_base = base;
    m_bump = bump;
    return true;
}

// MA 0x0003fd20
void BumpMaterial::postLoad() {
    if (m_base != nullptr && e05pending::textureAlphaBits(m_base) > 1 &&
        (m_state.blend() == 0 || m_state.blend() == 1))
        switchToAlphaBlending();
}

// The light vector as a colour (MA 0x00043ee0, its second pass).
std::uint32_t BumpMaterial::lightFactor(const Vec3& direction, const std::uint8_t* lightColor,
                                        const std::uint8_t* ambientColor) {
    const float lightLevel = static_cast<float>(luminance(lightColor[0], lightColor[1], lightColor[2]));
    // The ambient bytes go through floats first (exact).
    const float ambientLevel =
        static_cast<float>(luminance(static_cast<float>(ambientColor[0]), static_cast<float>(ambientColor[1]),
                                     static_cast<float>(ambientColor[2])));
    const X87 angle = math::atan2(direction.z, direction.x);
    const X87 cosine = math::cos(static_cast<float>(angle));
    X87 scale = static_cast<X87>(lightLevel) * kLevelToScale;
    if (static_cast<X87>(kMaxScale) < scale)
        scale = kMaxScale;
    float vx = static_cast<float>(scale * cosine);
    const float vy = static_cast<float>(static_cast<X87>(direction.y) * scale);
    vx = static_cast<float>(math::abs(vx));
    const X87 ambient = static_cast<X87>(ambientLevel) * kAmbientScale + kAmbientOffset;
    const X87 range = static_cast<X87>(255.0f) - ambient;
    const std::uint32_t red = channelOf(static_cast<X87>(vx) * range + ambient);
    const std::uint32_t green = channelOf(ambient - range * static_cast<X87>(vy));
    const std::uint32_t blue = channelOf(ambient);
    return blue | (red | 0xffffff00u) << 16 | green << 8;
}

// MA 0x00043ee0 BumpMaterial::SetupPass
bool BumpMaterial::setupClassPass(std::int32_t pass, std::int32_t stage, xgfx::Device* device) {
    (void)stage;
    (void)device;
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    RenderStateCache& cache = RenderStateCache::instance();
    if (pass == 0) {
        if (cache.setTexture(0, d3dTextureOf(m_base)) < 0)
            return false;
        cache.setTextureStageState(0, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE);
        cache.setTextureStageState(0, x::D3DTSS_COLORARG1, x::D3DTA_DIFFUSE);
        cache.setTextureStageState(0, x::D3DTSS_COLORARG2, x::D3DTA_TEXTURE);
        cache.setTextureStageState(1, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
        cache.setTextureStageState(0, x::D3DTSS_ALPHAOP, x::D3DTOP_MODULATE2X);
        cache.setTextureStageState(0, x::D3DTSS_ALPHAARG1, x::D3DTA_DIFFUSE);
        cache.setTextureStageState(0, x::D3DTSS_ALPHAARG2, x::D3DTA_TEXTURE);
        // The fog colour halved (the second pass adds to the first).
        std::uint8_t fog[4] = {};
        float start = 0.0f;
        float end = 0.0f;
        renderer->getFog(fog, &start, &end); // slot 51
        fog[2] = static_cast<std::uint8_t>(fog[2] >> 1);
        fog[1] = static_cast<std::uint8_t>(fog[1] >> 1);
        fog[0] = static_cast<std::uint8_t>(fog[0] >> 1);
        cache.setRenderState(x::D3DRS_FOGCOLOR, static_cast<std::uint32_t>(fog[0]) | fog[1] << 8 |
                                                    fog[2] << 16 | static_cast<std::uint32_t>(fog[3]) << 24);
        return true;
    }
    if (pass != 1)
        return false;
    cache.setRenderState(x::D3DRS_SPECULARENABLE, 0);
    cache.setTextureStageState(0, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    cache.setTextureStageState(1, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    if (cache.setTexture(0, d3dTextureOf(m_bump)) < 0)
        return false;
    if (cache.setTexture(1, d3dTextureOf(m_base)) < 0)
        return false;
    cache.setTextureStageState(0, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    cache.setTextureStageState(1, x::D3DTSS_MIPFILTER, x::D3DTEXF_LINEAR);
    cache.setTextureStageState(0, x::D3DTSS_MIPMAPLODBIAS, std::bit_cast<std::uint32_t>(kLodBias));
    cache.setTextureStageState(0, x::D3DTSS_MINFILTER, x::D3DTEXF_ANISOTROPIC);
    cache.setTextureStageState(1, x::D3DTSS_MINFILTER, x::D3DTEXF_ANISOTROPIC);
    cache.setTextureStageState(0, x::D3DTSS_MAXANISOTROPY, 2);
    cache.setTextureStageState(1, x::D3DTSS_MAXANISOTROPY, 2);
    cache.setTextureStageState(0, x::D3DTSS_TEXCOORDINDEX, 0);
    cache.setTextureStageState(1, x::D3DTSS_TEXCOORDINDEX, 0);

    // The scene's light (MA 0x0002fbb0, the renderer's +0x20; MA
    // 0x00035a00 and 0x00035a40): its direction and colour, the ambient
    // colour.
    D3DLightMgr* lights = renderer->lightManager();
    D3DLight* directional = lights != nullptr ? lights->findEnabledDirectional() : nullptr;
    D3DLight* ambient = lights != nullptr ? lights->findEnabledAmbient() : nullptr;
    Vec3 direction;
    std::uint8_t lightColor[4] = {};
    if (directional != nullptr) {
        static_cast<mgD3DDirectionalLight*>(directional)->getDirection(&direction); // slot 11
        directional->getColor(lightColor);                                          // slot 5
    }
    std::uint8_t ambientColor[4] = {};
    if (ambient != nullptr)
        ambient->getColor(ambientColor); // slot 5
    // The direction into the object's space: the world matrix transposed.
    Mat44 world;
    if (x::Device* d3d = d3dDevice())
        d3d->GetTransform(x::D3DTS_WORLD, world);
    world.transpose();                      // MA 0x001f6520
    world.transformPointInPlace(direction); // MA 0x001f6670
    direction.normalize();                  // MA 0x00037c50
    cache.setRenderState(x::D3DRS_TEXTUREFACTOR, lightFactor(direction, lightColor, ambientColor));

    cache.setTextureStageState(0, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
    cache.setTextureStageState(0, x::D3DTSS_COLOROP, x::D3DTOP_DOTPRODUCT3);
    cache.setTextureStageState(0, x::D3DTSS_COLORARG2, x::D3DTA_TFACTOR);
    cache.setTextureStageState(1, x::D3DTSS_COLORARG1, x::D3DTA_TEXTURE);
    cache.setTextureStageState(1, x::D3DTSS_COLOROP, x::D3DTOP_MODULATE);
    cache.setTextureStageState(1, x::D3DTSS_COLORARG2, x::D3DTA_CURRENT);
    cache.setTextureStageState(1, x::D3DTSS_ALPHAOP, x::D3DTOP_MODULATE2X);
    cache.setTextureStageState(1, x::D3DTSS_ALPHAARG1, x::D3DTA_DIFFUSE);
    cache.setTextureStageState(1, x::D3DTSS_ALPHAARG2, x::D3DTA_TEXTURE);
    cache.setRenderState(x::D3DRS_ALPHABLENDENABLE, 1);
    cache.setRenderState(x::D3DRS_SRCBLEND, x::D3DBLEND_ONE);
    cache.setRenderState(x::D3DRS_DESTBLEND, x::D3DBLEND_ONE);
    cache.setTextureStageState(2, x::D3DTSS_COLOROP, x::D3DTOP_DISABLE);
    cache.setTextureStageState(2, x::D3DTSS_ALPHAOP, x::D3DTOP_DISABLE);
    return true;
}

} // namespace ma::engine
