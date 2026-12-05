#pragma once

// Texture format facts and CPU conversions shared by both backends: sizes of
// levels and rows, the S3TC (DXT1/3/5) decoder used when the GPU or driver
// has no BCn support, P8 palette expansion, and a decoder from every
// colour format to A8R8G8B8 (the device's fallback storage and the tests'
// reference). Decoding follows what Direct3D returns when it samples the
// format (TextureFormat in Types.h); the S3TC rules are the public
// EXT_texture_compression_s3tc / Direct3D block formats, with the
// interpolated colours and alphas rounded to nearest (hardware differs by
// up to one step).

#include "render/Types.h"

#include <cstddef>
#include <cstdint>

namespace ma::render {

struct FormatInfo {
    std::uint8_t blockDim = 1;   // 1, or 4 for the block-compressed formats
    std::uint8_t blockBytes = 4; // bytes per texel or per 4x4 block
    bool compressed = false;
    bool depthStencil = false;
    bool hasAlpha = true; // an alpha channel is stored (false for the X formats, R5G6B5, L8)
    const char* name = "";
};

const FormatInfo& formatInfo(TextureFormat format);

// The size of one dimension at a mip level (at least 1).
constexpr std::uint32_t mipDim(std::uint32_t size, std::uint32_t level) {
    const std::uint32_t s = level < 32 ? size >> level : 0;
    return s ? s : 1;
}
// Bytes in one tightly packed row of texels (of 4x4 blocks when compressed).
std::uint32_t formatRowBytes(TextureFormat format, std::uint32_t width);
// Rows in a level (block rows when compressed).
std::uint32_t formatRows(TextureFormat format, std::uint32_t height);
// Bytes of a tightly packed level.
std::size_t formatLevelBytes(TextureFormat format, std::uint32_t width, std::uint32_t height);

// Decodes one 4x4 block to 16 texels of A8R8G8B8 bytes (B, G, R, A), row by
// row. DXT1 honours the 1-bit alpha mode (colour0 <= colour1: index 3 is
// transparent black); DXT3/DXT5 colour blocks always use four colours.
void decodeDxtBlock(TextureFormat format, const std::uint8_t* block, std::uint8_t* out64);

// Converts width x height texels of `format` (rows `rowPitch` bytes apart,
// 0 = tightly packed) to tightly packed A8R8G8B8 bytes (B, G, R, A), as
// Direct3D samples the format. P8 needs `palette` (256 D3DCOLOR entries).
// Returns false for D24S8, a P8 image without palette or a null source.
bool decodeToBgra8(TextureFormat format, const void* src, std::uint32_t width, std::uint32_t height,
                   std::uint32_t rowPitch, const std::uint32_t* palette, std::uint8_t* dst);

// RGBA8 bytes (R, G, B, A) of an A8R8G8B8 buffer, in place (swaps R and B).
void swapRedBlue(std::uint8_t* pixels, std::size_t count);

} // namespace ma::render
