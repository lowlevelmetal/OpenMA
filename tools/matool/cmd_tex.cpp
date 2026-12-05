// matool tex: describe a texture (a PIC bitmap, which the game names *.tif,
// or a .dds cube map) and optionally write one of its surfaces as PNG.
#include "Command.h"
#include "core/File.h"
#include "core/StringUtil.h"
#include "fmt/ChunkIO.h"
#include "fmt/DdsImage.h"
#include "fmt/PicImage.h"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <print>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

// The PNG writer, private to this file (static functions, so another
// command may compile its own copy).
#define STB_IMAGE_WRITE_STATIC
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include <stb_image_write.h>

namespace ma::tool {
namespace {

bool parseUint(std::string_view s, std::uint32_t& out) {
    const auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), out);
    return ec == std::errc{} && end == s.data() + s.size();
}

bool writePng(const char* path, std::uint32_t width, std::uint32_t height,
              const std::vector<std::uint8_t>& rgba) {
    std::vector<std::byte> png;
    const auto append = [](void* context, void* data, int size) {
        auto* out = static_cast<std::vector<std::byte>*>(context);
        const auto* bytes = static_cast<const std::byte*>(data);
        out->insert(out->end(), bytes, bytes + size);
    };
    if (!stbi_write_png_to_func(append, &png, static_cast<int>(width), static_cast<int>(height), 4,
                                rgba.data(), static_cast<int>(width * 4)))
        return false;
    return file::writeAtomic(str::toPath(path), png);
}

int describePic(const char* path, std::span<const std::byte> bytes, std::uint32_t level, const char* out) {
    std::string error;
    const auto image = fmt::readPic(bytes, fmt::pic::kContiguous, &error);
    if (!image) {
        std::println(stderr, "{}: {}", path, error);
        return 1;
    }
    const auto header = fmt::picD3DHeader(*image);
    std::println("{}: PIC version {}, {}x{}, {}, {} level{}", path, image->version, image->width,
                 image->height, fmt::picFormatName(image->flags), image->levels,
                 image->levels == 1 ? "" : "s");
    std::println("  flags {:#010x}, pitch {}, {} bytes of pixel data{}", image->flags, image->pitch,
                 image->bits.size(), image->repitched ? " (re-pitched to 64 bytes)" : "");
    std::println("  D3DFORMAT {:#04x} (engine format {}), Format {:#010x}, Size {:#010x}",
                 fmt::picD3DFormat(image->flags), fmt::engineTextureFormat(fmt::picD3DFormat(image->flags)),
                 header.format, header.size);
    for (const auto& lv : fmt::picLevels(*image))
        std::println("  level {}x{} at {:#x}, {} bytes", lv.width, lv.height, lv.offset, lv.size);
    if (!out)
        return 0;
    std::vector<std::uint8_t> rgba;
    if (!fmt::decodePicLevel(*image, level, rgba, &error)) {
        std::println(stderr, "{}: {}", path, error);
        return 1;
    }
    const auto lv = fmt::picLevels(*image)[level];
    if (!writePng(out, lv.width, lv.height, rgba)) {
        std::println(stderr, "{}: cannot write", out);
        return 1;
    }
    std::println("wrote level {} ({}x{}) to {}", level, lv.width, lv.height, out);
    return 0;
}

int describeDds(const char* path, std::span<const std::byte> bytes, std::uint32_t level, std::uint32_t face,
                const char* out) {
    std::string error;
    const auto dds = fmt::readDds(bytes, &error);
    if (!dds) {
        std::println(stderr, "{}: {}", path, error);
        return 1;
    }
    std::println("{}: DDS {}{}x{}, {}, {} level{}, {} face{}", path, dds->cube ? "cube map " : "", dds->width,
                 dds->height, fmt::ddsFormatName(dds->format), dds->levels, dds->levels == 1 ? "" : "s",
                 dds->faces, dds->faces == 1 ? "" : "s");
    if (!out)
        return 0;
    std::vector<std::uint8_t> rgba;
    if (!fmt::decodeDdsSurface(*dds, face, level, rgba, &error)) {
        std::println(stderr, "{}: {}", path, error);
        return 1;
    }
    const auto* s = dds->surface(face, level);
    if (!writePng(out, s->width, s->height, rgba)) {
        std::println(stderr, "{}: cannot write", out);
        return 1;
    }
    std::println("wrote face {} level {} ({}x{}) to {}", face, level, s->width, s->height, out);
    return 0;
}

int cmdTex(std::span<char* const> args) {
    std::vector<const char*> positional;
    std::uint32_t level = 0;
    std::uint32_t face = 0;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string_view arg = args[i];
        if ((arg == "--level" || arg == "--face") && i + 1 < args.size()) {
            if (!parseUint(args[++i], arg == "--level" ? level : face)) {
                std::println(stderr, "{}: not a number: {}", arg, args[i]);
                return 2;
            }
        } else {
            positional.push_back(args[i]);
        }
    }
    if (positional.empty() || positional.size() > 2) {
        std::println(stderr, "usage: matool tex <file.tif|file.dds> [<out.png>] [--level N] [--face N]");
        return 2;
    }
    const char* path = positional[0];
    const char* out = positional.size() == 2 ? positional[1] : nullptr;
    const auto file = OsFile::open(str::toPath(path));
    if (!file) {
        std::println(stderr, "{}: cannot open", path);
        return 1;
    }
    const auto bytes = file->readAll();
    if (bytes.size() >= 4 && loadLE<std::uint32_t>(bytes.data()) == fmt::fourcc("DDS "))
        return describeDds(path, bytes, level, face, out);
    return describePic(path, bytes, level, out);
}

const Registrar reg({"tex", "<file.tif|file.dds> [<out.png>] [--level N] [--face N]",
                     "describe a texture (PIC bitmap or DDS cube map), optionally as PNG", &cmdTex});

} // namespace
} // namespace ma::tool
