#include "engine/render/MaterialRenderState.h"

#include "core/X87.h"

#include <bit>

namespace ma::engine {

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

// MA 0x000336e0 MaterialRenderState::Equals
bool equals(const MaterialRenderState& a, const MaterialRenderState& b) {
    if (a.mask == 0 && b.mask == 0)
        return true;
    return a.mask == b.mask && a.bits == b.bits &&
           std::bit_cast<std::uint32_t>(a.alpha) == std::bit_cast<std::uint32_t>(b.alpha) &&
           std::bit_cast<std::uint32_t>(a.scale) == std::bit_cast<std::uint32_t>(b.scale);
}

} // namespace ma::engine
