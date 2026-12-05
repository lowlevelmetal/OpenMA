#include "fmt/ChunkIO.h"
#include "fmt/DdsImage.h"
#include "fmt/PicImage.h"
#include "fmt/Swizzle.h"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <vector>

using namespace ma::fmt;

namespace {

struct PicSpec {
    std::uint8_t version = 2;
    std::uint32_t flags = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    std::optional<std::uint32_t> mips;
    std::optional<std::uint32_t> size;
    std::vector<std::byte> bits;
    std::vector<std::uint32_t> palette; // written as a 'PAL ' chunk when not empty
};

// A PIC file as the engine's writer lays it out (MA 0x1fb980
// mgBitmap::WriteMGP: ver, flgs, wdth, hgt, mips, size, bits).
std::vector<std::byte> makePic(const PicSpec& s) {
    const auto pic = fourcc("PIC ");
    ChunkWriter w;
    w.writeValue(pic, fourcc("ver "), s.version);
    w.writeValue(pic, fourcc("flgs"), s.flags);
    w.writeValue(pic, fourcc("wdth"), s.width);
    w.writeValue(pic, fourcc("hgt "), s.height);
    if (s.mips)
        w.writeValue(pic, fourcc("mips"), *s.mips);
    if (s.size)
        w.writeValue(pic, fourcc("size"), *s.size);
    w.writeChunk(pic, fourcc("bits"), s.bits);
    if (!s.palette.empty()) {
        const auto pal = fourcc("PAL ");
        w.writeValue(pal, fourcc("pver"), std::uint8_t{1});
        w.writeValue(pal, fourcc("nclr"), static_cast<std::uint32_t>(s.palette.size()));
        w.writeChunk(pal, fourcc("rgb "), std::as_bytes(std::span(s.palette)));
    }
    return w.finish();
}

std::vector<std::byte> u16Bytes(const std::vector<std::uint16_t>& v) {
    const auto b = std::as_bytes(std::span(v));
    return {b.begin(), b.end()};
}

std::vector<std::byte> u32Bytes(const std::vector<std::uint32_t>& v) {
    const auto b = std::as_bytes(std::span(v));
    return {b.begin(), b.end()};
}

std::array<std::uint8_t, 4> pixel(const std::vector<std::uint8_t>& rgba, std::uint32_t width, std::uint32_t x,
                                  std::uint32_t y) {
    const std::size_t at = (std::size_t{y} * width + x) * 4;
    return {rgba[at], rgba[at + 1], rgba[at + 2], rgba[at + 3]};
}

} // namespace

TEST(Pic, Dxt1WithMipLevels) {
    // MA 0x1fd2c0 mgBitmap::ReadMGP + 0x1fcf90 Allocate
    PicSpec s;
    s.flags = pic::kDxt1;
    s.width = 64;
    s.height = 64;
    s.mips = 3;
    s.size = 2048 + 512 + 128;
    s.bits.assign(*s.size, std::byte{0});
    // Level 2 (16x16, 16 blocks) is solid red: c0 = 0xF800, indices 0.
    for (std::size_t b = 0; b < 16; ++b) {
        s.bits[2560 + b * 8 + 0] = std::byte{0x00};
        s.bits[2560 + b * 8 + 1] = std::byte{0xF8};
    }
    std::string error;
    const auto image = readPic(makePic(s), pic::kContiguous, &error);
    ASSERT_TRUE(image) << error;
    EXPECT_EQ(image->version, 2);
    EXPECT_EQ(image->flags, pic::kDxt1 | pic::kExplicitSize | pic::kContiguous);
    EXPECT_EQ(image->levels, 3u);
    EXPECT_EQ(image->pitch, 128u);
    EXPECT_EQ(image->bytesPerPixel, 2u);
    EXPECT_EQ(image->dataSize, 2688u);
    EXPECT_FALSE(image->repitched);
    EXPECT_EQ(picFormatName(image->flags), "DXT1");

    const auto levels = picLevels(*image);
    ASSERT_EQ(levels.size(), 3u);
    EXPECT_EQ(levels[1].offset, 2048u);
    EXPECT_EQ(levels[1].width, 32u);
    EXPECT_EQ(levels[2].offset, 2560u);
    EXPECT_EQ(levels[2].size, 128u);

    std::vector<std::uint8_t> rgba;
    ASSERT_TRUE(decodePicLevel(*image, 2, rgba, &error)) << error;
    ASSERT_EQ(rgba.size(), 16u * 16u * 4u);
    EXPECT_EQ(pixel(rgba, 16, 7, 9), (std::array<std::uint8_t, 4>{255, 0, 0, 255}));
    EXPECT_FALSE(decodePicLevel(*image, 3, rgba));

    // MA 0x1fbd10 and 0x1fca90 mgBitmap::BuildD3DTextureHeader
    EXPECT_EQ(picD3DFormat(image->flags), 0x0cu);
    EXPECT_EQ(engineTextureFormat(0x0c), 12u);
    const auto header = picD3DHeader(*image);
    EXPECT_EQ(header.common, 0x00840001u);
    EXPECT_EQ(header.format, 0x06630c2au); // log2 sizes 6/6, 3 levels, DXT1, 0x2a
    EXPECT_EQ(header.size, 0u);
}

