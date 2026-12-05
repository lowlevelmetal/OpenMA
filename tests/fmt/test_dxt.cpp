#include "fmt/Dxt.h"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace ma::fmt;

namespace {

using Rgba = std::array<std::uint8_t, 4>;

void put16(std::byte* p, std::uint16_t v) {
    p[0] = static_cast<std::byte>(v & 0xFF);
    p[1] = static_cast<std::byte>(v >> 8);
}

void put32(std::byte* p, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        p[i] = static_cast<std::byte>((v >> (8 * i)) & 0xFF);
}

// Texel i uses colour index i & 3.
std::uint32_t rampIndices() {
    std::uint32_t bits = 0;
    for (std::uint32_t i = 0; i < 16; ++i)
        bits |= (i & 3u) << (2 * i);
    return bits;
}

void colourBlock(std::byte* p, std::uint16_t c0, std::uint16_t c1) {
    put16(p, c0);
    put16(p + 2, c1);
    put32(p + 4, rampIndices());
}

Rgba texel(const std::uint8_t (&rgba)[16][4], int i) {
    return {rgba[i][0], rgba[i][1], rgba[i][2], rgba[i][3]};
}

} // namespace

TEST(Dxt, BlockAndSurfaceSizes) {
    EXPECT_EQ(dxtBlockBytes(DxtFormat::Dxt1), 8u);
    EXPECT_EQ(dxtBlockBytes(DxtFormat::Dxt3), 16u);
    EXPECT_EQ(dxtBlockBytes(DxtFormat::Dxt5), 16u);
    EXPECT_EQ(dxtSurfaceSize(DxtFormat::Dxt1, 256, 256), 32768u);
    EXPECT_EQ(dxtSurfaceSize(DxtFormat::Dxt5, 128, 256), 32768u);
    // Partial blocks round up; the smallest levels still take one block.
    EXPECT_EQ(dxtSurfaceSize(DxtFormat::Dxt1, 6, 5), 4u * 8u);
    EXPECT_EQ(dxtSurfaceSize(DxtFormat::Dxt1, 1, 1), 8u);
    EXPECT_EQ(dxtSurfaceSize(DxtFormat::Dxt3, 2, 1), 16u);
}

TEST(Dxt, Bc1FourColourBlock) {
    std::byte block[8];
    colourBlock(block, 0xF800, 0x001F); // red > blue
    std::uint8_t out[16][4];
    decodeDxtBlock(DxtFormat::Dxt1, block, out);
    EXPECT_EQ(texel(out, 0), (Rgba{255, 0, 0, 255}));
    EXPECT_EQ(texel(out, 1), (Rgba{0, 0, 255, 255}));
    EXPECT_EQ(texel(out, 2), (Rgba{170, 0, 85, 255}));
    EXPECT_EQ(texel(out, 3), (Rgba{85, 0, 170, 255}));
    EXPECT_EQ(texel(out, 15), (Rgba{85, 0, 170, 255}));
}

TEST(Dxt, Bc1ThreeColourBlockHasTransparentBlack) {
    std::byte block[8];
    colourBlock(block, 0x001F, 0xF800); // c0 <= c1
    std::uint8_t out[16][4];
    decodeDxtBlock(DxtFormat::Dxt1, block, out);
    EXPECT_EQ(texel(out, 0), (Rgba{0, 0, 255, 255}));
    EXPECT_EQ(texel(out, 1), (Rgba{255, 0, 0, 255}));
    EXPECT_EQ(texel(out, 2), (Rgba{128, 0, 128, 255}));
    EXPECT_EQ(texel(out, 3), (Rgba{0, 0, 0, 0}));
    // Equal end points take the three-colour mode too.
    colourBlock(block, 0x07E0, 0x07E0);
    decodeDxtBlock(DxtFormat::Dxt1, block, out);
    EXPECT_EQ(texel(out, 2), (Rgba{0, 255, 0, 255}));
    EXPECT_EQ(texel(out, 3), (Rgba{0, 0, 0, 0}));
}

