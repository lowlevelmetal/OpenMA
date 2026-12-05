#pragma once

// CPU decoding of the DXT (BC1/BC2/BC3) blocks the game's textures use, for
// the tools and for a renderer without BCn support. The GPU path uploads the
// blocks as they are; the Xbox GPU decoded them in hardware, so the exact
// rounding of the interpolated colours here is OpenMA's (inferred: 5/6-bit
// channels widened by bit replication, thirds rounded to nearest). Blocks are
// stored row by row, never swizzled (docs/formats/pic.md).

#include <cstddef>
#include <cstdint>
#include <span>

namespace ma::fmt {

enum class DxtFormat : std::uint8_t {
    Dxt1, // BC1: 8 bytes per block; colour 3 is transparent black when c0 <= c1
    Dxt3, // BC2: 16 bytes, 4-bit explicit alpha (DXT2, premultiplied, decodes alike)
    Dxt5, // BC3: 16 bytes, interpolated alpha (DXT4, premultiplied, decodes alike)
};

std::size_t dxtBlockBytes(DxtFormat format);
// Bytes of one surface: ceil(w/4) * ceil(h/4) blocks (at least one).
std::size_t dxtSurfaceSize(DxtFormat format, std::uint32_t width, std::uint32_t height);

// Decodes one 4x4 block to 16 RGBA8 texels (row by row).
void decodeDxtBlock(DxtFormat format, const std::byte* block, std::uint8_t (&rgba)[16][4]);

// Decodes a whole surface to tightly packed RGBA8 (width * height * 4 bytes);
// edge blocks are clipped. False when `blocks` is too short.
bool decodeDxt(DxtFormat format, std::span<const std::byte> blocks, std::uint32_t width, std::uint32_t height,
               std::span<std::uint8_t> rgba);

} // namespace ma::fmt
