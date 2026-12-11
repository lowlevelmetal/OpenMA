#pragma once

// Shared by unit G17's tests: synthetic PIC files (the chunk layout of the
// engine's writer, MA 0x001fb980 mgBitmap::WriteMGP: ver, flgs, wdth, hgt,
// mips, size, bits; version 2 as the level files store them) for the height
// field and the zone layers.

#include "fmt/ChunkIO.h"
#include "fmt/PicImage.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace ma::game::terrain_test {

inline std::vector<std::byte> makePicFile(std::uint32_t flags, std::uint32_t width, std::uint32_t height,
                                          const std::vector<std::byte>& bits) {
    const auto pic = fmt::fourcc("PIC ");
    fmt::ChunkWriter w;
    w.writeValue(pic, fmt::fourcc("ver "), std::uint8_t{2});
    w.writeValue(pic, fmt::fourcc("flgs"), flags);
    w.writeValue(pic, fmt::fourcc("wdth"), width);
    w.writeValue(pic, fmt::fourcc("hgt "), height);
    w.writeValue(pic, fmt::fourcc("mips"), std::uint32_t{1});
    w.writeValue(pic, fmt::fourcc("size"), static_cast<std::uint32_t>(bits.size()));
    w.writeChunk(pic, fmt::fourcc("bits"), bits);
    return w.finish();
}

// An 8-bit (L8) height field of size x size samples on a 64-byte pitch.
inline std::vector<std::byte> makeHeightField(std::uint32_t size,
                                              const std::function<std::uint8_t(int, int)>& at) {
    const std::uint32_t pitch = (size + 0x3f) & ~0x3fu;
    std::vector<std::byte> bits(static_cast<std::size_t>(pitch) * size, std::byte{0});
    for (std::uint32_t j = 0; j < size; ++j)
        for (std::uint32_t x = 0; x < size; ++x)
            bits[static_cast<std::size_t>(j) * pitch + x] =
                static_cast<std::byte>(at(static_cast<int>(x), static_cast<int>(j)));
    return makePicFile(fmt::pic::kL8, size, size, bits);
}

// A 16-bit (A4R4G4B4) zone bitmap of width x height pixels, linear, on a
// 64-byte pitch; `at(x, y)` gives each pixel.
inline std::vector<std::byte> makeZoneBitmap(std::uint32_t width, std::uint32_t height,
                                             const std::function<std::uint16_t(int, int)>& at) {
    const std::uint32_t pitch = (2 * width + 0x3f) & ~0x3fu;
    std::vector<std::byte> bits(static_cast<std::size_t>(pitch) * height, std::byte{0});
    for (std::uint32_t y = 0; y < height; ++y)
        for (std::uint32_t x = 0; x < width; ++x) {
            const std::uint16_t v = at(static_cast<int>(x), static_cast<int>(y));
            const std::size_t o = static_cast<std::size_t>(y) * pitch + 2 * static_cast<std::size_t>(x);
            bits[o] = static_cast<std::byte>(v & 0xff);
            bits[o + 1] = static_cast<std::byte>(v >> 8);
        }
    return makePicFile(fmt::pic::kA4R4G4B4, width, height, bits);
}

} // namespace ma::game::terrain_test
