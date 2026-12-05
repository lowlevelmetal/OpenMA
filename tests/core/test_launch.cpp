// Tests of the command line and the launch-data store (core/CmdLine.h,
// core/LaunchData.h).
#include "core/CmdLine.h"
#include "core/Crc32.h"
#include "core/LaunchData.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

using namespace ma;

namespace {

std::vector<std::byte> bytesOf(std::string_view s) {
    std::vector<std::byte> b;
    for (char c : s)
        b.push_back(static_cast<std::byte>(c));
    return b;
}

std::uint32_t u32At(const std::vector<std::byte>& b, std::size_t at) {
    return static_cast<std::uint32_t>(b[at]) | (static_cast<std::uint32_t>(b[at + 1]) << 8) |
           (static_cast<std::uint32_t>(b[at + 2]) << 16) | (static_cast<std::uint32_t>(b[at + 3]) << 24);
}

} // namespace

// MA 0x0001f490 CmdLine::NextToken
TEST(CmdLine, Tokens) {
    std::string tok;
    EXPECT_EQ(CmdLine::nextToken("-aa -b", &tok), 4u); // the space is used up
    EXPECT_EQ(tok, "-aa");
    EXPECT_EQ(CmdLine::nextToken("\"-m:a b\" -c", &tok), 8u); // both quotes
    EXPECT_EQ(tok, "-m:a b");
    EXPECT_EQ(CmdLine::nextToken("-end", &tok), 4u);
    EXPECT_EQ(tok, "-end");
    EXPECT_EQ(CmdLine::nextToken(" x", &tok), 1u);
    EXPECT_EQ(tok, "");
}

// MA 0x0001f4f0 CmdLine::Get
TEST(CmdLine, GetScansOptions) {
    CmdLine cmd("-vsynch:on -timelimit:90.5 /aa \"-m:Mission 1\" -loadorder -bad:x");
    float t = 0;
    EXPECT_EQ(cmd.get(false, false, "timelimit:%f", &t), 2);
    EXPECT_EQ(t, 90.5f);
    char buf[64] = {};
    EXPECT_EQ(cmd.get(false, false, "vsynch:%63s", buf), 2);
    EXPECT_STREQ(buf, "on");
    EXPECT_EQ(cmd.get(false, false, "aa"), 1); // a '/' option, bare flag
    EXPECT_EQ(cmd.get(false, false, "AA"), 1); // case-insensitive
    EXPECT_EQ(cmd.get(false, true, "AA"), 0);
    EXPECT_EQ(cmd.get(false, false, "m:%63[^\n]", buf), 2);
    EXPECT_STREQ(buf, "Mission 1");
    // The name is compared over its own length: "load" finds -loadorder.
    EXPECT_EQ(cmd.get(false, false, "load"), 1);
    EXPECT_EQ(cmd.get(false, false, "missing"), 0);
    // A conversion that fails counts 0 fields: 1 + 0.
    int n = 0;
    EXPECT_EQ(cmd.get(false, false, "bad:%d", &n), 1);
    // Names longer than 32 characters are refused.
    EXPECT_EQ(cmd.get(false, false, "abcdefghijklmnopqrstuvwxyz0123456789"), 0);
    // sscanf's EOF on an empty remainder gives 0.
    CmdLine bare("-timelimit");
    EXPECT_EQ(bare.get(false, false, "timelimit:%f", &t), 0);
    EXPECT_EQ(CmdLine().get(false, false, "x"), 0);
}

TEST(CmdLine, ResumeContinuesAfterTheLastMatch) {
    CmdLine cmd("-x:1 -y -x:2");
    static const char* const kFmt = "x:%d";
    int v = 0;
    EXPECT_EQ(cmd.get(true, false, kFmt, &v), 2);
    EXPECT_EQ(v, 1);
    EXPECT_EQ(cmd.get(true, false, kFmt, &v), 2);
    EXPECT_EQ(v, 2);
    EXPECT_EQ(cmd.get(true, false, kFmt, &v), 0);
    // Without resume the search starts over.
    EXPECT_EQ(cmd.get(false, false, kFmt, &v), 2);
    EXPECT_EQ(v, 1);
}

TEST(CmdLine, FindAndJoin) {
    const char* args[] = {"-source", "/path/with space", "-fast"};
    const std::string joined = CmdLine::join(args);
    EXPECT_EQ(joined, "-source \"/path/with space\" -fast");
    CmdLine cmd(joined);
    EXPECT_EQ(cmd.find("fast"), "");
    EXPECT_EQ(cmd.find("source"), "");
    EXPECT_FALSE(cmd.find("nothing").has_value());
    CmdLine kv("-level:Frosty");
    EXPECT_EQ(kv.find("level"), ":Frosty");
}

