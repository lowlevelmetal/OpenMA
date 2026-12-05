// The fmt readers over every distinct retail file of their formats (see
// RetailFiles.h for where the files come from). The expected counts are the
// census of the retail disc (local/re/maps/census.md, sections 3 and 4).
#include "RetailFiles.h"
#include "core/File.h"
#include "core/StringUtil.h"
#include "fmt/DdsImage.h"
#include "fmt/Font.h"
#include "fmt/IniFile.h"
#include "fmt/PicImage.h"
#include "fmt/Swizzle.h"
#include "fmt/TextTable.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <string>
#include <system_error>
#include <vector>

using namespace ma;
using namespace ma::fmt;

namespace {

// A file next to `dir` whose name matches without regard to case.
std::filesystem::path findBeside(const std::filesystem::path& dir, const std::string& name) {
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(dir, ec))
        if (str::iequals(str::fromPath(e.path().filename()), name))
            return e.path();
    return {};
}

// Mean absolute difference between level 1 and a 2x2 box filter of level 0,
// per channel. Small when both levels were laid out (unswizzled) right.
double mipMismatch(const std::vector<std::uint8_t>& l0, std::uint32_t w0, std::uint32_t h0,
                   const std::vector<std::uint8_t>& l1, std::uint32_t w1, std::uint32_t h1) {
    double sum = 0.0;
    std::size_t n = 0;
    for (std::uint32_t y = 0; y < h1 && y * 2 + 1 < h0; ++y) {
        for (std::uint32_t x = 0; x < w1 && x * 2 + 1 < w0; ++x) {
            for (int c = 0; c < 4; ++c) {
                const auto at = [&](std::uint32_t xx, std::uint32_t yy) {
                    return static_cast<int>(
                        l0[(std::size_t{yy} * w0 + xx) * 4 + static_cast<std::size_t>(c)]);
                };
                const int box = (at(x * 2, y * 2) + at(x * 2 + 1, y * 2) + at(x * 2, y * 2 + 1) +
                                 at(x * 2 + 1, y * 2 + 1) + 2) /
                                4;
                const int v = l1[(std::size_t{y} * w1 + x) * 4 + static_cast<std::size_t>(c)];
                sum += std::abs(box - v);
                ++n;
            }
        }
    }
    return n ? sum / static_cast<double>(n) : 0.0;
}

} // namespace

TEST(RetailPic, EveryDistinctTextureDecodes) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles({".tif"});
    EXPECT_EQ(files.size(), 1982u);
    std::map<std::string, int> formats;
    int swizzledChains = 0;
    double mismatch = 0.0;
    for (const auto& f : files) {
        SCOPED_TRACE(f.archive + ":" + f.path);
        const auto bytes = test::readRetailFile(f);
        ASSERT_EQ(bytes.size(), f.size);
        std::string error;
        const auto image = readPic(bytes, pic::kContiguous, &error);
        ASSERT_TRUE(image) << error;
        EXPECT_EQ(image->version, 2);
        EXPECT_FALSE(image->repitched);
        ++formats[picFormatName(image->flags)];

        // The data is exactly the levels the GPU reads, rounded up to 16 bytes.
        const auto levels = picLevels(*image);
        ASSERT_FALSE(levels.empty());
        std::size_t total = 0;
        for (const auto& level : levels)
            total += level.size;
        EXPECT_EQ((total + 15) & ~std::size_t{15}, image->bits.size());
        EXPECT_EQ(image->dataSize, image->bits.size());
        if (image->isSwizzled() || image->isDxt()) {
            EXPECT_TRUE(isPowerOfTwo(image->width) && isPowerOfTwo(image->height));
        } else {
            EXPECT_EQ(image->levels, 1u);
            EXPECT_EQ(image->pitch % 64, 0u);
        }

        std::vector<std::vector<std::uint8_t>> rgba(levels.size());
        for (std::uint32_t i = 0; i < levels.size(); ++i)
            ASSERT_TRUE(decodePicLevel(*image, i, rgba[i], &error)) << "level " << i << ": " << error;
        if (image->isSwizzled() && levels.size() > 1 && levels[0].width >= 8 && levels[0].height >= 8) {
            mismatch += mipMismatch(rgba[0], levels[0].width, levels[0].height, rgba[1], levels[1].width,
                                    levels[1].height);
            ++swizzledChains;
        }
    }
    // census.md 4.2: the formats of the distinct standalone textures.
    EXPECT_EQ(formats["DXT1"], 1245);
    EXPECT_EQ(formats["DXT3"], 196);
    EXPECT_EQ(formats["DXT5"], 175);
    EXPECT_EQ(formats["A8R8G8B8 swizzled"], 140);
    EXPECT_EQ(formats["A8R8G8B8 linear"], 52);
    EXPECT_EQ(formats["R5G6B5 swizzled"], 30);
    EXPECT_EQ(formats["R5G6B5 linear"], 115);
    EXPECT_EQ(formats["A4R4G4B4 swizzled"], 7);
    EXPECT_EQ(formats["A4R4G4B4 linear"], 22);
    EXPECT_EQ(formats.size(), 9u);
    // Unswizzled mip levels agree with each other: level 1 is close to a box
    // filter of level 0 (a wrong texel order would leave them unrelated).
    ASSERT_GT(swizzledChains, 0);
    EXPECT_LT(mismatch / swizzledChains, 2.0) << swizzledChains << " swizzled chains";
}

