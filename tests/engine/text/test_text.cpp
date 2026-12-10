// Unit E06's text classes on synthetic data: the resource registry and
// FindOrLoadByCrc (MA 0x001ff670), the text and font managers (MA
// 0x0021c690-0x0021cb90), the text tables (MA 0x0021cc50-0x0021d290), the
// font resource (MA 0x0007b570-0x0007c370) and the text layout of the
// TextWriter functions (MA 0x0007abd0-0x0007c450).
#include "TestData.h"
#include "core/File.h"
#include "engine/core/ResourceCache.h"
#include "engine/text/TextManager.h"
#include "engine/text/TextTable.h"
#include "engine/text/TextWriter.h"
#include "engine/text/mgFont.h"
#include "fmt/ChunkIO.h"
#include "vfs/FileManager.h"
#include "vfs/XdvdfsImage.h"

#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

void appendU32(std::vector<std::byte>& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<std::byte>((v >> (8 * i)) & 0xFF));
}

// A .mgText file (docs/formats/mgtext.md).
std::vector<std::byte> textFile(std::uint32_t firstId, std::uint32_t lastId,
                                const std::vector<std::pair<std::uint32_t, std::u16string>>& entries) {
    std::vector<std::byte> data;
    appendU32(data, static_cast<std::uint32_t>(entries.size()));
    appendU32(data, firstId);
    appendU32(data, lastId);
    appendU32(data, 0x10);
    auto offset = static_cast<std::uint32_t>(0x10 + entries.size() * 8);
    for (const auto& [id, text] : entries) {
        appendU32(data, id);
        appendU32(data, offset);
        offset += static_cast<std::uint32_t>((text.size() + 1) * 2);
    }
    for (const auto& entry : entries) {
        for (const char16_t c : entry.second) {
            data.push_back(static_cast<std::byte>(c & 0xFF));
            data.push_back(static_cast<std::byte>(c >> 8));
        }
        data.push_back(std::byte{0});
        data.push_back(std::byte{0});
    }
    const auto top = fmt::fourcc("TEXT");
    fmt::ChunkWriter w;
    w.writeValue(top, fmt::fourcc("ver "), 1.0f);
    w.writeChunk(top, fmt::fourcc("data"), data);
    return w.finish();
}

// A font in the INI form without pages: 'A' and 'B' 10 wide, the space 4,
// '-' 6, the default glyph (0x1f) 8; height 12, spacing 1.
const std::string_view kFont =
    "\r\n"
    "[fileinfo]\r\n"
    "file_version = 1.20\r\n"
    "\r\n"
    "[mgFont]\r\n"
    "FontName  = Test\r\n"
    "PointSize = 12\r\n"
    "Flags     = 0x00000001\r\n"
    "Width     = 10\r\n"
    "Height    = 12\r\n"
    "Ascent    = 10\r\n"
    "FirstChar = 0x001f\r\n"
    "LastChar  = 0x0042\r\n"
    "BreakChar = 0x0020\r\n"
    "DefaultChar = 0x001f\r\n"
    "GlobalSpacing = 1\r\n"
    "NumCodes  = 5\r\n"
    "Ranges    = 3\r\n"
    "NumPages  = 0\r\n"
    "\r\n"
    "[GlyphRangeData]\r\n"
    "range     = 31, 33, 2\r\n"
    "range     = 45, 46, 1\r\n"
    "range     = 65, 67, 2\r\n"
    "\r\n"
    "[GlyphData]\r\n"
    "glyph     = 0x001f, 0x0002, 0, 8, 0, 8, 0, 0, 8, 12, 0.0, 0.0, 0.1, 0.1, 0\r\n"
    "glyph     = 0x0020, 0x0008, 0, 4, 0, 4, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0.0, 0\r\n"
    "glyph     = 0x002d, 0x0002, 0, 6, 0, 6, 0, 3, 6, 2, 0.1, 0.1, 0.2, 0.2, 0\r\n"
    "glyph     = 0x0041, 0x0002, 0, 10, 0, 10, 1, 2, 9, 10, 0.2, 0.2, 0.3, 0.3, 0\r\n"
    "glyph     = 0x0042, 0x0002, 0, 10, 0, 10, 1, 2, 9, 10, 0.3, 0.3, 0.4, 0.4, 0\r\n";

std::vector<std::byte> fontFile() {
    return test::bytesOf(kFont);
}

