#include "fmt/Dxt.h"

#include "core/File.h"

#include <algorithm>
#include <cstring>

namespace ma::fmt {
namespace {

std::uint8_t widen5(unsigned v) {
    return static_cast<std::uint8_t>((v << 3) | (v >> 2));
}
std::uint8_t widen6(unsigned v) {
    return static_cast<std::uint8_t>((v << 2) | (v >> 4));
}

void rgb565(std::uint16_t c, std::uint8_t* out) {
    out[0] = widen5((c >> 11) & 0x1F);
    out[1] = widen6((c >> 5) & 0x3F);
    out[2] = widen5(c & 0x1F);
}

// The colour half of every block: two 5:6:5 end points and 2-bit indices.
// `allowTransparent` (BC1 only) selects the 3-colour mode when c0 <= c1.
void decodeColour(const std::byte* block, bool allowTransparent, std::uint8_t (&rgba)[16][4]) {
    const auto c0 = loadLE<std::uint16_t>(block);
    const auto c1 = loadLE<std::uint16_t>(block + 2);
    const auto indices = loadLE<std::uint32_t>(block + 4);
    std::uint8_t palette[4][4] = {};
    rgb565(c0, palette[0]);
    rgb565(c1, palette[1]);
    palette[0][3] = palette[1][3] = 255;
    if (c0 > c1 || !allowTransparent) {
        for (int ch = 0; ch < 3; ++ch) {
            palette[2][ch] = static_cast<std::uint8_t>((2 * palette[0][ch] + palette[1][ch] + 1) / 3);
            palette[3][ch] = static_cast<std::uint8_t>((palette[0][ch] + 2 * palette[1][ch] + 1) / 3);
        }
        palette[2][3] = palette[3][3] = 255;
    } else {
        for (int ch = 0; ch < 3; ++ch)
            palette[2][ch] = static_cast<std::uint8_t>((palette[0][ch] + palette[1][ch] + 1) / 2);
        palette[2][3] = 255;
        // palette[3] stays transparent black.
    }
    for (int i = 0; i < 16; ++i)
        std::memcpy(rgba[i], palette[(indices >> (2 * i)) & 3], 4);
}

} // namespace

std::size_t dxtBlockBytes(DxtFormat format) {
    return format == DxtFormat::Dxt1 ? 8 : 16;
}

std::size_t dxtSurfaceSize(DxtFormat format, std::uint32_t width, std::uint32_t height) {
    const std::size_t bw = std::max<std::size_t>(1, (std::size_t{width} + 3) / 4);
    const std::size_t bh = std::max<std::size_t>(1, (std::size_t{height} + 3) / 4);
    return bw * bh * dxtBlockBytes(format);
}

void decodeDxtBlock(DxtFormat format, const std::byte* block, std::uint8_t (&rgba)[16][4]) {
    switch (format) {
    case DxtFormat::Dxt1:
        decodeColour(block, true, rgba);
        break;
    case DxtFormat::Dxt3: {
        decodeColour(block + 8, false, rgba);
        const auto alpha = loadLE<std::uint64_t>(block);
        for (int i = 0; i < 16; ++i) {
            const auto a = static_cast<unsigned>((alpha >> (4 * i)) & 0xF);
            rgba[i][3] = static_cast<std::uint8_t>(a | (a << 4));
        }
        break;
    }
    case DxtFormat::Dxt5: {
        decodeColour(block + 8, false, rgba);
        const unsigned a0 = std::to_integer<unsigned>(block[0]);
        const unsigned a1 = std::to_integer<unsigned>(block[1]);
        unsigned palette[8] = {a0, a1};
        if (a0 > a1) {
            for (unsigned i = 1; i < 7; ++i)
                palette[i + 1] = ((7 - i) * a0 + i * a1 + 3) / 7;
        } else {
            for (unsigned i = 1; i < 5; ++i)
                palette[i + 1] = ((5 - i) * a0 + i * a1 + 2) / 5;
            palette[6] = 0;
            palette[7] = 255;
        }
        std::uint64_t bits = 0;
        for (int i = 0; i < 6; ++i)
            bits |= std::uint64_t{std::to_integer<std::uint8_t>(block[2 + i])} << (8 * i);
        for (int i = 0; i < 16; ++i)
            rgba[i][3] = static_cast<std::uint8_t>(palette[(bits >> (3 * i)) & 7]);
        break;
    }
    }
}

bool decodeDxt(DxtFormat format, std::span<const std::byte> blocks, std::uint32_t width, std::uint32_t height,
               std::span<std::uint8_t> rgba) {
    if (blocks.size() < dxtSurfaceSize(format, width, height) ||
        rgba.size() < std::size_t{width} * height * 4)
        return false;
    const std::size_t blockBytes = dxtBlockBytes(format);
    const std::uint32_t bw = std::max<std::uint32_t>(1, (width + 3) / 4);
    const std::uint32_t bh = std::max<std::uint32_t>(1, (height + 3) / 4);
    std::uint8_t texels[16][4];
    for (std::uint32_t by = 0; by < bh; ++by) {
        for (std::uint32_t bx = 0; bx < bw; ++bx) {
            decodeDxtBlock(format, blocks.data() + (std::size_t{by} * bw + bx) * blockBytes, texels);
            for (std::uint32_t ty = 0; ty < 4; ++ty) {
                const std::uint32_t y = by * 4 + ty;
                if (y >= height)
                    break;
                for (std::uint32_t tx = 0; tx < 4; ++tx) {
                    const std::uint32_t x = bx * 4 + tx;
                    if (x >= width)
                        break;
                    std::memcpy(rgba.data() + (std::size_t{y} * width + x) * 4, texels[ty * 4 + tx], 4);
                }
            }
        }
    }
    return true;
}

} // namespace ma::fmt
