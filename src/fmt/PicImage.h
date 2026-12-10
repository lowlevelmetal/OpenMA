#pragma once

// PIC bitmaps (mgCore Bitmap): every texture the game ships, stored in files
// named *.tif (and *.mgp, which the engine also accepts) and in bitmaps
// embedded in world files. A ChunkIO file with a 'PIC ' chunk whose children
// are read in this order: 'ver ' (u8), 'flgs', 'wdth', 'hgt ', for version 2
// 'mips' and 'size', then 'bits', the pixel data already in the Xbox GPU's
// layout (swizzled levels, 64-byte-pitch linear rows, or DXT blocks).
// Palettised bitmaps may carry a second chunk 'PAL '. Format notes:
// docs/formats/pic.md.

#include "fmt/ChunkIO.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ma::fmt {

// mgBitmap format flags (mgBitmap+0x0c; MA 0x1fcf90 mgBitmap::Allocate).
namespace pic {
inline constexpr std::uint32_t kFormatMask = 0x7; // the uncompressed pixel format:
inline constexpr std::uint32_t kA8R8G8B8 = 0;
inline constexpr std::uint32_t kR5G6B5 = 1;
inline constexpr std::uint32_t kA1R5G5B5 = 2;
inline constexpr std::uint32_t kA4R4G4B4 = 3;
inline constexpr std::uint32_t kP8 = 4; // 8-bit palette indices
inline constexpr std::uint32_t kL8 = 5; // 8-bit luminance
inline constexpr std::uint32_t kX8R8G8B8 = 6;
inline constexpr std::uint32_t kZeroFill = 0x08;       // clear the pixels on allocation
inline constexpr std::uint32_t kSwizzled = 0x10;       // levels in the GPU's swizzled order
inline constexpr std::uint32_t kExternalMemory = 0x20; // pixels owned by the caller
inline constexpr std::uint32_t kExplicitSize = 0x40;   // the data size came from the file
inline constexpr std::uint32_t kDxtMask = 0x700;       // 0x100 DXT1 ... 0x500 DXT5
inline constexpr std::uint32_t kDxt1 = 0x100;
inline constexpr std::uint32_t kDxt2 = 0x200;
inline constexpr std::uint32_t kDxt3 = 0x300;
inline constexpr std::uint32_t kDxt4 = 0x400;
inline constexpr std::uint32_t kDxt5 = 0x500;
inline constexpr std::uint32_t kContiguous = 0x80000000; // GPU (contiguous) memory: every texture
} // namespace pic

struct PicImage {
    std::uint8_t version = 0;
    // The bitmap's flags: the file's 'flgs' (version 1: the pixel format
    // plus one), | kExplicitSize when 'mips' and 'size' were read, | the
    // caller's extra flags.
    std::uint32_t flags = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t levels = 1;        // mgBitmap+0x20: the 'mips' value, at least 1
    std::uint32_t pitch = 0;         // mgBitmap+0x18: bytes per row of level 0 as Allocate computes it
    std::uint32_t bytesPerPixel = 0; // mgBitmap+0x1c
    std::uint32_t dataSize = 0;      // mgBitmap+0x24: the allocation (the 'size' value when given)
    bool repitched = false;          // the rows were re-laid on a 64-byte pitch while loading
    std::vector<std::byte> bits;     // the pixel data in the GPU's layout
    // The palette (D3DCOLOR, 0xAARRGGBB), when the caller asked for one
    // (extra flags format P8) or read it with readPalette().
    std::vector<std::uint32_t> palette;

    std::uint32_t pixelFormat() const { return flags & pic::kFormatMask; }
    std::uint32_t dxt() const { return flags & pic::kDxtMask; }
    bool isDxt() const { return dxt() != 0; }
    bool isSwizzled() const { return (flags & pic::kSwizzled) != 0; }
};

// One mip level in the GPU's layout of `bits`.
struct PicLevel {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::size_t offset = 0;
    std::size_t size = 0;
};

