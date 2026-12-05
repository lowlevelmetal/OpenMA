#include "core/Crc32.h"
#include "fmt/IniFile.h"

#include <gtest/gtest.h>

#include <string>
#include <string_view>

using namespace ma;
using namespace ma::fmt;

namespace {

IniFile parsed(std::string_view text) {
    IniFile ini;
    ini.parse(text);
    return ini;
}

} // namespace

TEST(IniFile, HashKeyIsTheEngineCrcOfTheLowerCasedText) {
    // MA 0x1fe330 IniFile::HashKey
    EXPECT_EQ(IniFile::hashKey("FontName"), crc32::hashString("fontname"));
    EXPECT_EQ(IniFile::hashKey("[mgFont]"), crc32::hashString("[mgfont]"));
}

TEST(IniFile, ReadsSectionsAndKeysWithoutRegardToCase) {
    // MA 0x1ff000 IniFile::Parse, 0x1feb80 FindSection, 0x1fe810 FindKey
    auto ini =
        parsed("[fileinfo]\r\nfile_version = 1.20\r\n\r\n[mgFont]\r\nFontName  = Arial Reg\t\t; name\r\n"
               "PointSize = 20\r\n");
    EXPECT_EQ(ini.sectionCount(), 2u);
    ASSERT_TRUE(ini.findSection("[MGFONT]"));
    EXPECT_EQ(ini.currentSection().value_or(""), "[mgFont]");
    // The value starts right after '=' (its leading blanks stay) and loses
    // its trailing blanks.
    EXPECT_EQ(ini.findKey("fontname").value_or(""), " Arial Reg");
    EXPECT_EQ(ini.currentKey().value_or(""), "FontName");
    int size = 0;
    EXPECT_EQ(ini.scan("POINTSIZE", "%d", &size), 1);
    EXPECT_EQ(size, 20);
    std::string first;
    EXPECT_EQ(ini.getString("FontName", first), 1);
    EXPECT_EQ(first, "Arial"); // %s stops at the blank
    // A key of another section is not found from this one.
    EXPECT_FALSE(ini.findKey("file_version"));
    ASSERT_TRUE(ini.findSection("[fileinfo]"));
    float version = 0.0f;
    EXPECT_EQ(ini.getFloat("file_version", version), 1);
    EXPECT_EQ(version, 1.2f);
    // The brackets are part of the name; a name without them is refused.
    EXPECT_FALSE(ini.findSection("fileinfo"));
}

TEST(IniFile, OnlyCarriageReturnsEndLinesAndAnUnterminatedLastLineIsDropped) {
    // MA 0x1ff000 IniFile::Parse: 13 retail .mat files lose their last key so.
    auto ini = parsed("[material]\r\nname = a\r\nshininess = 2\r\nanimRandomStart = 500");
    ASSERT_TRUE(ini.findSection("[material]"));
    EXPECT_EQ(ini.findKey("shininess").value_or(""), " 2");
    EXPECT_FALSE(ini.findKey("animRandomStart"));
    EXPECT_EQ(ini.lines().size(), 3u);

    // LF alone does not end a line: the ctime() stamps in .road and .node
    // files keep their line feed, and the comment after it stays on the line.
    auto lf = parsed("[a]\r\nTimeAndDate = Mon Feb 25 14:45:56 2002\n\t\t; stamp\r\nkey = 1\r\n");
    ASSERT_TRUE(lf.findSection("[a]"));
    EXPECT_EQ(lf.findKey("TimeAndDate").value_or(""), " Mon Feb 25 14:45:56 2002\n");
    EXPECT_EQ(lf.lines()[1].comment.value_or(""), " stamp");
    EXPECT_EQ(lf.findKey("key").value_or(""), " 1");
    // Whatever byte follows a CR is skipped, LF or not.
    auto cr = parsed("[a]\rXkey = 1\r\n");
    ASSERT_TRUE(cr.findSection("[a]"));
    EXPECT_EQ(cr.findKey("key").value_or(""), " 1");

    // A file of LF line ends is one unterminated line: nothing at all.
    auto unix = parsed("[a]\nkey = 1\n");
    EXPECT_EQ(unix.lines().size(), 0u);
    EXPECT_EQ(unix.sectionCount(), 0u);
}

