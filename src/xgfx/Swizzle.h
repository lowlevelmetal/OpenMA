#pragma once

// The NV2A's swizzled texture layout: texels of a power-of-two level in
// Morton (Z) order, the bits of x and y interleaved from the lowest bit with
// x first while both dimensions have bits left, then the remaining bits of
// the larger dimension. MA 0x002016f0 (the mask helper of mgCore's
// Swizzle16Bit/Swizzle32Bit, 0x00201950/0x00201a70) builds the same masks:
// x on the even bits of the shared range.

#include <cstddef>
#include <cstdint>

namespace ma::xgfx {

class Swizzler {
public:
    Swizzler(std::uint32_t width, std::uint32_t height);
    // The texel index of (x, y) in swizzled order.
    std::uint32_t offset(std::uint32_t x, std::uint32_t y) const;

private:
    std::uint32_t m_xMask = 0;
    std::uint32_t m_yMask = 0;
};

// Converts a level between swizzled and linear (tightly packed rows) order.
// Sizes must be powers of two; `bytesPerTexel` 1, 2 or 4.
void unswizzle(const void* swizzled, std::uint32_t width, std::uint32_t height, std::uint32_t bytesPerTexel,
               void* linear);
void swizzle(const void* linear, std::uint32_t width, std::uint32_t height, std::uint32_t bytesPerTexel,
             void* swizzled);

} // namespace ma::xgfx