TEST(Pic, SwizzledA8R8G8B8) {
    // 16x4, texel (x, y) = 0xAARRGGBB with R = x, G = y.
    std::vector<std::uint32_t> linear(64);
    for (std::uint32_t y = 0; y < 4; ++y)
        for (std::uint32_t x = 0; x < 16; ++x)
            linear[y * 16 + x] = 0x80000000u | (x << 16) | (y << 8) | 0x33u;
    PicSpec s;
    s.flags = pic::kA8R8G8B8 | pic::kSwizzled;
    s.width = 16;
    s.height = 4;
    s.mips = 1;
    s.size = 256;
    s.bits.resize(256);
    ASSERT_TRUE(swizzle(std::as_bytes(std::span(linear)), s.bits, 16, 4, 1, 4));
    const auto image = readPic(makePic(s), pic::kContiguous);
    ASSERT_TRUE(image);
    EXPECT_TRUE(image->isSwizzled());
    EXPECT_FALSE(image->repitched);
    EXPECT_EQ(picFormatName(image->flags), "A8R8G8B8 swizzled");
    std::vector<std::uint8_t> rgba;
    ASSERT_TRUE(decodePicLevel(*image, 0, rgba));
    for (std::uint32_t y = 0; y < 4; ++y)
        for (std::uint32_t x = 0; x < 16; ++x)
            EXPECT_EQ(pixel(rgba, 16, x, y),
                      (std::array<std::uint8_t, 4>{static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y),
                                                   0x33, 0x80}));
    EXPECT_EQ(picD3DFormat(image->flags), 0x06u);
    EXPECT_EQ(picD3DHeader(*image).format, 0x0241062au); // log2 h 2, log2 w 4
}

TEST(Pic, SwizzledLevelsOfAChainAreEachSwizzledOnTheirOwn) {
    // 8x8 R5G6B5 with 4 levels (8x8, 4x4, 2x2, 1x1) back to back; each level
    // holds its level number in every texel.
    PicSpec s;
    s.flags = pic::kR5G6B5 | pic::kSwizzled;
    s.width = 8;
    s.height = 8;
    s.mips = 4;
    s.size = 176; // (128 + 32 + 8 + 2) rounded up to 16
    s.bits.assign(176, std::byte{0});
    std::size_t at = 0;
    for (std::uint32_t level = 0; level < 4; ++level) {
        const std::uint32_t edge = 8u >> level;
        for (std::uint32_t i = 0; i < edge * edge; ++i)
            s.bits[at + i * 2] = static_cast<std::byte>(level + 1);
        at += std::size_t{edge} * edge * 2;
    }
    const auto image = readPic(makePic(s), pic::kContiguous);
    ASSERT_TRUE(image);
    const auto levels = picLevels(*image);
    ASSERT_EQ(levels.size(), 4u);
    EXPECT_EQ(levels[3].offset, 168u);
    EXPECT_EQ(levels[3].width, 1u);
    for (std::uint32_t level = 0; level < 4; ++level) {
        std::vector<std::byte> data;
        ASSERT_TRUE(picLevelData(*image, level, data));
        EXPECT_EQ(data.size(), std::size_t{levels[level].width} * levels[level].height * 2);
        for (std::size_t i = 0; i < data.size(); i += 2)
            EXPECT_EQ(data[i], static_cast<std::byte>(level + 1));
    }
}