TEST(IniFile, CommentsStartAtASemicolonOutsideQuotes) {
    auto ini =
        parsed("[s]\r\na = \"x;y\" ; comment\r\nb = 1;2\r\n; whole line\r\nc = \"q\\\";r\"\r\n; k = v\r\n");
    ASSERT_TRUE(ini.findSection("[s]"));
    EXPECT_EQ(ini.findKey("a").value_or(""), " \"x;y\"");
    EXPECT_EQ(ini.findKey("b").value_or(""), " 1");
    // \" does not toggle the quotes, so the ';' after it is still quoted.
    EXPECT_EQ(ini.findKey("c").value_or(""), " \"q\\\";r\"");
    const auto lines = ini.lines();
    ASSERT_EQ(lines.size(), 6u);
    EXPECT_EQ(lines[1].comment.value_or(""), " comment");
    // A comment line without '=' has no key but an empty value (its text up
    // to the comment), as a blank line has; one with '=' after the ';' has
    // neither.
    EXPECT_FALSE(lines[3].key);
    EXPECT_EQ(lines[3].value.value_or("x"), "");
    EXPECT_EQ(lines[3].comment.value_or(""), " whole line");
    EXPECT_FALSE(lines[5].key);
    EXPECT_FALSE(lines[5].value);
    EXPECT_EQ(lines[5].comment.value_or(""), " k = v");
    // So walking every line with a value meets the blank and comment lines.
    ASSERT_TRUE(ini.findSection("[s]"));
    EXPECT_EQ(ini.nextKey(std::nullopt).value_or(""), " \"x;y\"");
    EXPECT_EQ(ini.nextKey(std::nullopt).value_or(""), " 1");
    EXPECT_EQ(ini.nextKey(std::nullopt).value_or("x"), "");
    EXPECT_EQ(ini.nextKey(std::nullopt).value_or(""), " \"q\\\";r\"");
    EXPECT_FALSE(ini.nextKey(std::nullopt));
}

TEST(IniFile, KeysLoseTrailingBlanksAndValuesKeepLeadingOnes) {
    // MA 0x1fe390 IniFile::SplitLine
    auto ini = parsed("[s]\r\n  key \t =   value \t \r\nempty =\r\n");
    ASSERT_TRUE(ini.findSection("[s]"));
    EXPECT_EQ(ini.findKey("key").value_or(""), "   value");
    EXPECT_EQ(ini.currentKey().value_or(""), "key");
    EXPECT_EQ(ini.findKey("empty").value_or("x"), "");
    // An empty value scans as -1 (input failure), which callers take as found.
    int v = 7;
    EXPECT_EQ(ini.getInt("empty", v), -1);
    EXPECT_EQ(v, 7);
    EXPECT_EQ(ini.getInt("missing", v), 0);
}

TEST(IniFile, RepeatedKeysAreWalkedWithNextKey) {
    // MA 0x1fe8b0 IniFile::NextKey
    auto ini = parsed("[skins]\r\nskin = \"a\"\r\nother = 0\r\nSKIN = \"b\"\r\n[next]\r\nskin = \"c\"\r\n");
    ASSERT_TRUE(ini.findSection("[skins]"));
    EXPECT_EQ(ini.nextKey("skin").value_or(""), " \"a\"");
    EXPECT_EQ(ini.nextKey("skin").value_or(""), " \"b\"");
    // The walk stops at the end of the section and stays on its last line.
    EXPECT_FALSE(ini.nextKey("skin"));
    EXPECT_EQ(ini.currentKey().value_or(""), "SKIN");
    // Any key: every line with a value.
    ASSERT_TRUE(ini.findSection("[skins]"));
    EXPECT_EQ(ini.nextKey(std::nullopt).value_or(""), " \"a\"");
    EXPECT_EQ(ini.nextKey(std::nullopt).value_or(""), " 0");
}

TEST(IniFile, LinesWithoutAKeyHaveTheirTextAsValue) {
    // .map files list their nodes as "= id a b x y z n extra" lines.
    auto ini = parsed("[Nodes]\r\n= 1 2 3\r\n= 4\r\n");
    ASSERT_TRUE(ini.findSection("[Nodes]"));
    EXPECT_EQ(ini.nextKey(std::nullopt).value_or(""), " 1 2 3");
    EXPECT_FALSE(ini.currentKey());
    EXPECT_EQ(ini.nextKey(std::nullopt).value_or(""), " 4");
}

TEST(IniFile, FindKeySearchesTheSectionCircularlyFromTheCursor) {
    auto ini = parsed("[s]\r\na = 1\r\nb = 2\r\nc = 3\r\n");
    ASSERT_TRUE(ini.findSection("[s]"));
    EXPECT_EQ(ini.findKey("c").value_or(""), " 3");
    // From after 'c' to the section's end, then round from its header.
    EXPECT_EQ(ini.findKey("a").value_or(""), " 1");
    EXPECT_EQ(ini.currentKey().value_or(""), "a");
    // A miss leaves the cursor on the section's last line.
    EXPECT_FALSE(ini.findKey("zzz"));
    EXPECT_EQ(ini.currentKey().value_or(""), "c");
}

