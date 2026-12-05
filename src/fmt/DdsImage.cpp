#include "fmt/DdsImage.h"

#include "core/File.h"
#include "fmt/ChunkIO.h"
#include "fmt/Dxt.h"
#include "fmt/PicImage.h"

#include <algorithm>
#include <format>

namespace ma::fmt {
namespace {

constexpr std::size_t kHeaderSize = 128; // "DDS " + the 124-byte surface description

// DDSURFACEDESC2 / DDPIXELFORMAT flags.
constexpr std::uint32_t kFlagMipCount = 0x20000;
constexpr std::uint32_t kPfAlphaPixels = 0x1;
constexpr std::uint32_t kPfFourCC = 0x4;
constexpr std::uint32_t kPfRgb = 0x40;
constexpr std::uint32_t kPfLuminance = 0x20000;
constexpr std::uint32_t kCaps2Cubemap = 0x200;

bool fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

std::uint32_t bytesPerPixel(DdsFormat format) {
    switch (format) {
    case DdsFormat::A8R8G8B8:
    case DdsFormat::X8R8G8B8:
        return 4;
    case DdsFormat::R5G6B5:
    case DdsFormat::A1R5G5B5:
    case DdsFormat::X1R5G5B5:
    case DdsFormat::A4R4G4B4:
        return 2;
    case DdsFormat::L8:
        return 1;
    default:
        return 0;
    }
}

DxtFormat dxtOf(DdsFormat format) {
    switch (format) {
    case DdsFormat::Dxt1:
        return DxtFormat::Dxt1;
    case DdsFormat::Dxt2:
    case DdsFormat::Dxt3:
        return DxtFormat::Dxt3;
    default:
        return DxtFormat::Dxt5;
    }
}

std::optional<DdsFormat> formatOf(std::uint32_t pfFlags, std::uint32_t fourCC, std::uint32_t bits,
                                  std::uint32_t r, std::uint32_t g, std::uint32_t b, std::uint32_t a) {
    if (pfFlags & kPfFourCC) {
        if (fourCC == fourcc("DXT1"))
            return DdsFormat::Dxt1;
        if (fourCC == fourcc("DXT2"))
            return DdsFormat::Dxt2;
        if (fourCC == fourcc("DXT3"))
            return DdsFormat::Dxt3;
        if (fourCC == fourcc("DXT4"))
            return DdsFormat::Dxt4;
        if (fourCC == fourcc("DXT5"))
            return DdsFormat::Dxt5;
        return std::nullopt;
    }
    const bool alpha = (pfFlags & kPfAlphaPixels) != 0;
    if (pfFlags & kPfRgb) {
        if (bits == 32 && r == 0xff0000 && g == 0xff00 && b == 0xff)
            return alpha && a == 0xff000000u ? DdsFormat::A8R8G8B8 : DdsFormat::X8R8G8B8;
        if (bits == 16 && r == 0xf800 && g == 0x7e0 && b == 0x1f)
            return DdsFormat::R5G6B5;
        if (bits == 16 && r == 0x7c00 && g == 0x3e0 && b == 0x1f)
            return alpha && a == 0x8000 ? DdsFormat::A1R5G5B5 : DdsFormat::X1R5G5B5;
        if (bits == 16 && r == 0xf00 && g == 0xf0 && b == 0xf)
            return DdsFormat::A4R4G4B4;
    }
    if ((pfFlags & kPfLuminance) && bits == 8)
        return DdsFormat::L8;
    return std::nullopt;
}

} // namespace

const char* ddsFormatName(DdsFormat format) {
    switch (format) {
    case DdsFormat::Dxt1:
        return "DXT1";
    case DdsFormat::Dxt2:
        return "DXT2";
    case DdsFormat::Dxt3:
        return "DXT3";
    case DdsFormat::Dxt4:
        return "DXT4";
    case DdsFormat::Dxt5:
        return "DXT5";
    case DdsFormat::A8R8G8B8:
        return "A8R8G8B8";
    case DdsFormat::X8R8G8B8:
        return "X8R8G8B8";
    case DdsFormat::R5G6B5:
        return "R5G6B5";
    case DdsFormat::A1R5G5B5:
        return "A1R5G5B5";
    case DdsFormat::X1R5G5B5:
        return "X1R5G5B5";
    case DdsFormat::A4R4G4B4:
        return "A4R4G4B4";
    case DdsFormat::L8:
        return "L8";
    }
    return "?";
}

const DdsSurface* DdsImage::surface(std::uint32_t face, std::uint32_t level) const {
    for (const auto& s : surfaces)
        if (s.face == face && s.level == level)
            return &s;
    return nullptr;
}

std::optional<DdsImage> readDds(std::span<const std::byte> file, std::string* error) {
    if (file.size() < kHeaderSize || loadLE<std::uint32_t>(file.data()) != fourcc("DDS ") ||
        loadLE<std::uint32_t>(file.data() + 4) != 124) {
        fail(error, "dds: no DDS header");
        return std::nullopt;
    }
    auto u32 = [&](std::size_t offset) { return loadLE<std::uint32_t>(file.data() + offset); };
    DdsImage image;
    const std::uint32_t flags = u32(8);
    image.height = u32(12);
    image.width = u32(16);
    image.levels = (flags & kFlagMipCount) && u32(28) > 0 ? u32(28) : 1;
    const auto format = formatOf(u32(80), u32(84), u32(88), u32(92), u32(96), u32(100), u32(104));
    if (!format) {
        fail(error, std::format("dds: unsupported pixel format (flags {:#x}, fourcc {:#x}, {} bits)", u32(80),
                                u32(84), u32(88)));
        return std::nullopt;
    }
    image.format = *format;
    const std::uint32_t caps2 = u32(112);
    image.cube = (caps2 & kCaps2Cubemap) != 0;
    if (image.width == 0 || image.height == 0 || image.width > 16384 || image.height > 16384 ||
        image.levels > 32) {
        fail(error, std::format("dds: bad dimensions {}x{} with {} levels", image.width, image.height,
                                image.levels));
        return std::nullopt;
    }
    std::vector<std::uint32_t> faces;
    if (image.cube) {
        // Faces present: caps2 0x400 (+X) ... 0x8000 (-Z).
        for (std::uint32_t f = 0; f < 6; ++f)
            if (caps2 & (0x400u << f))
                faces.push_back(f);
    } else {
        faces.push_back(0);
    }
    image.faces = static_cast<std::uint32_t>(faces.size());
    image.data.assign(file.begin() + kHeaderSize, file.end());

    std::size_t offset = 0;
    for (const std::uint32_t face : faces) {
        for (std::uint32_t level = 0; level < image.levels; ++level) {
            DdsSurface s;
            s.face = face;
            s.level = level;
            s.width = std::max<std::uint32_t>(1, image.width >> level);
            s.height = std::max<std::uint32_t>(1, image.height >> level);
            s.offset = offset;
            s.size = image.isDxt() ? dxtSurfaceSize(dxtOf(image.format), s.width, s.height)
                                   : std::size_t{s.width} * s.height * bytesPerPixel(image.format);
            offset += s.size;
            image.surfaces.push_back(s);
        }
    }
    if (offset > image.data.size()) {
        fail(error, std::format("dds: {} bytes of surfaces, the file holds {}", offset, image.data.size()));
        return std::nullopt;
    }
    return image;
}

bool decodeDdsSurface(const DdsImage& image, std::uint32_t face, std::uint32_t level,
                      std::vector<std::uint8_t>& rgba, std::string* error) {
    const DdsSurface* s = image.surface(face, level);
    if (!s)
        return fail(error, std::format("dds: no surface for face {} level {}", face, level));
    const auto data = std::span(image.data).subspan(s->offset, s->size);
    rgba.assign(std::size_t{s->width} * s->height * 4, 0);
    if (image.isDxt())
        return decodeDxt(dxtOf(image.format), data, s->width, s->height, rgba) ||
               fail(error, "dds: short surface");
    std::uint32_t picFormat = pic::kA8R8G8B8;
    switch (image.format) {
    case DdsFormat::X8R8G8B8:
        picFormat = pic::kX8R8G8B8;
        break;
    case DdsFormat::R5G6B5:
        picFormat = pic::kR5G6B5;
        break;
    case DdsFormat::A1R5G5B5:
    case DdsFormat::X1R5G5B5:
        picFormat = pic::kA1R5G5B5;
        break;
    case DdsFormat::A4R4G4B4:
        picFormat = pic::kA4R4G4B4;
        break;
    case DdsFormat::L8:
        picFormat = pic::kL8;
        break;
    default:
        break;
    }
    picPixelsToRgba(picFormat, data, s->width * s->height, {}, rgba.data());
    if (image.format == DdsFormat::X1R5G5B5)
        for (std::size_t i = 3; i < rgba.size(); i += 4)
            rgba[i] = 255;
    return true;
}

} // namespace ma::fmt