// MA 0x1fcf90 mgBitmap::Allocate on a new bitmap (no explicit size): the
// pitch, bytes per pixel, level count and size its flags give, with that many
// bytes of pixels (zero here; the original leaves the heap's contents unless
// the flags have kZeroFill). The terrain's flat default heightfield is one.
PicImage allocatePic(std::uint32_t width, std::uint32_t height, std::uint32_t flags, std::uint32_t mips = 1);

// MA 0x1fd820 mgBitmap::LoadMGP: opens the chunk file and reads it.
// `extraFlags` is or-ed into the bitmap's flags as the callers do
// (pic::kContiguous for textures, 0 for bitmaps in world files); when its
// pixel format is P8 the palette chunk is read too.
std::optional<PicImage> readPic(std::span<const std::byte> file, std::uint32_t extraFlags = 0,
                                std::string* error = nullptr);
// MA 0x1fd2c0 mgBitmap::ReadMGP on an open chunk file.
std::optional<PicImage> readPic(ChunkReader& reader, std::uint32_t extraFlags = 0,
                                std::string* error = nullptr);

// MA 0x201650 mgPalette::ReadChunk: 'PAL ' with 'pver' (u8, not checked),
// 'nclr' (u32 count) and 'rgb ' (count D3DCOLORs). Entries already present
// are overwritten in place (a P8 bitmap allocates 256); otherwise `count` are
// made.
bool readPalette(ChunkReader& reader, std::vector<std::uint32_t>& entries, std::string* error = nullptr);

// MA 0x1fbd10: the Xbox D3DFORMAT for the flags (0x06 A8R8G8B8, 0x12
// LIN_A8R8G8B8, 0x0c DXT1, ...); 0 (D3DFMT_L8) for P8, L8 and anything else.
std::uint32_t picD3DFormat(std::uint32_t flags);

// The engine's texture format index (mgD3DTexture+0x34): the position of the
// D3DFORMAT in the table at MA 0x345c58 (MA 0x3ea70), 5 when it is not
// there. Indices 6..11 are the linear formats.
std::uint32_t engineTextureFormat(std::uint32_t d3dFormat);
inline constexpr std::uint32_t kEngineTextureFormats[19] = {0x06, 0x07, 0x27, 0x05, 0x02, 0x04, 0x12,
                                                            0x1e, 0x37, 0x11, 0x3d, 0x1d, 0x0c, 0x0e,
                                                            0x0e, 0x0f, 0x0f, 0x2a, 0x24};

// MA 0x1fca90 mgBitmap::BuildD3DTextureHeader: the D3DTexture resource
// header the engine registers over the pixels.
struct D3DTextureHeader {
    std::uint32_t common = 0;
    std::uint32_t data = 0;
    std::uint32_t lock = 0;
    std::uint32_t format = 0;
    std::uint32_t size = 0;
};
D3DTextureHeader picD3DHeader(const PicImage& image);

// The mip levels as the GPU finds them in `bits`: DXT levels of
// ceil(w/4) * ceil(h/4) blocks, swizzled levels of w * h texels, back to back;
// a linear bitmap has one level of pitch * height bytes.
std::vector<PicLevel> picLevels(const PicImage& image);

// One level unswizzled (or with the row padding removed) in its own pixel
// format, rows tightly packed: what an uncompressed upload needs. DXT levels
// come back as their blocks.
bool picLevelData(const PicImage& image, std::uint32_t level, std::vector<std::byte>& out,
                  std::string* error = nullptr);

// One level decoded to RGBA8 (width * height * 4 bytes, R first). P8 without
// a palette decodes as L8, as the engine hands such bitmaps to the GPU.
bool decodePicLevel(const PicImage& image, std::uint32_t level, std::vector<std::uint8_t>& rgba,
                    std::string* error = nullptr);

// "DXT1", "A8R8G8B8 swizzled", "R5G6B5 linear", ... for tools and messages.
std::string picFormatName(std::uint32_t flags);

// Uncompressed pixels (one row, tightly packed) in a PIC pixel format to RGBA8.
void picPixelsToRgba(std::uint32_t format, std::span<const std::byte> pixels, std::uint32_t count,
                     const std::vector<std::uint32_t>& palette, std::uint8_t* rgba);
std::uint32_t picBytesPerPixel(std::uint32_t format);

} // namespace ma::fmt
