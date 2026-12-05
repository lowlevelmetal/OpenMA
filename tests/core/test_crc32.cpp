#include "core/Crc32.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <string_view>
#include <vector>

using namespace ma;

TEST(Crc32, IsTheComplementOfZlibCrc32) {
    // zlib's CRC-32 of "123456789" is 0xCBF43926; the engine's form skips the
    // final inversion.
    EXPECT_EQ(crc32::update(std::string_view("123456789")), ~0xCBF43926u);
    std::vector<std::byte> bytes;
    for (char c : std::string_view("123456789"))
        bytes.push_back(static_cast<std::byte>(c));
    EXPECT_EQ(crc32::zlibCrc32(bytes), 0xCBF43926u);
    EXPECT_EQ(crc32::update(bytes), ~0xCBF43926u);
}

TEST(Crc32, ArchivePathHashMatchesTheTextArchive) {
    // text.mgf's first entry is \text\english\credits.mgtext with path hash 0x87d7fe66.
    EXPECT_EQ(crc32::hashString("\\text\\english\\credits.mgtext"), 0x87d7fe66u);
    EXPECT_EQ(crc32::hashStringNoCase("\\Text\\English\\Credits.MGTEXT"), 0x87d7fe66u);
}

TEST(Crc32, NoCaseLowersOnlyAsciiLetters) {
    EXPECT_EQ(crc32::hashStringNoCase("ABCxyz"), crc32::hashString("abcxyz"));
    // Bytes above 0x7F pass through unchanged, as the C runtime's "C" locale does.
    EXPECT_EQ(crc32::hashStringNoCase("\xC4"), crc32::hashString("\xC4"));
}

TEST(Crc32, HashNameIsZeroForAnEmptyName) {
    EXPECT_EQ(crc32::hashName("", false), 0u);
    EXPECT_EQ(crc32::hashName("", true), 0u);
    EXPECT_EQ(crc32::hashName("MAMech", false), crc32::hashString("MAMech"));
    EXPECT_NE(crc32::hashName("MAMech", false), crc32::hashName("mamech", false));
    EXPECT_EQ(crc32::hashName("MAMech", true), crc32::hashName("mamech", false));
}
