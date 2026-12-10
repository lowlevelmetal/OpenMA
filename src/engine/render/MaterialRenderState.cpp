#include "engine/render/MaterialRenderState.h"

#include "core/X87.h"
#include "engine/render/RenderStateCache.h"
#include "engine/render/mgD3DDevice.h"
#include "engine/render/mgD3DRenderer.h"
#include "xgfx/XboxD3D.h"

#include <bit>
#include <cstring>

namespace ma::engine {

namespace {

// The ALPHAREF values Apply reads from 0x002e9cbc (normal blending) and
// 0x002e9cb8 (the blended modes).
constexpr std::uint32_t kAlphaRefOpaque = 0xe0;
constexpr std::uint32_t kAlphaRefBlended = 0;

// mgD3DDevice::GetRenderMode (MA 0x00037250) on the renderer's device
// wrapper. OpenMA: before the renderer's Init there is no wrapper; its
// constructor's modes (colour and z write on) are reported.
bool renderMode(const mgD3DRenderer* renderer, std::int32_t mode) {
    const mgD3DDevice* device = renderer->deviceWrapper();
    if (device == nullptr)
        return mode == mgD3DDevice::kColor || mode == mgD3DDevice::kZWrite;
    return device->renderMode(mode);
}

// The fog colour bytes read as the dword the original passes on.
std::uint32_t colorWord(const std::uint8_t* bytes) {
    std::uint32_t word = 0;
    std::memcpy(&word, bytes, sizeof(word));
    return word;
}

} // namespace

// MA 0x0003d530 MaterialRenderState::MaterialRenderState
void MaterialRenderState::construct() {
    mask = 0;
    bits = 0;
    alpha = 0.5f;
    scale = 1.0f;
}

// MA 0x0003d550
bool MaterialRenderState::setDefaults() {
    mask |= 0x117;
    alpha = 0.5f;
    scale = 1.0f;
    bits = 0x427;
    return true;
}

// MA 0x000341a0 MaterialRenderState::SetBlend
bool MaterialRenderState::setBlend(std::int32_t mode) {
    const std::uint32_t field = static_cast<std::uint32_t>(mode) << 2;
    bits ^= (field ^ bits) & kBlendMask;
    mask |= kBlendSet;
    if (mode == 3 || mode == 4 || mode == 2)
        bits &= ~kZWrite;
    else
        bits |= kZWrite;
    mask |= kBlendSet | kZWriteSet;
    return true;
}

// MA 0x0003c330 RenderState::SetAlpha
bool MaterialRenderState::setAlpha(float a) {
    if (static_cast<X87>(a) < 0.0)
        return false;
    if (static_cast<X87>(a) > 1.0)
        return false;
    alpha = a;
    mask |= kAlphaSet;
    return true;
}

// MA 0x0003d500
bool MaterialRenderState::setScale(float s) {
    if (static_cast<X87>(s) < 0.0)
        return false;
    scale = s;
    mask |= kScaleSet;
    return true;
}

// MA 0x0003d570 MaterialRenderState::Merge
bool MaterialRenderState::merge(const MaterialRenderState& other) {
    if (other.mask == 0)
        return true;
    if (mask == 0) {
        *this = other;
        return true;
    }
    // Each test reads both masks again: setBlend claims the z write too.
    const auto take = [&](std::uint32_t flag, std::uint32_t field) {
        if ((other.mask & flag) != 0 && (mask & flag) == 0) {
            bits ^= (other.bits ^ bits) & field;
            mask |= flag;
        }
    };
    take(kShadingSet, kShadingMask);
    if ((other.mask & kBlendSet) != 0 && (mask & kBlendSet) == 0)
        setBlend(static_cast<std::int32_t>(other.blend()));
    take(kBits5Set, 0x60);
    take(kBit7Set, 0x80);
    take(kFilterSet, kPointFilter);
    take(kTwoSidedSet, kTwoSided);
    take(kZWriteSet, kZWrite);
    if ((other.mask & kAlphaSet) != 0) {
        X87 a = other.alpha;
        if ((mask & kAlphaSet) != 0)
            a = a * static_cast<X87>(alpha);
        setAlpha(static_cast<float>(a));
    }
    if ((other.mask & kScaleSet) != 0) {
        X87 s = other.scale;
        if ((mask & kScaleSet) != 0)
            s = static_cast<X87>(scale) * s;
        setScale(static_cast<float>(s));
    }
    take(kBits11Set, 0x1800);
    return true;
}

// MA 0x0003d160 MaterialRenderState::Apply
bool MaterialRenderState::apply() const {
    namespace x = xgfx;
    mgD3DRenderer* renderer = mgD3DRenderer::instance();
    RenderStateCache& cache = RenderStateCache::instance();
    if ((bits & kTwoSided) == 0)
        renderer->setCullMode(renderer->cullMode()); // slots 53, 52
    else
        cache.setRenderState(x::D3DRS_CULLMODE, 0);
    if (!renderMode(renderer, mgD3DDevice::kColor))
        return true;

    std::uint8_t fogColor[4] = {};
    float fogStart = 0.0f;
    float fogEnd = 0.0f;
    std::uint32_t alphaRef = kAlphaRefBlended;
    switch (blend()) {
    case 1: // normal
        cache.setRenderState(x::D3DRS_SRCBLEND, x::D3DBLEND_ONE);
        cache.setRenderState(x::D3DRS_DESTBLEND, x::D3DBLEND_ZERO);
        cache.setRenderState(x::D3DRS_BLENDOP, x::D3DBLENDOP_ADD);
        cache.setRenderState(x::D3DRS_ALPHABLENDENABLE, 0);
        if (renderer->isFogEnabled()) {
            renderer->getFog(fogColor, &fogStart, &fogEnd);
            cache.setRenderState(x::D3DRS_FOGCOLOR, colorWord(fogColor));
            cache.setRenderState(x::D3DRS_FOGEND, std::bit_cast<std::uint32_t>(fogEnd));
        }
        alphaRef = kAlphaRefOpaque;
        break;
    case 2: // alpha
        cache.setRenderState(x::D3DRS_SRCBLEND, x::D3DBLEND_SRCALPHA);
        cache.setRenderState(x::D3DRS_DESTBLEND, x::D3DBLEND_INVSRCALPHA);
        cache.setRenderState(x::D3DRS_BLENDOP, x::D3DBLENDOP_ADD);
        cache.setRenderState(x::D3DRS_ALPHABLENDENABLE, 1);
        if (renderer->isFogEnabled()) {
            renderer->getFog(fogColor, &fogStart, &fogEnd);
            cache.setRenderState(x::D3DRS_FOGCOLOR, colorWord(fogColor));
            cache.setRenderState(x::D3DRS_FOGEND, std::bit_cast<std::uint32_t>(fogEnd));
        }
        break;
    case 3: // additive: black fog, twice as far
        cache.setRenderState(x::D3DRS_SRCBLEND, x::D3DBLEND_SRCALPHA);
        cache.setRenderState(x::D3DRS_DESTBLEND, x::D3DBLEND_ONE);
        cache.setRenderState(x::D3DRS_BLENDOP, x::D3DBLENDOP_ADD);
        cache.setRenderState(x::D3DRS_ALPHABLENDENABLE, 1);
        if (renderer->isFogEnabled()) {
            renderer->getFog(fogColor, &fogStart, &fogEnd);
            fogEnd = static_cast<float>(static_cast<X87>(fogEnd) + static_cast<X87>(fogEnd));
            cache.setRenderState(x::D3DRS_FOGCOLOR, 0);
            cache.setRenderState(x::D3DRS_FOGEND, std::bit_cast<std::uint32_t>(fogEnd));
        }
        break;
    case 4: // subtractive: black fog
        cache.setRenderState(x::D3DRS_SRCBLEND, x::D3DBLEND_SRCALPHA);
        cache.setRenderState(x::D3DRS_DESTBLEND, x::D3DBLEND_ONE);
        cache.setRenderState(x::D3DRS_BLENDOP, x::D3DBLENDOP_REVSUBTRACT);
        cache.setRenderState(x::D3DRS_ALPHABLENDENABLE, 1);
        if (renderer->isFogEnabled())
            cache.setRenderState(x::D3DRS_FOGCOLOR, 0);
        break;
    default:
        return false;
    }
    cache.setRenderState(x::D3DRS_ALPHAREF, alphaRef);
    if (renderMode(renderer, mgD3DDevice::kZWrite))
        cache.setRenderState(x::D3DRS_ZWRITEENABLE, (bits >> 10) & 1);
    switch (shading()) {
    case 1:
        cache.setRenderState(x::D3DRS_LIGHTING, 0);
        break;
    case 2:
        cache.setRenderState(x::D3DRS_SHADEMODE, x::D3DSHADE_FLAT);
        cache.setRenderState(x::D3DRS_LIGHTING, 1);
        break;
    case 3:
        cache.setRenderState(x::D3DRS_SHADEMODE, x::D3DSHADE_GOURAUD);
        cache.setRenderState(x::D3DRS_LIGHTING, 1);
        break;
    default:
        break;
    }
    const std::uint32_t filter = (bits & kPointFilter) == 0 ? x::D3DTEXF_LINEAR : x::D3DTEXF_POINT;
    cache.setTextureStageState(0, x::D3DTSS_MAGFILTER, filter);
    cache.setTextureStageState(0, x::D3DTSS_MINFILTER, filter);
    cache.setTextureStageState(1, x::D3DTSS_MAGFILTER, filter);
    cache.setTextureStageState(1, x::D3DTSS_MINFILTER, filter);
    cache.setTextureStageState(2, x::D3DTSS_MAGFILTER, filter);
    cache.setTextureStageState(2, x::D3DTSS_MINFILTER, filter);
    cache.setRenderState(x::D3DRS_FILLMODE, x::D3DFILL_SOLID);
    return true;
}

// MA 0x000336e0 MaterialRenderState::Equals
bool equals(const MaterialRenderState& a, const MaterialRenderState& b) {
    if (a.mask == 0 && b.mask == 0)
        return true;
    return a.mask == b.mask && a.bits == b.bits &&
           std::bit_cast<std::uint32_t>(a.alpha) == std::bit_cast<std::uint32_t>(b.alpha) &&
           std::bit_cast<std::uint32_t>(a.scale) == std::bit_cast<std::uint32_t>(b.scale);
}

} // namespace ma::engine
