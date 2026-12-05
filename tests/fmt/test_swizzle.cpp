#include "fmt/Swizzle.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

using namespace ma::fmt;

namespace {

// Morton order with x on the even bits, for square power-of-two surfaces.
std::uint32_t morton(std::uint32_t x, std::uint32_t y) {
    std::uint32_t out = 0;
    for (int b = 0; b < 16; ++b) {
        out |= ((x >> b) & 1u) << (2 * b);
        out |= ((y >> b) & 1u) << (2 * b + 1);
    }
    return out;
}

std::vector<std::byte> pattern(std::size_t n) {
    std::vector<std::byte> v(n);
    for (std::size_t i = 0; i < n; ++i)
        v[i] = static_cast<std::byte>((i * 37 + 11) & 0xFF);
    return v;
}

} // namespace

TEST(Swizzle, MasksInterleaveTheDimensions) {
    // MA 0x201770 Swizzler::Swizzler
    const Swizzler square(4, 4);
    EXPECT_EQ(square.maskU(), 0x5u);
    EXPECT_EQ(square.maskV(), 0xAu);
    EXPECT_EQ(square.maskW(), 0u);
    // A dimension drops out of the rotation once it has no bits left.
    const Swizzler wide(16, 4);
    EXPECT_EQ(wide.maskU(), 0x35u); // bits 0, 2, 4, 5
    EXPECT_EQ(wide.maskV(), 0x0Au);
    const Swizzler tall(2, 8);
    EXPECT_EQ(tall.maskU(), 0x1u);
    EXPECT_EQ(tall.maskV(), 0xEu);
    const Swizzler volume(4, 4, 4);
    EXPECT_EQ(volume.maskU(), 0x09u);
    EXPECT_EQ(volume.maskV(), 0x12u);
    EXPECT_EQ(volume.maskW(), 0x24u);
    const Swizzler one(1, 1);
    EXPECT_EQ(one.maskU(), 0u);
    EXPECT_EQ(one.maskV(), 0u);
}

TEST(Swizzle, SquareSurfacesAreMortonOrder) {
    // MA 0x2017f0 / 0x201820
    const Swizzler s(64, 64);
    for (std::uint32_t y = 0; y < 64; y += 3)
        for (std::uint32_t x = 0; x < 64; x += 5)
            EXPECT_EQ(s.offset(x, y), morton(x, y)) << x << "," << y;
}

TEST(Swizzle, NarrowSurfacesComeOutLinear) {
    // 2 wide (or 1 high) leaves nothing to interleave.
    const Swizzler narrow(2, 16);
    for (std::uint32_t y = 0; y < 16; ++y)
        for (std::uint32_t x = 0; x < 2; ++x)
            EXPECT_EQ(narrow.offset(x, y), y * 2 + x);
    const Swizzler flat(32, 1);
    for (std::uint32_t x = 0; x < 32; ++x)
        EXPECT_EQ(flat.offset(x, 0), x);
}

TEST(Swizzle, RoundTripsEveryShapeAndTexelSize) {
    for (std::uint32_t bpp : {1u, 2u, 4u}) {
        for (std::uint32_t w : {1u, 2u, 4u, 8u, 64u, 256u}) {
            for (std::uint32_t h : {1u, 2u, 16u, 128u}) {
                const auto linear = pattern(std::size_t{w} * h * bpp);
                std::vector<std::byte> swizzled(linear.size());
                std::vector<std::byte> back(linear.size());
                ASSERT_TRUE(swizzle(linear, swizzled, w, h, 1, bpp));
                ASSERT_TRUE(unswizzle(swizzled, back, w, h, 1, bpp));
                EXPECT_EQ(back, linear) << w << "x" << h << " bpp " << bpp;
            }
        }
    }
}

TEST(Swizzle, UnswizzlePlacesEachTexel) {
    // 4x4 of 2-byte texels: linear texel (x, y) holds y * 4 + x.
    std::vector<std::uint16_t> swizzled(16);
    for (std::uint32_t y = 0; y < 4; ++y)
        for (std::uint32_t x = 0; x < 4; ++x)
            swizzled[morton(x, y)] = static_cast<std::uint16_t>(y * 4 + x);
    std::vector<std::uint16_t> linear(16);
    ASSERT_TRUE(
        unswizzle(std::as_bytes(std::span(swizzled)), std::as_writable_bytes(std::span(linear)), 4, 4, 1, 2));
    for (std::uint16_t i = 0; i < 16; ++i)
        EXPECT_EQ(linear[i], i);
}

TEST(Swizzle, PitchedLinearRows) {
    const auto linear = pattern(4 * 64); // 4 rows of 8 RGBA texels on a 64-byte pitch
    std::vector<std::byte> swizzled(8 * 4 * 4);
    ASSERT_TRUE(swizzle(linear, swizzled, 8, 4, 1, 4, 64));
    std::vector<std::byte> back(4 * 64);
    ASSERT_TRUE(unswizzle(swizzled, back, 8, 4, 1, 4, 64));
    for (int y = 0; y < 4; ++y)
        EXPECT_EQ(std::memcmp(back.data() + y * 64, linear.data() + y * 64, 32), 0);
}

TEST(Swizzle, RejectsNonPowerOfTwoAndShortBuffers) {
    std::vector<std::byte> a(64 * 64 * 4);
    std::vector<std::byte> b(64 * 64 * 4);
    EXPECT_FALSE(unswizzle(a, b, 48, 64, 1, 4));
    EXPECT_FALSE(unswizzle(std::span(a).first(100), b, 64, 64, 1, 4));
    EXPECT_FALSE(unswizzle(a, std::span(b).first(100), 64, 64, 1, 4));
    EXPECT_FALSE(unswizzle(a, b, 64, 64, 1, 0));
}

TEST(Swizzle, ChainAndCubeSizes) {
    // 8x8 RGBA with 4 levels: 256 + 64 + 16 + 4 bytes.
    EXPECT_EQ(swizzledChainSize(8, 8, 4, 4), 340u);
    // Non-square chains clamp each side at 1.
    EXPECT_EQ(swizzledChainSize(4, 1, 3, 2), 8u + 4u + 2u);
    // Cube faces are padded to 128 bytes (inferred).
    EXPECT_EQ(cubeFaceOffset(8, 4, 4, 0), 0u);
    EXPECT_EQ(cubeFaceOffset(8, 4, 4, 1), 384u);
    EXPECT_EQ(cubeFaceOffset(8, 4, 4, 5), 5u * 384u);

    // Six faces of a 4x4 cube: each face comes out as its own linear surface.
    const std::uint32_t edge = 4;
    std::vector<std::byte> faces(cubeFaceOffset(edge, 1, 4, 6));
    std::vector<std::byte> linear(6 * edge * edge * 4);
    for (std::uint32_t f = 0; f < 6; ++f) {
        const auto face = pattern(edge * edge * 4);
        ASSERT_TRUE(swizzle(face, std::span(faces).subspan(cubeFaceOffset(edge, 1, 4, f), face.size()), edge,
                            edge, 1, 4));
    }
    ASSERT_TRUE(unswizzleCube(faces, linear, edge, 1, 4));
    const auto face = pattern(edge * edge * 4);
    for (std::uint32_t f = 0; f < 6; ++f)
        EXPECT_EQ(std::memcmp(linear.data() + f * face.size(), face.data(), face.size()), 0);
}
