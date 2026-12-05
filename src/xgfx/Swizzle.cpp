#include "xgfx/Swizzle.h"

#include <cstring>

namespace ma::xgfx {

namespace {

// Deposits the low bits of `v` into the set bits of `mask`.
std::uint32_t deposit(std::uint32_t v, std::uint32_t mask) {
    std::uint32_t r = 0;
    for (std::uint32_t bit = 1; mask; bit <<= 1) {
        const std::uint32_t low = mask & (~mask + 1);
        if (v & bit)
            r |= low;
        mask &= mask - 1;
    }
    return r;
}

} // namespace

Swizzler::Swizzler(std::uint32_t width, std::uint32_t height) {
    std::uint32_t bit = 1;
    for (std::uint32_t w = width, h = height; w > 1 || h > 1;) {
        if (w > 1) {
            m_xMask |= bit;
            bit <<= 1;
            w >>= 1;
        }
        if (h > 1) {
            m_yMask |= bit;
            bit <<= 1;
            h >>= 1;
        }
    }
}

std::uint32_t Swizzler::offset(std::uint32_t x, std::uint32_t y) const {
    return deposit(x, m_xMask) | deposit(y, m_yMask);
}

void unswizzle(const void* swizzled, std::uint32_t width, std::uint32_t height, std::uint32_t bpp,
               void* linear) {
    const Swizzler s(width, height);
    const auto* src = static_cast<const std::byte*>(swizzled);
    auto* dst = static_cast<std::byte*>(linear);
    for (std::uint32_t y = 0; y < height; ++y)
        for (std::uint32_t x = 0; x < width; ++x)
            std::memcpy(dst + (std::size_t{y} * width + x) * bpp, src + std::size_t{s.offset(x, y)} * bpp,
                        bpp);
}

void swizzle(const void* linear, std::uint32_t width, std::uint32_t height, std::uint32_t bpp,
             void* swizzled) {
    const Swizzler s(width, height);
    const auto* src = static_cast<const std::byte*>(linear);
    auto* dst = static_cast<std::byte*>(swizzled);
    for (std::uint32_t y = 0; y < height; ++y)
        for (std::uint32_t x = 0; x < width; ++x)
            std::memcpy(dst + std::size_t{s.offset(x, y)} * bpp, src + (std::size_t{y} * width + x) * bpp,
                        bpp);
}

} // namespace ma::xgfx
