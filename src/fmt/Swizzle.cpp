#include "fmt/Swizzle.h"

#include <algorithm>
#include <cstring>
#include <vector>

namespace ma::fmt {

bool isPowerOfTwo(std::uint32_t v) {
    return v != 0 && (v & (v - 1)) == 0;
}

// MA 0x201770 Swizzler::Swizzler (MA 0x1fc600 is mgBitmap's copy of it):
// each round hands the next output bit to every dimension that still has
// bits, in the order U, V, W, until a round hands out none.
Swizzler::Swizzler(std::uint32_t width, std::uint32_t height, std::uint32_t depth) {
    std::uint64_t bit = 1;
    std::uint64_t level = 1;
    bool took = true;
    while (took && bit <= 0x80000000u) {
        took = false;
        if (level < width) {
            m_maskU |= static_cast<std::uint32_t>(bit);
            bit <<= 1;
            took = true;
        }
        if (level < height) {
            m_maskV |= static_cast<std::uint32_t>(bit);
            bit <<= 1;
            took = true;
        }
        if (level < depth) {
            m_maskW |= static_cast<std::uint32_t>(bit);
            bit <<= 1;
            took = true;
        }
        level <<= 1;
    }
}

// MA 0x2017f0 Swizzler::SwizzleU (0x201820 SwizzleV): deposits the value's
// low bits into the mask's set bits, lowest first.
std::uint32_t Swizzler::spread(std::uint32_t value, std::uint32_t mask) {
    std::uint32_t result = 0;
    std::uint64_t v = value;
    for (std::uint64_t bit = 1; bit <= mask; bit <<= 1) {
        if (bit & mask)
            result |= static_cast<std::uint32_t>(bit & v);
        else
            v <<= 1;
    }
    return result;
}

namespace {

bool checkSizes(std::size_t swizzledSize, std::size_t linearSize, std::uint32_t width, std::uint32_t height,
                std::uint32_t depth, std::uint32_t bytesPerTexel, std::uint32_t& pitch) {
    if (!isPowerOfTwo(width) || !isPowerOfTwo(height) || !isPowerOfTwo(depth) || bytesPerTexel == 0)
        return false;
    const std::uint64_t row = std::uint64_t{width} * bytesPerTexel;
    if (pitch == 0)
        pitch = static_cast<std::uint32_t>(row);
    if (pitch < row)
        return false;
    const std::uint64_t rows = std::uint64_t{height} * depth;
    if (swizzledSize < row * rows)
        return false;
    return linearSize >= (rows - 1) * pitch + row;
}

template <bool ToLinear>
void copyTexels(const std::byte* src, std::byte* dst, std::uint32_t width, std::uint32_t height,
                std::uint32_t depth, std::uint32_t bytesPerTexel, std::uint32_t pitch) {
    const Swizzler swz(width, height, depth);
    std::vector<std::uint32_t> u(width);
    for (std::uint32_t x = 0; x < width; ++x)
        u[x] = swz.swizzleU(x);
    for (std::uint32_t z = 0; z < depth; ++z) {
        const std::uint32_t w = swz.swizzleW(z);
        for (std::uint32_t y = 0; y < height; ++y) {
            const std::uint32_t vw = swz.swizzleV(y) | w;
            const std::size_t line = (std::size_t{z} * height + y) * pitch;
            for (std::uint32_t x = 0; x < width; ++x) {
                const std::size_t s = std::size_t{u[x] | vw} * bytesPerTexel;
                const std::size_t l = line + std::size_t{x} * bytesPerTexel;
                if constexpr (ToLinear)
                    std::memcpy(dst + l, src + s, bytesPerTexel);
                else
                    std::memcpy(dst + s, src + l, bytesPerTexel);
            }
        }
    }
}

} // namespace

bool unswizzle(std::span<const std::byte> swizzled, std::span<std::byte> linear, std::uint32_t width,
               std::uint32_t height, std::uint32_t depth, std::uint32_t bytesPerTexel, std::uint32_t pitch) {
    if (!checkSizes(swizzled.size(), linear.size(), width, height, depth, bytesPerTexel, pitch))
        return false;
    copyTexels<true>(swizzled.data(), linear.data(), width, height, depth, bytesPerTexel, pitch);
    return true;
}

bool swizzle(std::span<const std::byte> linear, std::span<std::byte> swizzled, std::uint32_t width,
             std::uint32_t height, std::uint32_t depth, std::uint32_t bytesPerTexel, std::uint32_t pitch) {
    if (!checkSizes(swizzled.size(), linear.size(), width, height, depth, bytesPerTexel, pitch))
        return false;
    copyTexels<false>(linear.data(), swizzled.data(), width, height, depth, bytesPerTexel, pitch);
    return true;
}

std::size_t swizzledChainSize(std::uint32_t width, std::uint32_t height, std::uint32_t levels,
                              std::uint32_t bytesPerTexel) {
    std::size_t total = 0;
    for (std::uint32_t i = 0; i < levels && i < 32; ++i) {
        const std::size_t w = std::max<std::uint32_t>(1, width >> i);
        const std::size_t h = std::max<std::uint32_t>(1, height >> i);
        total += w * h * bytesPerTexel;
    }
    return total;
}

std::size_t cubeFaceOffset(std::uint32_t edge, std::uint32_t levels, std::uint32_t bytesPerTexel,
                           std::uint32_t face) {
    const std::size_t faceSize =
        (swizzledChainSize(edge, edge, levels, bytesPerTexel) + 127) & ~std::size_t{127};
    return faceSize * face;
}

bool unswizzleCube(std::span<const std::byte> swizzled, std::span<std::byte> linear, std::uint32_t edge,
                   std::uint32_t levels, std::uint32_t bytesPerTexel) {
    const std::size_t faceLinear = std::size_t{edge} * edge * bytesPerTexel;
    if (linear.size() < faceLinear * 6)
        return false;
    for (std::uint32_t face = 0; face < 6; ++face) {
        const std::size_t at = cubeFaceOffset(edge, levels, bytesPerTexel, face);
        if (at > swizzled.size())
            return false;
        if (!unswizzle(swizzled.subspan(at), linear.subspan(face * faceLinear, faceLinear), edge, edge, 1,
                       bytesPerTexel))
            return false;
    }
    return true;
}

} // namespace ma::fmt