// A file manager with one package, D:\test.mgf, holding `files`.
std::unique_ptr<vfs::FileManager> filesWith(const std::vector<test::MgfFile>& files) {
    auto manager = std::make_unique<vfs::FileManager>();
    auto image = vfs::XdvdfsImage::openImage(
        std::make_shared<MemoryFile>(test::makeXdvdfsImage({{"test.mgf", test::makeMgfArchive(files)}})),
        "test");
    EXPECT_TRUE(image);
    manager->mapDrive('D', image);
    EXPECT_TRUE(manager->addPackage("D:\\test.mgf"));
    return manager;
}

std::unique_ptr<vfs::FileManager> standardFiles() {
    const auto english = textFile(10, 20, {{10, u"Ten"}, {12, u"Twelve"}});
    const auto german = textFile(10, 20, {{10, u"Zehn"}});
    const auto extra = textFile(100, 101, {{100, u"Hundred"}, {12, u"Shadowed"}});
    return filesWith({{"\\Text\\English\\FrontEnd.mgText", english},
                      {"\\Text\\German\\FrontEnd.mgText", german},
                      {"\\Text\\English\\Extra.mgText", extra},
                      {"\\Text\\Japanese\\FrontEnd.mgText", english},
                      {"\\Fonts\\English\\Test.mgFont", fontFile()}});
}

std::unique_ptr<mgFont> testFont() {
    fmt::Font parsed;
    std::string error;
    EXPECT_TRUE(parsed.load(fontFile(), &error)) << error;
    auto font = std::make_unique<mgFont>(nullptr);
    font->setFont(std::move(parsed));
    return font;
}

} // namespace

// MA 0x0021c900 TextManager::LoadTable, 0x0021c700 GetString: the tables of
// the language's folder, looked up in load order, "NULL" for an unknown id.
TEST(TextManager, LoadsTablesOfItsLanguageAndLooksUpInOrder) {
    auto files = standardFiles();
    {
        TextManager text;
        text.setFileManager(files.get());
        EXPECT_EQ(text.language(), 1);
        TextTable* frontEnd = nullptr;
        ASSERT_TRUE(text.loadTable("anything\\FrontEnd.mgText", &frontEnd));
        ASSERT_NE(frontEnd, nullptr);
        EXPECT_EQ(frontEnd->name(), "FrontEnd.mgText");
        EXPECT_EQ(frontEnd->refCount(), 1);
        TextTable* extra = nullptr;
        ASSERT_TRUE(text.loadTable("Extra.mgText", &extra));
        EXPECT_EQ(std::u16string_view(text.getString(10)), u"Ten");
        EXPECT_EQ(std::u16string_view(text.getString(12)), u"Twelve"); // the first table wins
        EXPECT_EQ(std::u16string_view(text.getString(100)), u"Hundred");
        EXPECT_EQ(std::u16string_view(text.getString(11)), u"NULL");
        EXPECT_EQ(text.resources().size(), 2u);
        EXPECT_EQ(files->currentDirectory().get(), "\\"); // both folders popped
        EXPECT_FALSE(text.loadTable("", &extra));
        EXPECT_FALSE(text.loadTable("Missing.mgText", &extra));
    }
    // The managers delete their tables, which leave the registry.
    EXPECT_EQ(resource_registry::size(), 0u);
}

// MA 0x0021ca10: 1..4 only; MA 0x00201200 the folder names.
TEST(TextManager, SetLanguageTakesOneToFour) {
    TextManager text;
    EXPECT_FALSE(text.setLanguage(0));
    EXPECT_FALSE(text.setLanguage(5));
    EXPECT_TRUE(text.setLanguage(3));
    EXPECT_EQ(text.language(), 3);
    EXPECT_STREQ(languageFolder(1), "English");
    EXPECT_STREQ(languageFolder(2), "Japanese");
    EXPECT_STREQ(languageFolder(3), "German");
    EXPECT_STREQ(languageFolder(4), "French");
    EXPECT_STREQ(languageFolder(0), "Undefined");
}