TEST(Pic, LinearRowsOnA64BytePitch) {
    // 10x3 R5G6B5: 20 bytes of texels per 64-byte row.
    std::vector<std::uint16_t> rows(32 * 3, 0);
    for (std::uint32_t y = 0; y < 3; ++y)
        for (std::uint32_t x = 0; x < 10; ++x)
            rows[y * 32 + x] = y == 1 ? 0x07E0 : 0xF800;
    PicSpec s;
    s.flags = pic::kR5G6B5;
    s.width = 10;
    s.height = 3;
    s.mips = 1;
    s.size = 192;
    s.bits = u16Bytes(rows);
    const auto image = readPic(makePic(s), pic::kContiguous);
    ASSERT_TRUE(image);
    EXPECT_EQ(image->pitch, 64u);
    EXPECT_FALSE(image->repitched);
    const auto levels = picLevels(*image);
    ASSERT_EQ(levels.size(), 1u);
    EXPECT_EQ(levels[0].size, 192u);
    std::vector<std::byte> tight;
    ASSERT_TRUE(picLevelData(*image, 0, tight));
    EXPECT_EQ(tight.size(), 60u);
    std::vector<std::uint8_t> rgba;
    ASSERT_TRUE(decodePicLevel(*image, 0, rgba));
    EXPECT_EQ(pixel(rgba, 10, 9, 0), (std::array<std::uint8_t, 4>{255, 0, 0, 255}));
    EXPECT_EQ(pixel(rgba, 10, 0, 1), (std::array<std::uint8_t, 4>{0, 255, 0, 255}));
    EXPECT_EQ(picD3DFormat(image->flags), 0x11u);
    const auto header = picD3DHeader(*image);
    EXPECT_EQ(header.format, 0x0001112au);
    EXPECT_EQ(header.size, 0x00002009u); // pitch 64 -> 0, height - 1 = 2, width - 1 = 9
}

TEST(Pic, RowsOffTheGpuPitchAreRepitched) {
    // MA 0x1fc670: size / height not a multiple of 64 in a single-level
    // uncompressed bitmap.
    std::vector<std::uint16_t> rows(10 * 3);
    for (std::size_t i = 0; i < rows.size(); ++i)
        rows[i] = static_cast<std::uint16_t>(i);
    PicSpec s;
    s.flags = pic::kA4R4G4B4;
    s.width = 10;
    s.height = 3;
    s.mips = 1;
    s.size = 60;
    s.bits = u16Bytes(rows);
    const auto image = readPic(makePic(s), pic::kContiguous);
    ASSERT_TRUE(image);
    EXPECT_TRUE(image->repitched);
    EXPECT_EQ(image->pitch, 64u);
    EXPECT_EQ(image->dataSize, 192u);
    ASSERT_EQ(image->bits.size(), 192u);
    std::uint16_t v = 0;
    std::memcpy(&v, image->bits.data() + 64 + 2, 2);
    EXPECT_EQ(v, 11u);
    EXPECT_EQ(image->bits[64 - 1], std::byte{0}); // the padding is cleared
}

TEST(Pic, VersionOneStoresTheFormatOneLower) {
    PicSpec s;
    s.version = 1;
    s.flags = 0; // read as 1, R5G6B5
    s.width = 4;
    s.height = 4;
    s.bits.assign(256, std::byte{0});
    const auto image = readPic(makePic(s), pic::kContiguous);
    ASSERT_TRUE(image);
    EXPECT_EQ(image->pixelFormat(), pic::kR5G6B5);
    EXPECT_EQ(image->flags & pic::kExplicitSize, 0u);
    // Without 'size' the allocation is pitch * height plus the mip tail.
    EXPECT_EQ(image->dataSize, 256u);
}

TEST(Pic, OtherVersionsReadNeitherMipsNorSize) {
    // Only version 2 looks for 'mips' and 'size'; otherwise Allocate sizes
    // the data from the dimensions (no flag 0x40).
    PicSpec s;
    s.version = 3;
    s.flags = pic::kDxt5;
    s.width = 8;
    s.height = 8;
    s.mips = 2;
    s.size = 80;
    s.bits.assign(80, std::byte{0});
    const auto image = readPic(makePic(s));
    ASSERT_TRUE(image);
    EXPECT_EQ(image->levels, 1u);
    EXPECT_EQ(image->flags & pic::kExplicitSize, 0u);
    EXPECT_EQ(image->dataSize, 64u);
}

TEST(Pic, VersionTwoWithoutSizeLosesTheBits) {
    // A failed search for 'size' leaves the walk at the end of the chunk, so
    // 'bits' is not found after it (the original fails the same way).
    PicSpec s;
    s.flags = pic::kDxt1;
    s.width = 8;
    s.height = 8;
    s.mips = 1;
    s.bits.assign(32, std::byte{0});
    std::string error;
    EXPECT_FALSE(readPic(makePic(s), 0, &error));
    EXPECT_NE(error.find("bits"), std::string::npos);
}