// MA 0x00022420 Set, 0x00022020 GetData, 0x00022060 Has, 0x00022140 Remove,
// 0x000220a0 GetCmdString
TEST(LaunchData, Entries) {
    LaunchData s;
    s.set("menu_start", bytesOf("abcd"));
    s.setString("cmd", "-timelimit:90");
    EXPECT_TRUE(s.has("MENU_START")); // keys are case-insensitive hashes
    EXPECT_EQ(*s.get("menu_start"), bytesOf("abcd"));
    EXPECT_EQ(s.cmdString(), "-timelimit:90");
    EXPECT_EQ(s.get("cmd")->size(), 14u); // with the NUL
    EXPECT_EQ(s.entries()[0].key, crc32::hashName("menu_start", true));
    // Replacing keeps the entry's place.
    s.set("Menu_Start", bytesOf("xy"));
    EXPECT_EQ(s.entries().size(), 2u);
    EXPECT_EQ(s.entries()[0].data, bytesOf("xy"));
    s.remove("menu_start");
    EXPECT_FALSE(s.has("menu_start"));
    EXPECT_EQ(s.entries().size(), 1u);
    s.clear();
    EXPECT_EQ(s.cmdString(), "");
}

// MA 0x00021f60 LaunchStore::Serialize, 0x00022450 LaunchStore::Deserialize
TEST(LaunchData, SerializedFormRoundTrips) {
    LaunchData s;
    EXPECT_FALSE(s.serialize().has_value()); // nothing to carry
    s.set("empty", {});
    EXPECT_FALSE(s.serialize().has_value()); // no bytes at all: still nothing
    s.setString("cmd", "-x");
    s.set("menu_queued", bytesOf("\x01\x02\x03"));
    const auto blob = s.serialize();
    ASSERT_TRUE(blob.has_value());
    // u32 magic, u32 count, then {u32 key, u32 size, bytes} per entry.
    ASSERT_EQ(blob->size(), 8u + 8u + (8u + 3u) + (8u + 3u));
    EXPECT_EQ(u32At(*blob, 0), 0x33f61720u);
    EXPECT_EQ(u32At(*blob, 4), 3u);
    EXPECT_EQ(u32At(*blob, 8), crc32::hashName("empty", true));
    EXPECT_EQ(u32At(*blob, 12), 0u);
    EXPECT_EQ(u32At(*blob, 16), crc32::hashName("cmd", true));
    EXPECT_EQ(u32At(*blob, 20), 3u);
    EXPECT_EQ((*blob)[24], std::byte{'-'});

    LaunchData back;
    std::string error;
    ASSERT_TRUE(back.deserialize(*blob, &error)) << error;
    ASSERT_EQ(back.entries().size(), 3u);
    for (std::size_t i = 0; i < 3; ++i) {
        EXPECT_EQ(back.entries()[i].key, s.entries()[i].key);
        EXPECT_EQ(back.entries()[i].data, s.entries()[i].data);
    }
    EXPECT_EQ(back.serialize(), blob);

    // Deserialize adds to what is there.
    LaunchData more;
    more.setString("cmd", "-old");
    more.setString("other", "1");
    ASSERT_TRUE(more.deserialize(*blob));
    EXPECT_EQ(more.cmdString(), "-x");
    EXPECT_TRUE(more.has("other"));
}

TEST(LaunchData, CommandLineTextAndBadBlobs) {
    LaunchData s;
    ASSERT_TRUE(s.deserialize(bytesOf(std::string("-m:Frosty -aa\0junk", 18))));
    EXPECT_EQ(s.cmdString(), "-m:Frosty -aa");
    EXPECT_EQ(s.get("cmd")->size(), 14u);

    LaunchData good;
    good.setString("cmd", "-x");
    std::vector<std::byte> blob = *good.serialize();
    for (std::size_t cut = 4; cut < blob.size(); ++cut) {
        LaunchData t;
        std::string error;
        const std::vector<std::byte> part(blob.begin(), blob.begin() + static_cast<std::ptrdiff_t>(cut));
        EXPECT_FALSE(t.deserialize(part, &error)) << cut;
        EXPECT_FALSE(error.empty());
        EXPECT_TRUE(t.entries().empty());
    }
    // A count larger than the entries present.
    blob[4] = std::byte{0xff};
    LaunchData t;
    EXPECT_FALSE(t.deserialize(blob));
}