// MA 0x001ff670 ResourceCache::FindOrLoadByCrc: a file whose content is
// loaded already, by any cache, is that resource again (found, not added to
// the second manager's list), with one more reference.
TEST(TextManager, IdenticalContentSharesOneResource) {
    auto files = standardFiles();
    TextManager english;
    english.setFileManager(files.get());
    TextManager japanese;
    japanese.setFileManager(files.get());
    ASSERT_TRUE(japanese.setLanguage(2));
    TextTable* first = nullptr;
    ASSERT_TRUE(english.loadTable("FrontEnd.mgText", &first));
    TextTable* second = nullptr;
    ASSERT_TRUE(japanese.loadTable("FrontEnd.mgText", &second));
    EXPECT_EQ(first, second);
    EXPECT_EQ(first->refCount(), 2);
    EXPECT_EQ(japanese.resources().size(), 0u);
    EXPECT_EQ(std::u16string_view(japanese.getString(10)), u"NULL"); // not on its list
    // Loading again finds it too, and does not list it twice.
    TextTable* again = nullptr;
    ASSERT_TRUE(english.loadTable("FrontEnd.mgText", &again));
    EXPECT_EQ(english.resources().size(), 1u);
    EXPECT_EQ(again->refCount(), 3);
    // A German table differs.
    TextManager german;
    german.setFileManager(files.get());
    ASSERT_TRUE(german.setLanguage(3));
    TextTable* zehn = nullptr;
    ASSERT_TRUE(german.loadTable("FrontEnd.mgText", &zehn));
    EXPECT_NE(zehn, first);
    EXPECT_EQ(std::u16string_view(german.getString(10)), u"Zehn");
}

// MA 0x0021c740 and 0x0021cc50: every string of every table in file order
// until the callback stops.
TEST(TextManager, ForEachStringVisitsInOrder) {
    auto files = standardFiles();
    TextManager text;
    text.setFileManager(files.get());
    TextTable* table = nullptr;
    ASSERT_TRUE(text.loadTable("FrontEnd.mgText", &table));
    ASSERT_TRUE(text.loadTable("Extra.mgText", &table));
    std::vector<std::uint32_t> ids;
    text.forEachString(
        [](std::uint32_t id, std::u16string_view, void* context) {
            static_cast<std::vector<std::uint32_t>*>(context)->push_back(id);
            return true;
        },
        &ids);
    EXPECT_EQ(ids, (std::vector<std::uint32_t>{10, 12, 100, 12}));
    EXPECT_FALSE(table->forEach(nullptr, nullptr));
}

// MA 0x0021cf80: a loaded table refuses a second load; MA 0x0021d150
// empties it.
TEST(TextTable, LoadsOnceAndUnloads) {
    auto files = standardFiles();
    TextManager text;
    text.setFileManager(files.get());
    TextTable* table = nullptr;
    ASSERT_TRUE(text.loadTable("FrontEnd.mgText", &table));
    files->currentDirectory().push("Text\\English");
    EXPECT_FALSE(table->loadResource("FrontEnd.mgText"));
    files->currentDirectory().pop();
    EXPECT_TRUE(table->unload());
    EXPECT_FALSE(table->loaded());
    EXPECT_EQ(table->find(10), nullptr);
}

// MA 0x0021cb90 FontManager::LoadFont: Fonts\<language>\<name>, or the path
// as it is.
TEST(FontManager, LoadsFontsFromTheLanguageFolder) {
    auto files = standardFiles();
    FontManager fonts;
    fonts.setFileManager(files.get());
    mgFont* font = nullptr;
    ASSERT_TRUE(fonts.loadFont("\\fonts\\Test.mgfont", &font, false));
    ASSERT_NE(font, nullptr);
    EXPECT_EQ(font->lineHeight(), 12);
    EXPECT_EQ(font->pageCount(), 0u);
    EXPECT_EQ(files->currentDirectory().get(), "\\");
    mgFont* same = nullptr;
    ASSERT_TRUE(fonts.loadFont("\\Fonts\\English\\Test.mgFont", &same, true));
    EXPECT_EQ(same, font);
    EXPECT_EQ(fonts.resources().size(), 1u);
    EXPECT_FALSE(fonts.loadFont("Missing.mgFont", &same, false));
    // MA 0x0007c370: a loaded font refuses a second load.
    EXPECT_FALSE(font->loadResource("\\Fonts\\English\\Test.mgFont"));
}

