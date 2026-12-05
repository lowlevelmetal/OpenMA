#include "fmt/ChunkIO.h"
#include "fmt/Font.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace ma::fmt;

namespace {

// A font in the retail INI form: an empty first line, CRLF line ends,
// comments after the values.
const std::string_view kIniFont =
    "\r\n"
    "[fileinfo]\r\n"
    "file_version = 1.20\t\t; Current file version\r\n"
    "\r\n"
    "[mgFont]\r\n"
    "FontName  = Arial Reg\t\t; True type Family Name\r\n"
    "PointSize = 20\r\n"
    "Flags\t  = 0x00000001\r\n"
    "Width\t  = 20\r\n"
    "Height\t  = 23\r\n"
    "Ascent\t  = 19\r\n"
    "FirstChar = 0x0009\r\n"
    "LastChar  = 0x00ff\r\n"
    "BreakChar = 0x0020\r\n"
    "DefaultChar = 0x001f\r\n"
    "NumCodes  = 4\r\n"
    "Ranges\t  = 2\r\n"
    "NumPages  = 2\r\n"
    "material  = \"Test_01.tif\"\t; Name of texture file\r\n"
    "material  = \"Test_02.tif\"\r\n"
    "\r\n"
    "[GlyphRangeData]\r\n"
    "; Start, End, Length\r\n"
    "range\t  = 31, 33, 2\r\n"
    "range\t  = 65, 67, 2\r\n"
    "\r\n"
    "[GlyphData]\r\n"
    "glyph\t  = 0x001f, 0x0002, 2, 10, 3, 15, 2, 6, 10, 13, 0.4687500000, 0.1, 0.5, 0.2, 0\r\n"
    "glyph\t  = 0x0020, 0x0008, 0, 6, 0, 6, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0.0, 0\r\n"
    "glyph\t  = 0x0041, 0x0002, 0, 14, 0, 14, -1, 5, 15, 18, 0.25, 0.5, 0.375, 0.625, 1\r\n"
    "glyph\t  = 0x0042, 0x0002, 1, 11, 1, 13, 1, 5, 11, 18, 0.5, 0.5, 0.625, 0.625, 1\r\n";

std::span<const std::byte> bytesOf(std::string_view s) {
    return std::as_bytes(std::span(s.data(), s.size()));
}

std::string replaced(std::string_view text, std::string_view from, std::string_view to) {
    std::string out(text);
    const auto at = out.find(from);
    EXPECT_NE(at, std::string::npos) << from;
    if (at != std::string::npos)
        out.replace(at, from.size(), to);
    return out;
}

} // namespace

TEST(Font, LoadsTheIniForm) {
    // MA 0x7c260 mgFont::Load -> 0x7c060 LoadIni
    Font font;
    std::string error;
    ASSERT_TRUE(font.load(bytesOf(kIniFont), &error)) << error;
    EXPECT_FALSE(font.isBinary());
    EXPECT_EQ(font.fileVersion(), 1.2f);
    const FontHeader& h = font.header();
    EXPECT_EQ(std::string(h.name.data()), "Arial"); // FontName is scanned with %s
    EXPECT_EQ(h.pointSize, 20);
    EXPECT_EQ(h.flags, 1u);
    EXPECT_EQ(h.width, 20);
    EXPECT_EQ(h.height, 23);
    EXPECT_EQ(h.ascent, 19);
    EXPECT_EQ(h.firstChar, 9);
    EXPECT_EQ(h.lastChar, 0xff);
    EXPECT_EQ(h.breakChar, 0x20);
    EXPECT_EQ(h.defaultChar, 0x1f);
    EXPECT_EQ(h.numCodes, 4);
    EXPECT_EQ(h.numRanges, 2);
    EXPECT_EQ(h.numPages, 2);
    EXPECT_EQ(h.globalSpacing, 0);
    ASSERT_EQ(font.pages().size(), 2u);
    EXPECT_EQ(font.pages()[0], "Test_01.tif");
    EXPECT_EQ(font.pages()[1], "Test_02.tif");
    ASSERT_EQ(font.ranges().size(), 2u);
    EXPECT_EQ(font.ranges()[1].start, 65);
    EXPECT_EQ(font.ranges()[1].end, 67);
    EXPECT_EQ(font.ranges()[1].length, 2);

    const FontGlyph& a = font.glyphs()[2];
    EXPECT_EQ(a.code, 0x41);
    EXPECT_EQ(a.flags, 2);
    EXPECT_EQ(a.b, 14);
    EXPECT_EQ(a.xOffset, -1);
    EXPECT_EQ(a.height, 18);
    EXPECT_EQ(a.u1, 0.25f);
    EXPECT_EQ(a.v2, 0.625f);
    EXPECT_EQ(a.page, 1);
    EXPECT_EQ(font.glyphs()[0].u1, 0.46875f);
}

TEST(Font, GlyphsAreFoundThroughTheRanges) {
    // MA 0x7ab70: codes start..end-1 of each range take the next glyphs.
    Font font;
    ASSERT_TRUE(font.load(bytesOf(kIniFont)));
    ASSERT_NE(font.findGlyph(0x42), nullptr);
    EXPECT_EQ(font.findGlyph(0x42)->code, 0x42);
    EXPECT_EQ(font.findGlyph(0x20)->code, 0x20);
    // Codes in no range give the default glyph, looked up at load time.
    ASSERT_NE(font.defaultGlyph(), nullptr);
    EXPECT_EQ(font.defaultGlyph()->code, 0x1f);
    EXPECT_EQ(font.findGlyph(0x43), font.defaultGlyph());
    EXPECT_EQ(font.findGlyph(0x7000), font.defaultGlyph());
    ASSERT_NE(font.breakGlyph(), nullptr);
    EXPECT_EQ(font.breakGlyph()->code, 0x20);
}