TEST(RetailDds, EveryDistinctCubeMapDecodes) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles({".dds"});
    EXPECT_EQ(files.size(), 11u);
    int nonSquare = 0;
    std::map<std::string, int> formats;
    for (const auto& f : files) {
        SCOPED_TRACE(f.archive + ":" + f.path);
        std::string error;
        const auto dds = readDds(test::readRetailFile(f), &error);
        ASSERT_TRUE(dds) << error;
        EXPECT_TRUE(dds->cube);
        EXPECT_EQ(dds->faces, 6u);
        EXPECT_EQ(dds->levels, 1u);
        ++formats[ddsFormatName(dds->format)];
        if (dds->width != dds->height) {
            ++nonSquare;
            EXPECT_EQ(dds->width, 128u);
            EXPECT_EQ(dds->height, 126u);
        }
        std::vector<std::uint8_t> rgba;
        for (std::uint32_t face = 0; face < 6; ++face)
            ASSERT_TRUE(decodeDdsSurface(*dds, face, 0, rgba, &error)) << error;
    }
    EXPECT_EQ(nonSquare, 1); // mission04_env.dds
    // census.md 4.11: DXT1 6, DXT3 2, 32-bit 2, 16-bit 1.
    EXPECT_EQ(formats["DXT1"], 6);
    EXPECT_EQ(formats["DXT3"], 2);
    EXPECT_EQ(formats["A8R8G8B8"] + formats["X8R8G8B8"], 2);
    EXPECT_EQ(formats["R5G6B5"] + formats["A1R5G5B5"] + formats["X1R5G5B5"] + formats["A4R4G4B4"], 1);
}

TEST(RetailText, EveryDistinctStringTableLoads) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles({".mgtext"});
    EXPECT_EQ(files.size(), 9u);
    for (const auto& f : files) {
        SCOPED_TRACE(f.archive + ":" + f.path);
        TextTable table;
        std::string error;
        ASSERT_TRUE(table.load(test::readRetailFile(f), &error)) << error;
        // FrontEnd 1,024 entries, Persistent 585, Credits 228.
        EXPECT_TRUE(table.count() == 1024 || table.count() == 585 || table.count() == 228) << table.count();
        for (const auto& e : table.entries()) {
            EXPECT_GE(e.id, table.firstId());
            EXPECT_LE(e.id, table.lastId());
        }
    }
}

TEST(RetailText, TheEnglishTablesAnswerLikeTheTextManager) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto dir = test::extractDir() / "text.mgf" / "Text" / "English";
    TextManager manager;
    for (const char* name : {"FrontEnd.mgText", "Persistent.mgText", "Credits.mgText"}) {
        const auto file = OsFile::open(dir / name);
        ASSERT_TRUE(file) << name;
        TextTable table;
        ASSERT_TRUE(table.load(file->readAll())) << name;
        manager.addTable(std::move(table));
    }
    // The three tables' ids do not overlap (FrontEnd 0..1023, Credits from
    // 0x4000, Persistent from 0x7c00), so every id answers with its own
    // string; ids in no table give L"NULL".
    EXPECT_EQ(manager.getString(0x3000), u"NULL");
    std::size_t entries = 0;
    for (const auto& table : manager.tables()) {
        for (const auto& e : table.entries()) {
            EXPECT_EQ(manager.getString(e.id), e.text) << e.id;
            ++entries;
        }
    }
    EXPECT_EQ(entries, 1024u + 585u + 228u);
}

