#pragma once

// The Xbox GPU's swizzled texture layout (mgCore\Swizzle.cpp, MA
// 0x201770-0x202190, and mgBitmap's own masks, MA 0x1fc600). Texel (x, y, z)
// of a power-of-two surface lives at element offset U(x) | V(y) | W(z), where
// U, V and W spread the coordinate's bits over interleaved masks: bit 0 to U,
// bit 1 to V, bit 2 to W, bit 3 to U, ..., a dimension dropping out of the
// rotation once it has no bits left (a 2D surface is Morton order with x on
// the even bits). Surfaces 1 or 2 texels wide, or 1 high, come out linear:
// swizzling leaves them as they are.

#include <cstddef>
#include <cstdint>
#include <span>

namespace ma::fmt {

class Swizzler {
public:
    // MA 0x201770 Swizzler::Swizzler(width, height, depth). Dimensions are
    // powers of two (1 for an unused one).
    Swizzler(std::uint32_t width, std::uint32_t height, std::uint32_t depth = 1);

    // MA 0x2017f0 / 0x201820: a coordinate spread over its mask.
    std::uint32_t swizzleU(std::uint32_t x) const { return spread(x, m_maskU); }
    std::uint32_t swizzleV(std::uint32_t y) const { return spread(y, m_maskV); }
    std::uint32_t swizzleW(std::uint32_t z) const { return spread(z, m_maskW); }
    std::uint32_t offset(std::uint32_t x, std::uint32_t y, std::uint32_t z = 0) const {
        return swizzleU(x) | swizzleV(y) | swizzleW(z);
    }

    std::uint32_t maskU() const { return m_maskU; }
    std::uint32_t maskV() const { return m_maskV; }
    std::uint32_t maskW() const { return m_maskW; }

private:
    static std::uint32_t spread(std::uint32_t value, std::uint32_t mask);

    std::uint32_t m_maskU = 0;
    std::uint32_t m_maskV = 0;
    std::uint32_t m_maskW = 0;
};

bool isPowerOfTwo(std::uint32_t v);

// Swizzled <-> linear for one surface of `bytesPerTexel`-sized texels (1, 2
// or 4). The linear side has rows `pitch` bytes apart (0: tightly packed);
// volumes have `depth` slices of height rows each. The swizzled side is
// width * height * depth * bytesPerTexel bytes. Both return false when a
// dimension is not a power of two or a buffer is too small.
bool unswizzle(std::span<const std::byte> swizzled, std::span<std::byte> linear, std::uint32_t width,
               std::uint32_t height, std::uint32_t depth, std::uint32_t bytesPerTexel,
               std::uint32_t pitch = 0);
bool swizzle(std::span<const std::byte> linear, std::span<std::byte> swizzled, std::uint32_t width,
             std::uint32_t height, std::uint32_t depth, std::uint32_t bytesPerTexel, std::uint32_t pitch = 0);

// Size in bytes of a swizzled surface with its mip chain (each level
// max(1, w >> i) x max(1, h >> i), back to back).
std::size_t swizzledChainSize(std::uint32_t width, std::uint32_t height, std::uint32_t levels,
                              std::uint32_t bytesPerTexel);

// Cube maps: six faces (+X, -X, +Y, -Y, +Z, -Z), each a square swizzled
// surface with its mip chain, one after another, each face's size rounded up
// to 128 bytes (the XDK's cube face alignment; inferred, as no retail file is
// a swizzled cube map: the game's cube maps are .dds files that D3DX
// converts). Offset of a face's level-0 surface:
std::size_t cubeFaceOffset(std::uint32_t edge, std::uint32_t levels, std::uint32_t bytesPerTexel,
                           std::uint32_t face);
// Unswizzles level 0 of each face into six tightly packed linear surfaces.
bool unswizzleCube(std::span<const std::byte> swizzled, std::span<std::byte> linear, std::uint32_t edge,
                   std::uint32_t levels, std::uint32_t bytesPerTexel);

} // namespace ma::fmt
