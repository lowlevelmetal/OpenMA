#pragma once

// DirectDraw Surface files: the game's environment cube maps (\Maps\*_env.dds,
// 11 distinct files), which the original hands to D3DX
// (D3DXCreateCubeTextureFromFileInMemoryEx in MA 0x343d0
// LoadCubeTextureFromFile). D3DX is replaced, not ported: this reader follows
// the DDS layout and the formats the retail files use (DXT1, DXT3, 32-bit
// A8R8G8B8, 16-bit R5G6B5) plus the other common 16-bit and 8-bit ones.
// Surfaces are standard DDS order: each face (+X, -X, +Y, -Y, +Z, -Z for a
// cube map) with its mip chain, linear rows, never swizzled.
//
// mission04_env.dds is 128x126, not square: the faces are decoded as stored.
// What D3DX made of it (it creates the cube from the file's width and filters
// each face into it, inferred from the D3DX documentation; whether the Xbox
// D3DX accepted it at all is open) is the renderer's business.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ma::fmt {

enum class DdsFormat : std::uint8_t {
    Dxt1,
    Dxt2,
    Dxt3,
    Dxt4,
    Dxt5,
    A8R8G8B8,
    X8R8G8B8,
    R5G6B5,
    A1R5G5B5,
    X1R5G5B5,
    A4R4G4B4,
    L8
};

struct DdsSurface {
    std::uint32_t face = 0;
    std::uint32_t level = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::size_t offset = 0; // into DdsImage::data
    std::size_t size = 0;
};

struct DdsImage {
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t levels = 1;
    std::uint32_t faces = 1;
    bool cube = false;
    DdsFormat format = DdsFormat::A8R8G8B8;
    std::vector<std::byte> data; // everything after the 128-byte header
    std::vector<DdsSurface> surfaces;

    bool isDxt() const { return format <= DdsFormat::Dxt5; }
    const DdsSurface* surface(std::uint32_t face, std::uint32_t level) const;
};

std::optional<DdsImage> readDds(std::span<const std::byte> file, std::string* error = nullptr);

// One surface decoded to RGBA8 (width * height * 4 bytes, R first).
bool decodeDdsSurface(const DdsImage& image, std::uint32_t face, std::uint32_t level,
                      std::vector<std::uint8_t>& rgba, std::string* error = nullptr);

const char* ddsFormatName(DdsFormat format);

} // namespace ma::fmt
