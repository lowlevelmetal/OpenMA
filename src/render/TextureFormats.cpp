#include "render/TextureFormats.h"

#include <algorithm>
#include <array>
#include <cstring>

namespace ma::render {

namespace {

constexpr std::array<FormatInfo, kTextureFormatCount> kFormats = {{
    {1, 4, false, false, true, "RGBA8"},
    {1, 4, false, false, true, "A8R8G8B8"},
    {1, 4, false, false, false, "X8R8G8B8"},
    {1, 2, false, false, false, "R5G6B5"},
    {1, 2, false, false, false, "X1R5G5B5"},
    {1, 2, false, false, true, "A1R5G5B5"},
    {1, 2, false, false, true, "A4R4G4B4"},
    {1, 1, false, false, false, "L8"},
    {1, 1, false, false, true, "A8"},
    {1, 2, false, false, true, "A8L8"},
    {4, 8, true, false, true, "DXT1"},
    {4, 16, true, false, true, "DXT3"},
    {4, 16, true, false, true, "DXT5"},
    {1, 1, false, false, true, "P8"},
    {1, 4, false, true, false, "D24S8"},
}};

// 5- and 6-bit channels to 8 bits by bit replication (equal to rounding
// c * 255 / 31 or / 63 for every value).
constexpr std::uint8_t expand5(std::uint32_t c) {
    return static_cast<std::uint8_t>((c << 3) | (c >> 2));
}
constexpr std::uint8_t expand6(std::uint32_t c) {
    return static_cast<std::uint8_t>((c << 2) | (c >> 4));
}
constexpr std::uint8_t expand4(std::uint32_t c) {
    return static_cast<std::uint8_t>(c * 17);
}
constexpr std::uint8_t expand1(std::uint32_t c) {
    return c ? 255 : 0;
}

void put(std::uint8_t* p, std::uint8_t r, std::uint8_t g, std::uint8_t b, std::uint8_t a) {
    p[0] = b;
    p[1] = g;
    p[2] = r;
    p[3] = a;
}

std::uint16_t load16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}

// The colour part of a DXT block (8 bytes) into out64's B, G, R (and A for
// the DXT1 transparent texel).
void decodeColorBlock(const std::uint8_t* block, bool fourColorsOnly, std::uint8_t* out64) {
    const std::uint32_t c0 = load16(block), c1 = load16(block + 2);
    std::uint8_t pal[4][4]; // B, G, R, A
    put(pal[0], expand5(c0 >> 11), expand6((c0 >> 5) & 63), expand5(c0 & 31), 255);
    put(pal[1], expand5(c1 >> 11), expand6((c1 >> 5) & 63), expand5(c1 & 31), 255);
    if (fourColorsOnly || c0 > c1) {
        for (int ch = 0; ch < 3; ++ch) {
            pal[2][ch] = static_cast<std::uint8_t>((2 * pal[0][ch] + pal[1][ch] + 1) / 3);
            pal[3][ch] = static_cast<std::uint8_t>((pal[0][ch] + 2 * pal[1][ch] + 1) / 3);
        }
        pal[2][3] = pal[3][3] = 255;
    } else {
        for (int ch = 0; ch < 3; ++ch)
            pal[2][ch] = static_cast<std::uint8_t>((pal[0][ch] + pal[1][ch] + 1) / 2);
        pal[2][3] = 255;
        pal[3][0] = pal[3][1] = pal[3][2] = pal[3][3] = 0; // transparent black
    }
    for (int i = 0; i < 16; ++i) {
        const std::uint32_t idx = (block[4 + i / 4] >> ((i % 4) * 2)) & 3u;
        std::memcpy(out64 + i * 4, pal[idx], 4);
    }
}

void decodeTexel(TextureFormat f, const std::uint8_t* s, std::uint32_t x, const std::uint32_t* palette,
                 std::uint8_t* d) {
    switch (f) {
    case TextureFormat::RGBA8:
        put(d, s[x * 4], s[x * 4 + 1], s[x * 4 + 2], s[x * 4 + 3]);
        break;
    case TextureFormat::A8R8G8B8:
        std::memcpy(d, s + x * 4, 4);
        break;
    case TextureFormat::X8R8G8B8:
        std::memcpy(d, s + x * 4, 3);
        d[3] = 255;
        break;
    case TextureFormat::R5G6B5: {
        const std::uint32_t v = load16(s + x * 2);
        put(d, expand5(v >> 11), expand6((v >> 5) & 63), expand5(v & 31), 255);
        break;
    }
    case TextureFormat::X1R5G5B5:
    case TextureFormat::A1R5G5B5: {
        const std::uint32_t v = load16(s + x * 2);
        put(d, expand5((v >> 10) & 31), expand5((v >> 5) & 31), expand5(v & 31),
            f == TextureFormat::X1R5G5B5 ? 255 : expand1(v >> 15));
        break;
    }
    case TextureFormat::A4R4G4B4: {
        const std::uint32_t v = load16(s + x * 2);
        put(d, expand4((v >> 8) & 15), expand4((v >> 4) & 15), expand4(v & 15), expand4(v >> 12));
        break;
    }
    case TextureFormat::L8:
        put(d, s[x], s[x], s[x], 255);
        break;
    case TextureFormat::A8:
        put(d, 255, 255, 255, s[x]);
        break;
    case TextureFormat::A8L8:
        put(d, s[x * 2], s[x * 2], s[x * 2], s[x * 2 + 1]);
        break;
    case TextureFormat::P8: {
        const std::uint32_t c = palette[s[x]];
        put(d, static_cast<std::uint8_t>(c >> 16), static_cast<std::uint8_t>(c >> 8),
            static_cast<std::uint8_t>(c), static_cast<std::uint8_t>(c >> 24));
        break;
    }
    default:
        break;
    }
}

} // namespace