TEST(Font, HeaderRangesAreChecked) {
    // MA 0x7bca0 mgFont::ParseHeader
    Font font;
    std::string error;
    EXPECT_FALSE(Font().load(bytesOf(replaced(kIniFont, "Ascent\t  = 19", "Ascent\t  = 25")), &error));
    EXPECT_NE(error.find("Ascent"), std::string::npos);
    EXPECT_FALSE(
        Font().load(bytesOf(replaced(kIniFont, "BreakChar = 0x0020", "BreakChar = 0x0005")), &error));
    EXPECT_FALSE(Font().load(bytesOf(replaced(kIniFont, "NumPages  = 2", "NumPages  = 257")), &error));
    EXPECT_FALSE(Font().load(bytesOf(replaced(kIniFont, "Ranges\t  = 2", "Ranges\t  = 0")), &error));
    EXPECT_FALSE(
        Font().load(bytesOf(replaced(kIniFont, "file_version = 1.20", "file_version = 0.9")), &error));
    // GlobalSpacing outside +-Width becomes 0; inside it is kept.
    Font spaced;
    ASSERT_TRUE(
        spaced.load(bytesOf(replaced(kIniFont, "PointSize = 20", "PointSize = 20\r\nGlobalSpacing = -3"))));
    EXPECT_EQ(spaced.header().globalSpacing, -3);
    Font wide;
    ASSERT_TRUE(
        wide.load(bytesOf(replaced(kIniFont, "PointSize = 20", "PointSize = 20\r\nGlobalSpacing = 21"))));
    EXPECT_EQ(wide.header().globalSpacing, 0);
    // A missing DefaultChar is 0x1f.
    Font noDefault;
    ASSERT_TRUE(noDefault.load(bytesOf(replaced(kIniFont, "DefaultChar = 0x001f\r\n", ""))));
    EXPECT_EQ(noDefault.header().defaultChar, 0x1f);
}

TEST(Font, MissingGlyphsOrPagesFail) {
    // ParseGlyphData wants NumCodes "glyph" lines, ParseIni NumPages "material" lines.
    std::string error;
    EXPECT_FALSE(Font().load(bytesOf(replaced(kIniFont, "NumCodes  = 4", "NumCodes  = 5")), &error));
    EXPECT_NE(error.find("glyph"), std::string::npos);
    EXPECT_FALSE(Font().load(bytesOf(replaced(kIniFont, "NumPages  = 2", "NumPages  = 3")), &error));
    EXPECT_NE(error.find("material"), std::string::npos);
    EXPECT_FALSE(
        Font().load(bytesOf(replaced(kIniFont, "range\t  = 65, 67, 2", "range\t  = 65, 67")), &error));
    // A font loads once.
    Font font;
    ASSERT_TRUE(font.load(bytesOf(kIniFont)));
    EXPECT_FALSE(font.load(bytesOf(kIniFont)));
}

TEST(Font, LoadsTheBinaryForm) {
    // MA 0x7b760 mgFont::LoadBinary (no retail font uses it).
    std::vector<std::byte> data(0x5c, std::byte{0});
    auto put16 = [&](std::size_t at, std::uint16_t v) {
        data[at] = static_cast<std::byte>(v & 0xFF);
        data[at + 1] = static_cast<std::byte>(v >> 8);
    };
    put16(0x04, 12);  // Width
    put16(0x06, 14);  // Height
    put16(0x0a, 2);   // NumCodes
    put16(0x0c, 'A'); // BreakChar
    put16(0x0e, 'B'); // DefaultChar
    put16(0x14, 3);   // NumPages
    put16(0x18, 1);   // Ranges
    std::memcpy(data.data() + 0x1c, "Bin", 3);
    std::vector<std::byte> ranges(8, std::byte{0});
    ranges[0] = std::byte{'A'};
    ranges[2] = std::byte{'C'};
    ranges[4] = std::byte{2};
    std::vector<std::byte> glyphs(2 * 40, std::byte{0});
    glyphs[2] = std::byte{'A'};
    glyphs[40 + 2] = std::byte{'B'};
    const auto top = fourcc("FONT");
    ChunkWriter w;
    w.writeValue(top, fourcc("ver "), 1.0f);
    w.writeChunk(top, fourcc("data"), data);
    const std::string_view name = "Pages";
    w.writeChunk(top, fourcc("tnam"), std::as_bytes(std::span(name.data(), name.size())));
    w.writeChunk(top, fourcc("rngs"), ranges);
    w.writeChunk(top, fourcc("glph"), glyphs);
    const auto file = w.finish();

    Font font;
    std::string error;
    ASSERT_TRUE(font.load(file, &error)) << error;
    EXPECT_TRUE(font.isBinary());
    EXPECT_EQ(std::string(font.header().name.data()), "Bin");
    ASSERT_EQ(font.pages().size(), 3u);
    EXPECT_EQ(font.pages()[0], "Pages_01.tif");
    EXPECT_EQ(font.pages()[2], "Pages_03.tif");
    EXPECT_EQ(font.findGlyph('B')->code, 'B');
    EXPECT_EQ(font.defaultGlyph()->code, 'B');
    EXPECT_EQ(font.breakGlyph()->code, 'A');
}