// MA 0x0007b4d0, 0x0007b540, 0x0007b390, 0x0007b380: the writer's defaults
// and its font reference.
TEST(TextWriter, DefaultsAndFontReference) {
    auto font = testFont();
    font->addRef(); // the test's own reference
    {
        TextWriter writer;
        EXPECT_EQ(writer.font(), nullptr);
        EXPECT_EQ(writer.color(), TextWriter::kDefaultColor);
        EXPECT_EQ(writer.shadowColor(), TextWriter::kDefaultShadowColor);
        EXPECT_EQ(writer.blend(), 1);
        EXPECT_EQ(writer.alpha(), 1.0f);
        EXPECT_FALSE(writer.shadow());
        EXPECT_FALSE(writer.setFont(nullptr));
        EXPECT_TRUE(writer.setFont(font.get()));
        EXPECT_EQ(font->refCount(), 2);
        mgFont* acquired = writer.acquireFont();
        EXPECT_EQ(acquired, font.get());
        EXPECT_EQ(font->refCount(), 3);
        acquired->release();
    }
    EXPECT_EQ(font->refCount(), 1);
    font.release()->release(); // deletes it
}

// MA 0x0007ac70 and 0x0007ad70: wrapping at the space or '-', the default
// glyph for unknown characters, newlines.
TEST(TextWriter, MeasuresWithWrapping) {
    auto font = testFont();
    font->addRef();
    TextWriter writer;
    writer.setFont(font.get());
    std::int32_t w = 0;
    std::int32_t h = 0;
    // "AB AB": advances 11, 11, 5, 11, 11 (each +1 spacing).
    ASSERT_TRUE(measureText(&w, &h, 1000, writer, u"AB AB"));
    EXPECT_EQ(w, 49);
    EXPECT_EQ(h, 12);
    // 30 wide: the second "AB" wraps after the space (at 22).
    ASSERT_TRUE(measureText(&w, &h, 30, writer, u"AB AB"));
    EXPECT_EQ(w, 27);
    EXPECT_EQ(h, 24);
    ASSERT_TRUE(measureText(&w, &h, 1000, writer, u"A\nAB"));
    EXPECT_EQ(w, 22);
    EXPECT_EQ(h, 24);
    EXPECT_EQ(measureTextWidth(writer, u"AB\nA"), 22);
    EXPECT_EQ(measureTextWidth(writer, u"\x0001"), 9); // the default glyph
    TextWriter empty;
    EXPECT_FALSE(measureText(&w, &h, 10, empty, u"A"));
    EXPECT_EQ(measureTextWidth(empty, u"A"), 0);
}

namespace {
struct GlyphRun {
    std::int32_t x;
    std::int32_t y;
    std::u16string codes;
};
void recordRun(std::int32_t x, std::int32_t y, const fmt::FontGlyph* const* glyphs, std::int32_t count,
               void* context) {
    GlyphRun run{x, y, {}};
    for (std::int32_t i = 0; i < count; ++i)
        run.codes.push_back(static_cast<char16_t>(glyphs[i]->code));
    static_cast<std::vector<GlyphRun>*>(context)->push_back(run);
}
} // namespace

// MA 0x0007ae90: lines broken at '\n' and at the last space before the clip
// width, aligned in the box, the pen position kept.
TEST(TextWriter, LaysOutLinesAndAligns) {
    auto font = testFont();
    font->addRef();
    TextWriter writer;
    writer.setFont(font.get());
    std::vector<GlyphRun> runs;
    setGlyphRunObserver(&recordRun, &runs);

    EXPECT_EQ(drawTextAt(5, 7, writer, u"AB\nA"), 22);
    ASSERT_EQ(runs.size(), 2u);
    EXPECT_EQ(runs[0].x, 5);
    EXPECT_EQ(runs[0].y, 7);
    EXPECT_EQ(runs[0].codes, u"AB");
    EXPECT_EQ(runs[1].y, 19);
    EXPECT_EQ(runs[1].codes, u"A");
    std::int32_t x = 0;
    std::int32_t y = 0;
    lastTextPosition(&x, &y);
    EXPECT_EQ(x, 5 + 11);
    EXPECT_EQ(y, 19);

    // Wrapped at the space: the space is dropped.
    runs.clear();
    drawText({0, 0, 100, 100}, {0, 0, 30, 1000}, writer, u"AB AB");
    ASSERT_EQ(runs.size(), 2u);
    EXPECT_EQ(runs[0].codes, u"AB");
    EXPECT_EQ(runs[1].codes, u"AB");
    EXPECT_EQ(runs[1].y, 12);

    // Centred in a 100x100 box: x by the line's width, y by the measured
    // height.
    runs.clear();
    writer.setHAlign(1);
    writer.setVAlign(1);
    drawText({0, 0, 100, 100}, {0, 0, 0x1000, 0x1000}, writer, u"AB");
    ASSERT_EQ(runs.size(), 1u);
    EXPECT_EQ(runs[0].x, (100 - 22) / 2);
    EXPECT_EQ(runs[0].y, (100 - 12 - 12) / 2);
    writer.setHAlign(2);
    writer.setVAlign(2);
    runs.clear();
    drawText({0, 0, 100, 100}, {0, 0, 0x1000, 0x1000}, writer, u"AB");
    EXPECT_EQ(runs[0].x, 100 - 22);
    EXPECT_EQ(runs[0].y, 100 - 12 - 12);

    // Only lines whose top is in the clip's band are drawn.
    writer.setHAlign(0);
    writer.setVAlign(0);
    runs.clear();
    drawText({0, 0, 0x1000, 0x1000}, {0, 12, 0x1000, 12}, writer, u"A\nB\nA");
    ASSERT_EQ(runs.size(), 1u);
    EXPECT_EQ(runs[0].codes, u"B");
    EXPECT_EQ(runs[0].y, 0); // the pen moves only for drawn lines

    setGlyphRunObserver(nullptr, nullptr);
}

