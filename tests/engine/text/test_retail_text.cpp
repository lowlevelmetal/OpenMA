// Unit E06's text classes on the retail text.mgf: every language's string
// tables load through the text manager (MA 0x0021c900 LoadTable) and look
// up as the menus do (MA 0x0021c700 GetString); identical files share one
// table (MA 0x001ff670 FindOrLoadByCrc over File::GetCrc); every font lays
// out a FrontEnd string with the TextWriter functions (MA 0x0007ac70,
// 0x0007ae90) without a missing glyph. Gated on OPENMA_GAME_DATA.
#include "TestData.h"
#include "engine/core/ResourceCache.h"
#include "engine/text/TextManager.h"
#include "engine/text/TextTable.h"
#include "engine/text/TextWriter.h"
#include "engine/text/mgFont.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/MgfArchive.h"
#include "vfs/StreamIO.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

std::unique_ptr<vfs::FileManager> textFiles() {
    const vfs::GameSource* source = test::gameSource();
    if (!source || !source->files)
        return nullptr;
    auto files = std::make_unique<vfs::FileManager>();
    files->mapDrive('D', source->files);
    if (!files->addPackage("D:\\text.mgf"))
        return nullptr;
    return files;
}

} // namespace

// The FrontEnd, Persistent and Credits tables of the four languages, by the
// census's counts (census map 4.5): 1,024 FrontEnd entries, 585 Persistent,
// 228 Credits; the menus' lookups find their strings and "NULL" outside.
TEST(RetailText, EveryLanguagesTablesLoad) {
    MA_REQUIRE_GAME_DATA();
    auto files = textFiles();
    ASSERT_TRUE(files);
    for (std::int32_t language = 1; language <= 4; ++language) {
        SCOPED_TRACE(languageFolder(language));
        TextManager text;
        text.setFileManager(files.get());
        ASSERT_TRUE(text.setLanguage(language));
        TextTable* frontEnd = nullptr;
        ASSERT_TRUE(text.loadTable("FrontEnd.mgText", &frontEnd));
        EXPECT_EQ(frontEnd->table().count(), 1024u);
        TextTable* persistent = nullptr;
        ASSERT_TRUE(text.loadTable("Persistent.mgText", &persistent));
        EXPECT_EQ(persistent->table().count(), 585u);
        TextTable* credits = nullptr;
        if (text.loadTable("Credits.mgText", &credits)) {
            EXPECT_EQ(credits->table().count(), 228u);
        }
        EXPECT_NE(std::u16string_view(text.getString(0)), u"NULL");
        EXPECT_NE(std::u16string_view(text.getString(0x7c00)), u"NULL");
        EXPECT_EQ(std::u16string_view(text.getString(0x3fff)), u"NULL");
        EXPECT_EQ(files->currentDirectory().get(), "\\");
    }
    EXPECT_EQ(resource_registry::size(), 0u);
}

// The disc stores identical files once (frontend map 9.1: the Japanese
// Persistent table is the English one), so their content CRCs are equal and
// the second manager is handed the first one's table.
TEST(RetailText, IdenticalTablesAreOneResource) {
    MA_REQUIRE_GAME_DATA();
    auto files = textFiles();
    ASSERT_TRUE(files);
    TextManager english;
    english.setFileManager(files.get());
    TextManager japanese;
    japanese.setFileManager(files.get());
    ASSERT_TRUE(japanese.setLanguage(2));
    TextTable* a = nullptr;
    TextTable* b = nullptr;
    ASSERT_TRUE(english.loadTable("Persistent.mgText", &a));
    ASSERT_TRUE(japanese.loadTable("Persistent.mgText", &b));
    EXPECT_EQ(fileContentCrc(files.get(), "\\Text\\English\\Persistent.mgText"),
              fileContentCrc(files.get(), "\\Text\\Japanese\\Persistent.mgText"));
    EXPECT_EQ(a, b);
    EXPECT_EQ(a->refCount(), 2);
}

// Every font of every language: parsed (fmt), its FrontEnd strings laid out
// with every glyph found (the default glyph standing in for characters the
// font lacks) and the measured sizes positive.
TEST(RetailText, EveryFontLaysOutFrontEndStrings) {
    MA_REQUIRE_GAME_DATA();
    auto files = textFiles();
    ASSERT_TRUE(files);
    std::size_t fonts = 0;
    for (std::int32_t language = 1; language <= 4; ++language) {
        TextManager text;
        text.setFileManager(files.get());
        ASSERT_TRUE(text.setLanguage(language));
        TextTable* frontEnd = nullptr;
        ASSERT_TRUE(text.loadTable("FrontEnd.mgText", &frontEnd));
        for (const char* name :
             {"ArialReg20.mgFont", "ArialUnicodeMSBold10.mgFont", "ArialUnicodeMSBold14.mgFont",
              "EigenstateReg16.mgFont", "EurostileXboxThin16.mgFont"}) {
            const std::string path = std::string("\\Fonts\\") + languageFolder(language) + "\\" + name;
            if (!files->exists(path))
                continue;
            SCOPED_TRACE(path);
            vfs::StreamIO stream;
            ASSERT_TRUE(stream.open(files.get(), path, vfs::StreamIO::kRead));
            fmt::Font parsed;
            std::string error;
            ASSERT_TRUE(parsed.load(stream.file()->readAll(), &error)) << error;
            mgFont font(nullptr);
            font.setFont(std::move(parsed));
            font.addRef();
            TextWriter writer;
            writer.setFont(&font);
            std::size_t missing = 0;
            for (const fmt::TextTable::Entry& entry : frontEnd->table().entries()) {
                for (const char16_t c : entry.text) {
                    if (c != u'\n' && font.findGlyph(c) == nullptr)
                        ++missing;
                }
                std::int32_t w = 0;
                std::int32_t h = 0;
                ASSERT_TRUE(measureText(&w, &h, 400, writer, entry.text));
                EXPECT_GE(h, font.lineHeight());
            }
            EXPECT_EQ(missing, 0u);
            ++fonts;
        }
    }
    EXPECT_GT(fonts, 10u);
}