TEST(IniFile, AFailedFindSectionMakesTheFirstSectionCurrent) {
    auto ini = parsed("[one]\r\na = 1\r\n[two]\r\nb = 2\r\n");
    ASSERT_TRUE(ini.findSection("[two]"));
    EXPECT_FALSE(ini.findSection("[three]"));
    EXPECT_EQ(ini.currentSection().value_or(""), "[one]");
    EXPECT_EQ(ini.findKey("a").value_or(""), " 1");
}

TEST(IniFile, KeysBeforeTheFirstSectionAreOutsideEverySection) {
    auto ini = parsed("loose = 1\r\n[s]\r\nk = 2\r\n");
    ASSERT_TRUE(ini.findSection("[s]"));
    EXPECT_FALSE(ini.findKey("loose"));
    EXPECT_EQ(ini.findKey("k").value_or(""), " 2");
}

TEST(IniFile, SectionsCanBeWalkedToTheEndOfFileSentinel) {
    // MA 0x1fe9a0 / 0x1fe9d0
    auto ini = parsed("[a]\r\n[b]\r\n");
    ASSERT_TRUE(ini.findSection("[a]"));
    EXPECT_EQ(ini.nextSection().value_or(""), "[b]");
    EXPECT_EQ(ini.nextSection().value_or(""), "__EndOfFile__");
    EXPECT_FALSE(ini.nextSection());
}

TEST(IniFile, AnUnclosedSectionHeaderKeepsNoKey) {
    // The original asserts "IniFile Section header must end with ']'".
    auto ini = parsed("[broken\r\nk = 1\r\n");
    EXPECT_EQ(ini.sectionCount(), 0u);
    EXPECT_EQ(ini.lines().size(), 2u);
    EXPECT_FALSE(ini.lines()[0].key);
}

TEST(IniFile, GetBoolAcceptsTrueYesAndNonZeroDigits) {
    // MA 0x1fe9f0 IniFile::GetBool, 0x1fe430 ParseBool
    auto ini = parsed("[s]\r\na = TRUE\r\nb = yes please\r\nc = 1\r\nd = 0\r\ne = false\r\nf = 7x\r\n"
                      "g = Yesterday\r\nh = on\r\n");
    ASSERT_TRUE(ini.findSection("[s]"));
    const auto get = [&](const char* key) {
        bool v = false;
        EXPECT_TRUE(ini.getBool(key, v)) << key;
        return v;
    };
    EXPECT_TRUE(get("a"));
    EXPECT_TRUE(get("b"));
    EXPECT_TRUE(get("c"));
    EXPECT_FALSE(get("d"));
    EXPECT_FALSE(get("e"));
    EXPECT_TRUE(get("f"));
    EXPECT_TRUE(get("g")); // "yes" is a prefix match
    EXPECT_FALSE(get("h"));
    bool untouched = true;
    EXPECT_FALSE(ini.getBool("missing", untouched));
    EXPECT_TRUE(untouched);
}

TEST(IniFile, VectorsAndQuotedStrings) {
    auto ini = parsed("[node]\r\nposition = 1.5, -2, 3e1\r\nmaterial = \"Materials\\\\a b.mat\"\r\n");
    ASSERT_TRUE(ini.findSection("[node]"));
    float v[3] = {};
    EXPECT_EQ(ini.getVector3("position", v), 3);
    EXPECT_EQ(v[0], 1.5f);
    EXPECT_EQ(v[1], -2.0f);
    EXPECT_EQ(v[2], 30.0f);
    std::string path;
    EXPECT_EQ(ini.getQuoted("material", path), 1);
    EXPECT_EQ(path, "Materials\\\\a b.mat");
    unsigned hex = 0;
    auto flags = parsed("[f]\r\nFlags = 0x00000001\r\n");
    ASSERT_TRUE(flags.findSection("[f]"));
    EXPECT_EQ(flags.getHex("flags", hex), 1);
    EXPECT_EQ(hex, 1u);
}

TEST(IniFile, ScanCurrentReadsTheCursorLineOnly) {
    // MA 0x1fe790
    auto ini = parsed("[s]\r\na = 1\r\nb = 2\r\n");
    ASSERT_TRUE(ini.findSection("[s]"));
    ASSERT_TRUE(ini.findKey("a"));
    int v = 0;
    EXPECT_EQ(ini.scanCurrent("b", "%d", &v), 0);
    EXPECT_EQ(ini.scanCurrent("A", "%d", &v), 1);
    EXPECT_EQ(v, 1);
}