TEST(Dxt, Bc2ExplicitAlphaAndFourColourMode) {
    std::byte block[16];
    std::uint64_t alpha = 0;
    for (std::uint64_t i = 0; i < 16; ++i)
        alpha |= i << (4 * i);
    put32(block, static_cast<std::uint32_t>(alpha));
    put32(block + 4, static_cast<std::uint32_t>(alpha >> 32));
    colourBlock(block + 8, 0x001F, 0xF800); // c0 <= c1 is still four colours in BC2
    std::uint8_t out[16][4];
    decodeDxtBlock(DxtFormat::Dxt3, block, out);
    for (int i = 0; i < 16; ++i)
        EXPECT_EQ(out[i][3], i * 17) << i;
    EXPECT_EQ(texel(out, 2), (Rgba{85, 0, 170, 2 * 17}));
    EXPECT_EQ(texel(out, 3), (Rgba{170, 0, 85, 3 * 17}));
}

TEST(Dxt, Bc3InterpolatedAlpha) {
    std::byte block[16] = {};
    // Texel i takes alpha index i & 7.
    std::uint64_t bits = 0;
    for (std::uint64_t i = 0; i < 16; ++i)
        bits |= (i & 7u) << (3 * i);
    block[0] = std::byte{255};
    block[1] = std::byte{0};
    for (int i = 0; i < 6; ++i)
        block[2 + i] = static_cast<std::byte>((bits >> (8 * i)) & 0xFF);
    colourBlock(block + 8, 0xFFFF, 0x0000);
    std::uint8_t out[16][4];
    decodeDxtBlock(DxtFormat::Dxt5, block, out);
    // Eight levels: a0, a1 and six sevenths between them, rounded to nearest.
    const std::uint8_t eight[8] = {255, 0, 219, 182, 146, 109, 73, 36};
    for (int i = 0; i < 16; ++i)
        EXPECT_EQ(out[i][3], eight[i & 7]) << i;
    EXPECT_EQ(texel(out, 0), (Rgba{255, 255, 255, 255}));

    // a0 <= a1: four fifths between them, then 0 and 255.
    block[0] = std::byte{0};
    block[1] = std::byte{255};
    decodeDxtBlock(DxtFormat::Dxt5, block, out);
    const std::uint8_t six[8] = {0, 255, 51, 102, 153, 204, 0, 255};
    for (int i = 0; i < 16; ++i)
        EXPECT_EQ(out[i][3], six[i & 7]) << i;
}

TEST(Dxt, SurfacesClipTheEdgeBlocks) {
    // 6x5: 2x2 blocks; block (bx, by) is a solid colour.
    const std::uint16_t colours[4] = {0xF800, 0x07E0, 0x001F, 0xFFFF};
    std::vector<std::byte> blocks(4 * 8);
    for (int b = 0; b < 4; ++b) {
        put16(blocks.data() + b * 8, colours[b]);
        put16(blocks.data() + b * 8 + 2, 0);
        put32(blocks.data() + b * 8 + 4, 0); // every texel takes c0
    }
    std::vector<std::uint8_t> rgba(6 * 5 * 4);
    ASSERT_TRUE(decodeDxt(DxtFormat::Dxt1, blocks, 6, 5, rgba));
    auto at = [&](int x, int y) {
        const auto* p = &rgba[static_cast<std::size_t>((y * 6 + x) * 4)];
        return Rgba{p[0], p[1], p[2], p[3]};
    };
    EXPECT_EQ(at(0, 0), (Rgba{255, 0, 0, 255}));
    EXPECT_EQ(at(5, 0), (Rgba{0, 255, 0, 255}));
    EXPECT_EQ(at(0, 4), (Rgba{0, 0, 255, 255}));
    EXPECT_EQ(at(5, 4), (Rgba{255, 255, 255, 255}));
    EXPECT_FALSE(decodeDxt(DxtFormat::Dxt1, std::span(blocks).first(24), 6, 5, rgba));
    std::vector<std::uint8_t> small(10);
    EXPECT_FALSE(decodeDxt(DxtFormat::Dxt1, blocks, 6, 5, small));
}
