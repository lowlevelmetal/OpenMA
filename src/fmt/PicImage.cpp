#include "fmt/PicImage.h"

#include "core/File.h"
#include "fmt/Dxt.h"
#include "fmt/Swizzle.h"

#include <algorithm>
#include <cstring>
#include <format>
#include <limits>

namespace ma::fmt {
namespace {

constexpr std::uint32_t kTagPic = fourcc("PIC ");
constexpr std::uint32_t kTagPal = fourcc("PAL ");

// More levels than any surface the GPU takes (4096 = 13 levels); a bigger
// 'mips' value is malformed (the original would loop for a very long time).
constexpr std::uint32_t kMaxLevels = 32;

bool fail(std::string* error, std::string message) {
    if (error)
        *error = std::move(message);
    return false;
}

std::optional<DxtFormat> dxtFormatOf(std::uint32_t dxt) {
    switch (dxt) {
    case pic::kDxt1:
        return DxtFormat::Dxt1;
    case pic::kDxt2:
    case pic::kDxt3:
        return DxtFormat::Dxt3;
    case pic::kDxt4:
    case pic::kDxt5:
        return DxtFormat::Dxt5;
    default:
        return std::nullopt;
    }
}

// MA 0x1fcf90 mgBitmap::Allocate: the pitch, bytes per pixel, level count
// and allocation size it derives from the dimensions and flags.
void allocate(PicImage& image, std::uint32_t width, std::uint32_t height, std::uint32_t flags,
              std::uint32_t explicitSize, std::uint32_t mips) {
    std::uint32_t bpp = 0;
    std::uint32_t pitch = 0;
    std::uint32_t size = 0;
    const std::uint32_t dxt = flags & pic::kDxtMask;
    if (dxt == 0) {
        bpp = picBytesPerPixel(flags & pic::kFormatMask);
        pitch = (bpp * width + 0x3f) & ~0x3fu;
        size = pitch * height;
    } else if (dxt == pic::kDxt1) {
        pitch = width * 2;
        bpp = 2;
        size = static_cast<std::uint32_t>(static_cast<std::int32_t>(width * height) / 2);
    } else if (dxt == pic::kDxt2 || dxt == pic::kDxt3 || dxt == pic::kDxt4 || dxt == pic::kDxt5) {
        bpp = 2;
        pitch = width * 4;
        size = width * height;
    }
    // (0x600 and 0x700 set none of them.)
    const std::uint32_t levels = static_cast<std::int32_t>(mips) < 1 ? 1 : mips;
    if ((flags & pic::kExplicitSize) == 0) {
        // The mip tail: each level a quarter of the previous, the tail
        // rounded up to 16 bytes.
        std::uint32_t tail = 0;
        std::uint8_t shift = 2;
        for (std::uint32_t i = 1; i < levels; ++i) {
            tail += size >> (shift & 0x1f);
            shift = static_cast<std::uint8_t>(shift + 2);
        }
        size += ((0u - tail) & 0xfu) + tail;
    }
    if ((flags & pic::kExplicitSize) != 0 && explicitSize != 0)
        size = explicitSize;
    image.flags = flags;
    image.width = width;
    image.height = height;
    image.levels = levels;
    image.pitch = pitch;
    image.bytesPerPixel = bpp;
    image.dataSize = size;
}

// MA 0x1f5bc0 Math::Log2OfPowerOfTwo: 0 for 0, 1 and anything not a power of two.
std::uint32_t log2OfPowerOfTwo(std::uint32_t v) {
    if (v == 0 || (v & (v - 1)) != 0 || v == 1)
        return 0;
    std::uint32_t n = 0;
    while ((1u << n) != v)
        ++n;
    return n;
}

std::uint8_t widen4(unsigned v) {
    return static_cast<std::uint8_t>(v * 17);
}
std::uint8_t widen5(unsigned v) {
    return static_cast<std::uint8_t>((v << 3) | (v >> 2));
}
std::uint8_t widen6(unsigned v) {
    return static_cast<std::uint8_t>((v << 2) | (v >> 4));
}

} // namespace

std::uint32_t picBytesPerPixel(std::uint32_t format) {
    switch (format & pic::kFormatMask) {
    case pic::kA8R8G8B8:
    case pic::kX8R8G8B8:
        return 4;
    case pic::kR5G6B5:
    case pic::kA1R5G5B5:
    case pic::kA4R4G4B4:
        return 2;
    case pic::kP8:
    case pic::kL8:
        return 1;
    default:
        return 0;
    }
}

PicImage allocatePic(std::uint32_t width, std::uint32_t height, std::uint32_t flags, std::uint32_t mips) {
    PicImage image;
    allocate(image, width, height, flags, 0, mips);
    image.bits.assign(image.dataSize, std::byte{0});
    return image;
}

std::optional<PicImage> readPic(std::span<const std::byte> file, std::uint32_t extraFlags,
                                std::string* error) {
    // MA 0x1fd820 mgBitmap::LoadMGP
    ChunkReader reader;
    if (!reader.open(file, error))
        return std::nullopt;
    return readPic(reader, extraFlags, error);
}

// MA 0x1fd2c0 mgBitmap::ReadMGP
std::optional<PicImage> readPic(ChunkReader& reader, std::uint32_t extraFlags, std::string* error) {
    if (!reader.openChunk(kTagPic)) {
        fail(error, "pic: no 'PIC ' chunk");
        return std::nullopt;
    }
    std::uint8_t version = 0;
    std::uint32_t flags = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::uint32_t mips = 0;
    std::uint32_t size = 0;
    // 'ver ' is looked for from the first child, the others each after the
    // previous one, so they must come in this order.
    const auto child = [&](const char (&tag)[5], bool fromStart, auto& value) {
        if (reader.findChunk(fourcc(tag), fromStart) && reader.readValue(value))
            return true;
        return fail(error, std::format("pic: no '{}' chunk where expected", tag));
    };
    if (!child("ver ", true, version) || !child("flgs", false, flags) || !child("wdth", false, width) ||
        !child("hgt ", false, height))
        return std::nullopt;
    if (version == 1) {
        // Version 1 files store the pixel format one lower.
        flags = (((flags & 7) + 1) | (flags & ~7u));
    } else if (version == 2 && reader.findChunk(fourcc("mips"), false) && reader.readValue(mips) &&
               reader.findChunk(fourcc("size"), false) && reader.readValue(size)) {
        flags |= pic::kExplicitSize;
    }
    if (!reader.findChunk(fourcc("bits"), false)) {
        fail(error, "pic: no 'bits' chunk where expected");
        return std::nullopt;
    }
    if (mips > kMaxLevels) {
        fail(error, std::format("pic: {} mip levels", mips));
        return std::nullopt;
    }
    // OpenMA: the original divides by the height below (a crash for 0) and
    // cannot load into caller memory without a buffer (flag 0x20).
    if (height == 0 || (static_cast<std::int32_t>(size) == std::numeric_limits<std::int32_t>::min() &&
                        static_cast<std::int32_t>(height) == -1)) {
        fail(error, std::format("pic: bad size {} for height {}", size, height));
        return std::nullopt;
    }
    const std::uint32_t allFlags = flags | extraFlags;
    if (allFlags & pic::kExternalMemory) {
        fail(error, "pic: flag 0x20 (external memory) set");
        return std::nullopt;
    }

    PicImage image;
    image.version = version;
    const auto rowBytes =
        static_cast<std::uint32_t>(static_cast<std::int32_t>(size) / static_cast<std::int32_t>(height));
    if ((rowBytes & 0x3f) == 0 || mips != 1 || (allFlags & pic::kDxtMask) != 0) {
        // The data goes straight into the bitmap: it is already laid out for
        // the GPU. (The original copies the whole payload into an allocation
        // of dataSize bytes, whatever their sizes.)
        allocate(image, width, height, allFlags, size, mips);
        const auto payload = reader.chunkData();
        if (!payload) {
            fail(error, "pic: unreadable 'bits' chunk");
            return std::nullopt;
        }
        image.bits.assign(payload->begin(), payload->end());
    } else {
        // MA 0x1fc670: rows of size / height bytes re-laid on a pitch rounded
        // up to 64 bytes, the padding zeroed. (No retail file needs it.)
        const std::uint32_t dstPitch = (rowBytes + 0x3f) & ~0x3fu;
        allocate(image, width, height, allFlags, dstPitch * height, mips);
        const auto payload = reader.chunkData();
        if (!payload) {
            fail(error, "pic: unreadable 'bits' chunk");
            return std::nullopt;
        }
        if (payload->size() < std::size_t{rowBytes} * height) {
            fail(error, std::format("pic: 'bits' holds {} bytes, rows need {}", payload->size(),
                                    std::size_t{rowBytes} * height));
            return std::nullopt;
        }
        image.bits.assign(std::size_t{dstPitch} * height, std::byte{0});
        for (std::uint32_t y = 0; y < height; ++y)
            std::memcpy(image.bits.data() + std::size_t{y} * dstPitch,
                        payload->data() + std::size_t{y} * rowBytes, rowBytes);
        image.repitched = true;
    }

    if ((extraFlags & pic::kFormatMask) == pic::kP8) {
        // The caller asked for a palettised bitmap: Allocate made a 256-entry
        // palette, which the 'PAL ' chunk fills. (When the result is not P8
        // the original has no palette to fill and crashes.)
        if (image.pixelFormat() != pic::kP8 || image.isDxt()) {
            fail(error, "pic: a palette was asked for, but the bitmap is not P8");
            return std::nullopt;
        }
        image.palette.assign(256, 0);
        if (!readPalette(reader, image.palette, error))
            return std::nullopt;
    }
    return image;
}

// MA 0x201650 mgPalette::ReadChunk
bool readPalette(ChunkReader& reader, std::vector<std::uint32_t>& entries, std::string* error) {
    std::uint8_t version = 0;
    std::uint32_t count = 0;
    if (!reader.openChunk(kTagPal))
        return fail(error, "pic: no 'PAL ' chunk");
    if (!reader.findChunk(fourcc("pver"), true) || !reader.readValue(version))
        return fail(error, "pic: no 'pver' chunk");
    if (!reader.findChunk(fourcc("nclr"), false) || !reader.readValue(count))
        return fail(error, "pic: no 'nclr' chunk");
    if (!reader.findChunk(fourcc("rgb "), true))
        return fail(error, "pic: no 'rgb ' chunk");
    // MA 0x2012f0: entries are made only when there are none yet.
    if (entries.empty())
        entries.assign(count, 0);
    if (entries.empty())
        return fail(error, "pic: palette of 0 colours");
    const auto payload = reader.chunkData();
    if (!payload)
        return fail(error, "pic: unreadable 'rgb ' chunk");
    // The original copies the whole payload over the entries; OpenMA copies
    // only what fits.
    const std::size_t n = std::min(entries.size(), payload->size() / 4);
    for (std::size_t i = 0; i < n; ++i)
        entries[i] = loadLE<std::uint32_t>(payload->data() + i * 4);
    return true;
}

// MA 0x1fbd10
std::uint32_t picD3DFormat(std::uint32_t flags) {
    switch (flags & pic::kDxtMask) {
    case 0:
        break;
    case pic::kDxt1:
        return 0x0c;
    case pic::kDxt2:
    case pic::kDxt3:
        return 0x0e;
    case pic::kDxt4:
    case pic::kDxt5:
        return 0x0f;
    default:
        return 0;
    }
    const bool swizzled = (flags & pic::kSwizzled) != 0;
    switch (flags & pic::kFormatMask) {
    case pic::kA8R8G8B8:
        return swizzled ? 0x06 : 0x12;
    case pic::kX8R8G8B8:
        return swizzled ? 0x07 : 0x1e;
    case pic::kR5G6B5:
        return swizzled ? 0x05 : 0x11;
    case pic::kA1R5G5B5:
        return swizzled ? 0x02 : 0x10;
    case pic::kA4R4G4B4:
        return swizzled ? 0x04 : 0x1d;
    default:
        return 0;
    }
}

// The lookup in MA 0x3ea70 mgD3DTexture::LoadMGP
std::uint32_t engineTextureFormat(std::uint32_t d3dFormat) {
    for (std::uint32_t i = 0; i < std::size(kEngineTextureFormats); ++i)
        if (kEngineTextureFormats[i] == d3dFormat)
            return i;
    return 5;
}

// MA 0x1fca90 mgBitmap::BuildD3DTextureHeader. (The original builds it only
// for bitmaps in contiguous memory, which every texture is.)
D3DTextureHeader picD3DHeader(const PicImage& image) {
    D3DTextureHeader header;
    header.common = 0x00840001;
    header.format = ((picD3DFormat(image.flags) | image.levels << 8) << 8) | 0x2a;
    if (!image.isSwizzled() && !image.isDxt()) {
        const auto pitch = static_cast<std::int32_t>(image.pitch);
        header.size = ((static_cast<std::uint32_t>(pitch / 64 - 1) * 0x1000 | (image.height - 1)) << 12) |
                      (image.width - 1);
    } else {
        header.format |= (log2OfPowerOfTwo(image.height) << 4 | log2OfPowerOfTwo(image.width)) << 20;
        header.size = 0;
    }
    return header;
}

std::vector<PicLevel> picLevels(const PicImage& image) {
    std::vector<PicLevel> levels;
    if (image.isDxt()) {
        const auto format = dxtFormatOf(image.dxt());
        if (!format)
            return levels;
        std::size_t offset = 0;
        for (std::uint32_t i = 0; i < image.levels && i < kMaxLevels; ++i) {
            PicLevel level;
            level.width = std::max<std::uint32_t>(1, image.width >> i);
            level.height = std::max<std::uint32_t>(1, image.height >> i);
            level.offset = offset;
            level.size = dxtSurfaceSize(*format, level.width, level.height);
            offset += level.size;
            levels.push_back(level);
        }
    } else if (image.isSwizzled()) {
        const std::uint32_t bpp = picBytesPerPixel(image.pixelFormat());
        if (bpp == 0)
            return levels;
        std::size_t offset = 0;
        for (std::uint32_t i = 0; i < image.levels && i < kMaxLevels; ++i) {
            PicLevel level;
            level.width = std::max<std::uint32_t>(1, image.width >> i);
            level.height = std::max<std::uint32_t>(1, image.height >> i);
            level.offset = offset;
            level.size = std::size_t{level.width} * level.height * bpp;
            offset += level.size;
            levels.push_back(level);
        }
    } else if (picBytesPerPixel(image.pixelFormat()) != 0) {
        // The GPU has no mip maps for linear textures.
        levels.push_back(PicLevel{image.width, image.height, 0, std::size_t{image.pitch} * image.height});
    }
    return levels;
}

bool picLevelData(const PicImage& image, std::uint32_t level, std::vector<std::byte>& out,
                  std::string* error) {
    const auto levels = picLevels(image);
    if (levels.empty())
        return fail(error, std::format("pic: unsupported format flags {:#x}", image.flags));
    if (level >= levels.size())
        return fail(error, std::format("pic: no level {} (the bitmap has {})", level, levels.size()));
    const PicLevel& lv = levels[level];
    if (lv.offset > image.bits.size() || lv.size > image.bits.size() - lv.offset)
        return fail(error, std::format("pic: level {} needs bytes {}..{}, the data has {}", level, lv.offset,
                                       lv.offset + lv.size, image.bits.size()));
    const auto data = std::span(image.bits).subspan(lv.offset, lv.size);
    if (image.isDxt()) {
        out.assign(data.begin(), data.end());
        return true;
    }
    const std::uint32_t bpp = picBytesPerPixel(image.pixelFormat());
    const std::size_t row = std::size_t{lv.width} * bpp;
    out.resize(row * lv.height);
    if (image.isSwizzled()) {
        if (!unswizzle(data, out, lv.width, lv.height, 1, bpp))
            return fail(error, std::format("pic: cannot unswizzle a {}x{} level", lv.width, lv.height));
        return true;
    }
    for (std::uint32_t y = 0; y < lv.height; ++y)
        std::memcpy(out.data() + y * row, data.data() + std::size_t{y} * image.pitch, row);
    return true;
}

bool decodePicLevel(const PicImage& image, std::uint32_t level, std::vector<std::uint8_t>& rgba,
                    std::string* error) {
    std::vector<std::byte> data;
    if (!picLevelData(image, level, data, error))
        return false;
    const PicLevel lv = picLevels(image)[level];
    rgba.assign(std::size_t{lv.width} * lv.height * 4, 0);
    if (image.isDxt())
        return decodeDxt(*dxtFormatOf(image.dxt()), data, lv.width, lv.height, rgba) ||
               fail(error, "pic: short DXT level");
    picPixelsToRgba(image.pixelFormat(), data, lv.width * lv.height, image.palette, rgba.data());
    return true;
}

std::string picFormatName(std::uint32_t flags) {
    static constexpr const char* kDxt[8] = {"",     "DXT1", "DXT2",      "DXT3",
                                            "DXT4", "DXT5", "DXT 0x600", "DXT 0x700"};
    static constexpr const char* kPixel[8] = {"A8R8G8B8", "R5G6B5", "A1R5G5B5", "A4R4G4B4",
                                              "P8",       "L8",     "X8R8G8B8", "format 7"};
    if (flags & pic::kDxtMask)
        return kDxt[(flags & pic::kDxtMask) >> 8];
    return std::format("{} {}", kPixel[flags & pic::kFormatMask],
                       (flags & pic::kSwizzled) ? "swizzled" : "linear");
}

void picPixelsToRgba(std::uint32_t format, std::span<const std::byte> pixels, std::uint32_t count,
                     const std::vector<std::uint32_t>& palette, std::uint8_t* rgba) {
    const std::uint32_t bpp = picBytesPerPixel(format);
    if (bpp == 0 || pixels.size() < std::size_t{count} * bpp) {
        std::memset(rgba, 0, std::size_t{count} * 4);
        return;
    }
    for (std::uint32_t i = 0; i < count; ++i) {
        const std::byte* p = pixels.data() + std::size_t{i} * bpp;
        std::uint8_t* o = rgba + std::size_t{i} * 4;
        switch (format & pic::kFormatMask) {
        case pic::kA8R8G8B8:
        case pic::kX8R8G8B8: {
            const auto v = loadLE<std::uint32_t>(p);
            o[0] = static_cast<std::uint8_t>(v >> 16);
            o[1] = static_cast<std::uint8_t>(v >> 8);
            o[2] = static_cast<std::uint8_t>(v);
            o[3] = (format & pic::kFormatMask) == pic::kX8R8G8B8 ? 255 : static_cast<std::uint8_t>(v >> 24);
            break;
        }
        case pic::kR5G6B5: {
            const auto v = loadLE<std::uint16_t>(p);
            o[0] = widen5((v >> 11) & 0x1f);
            o[1] = widen6((v >> 5) & 0x3f);
            o[2] = widen5(v & 0x1f);
            o[3] = 255;
            break;
        }
        case pic::kA1R5G5B5: {
            const auto v = loadLE<std::uint16_t>(p);
            o[0] = widen5((v >> 10) & 0x1f);
            o[1] = widen5((v >> 5) & 0x1f);
            o[2] = widen5(v & 0x1f);
            o[3] = (v & 0x8000) ? 255 : 0;
            break;
        }
        case pic::kA4R4G4B4: {
            const auto v = loadLE<std::uint16_t>(p);
            o[0] = widen4((v >> 8) & 0xf);
            o[1] = widen4((v >> 4) & 0xf);
            o[2] = widen4(v & 0xf);
            o[3] = widen4((v >> 12) & 0xf);
            break;
        }
        case pic::kP8: {
            const auto index = std::to_integer<std::uint8_t>(*p);
            if (!palette.empty()) {
                const std::uint32_t c = index < palette.size() ? palette[index] : 0;
                o[0] = static_cast<std::uint8_t>(c >> 16);
                o[1] = static_cast<std::uint8_t>(c >> 8);
                o[2] = static_cast<std::uint8_t>(c);
                o[3] = static_cast<std::uint8_t>(c >> 24);
                break;
            }
            [[fallthrough]];
        }
        case pic::kL8: {
            const auto l = std::to_integer<std::uint8_t>(*p);
            o[0] = o[1] = o[2] = l;
            o[3] = 255;
            break;
        }
        default:
            break;
        }
    }
}

} // namespace ma::fmt