TEST(Pic, PalettisedBitmapsReadThePaletteChunk) {
    // MA 0x201650 mgPalette::ReadChunk, read when the caller asks for P8.
    std::vector<std::uint8_t> indices(64 * 2, 0);
    indices[0] = 1;
    indices[64 + 3] = 255;
    PicSpec s;
    s.flags = pic::kP8;
    s.width = 4;
    s.height = 2;
    s.mips = 1;
    s.size = 128;
    s.bits.assign(reinterpret_cast<const std::byte*>(indices.data()),
                  reinterpret_cast<const std::byte*>(indices.data()) + indices.size());
    s.palette.assign(256, 0xFF000000u);
    s.palette[1] = 0x80112233u;
    s.palette[255] = 0xFFFFFFFFu;
    const auto file = makePic(s);

    std::string error;
    const auto withPalette = readPic(file, pic::kP8, &error);
    ASSERT_TRUE(withPalette) << error;
    ASSERT_EQ(withPalette->palette.size(), 256u);
    std::vector<std::uint8_t> rgba;
    ASSERT_TRUE(decodePicLevel(*withPalette, 0, rgba));
    EXPECT_EQ(pixel(rgba, 4, 0, 0), (std::array<std::uint8_t, 4>{0x11, 0x22, 0x33, 0x80}));
    EXPECT_EQ(pixel(rgba, 4, 3, 1), (std::array<std::uint8_t, 4>{255, 255, 255, 255}));
    EXPECT_EQ(pixel(rgba, 4, 1, 0), (std::array<std::uint8_t, 4>{0, 0, 0, 255}));

    // Without the request the palette is not read; the indices decode as L8.
    const auto plain = readPic(file, pic::kContiguous);
    ASSERT_TRUE(plain);
    EXPECT_TRUE(plain->palette.empty());
    ASSERT_TRUE(decodePicLevel(*plain, 0, rgba));
    EXPECT_EQ(pixel(rgba, 4, 0, 0), (std::array<std::uint8_t, 4>{1, 1, 1, 255}));
}

TEST(Pic, ChildrenMustComeInTheReadersOrder) {
    // 'flgs' is looked for after 'ver ': a file with them swapped fails.
    const auto pic = fourcc("PIC ");
    ChunkWriter w;
    w.writeValue(pic, fourcc("flgs"), std::uint32_t{0});
    w.writeValue(pic, fourcc("ver "), std::uint8_t{2});
    w.writeValue(pic, fourcc("wdth"), std::uint32_t{4});
    w.writeValue(pic, fourcc("hgt "), std::uint32_t{4});
    w.writeChunk(pic, fourcc("bits"), std::vector<std::byte>(256));
    std::string error;
    EXPECT_FALSE(readPic(w.finish(), 0, &error));
    EXPECT_NE(error.find("flgs"), std::string::npos);
}

TEST(Pic, MalformedFilesFail) {
    std::string error;
    EXPECT_FALSE(readPic(std::vector<std::byte>(16), 0, &error));
    ChunkWriter w;
    w.writeValue(fourcc("TEXT"), fourcc("ver "), 1.0f);
    EXPECT_FALSE(readPic(w.finish(), 0, &error));
    EXPECT_NE(error.find("PIC "), std::string::npos);

    // A zero height (the original divides by it).
    PicSpec s;
    s.flags = pic::kA8R8G8B8;
    s.width = 4;
    s.height = 0;
    s.mips = 1;
    s.size = 64;
    s.bits.assign(64, std::byte{0});
    EXPECT_FALSE(readPic(makePic(s)));

    // Fewer bytes than the levels need: reading works, decoding fails.
    s.width = 8;
    s.height = 8;
    s.flags = pic::kDxt1;
    s.size = 32;
    s.bits.assign(16, std::byte{0});
    const auto image = readPic(makePic(s));
    ASSERT_TRUE(image);
    std::vector<std::uint8_t> rgba;
    EXPECT_FALSE(decodePicLevel(*image, 0, rgba, &error));
}