TEST(RetailFont, EveryDistinctFontLoadsWithItsPages) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles({".mgfont"});
    EXPECT_EQ(files.size(), 15u);
    for (const auto& f : files) {
        SCOPED_TRACE(f.archive + ":" + f.path);
        Font font;
        std::string error;
        ASSERT_TRUE(font.load(test::readRetailFile(f), &error)) << error;
        EXPECT_FALSE(font.isBinary());
        EXPECT_EQ(font.fileVersion(), 1.2f);
        EXPECT_EQ(font.glyphs().size(), font.header().numCodes);
        ASSERT_NE(font.defaultGlyph(), nullptr);
        ASSERT_NE(font.breakGlyph(), nullptr);
        EXPECT_EQ(font.breakGlyph()->code, font.header().breakChar);
        // The ranges cover the glyphs in order: each glyph is found by its code.
        std::size_t covered = 0;
        for (const auto& r : font.ranges())
            covered += r.length;
        EXPECT_EQ(covered, font.glyphs().size());
        for (const auto& g : font.glyphs())
            EXPECT_EQ(font.findGlyph(g.code), &g) << "code " << g.code;
        // Its pages are PIC textures beside it.
        ASSERT_EQ(font.pages().size(), font.header().numPages);
        for (const auto& page : font.pages()) {
            const auto path = findBeside(f.file.parent_path(), page);
            ASSERT_FALSE(path.empty()) << page;
            const auto file = OsFile::open(path);
            ASSERT_TRUE(file);
            const auto image = readPic(file->readAll(), pic::kContiguous, &error);
            ASSERT_TRUE(image) << page << ": " << error;
            for (const auto& g : font.glyphs())
                EXPECT_LE(g.u2, 1.0f);
        }
    }
}

TEST(RetailIni, EveryDistinctTextFileParsesAndDropsWhatFollowsTheLastCarriageReturn) {
    MA_REQUIRE_EXTRACT_DIR();
    const auto files = test::distinctRetailFiles(
        {".mat", ".mesh", ".node", ".bv", ".mgfont", ".mgv", ".road", ".map", ".ini", ".txt"});
    EXPECT_GT(files.size(), 24000u);
    int unterminated = 0;
    int lostKeys = 0;
    for (const auto& f : files) {
        const auto bytes = test::readRetailFile(f);
        IniFile ini;
        ini.parse(bytes);
        // One record per carriage return; whatever follows the last is not
        // read (census.md 5.1).
        const auto crs = std::count(bytes.begin(), bytes.end(), std::byte{'\r'});
        ASSERT_EQ(ini.lines().size(), static_cast<std::size_t>(crs)) << f.path;
        std::size_t lastCr = bytes.size();
        for (std::size_t i = bytes.size(); i-- > 0;)
            if (bytes[i] == std::byte{'\r'}) {
                lastCr = i;
                break;
            }
        const std::size_t tail = lastCr == bytes.size() ? 0 : lastCr + 2;
        if (tail < bytes.size()) {
            const std::string rest(reinterpret_cast<const char*>(bytes.data()) + tail, bytes.size() - tail);
            if (str::iendsWith(f.path, ".mat") || str::iendsWith(f.path, ".node")) {
                ++unterminated;
                const auto eq = rest.find('=');
                if (eq != std::string::npos && eq < rest.find(';'))
                    ++lostKeys;
            }
        }
    }
    // 16 .mat and 2 .node files end without a CR. 12 .mat files lose a key
    // so (correct_shading 3, animRandomStart 7, base_mipmap_bias 2); the
    // others lose a comment or a commented-out key. (census.md 5.1 counts 13,
    // one of them a commented-out animRandomStart.)
    EXPECT_EQ(unterminated, 18);
    EXPECT_EQ(lostKeys, 12);
}
