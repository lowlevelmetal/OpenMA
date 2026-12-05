#include "fmt/ChunkIO.h"
#include "fmt/TextTable.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace ma::fmt;

namespace {

void appendU32(std::vector<std::byte>& out, std::uint32_t v) {
    for (int i = 0; i < 4; ++i)
        out.push_back(static_cast<std::byte>((v >> (8 * i)) & 0xFF));
}

// The 'data' payload: {count, firstId, lastId, 0x10}, the {id, offset}
// pairs, then the UTF-16LE strings.
std::vector<std::byte> textData(std::uint32_t firstId, std::uint32_t lastId,
                                const std::vector<std::pair<std::uint32_t, std::u16string>>& entries) {
    std::vector<std::byte> out;
    appendU32(out, static_cast<std::uint32_t>(entries.size()));
    appendU32(out, firstId);
    appendU32(out, lastId);
    appendU32(out, 0x10);
    auto offset = static_cast<std::uint32_t>(0x10 + entries.size() * 8);
    for (const auto& [id, text] : entries) {
        appendU32(out, id);
        appendU32(out, offset);
        offset += static_cast<std::uint32_t>((text.size() + 1) * 2);
    }
    for (const auto& entry : entries) {
        for (const char16_t c : entry.second) {
            out.push_back(static_cast<std::byte>(c & 0xFF));
            out.push_back(static_cast<std::byte>(c >> 8));
        }
        out.push_back(std::byte{0});
        out.push_back(std::byte{0});
    }
    return out;
}

std::vector<std::byte> textFile(float version, const std::vector<std::byte>& data) {
    const auto top = fourcc("TEXT");
    ChunkWriter w;
    w.writeValue(top, fourcc("ver "), version);
    w.writeChunk(top, fourcc("data"), data);
    std::vector<std::byte> tuse(8192, std::byte{0});
    tuse[0] = std::byte{0x00};
    tuse[1] = std::byte{0x04};
    w.writeChunk(top, fourcc("tuse"), tuse);
    return w.finish();
}

} // namespace

TEST(TextTable, LoadsIdsAndUtf16Strings) {
    // MA 0x21cf80 TextTable::Load, 0x21ccf0 TextTable::Find
    const auto file = textFile(1.0f, textData(100, 110, {{100, u"Hello"}, {105, u"Grüße"}, {110, u""}}));
    TextTable table;
    std::string error;
    ASSERT_TRUE(table.load(file, &error)) << error;
    EXPECT_EQ(table.count(), 3u);
    EXPECT_EQ(table.firstId(), 100u);
    EXPECT_EQ(table.lastId(), 110u);
    EXPECT_EQ(table.find(100).value_or(u"?"), u"Hello");
    EXPECT_EQ(table.find(105).value_or(u"?"), u"Grüße");
    EXPECT_EQ(table.find(110).value_or(u"?"), u"");
    EXPECT_FALSE(table.find(101));
    EXPECT_FALSE(table.find(99));
    EXPECT_EQ(utf16ToUtf8(*table.find(105)), "Gr\xC3\xBC\xC3\x9F"
                                             "e");
    ASSERT_EQ(table.entries().size(), 3u);
    EXPECT_EQ(table.entries()[1].id, 105u);
    // A table loads once.
    EXPECT_FALSE(table.load(file, &error));
}

TEST(TextTable, IdsOutsideTheDeclaredRangeAreNotFound) {
    // Find checks firstId <= id <= lastId before the map.
    const auto file = textFile(1.0f, textData(10, 20, {{5, u"low"}, {15, u"mid"}, {25, u"high"}}));
    TextTable table;
    ASSERT_TRUE(table.load(file));
    EXPECT_FALSE(table.find(5));
    EXPECT_EQ(table.find(15).value_or(u"?"), u"mid");
    EXPECT_FALSE(table.find(25));
}

TEST(TextTable, ARepeatedIdKeepsTheLastString) {
    const auto file = textFile(1.0f, textData(1, 1, {{1, u"first"}, {1, u"second"}}));
    TextTable table;
    ASSERT_TRUE(table.load(file));
    EXPECT_EQ(table.find(1).value_or(u"?"), u"second");
}

TEST(TextTable, RejectsOtherVersionsAndBrokenData) {
    TextTable table;
    std::string error;
    EXPECT_FALSE(table.load(textFile(2.0f, textData(1, 1, {{1, u"x"}})), &error));
    EXPECT_NE(error.find("version"), std::string::npos);

    // An entry table that runs past the payload.
    auto data = textData(1, 1, {{1, u"x"}});
    data[0] = std::byte{100};
    EXPECT_FALSE(table.load(textFile(1.0f, data), &error));
    // A string without its terminator.
    data = textData(1, 1, {{1, u"x"}});
    data.resize(data.size() - 2);
    EXPECT_FALSE(table.load(textFile(1.0f, data), &error));
    EXPECT_FALSE(table.load(std::vector<std::byte>(40), &error));
}

TEST(TextManager, GetStringSearchesTheTablesInLoadOrder) {
    // MA 0x21c700 TextManager::GetString
    TextManager manager;
    EXPECT_EQ(manager.getString(1), u"NULL");
    TextTable a;
    TextTable b;
    ASSERT_TRUE(a.load(textFile(1.0f, textData(0, 10, {{1, u"from a"}}))));
    ASSERT_TRUE(b.load(textFile(1.0f, textData(0, 10, {{1, u"from b"}, {2, u"only b"}}))));
    manager.addTable(std::move(a));
    manager.addTable(std::move(b));
    EXPECT_EQ(manager.getString(1), u"from a");
    EXPECT_EQ(manager.getString(2), u"only b");
    EXPECT_EQ(manager.getString(3), u"NULL");
}

TEST(TextTable, Utf8Conversion) {
    EXPECT_EQ(utf16ToUtf8(u"Aé日"), "A\xC3\xA9\xE6\x97\xA5");
    EXPECT_EQ(utf16ToUtf8(u"\U0001F600"), "\xF0\x9F\x98\x80");
    const char16_t lone[] = {0xD800, u'x', 0};
    EXPECT_EQ(utf16ToUtf8(lone), "\xEF\xBF\xBDx");
}
