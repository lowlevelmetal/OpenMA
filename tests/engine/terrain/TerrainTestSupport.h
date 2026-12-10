#pragma once

// Shared by unit E13's tests: synthetic heightfields and a reference of the
// physics height sampler written from local/re/maps/world.md 2.4 (its own
// code, not the port's), so the port is checked against the description.

#include "core/Math.h"
#include "engine/terrain/Terrain.h"
#include "fmt/PicImage.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace ma::engine::terrain_test {

// An 8-bit bitmap of (n + 1) x (n + 1) samples on a 64-byte pitch; every
// padding byte is `padding`. sample(x, j) is bitmap row j (world row n - j).
inline fmt::PicImage makeHeightBitmap(std::int32_t n, const std::function<std::uint8_t(int, int)>& sample,
                                      std::uint8_t padding = 0xc8) {
    fmt::PicImage image;
    image.version = 2;
    image.flags = fmt::pic::kP8;
    image.width = static_cast<std::uint32_t>(n + 1);
    image.height = static_cast<std::uint32_t>(n + 1);
    image.bytesPerPixel = 1;
    image.pitch = (image.width + 0x3f) & ~0x3fu;
    image.dataSize = image.pitch * image.height;
    image.bits.assign(image.dataSize, static_cast<std::byte>(padding));
    for (int j = 0; j <= n; ++j)
        for (int x = 0; x <= n; ++x)
            image.bits[static_cast<std::size_t>(j) * image.pitch + static_cast<std::size_t>(x)] =
                static_cast<std::byte>(sample(x, j));
    return image;
}

// A terrain set up the way MATerrain::Activate does (world.md 2.2): lit,
// spacing, cell size, heights, the bitmap, then Initialize.
inline void setUpTerrain(Terrain& terrain, const fmt::PicImage& bitmap, float spacing = 8.0f,
                         std::int32_t cellVerts = 16, float minHeight = -20.0f, float maxHeight = 100.0f) {
    terrain.setLighting(true);
    terrain.setSampleSpacing(spacing);
    terrain.setCellVerts(cellVerts);
    terrain.setMinHeight(minHeight);
    terrain.setMaxHeight(maxHeight);
    terrain.setHeightBitmap(bitmap);
    terrain.initialize();
}

// The reference sampler: the bitmap read through world rows (world row z is
// bitmap row n - z; byte offsets may fall into the padding), the palette
// linear. Returns 0 outside [0, n-1) quads.
struct ReferenceField {
    const fmt::PicImage* bitmap = nullptr;
    std::int32_t n = 0;
    float spacing = 8.0f;
    float minHeight = -20.0f;
    float maxHeight = 100.0f;

    float palette(std::uint8_t i) const {
        const auto curve = static_cast<float>(static_cast<double>(i) / 255.0f);
        return static_cast<float>((static_cast<double>(maxHeight) - minHeight) * curve + minHeight);
    }
    std::uint8_t byteAt(std::int32_t worldRow, std::int32_t col) const {
        const std::int64_t offset =
            static_cast<std::int64_t>(n - worldRow) * bitmap->pitch + static_cast<std::int64_t>(col);
        return static_cast<std::uint8_t>(bitmap->bits[static_cast<std::size_t>(offset)]);
    }
    // The cell index of GetHeight: f - 0.5 plus 2^23 rounded to float; a
    // result below 2^23 (f in [0, 0.25)) is the index -1.
    static std::int32_t roundedIndex(float f) {
        const auto t = static_cast<float>(static_cast<double>(f) - 0.5 + 8388608.0);
        if (t < 8388608.0f)
            return -1;
        return static_cast<std::int32_t>(t - 8388608.0f);
    }
    float height(float x, float z) const {
        const auto fx = static_cast<float>(static_cast<double>(x) / spacing);
        const auto fz = static_cast<float>(static_cast<double>(z) / spacing);
        if (!(fx >= 0.0f && fx < static_cast<float>(n - 1) && fz >= 0.0f && fz < static_cast<float>(n - 1)))
            return 0.0f;
        const std::int32_t ix = roundedIndex(fx);
        const std::int32_t iz = roundedIndex(fz);
        const double tx = static_cast<double>(fx) - ix;
        const double tz = static_cast<double>(fz) - iz;
        const float h00 = palette(byteAt(iz, ix));
        const float h11 = palette(byteAt(iz + 1, ix + 1));
        float h10 = 0.0f;
        float h01 = 0.0f;
        if (tx > tz) {
            h10 = palette(byteAt(iz, ix + 1));
            const double mid = (static_cast<double>(h00) + h11) * 0.5;
            h01 = static_cast<float>(2.0 * (mid - h10) + h10);
        } else {
            h01 = palette(byteAt(iz + 1, ix));
            const double mid = (static_cast<double>(h00) + h11) * 0.5;
            h10 = static_cast<float>(2.0 * (mid - h01) + h01);
        }
        const auto a = static_cast<float>((static_cast<double>(h10) - h00) * tx + h00);
        const auto b = static_cast<float>((static_cast<double>(h11) - h01) * tx + h01);
        return static_cast<float>((static_cast<double>(b) - a) * tz + a);
    }
};

} // namespace ma::engine::terrain_test