// MA 0x0007ae90: a word that does not fit and has no break glyph before it:
// the first line drawn up to the glyph that crosses the width, which is
// lost (stored before the line array), then the next lines lose their first
// glyph as the break count 0 is taken for a break at the start.
TEST(TextWriter, OverlongWordsKeepTheOriginalsQuirks) {
    auto font = testFont();
    font->addRef();
    TextWriter writer;
    writer.setFont(font.get());
    std::vector<GlyphRun> runs;
    setGlyphRunObserver(&recordRun, &runs);
    drawText({0, 0, 0x1000, 0x1000}, {0, 0, 25, 0x1000}, writer, u"ABABA");
    setGlyphRunObserver(nullptr, nullptr);
    ASSERT_EQ(runs.size(), 3u);
    EXPECT_EQ(runs[0].codes, u"AB");
    EXPECT_EQ(runs[1].codes, u"");
    EXPECT_EQ(runs[2].codes, u"A");
}

// MA 0x0007c450: the colour bytes: red, green, blue from the colour's
// second to fourth floats times 255 (truncated), alpha from the writer's
// alpha times 128; the shadow likewise with the same alpha.
TEST(TextWriter, GlyphColours) {
    TextWriter writer;
    GlyphColors c = glyphColors(writer);
    EXPECT_EQ(c.color, 0x80ffffffu);
    EXPECT_EQ(c.shadow, 0x807f7f7fu);
    writer.setColor({0.0f, 1.0f, 0.5f, 0.25f});
    writer.setAlpha(0.5f);
    c = glyphColors(writer);
    EXPECT_EQ(c.color, 0x40ff7f3fu);
}

// MA 0x0007ae00 and 0x0007ae40.
TEST(TextWriter, WidensAndNarrows) {
    EXPECT_EQ(widenAscii(nullptr), nullptr);
    EXPECT_EQ(std::u16string_view(widenAscii("Hi!")), u"Hi!");
    // A char above 0x7f is sign-extended.
    EXPECT_EQ(widenAscii("\xe9")[0], u'\xffe9');
    EXPECT_EQ(narrowToAscii(nullptr), nullptr);
    EXPECT_STREQ(narrowToAscii(u"A\u00e9\u4e00"), "A\xe9\x7f");
    std::u16string longText(5000, u'x');
    EXPECT_EQ(std::string_view(narrowToAscii(longText.c_str())).size(), 4096u);
}

// MA 0x0007abf0, 0x0007ac30: integer halves truncate towards zero.
TEST(TextWriter, Alignment) {
    TextWriter writer;
    EXPECT_EQ(alignX(10, 5, 20, writer), 10);
    writer.setHAlign(1);
    EXPECT_EQ(alignX(10, 5, 20, writer), 17);
    EXPECT_EQ(alignX(10, 25, 20, writer), 8); // -5 / 2 = -2
    writer.setHAlign(2);
    EXPECT_EQ(alignX(10, 5, 20, writer), 25);
    writer.setHAlign(3);
    EXPECT_EQ(alignX(10, 5, 20, writer), 10);
    writer.setVAlign(1);
    EXPECT_EQ(alignY(0, 3, 10, writer), 3);
}