const FormatInfo& formatInfo(TextureFormat format) {
    const auto i = static_cast<std::size_t>(format);
    return kFormats[i < kFormats.size() ? i : 0];
}

std::uint32_t formatRowBytes(TextureFormat format, std::uint32_t width) {
    const FormatInfo& fi = formatInfo(format);
    return (width + fi.blockDim - 1) / fi.blockDim * fi.blockBytes;
}

std::uint32_t formatRows(TextureFormat format, std::uint32_t height) {
    const FormatInfo& fi = formatInfo(format);
    return (height + fi.blockDim - 1) / fi.blockDim;
}

std::size_t formatLevelBytes(TextureFormat format, std::uint32_t width, std::uint32_t height) {
    return static_cast<std::size_t>(formatRowBytes(format, width)) * formatRows(format, height);
}

void decodeDxtBlock(TextureFormat format, const std::uint8_t* block, std::uint8_t* out64) {
    switch (format) {
    case TextureFormat::DXT1:
        decodeColorBlock(block, false, out64);
        break;
    case TextureFormat::DXT3:
        decodeColorBlock(block + 8, true, out64);
        // Explicit 4-bit alpha, two texels per byte, low nibble first.
        for (int i = 0; i < 16; ++i)
            out64[i * 4 + 3] = expand4((block[i / 2] >> ((i % 2) * 4)) & 15u);
        break;
    case TextureFormat::DXT5: {
        decodeColorBlock(block + 8, true, out64);
        const std::uint32_t a0 = block[0], a1 = block[1];
        std::uint8_t alpha[8];
        alpha[0] = static_cast<std::uint8_t>(a0);
        alpha[1] = static_cast<std::uint8_t>(a1);
        if (a0 > a1) {
            for (std::uint32_t i = 1; i < 7; ++i)
                alpha[i + 1] = static_cast<std::uint8_t>(((7 - i) * a0 + i * a1 + 3) / 7);
        } else {
            for (std::uint32_t i = 1; i < 5; ++i)
                alpha[i + 1] = static_cast<std::uint8_t>(((5 - i) * a0 + i * a1 + 2) / 5);
            alpha[6] = 0;
            alpha[7] = 255;
        }
        // 16 three-bit indices in the 48 bits after the two endpoints.
        std::uint64_t bits = 0;
        for (int i = 0; i < 6; ++i)
            bits |= static_cast<std::uint64_t>(block[2 + i]) << (8 * i);
        for (int i = 0; i < 16; ++i)
            out64[i * 4 + 3] = alpha[(bits >> (3 * i)) & 7u];
        break;
    }
    default:
        std::memset(out64, 0, 64);
        break;
    }
}

bool decodeToBgra8(TextureFormat format, const void* src, std::uint32_t width, std::uint32_t height,
                   std::uint32_t rowPitch, const std::uint32_t* palette, std::uint8_t* dst) {
    const FormatInfo& fi = formatInfo(format);
    if (!src || fi.depthStencil || (format == TextureFormat::P8 && !palette))
        return false;
    const auto* s = static_cast<const std::uint8_t*>(src);
    const std::uint32_t pitch = rowPitch ? rowPitch : formatRowBytes(format, width);
    if (fi.compressed) {
        std::uint8_t texels[64];
        for (std::uint32_t by = 0; by < formatRows(format, height); ++by) {
            for (std::uint32_t bx = 0; bx < (width + 3) / 4; ++bx) {
                decodeDxtBlock(format, s + static_cast<std::size_t>(by) * pitch + bx * fi.blockBytes, texels);
                for (std::uint32_t py = 0; py < 4; ++py) {
                    const std::uint32_t y = by * 4 + py;
                    if (y >= height)
                        break;
                    for (std::uint32_t px = 0; px < 4; ++px) {
                        const std::uint32_t x = bx * 4 + px;
                        if (x < width)
                            std::memcpy(dst + (static_cast<std::size_t>(y) * width + x) * 4,
                                        texels + (py * 4 + px) * 4, 4);
                    }
                }
            }
        }
        return true;
    }
    for (std::uint32_t y = 0; y < height; ++y) {
        const std::uint8_t* row = s + static_cast<std::size_t>(y) * pitch;
        std::uint8_t* out = dst + static_cast<std::size_t>(y) * width * 4;
        for (std::uint32_t x = 0; x < width; ++x)
            decodeTexel(format, row, x, palette, out + x * 4);
    }
    return true;
}

void swapRedBlue(std::uint8_t* pixels, std::size_t count) {
    for (std::size_t i = 0; i < count; ++i)
        std::swap(pixels[i * 4], pixels[i * 4 + 2]);
}

} // namespace ma::render