TEST(Pic, EngineFormatTable) {
    // The table at MA 0x345c58, looked up by MA 0x3ea70 mgD3DTexture::LoadMGP.
    EXPECT_EQ(engineTextureFormat(0x06), 0u);
    EXPECT_EQ(engineTextureFormat(0x05), 3u);
    EXPECT_EQ(engineTextureFormat(0x12), 6u);
    EXPECT_EQ(engineTextureFormat(0x11), 9u);
    EXPECT_EQ(engineTextureFormat(0x1d), 11u);
    EXPECT_EQ(engineTextureFormat(0x0e), 13u);
    EXPECT_EQ(engineTextureFormat(0x0f), 15u);
    EXPECT_EQ(engineTextureFormat(0x99), 5u);
    // 0x1fbd10 for the uncompressed formats.
    EXPECT_EQ(picD3DFormat(pic::kA1R5G5B5), 0x10u);
    EXPECT_EQ(picD3DFormat(pic::kA1R5G5B5 | pic::kSwizzled), 0x02u);
    EXPECT_EQ(picD3DFormat(pic::kX8R8G8B8 | pic::kSwizzled), 0x07u);
    EXPECT_EQ(picD3DFormat(pic::kA4R4G4B4), 0x1du);
    EXPECT_EQ(picD3DFormat(pic::kL8), 0u);
    EXPECT_EQ(picD3DFormat(pic::kDxt2), 0x0eu);
    EXPECT_EQ(picD3DFormat(pic::kDxt4), 0x0fu);
}

TEST(Dds, ReadsAndDecodesACubeMap) {
    // A 4x4 DXT1 cube with all six faces, each a solid colour.
    std::vector<std::byte> file(128, std::byte{0});
    auto put = [&](std::size_t at, std::uint32_t v) {
        for (int i = 0; i < 4; ++i)
            file[at + static_cast<std::size_t>(i)] = static_cast<std::byte>((v >> (8 * i)) & 0xFF);
    };
    put(0, fourcc("DDS "));
    put(4, 124);
    put(8, 0x1007);
    put(12, 4); // height
    put(16, 4); // width
    put(76, 32);
    put(80, 0x4); // DDPF_FOURCC
    put(84, fourcc("DXT1"));
    put(108, 0x1008);
    put(112, 0xFE00);
    const std::uint16_t colours[6] = {0xF800, 0x07E0, 0x001F, 0xFFFF, 0xF81F, 0x0000};
    for (const auto c : colours) {
        const std::byte block[8] = {static_cast<std::byte>(c & 0xFF), static_cast<std::byte>(c >> 8)};
        file.insert(file.end(), block, block + 8);
    }
    std::string error;
    const auto dds = readDds(file, &error);
    ASSERT_TRUE(dds) << error;
    EXPECT_TRUE(dds->cube);
    EXPECT_EQ(dds->faces, 6u);
    EXPECT_EQ(dds->format, DdsFormat::Dxt1);
    std::vector<std::uint8_t> rgba;
    ASSERT_TRUE(decodeDdsSurface(*dds, 2, 0, rgba, &error)) << error;
    EXPECT_EQ(pixel(rgba, 4, 3, 3), (std::array<std::uint8_t, 4>{0, 0, 255, 255}));
    ASSERT_TRUE(decodeDdsSurface(*dds, 4, 0, rgba));
    EXPECT_EQ(pixel(rgba, 4, 0, 0), (std::array<std::uint8_t, 4>{255, 0, 255, 255}));
    EXPECT_FALSE(decodeDdsSurface(*dds, 6, 0, rgba));

    // Truncated surfaces are refused.
    file.resize(file.size() - 1);
    EXPECT_FALSE(readDds(file));
    EXPECT_FALSE(readDds(std::span(file).first(100)));
}

TEST(Dds, UncompressedRgb) {
    std::vector<std::byte> file(128, std::byte{0});
    auto put = [&](std::size_t at, std::uint32_t v) {
        for (int i = 0; i < 4; ++i)
            file[at + static_cast<std::size_t>(i)] = static_cast<std::byte>((v >> (8 * i)) & 0xFF);
    };
    put(0, fourcc("DDS "));
    put(4, 124);
    put(12, 1);
    put(16, 2);
    put(80, 0x40); // DDPF_RGB, no alpha
    put(88, 32);
    put(92, 0xFF0000);
    put(96, 0xFF00);
    put(100, 0xFF);
    const auto px = u32Bytes({0x00102030u, 0xFFA0B0C0u});
    file.insert(file.end(), px.begin(), px.end());
    const auto dds = readDds(file);
    ASSERT_TRUE(dds);
    EXPECT_FALSE(dds->cube);
    EXPECT_EQ(dds->format, DdsFormat::X8R8G8B8);
    std::vector<std::uint8_t> rgba;
    ASSERT_TRUE(decodeDdsSurface(*dds, 0, 0, rgba));
    EXPECT_EQ(pixel(rgba, 2, 0, 0), (std::array<std::uint8_t, 4>{0x10, 0x20, 0x30, 255}));
    EXPECT_EQ(pixel(rgba, 2, 1, 0), (std::array<std::uint8_t, 4>{0xA0, 0xB0, 0xC0, 255}));
}
