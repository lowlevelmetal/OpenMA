// The smaller pieces of unit E01: the string table (MA 0x00027d50-
// 0x00028370), the per-frame table (MA 0x00021eb0, 0x00021f40), the TIFF
// helpers (MA 0x001ff720-0x001ff9bf) and ObjectDB::LoadFile (MA 0x0002c5b0)
// on a file of a host drive.
#include "TestData.h"
#include "core/Crc32.h"
#include "engine/core/FrameHashTable.h"
#include "engine/core/Memory.h"
#include "engine/core/ObjectDB.h"
#include "engine/core/StringTable.h"
#include "engine/core/TiffStream.h"
#include "moe/StreamBuilder.h"
#include "vfs/FileManager.h"
#include "vfs/StreamIO.h"

#include <gtest/gtest.h>

#include <cstring>
#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

struct MemReset : ::testing::Test {
    void SetUp() override { mem::shutdown(); }
    void TearDown() override { mem::shutdown(); }
};

} // namespace

using EngineStringTable = MemReset;

TEST_F(EngineStringTable, StoresEachStringOnce) {
    StringTable t(64, nullptr);
    std::string path;
    ASSERT_TRUE(mem::heapPath(t.heap(), &path));
    EXPECT_EQ(path, "$\\mgCore\\StringResource\\");
    EXPECT_EQ(t.used(), 4u);
    EXPECT_EQ(t.at(0), nullptr); // "MGI\0" holds offset 0
    const std::int32_t a = t.add("abc");
    EXPECT_EQ(a, 4);
    EXPECT_EQ(t.used(), 8u); // 4 + 4 bytes, 4-aligned
    const std::int32_t b = t.add("hello");
    EXPECT_EQ(b, 8);
    EXPECT_EQ(t.used(), 16u);
    EXPECT_EQ(t.add("abc"), a);
    EXPECT_STREQ(t.at(b), "hello");
    EXPECT_EQ(t.at(16), nullptr);
    EXPECT_EQ(t.find(crc32::hashString("hello")), b);
    EXPECT_EQ(t.find(crc32::hashString("nope")), 0);
    EXPECT_EQ(t.add(nullptr), 0);

    // MA 0x00028160 grows the pool by 0x10000 when a string does not fit.
    const std::string longer(60, 'x');
    const std::int32_t c = t.add(longer.c_str());
    EXPECT_EQ(c, 16);
    EXPECT_EQ(t.capacity(), 64u + 0x10000u);
    EXPECT_EQ(std::string(t.at(c)), longer);
    EXPECT_STREQ(t.at(a), "abc");

    // MA 0x00028210: a string of another table.
    StringTable other;
    EXPECT_EQ(other.capacity(), 0x40000u);
    EXPECT_EQ(other.addFrom(b, t), 4);
    EXPECT_STREQ(other.at(4), "hello");
    // Offset 3 is the NUL ending "MGI": the empty string, which is stored.
    EXPECT_EQ(other.addFrom(3, t), 12);
    EXPECT_EQ(other.addFrom(0, t), 0); // out of range: no string
}

TEST(EngineFrameHashTable, LazyAndRecreated) {
    FrameHashTable::destroy();
    FrameHashTable* t = FrameHashTable::get();
    ASSERT_TRUE(t);
    EXPECT_EQ(FrameHashTable::get(), t);
    EXPECT_EQ(t->size(), 0u);
    t->clear();
    EXPECT_TRUE(FrameHashTable::create());
    EXPECT_TRUE(FrameHashTable::get());
    FrameHashTable::destroy();
}

namespace {

std::vector<std::byte> tiffFile() {
    moe::test::Bytes b;
    b.raw("II").u8(42).u8(0).u32(16);               // header, the directory at 16
    b.u32(0x11223344).u32(0x55667788);              // strip data at 8
    b.u8(2).u8(0);                                  // two entries
    b.u8(0x11).u8(0x01).u8(4).u8(0).u32(2).u32(8);  // StripOffsets (0x111), LONG, 2, at 8
    b.u8(0x17).u8(0x01).u8(4).u8(0).u32(2).u32(40); // StripByteCounts (0x117)
    return b.data();
}

struct Pixels {
    int w = 2, h = 2;
    std::vector<std::uint32_t> p = {0xaabbccdd, 0x11223344, 0x00ff0000, 0x000000ff};
    std::vector<std::pair<int, int>> order;
    int width() const { return w; }
    int height() const { return h; }
    std::uint32_t pixel(int x, int y) const { return p[static_cast<std::size_t>(y * w + x)]; }
    void setPixel(int x, int y, std::uint32_t v) {
        order.emplace_back(x, y);
        p[static_cast<std::size_t>(y * w + x)] = v;
    }
};

} // namespace

using EngineTiff = MemReset;

TEST_F(EngineTiff, Helpers) {
    const test::TempDir dir("e01tiff");
    test::writeFile(dir.path() / "a.tif", tiffFile());
    test::writeFile(dir.path() / "pic.tif", test::bytesOf(std::string_view("\0\0\1\0MGIc", 8)));
    vfs::FileManager files;
    files.mapHostDrive('Z', dir.path());

    vfs::StreamIO s;
    ASSERT_TRUE(s.open(&files, "Z:\\a.tif", vfs::StreamIO::kRead));
    ASSERT_TRUE(s.seek(5));
    EXPECT_TRUE(tiff::isTiffStream(s));
    EXPECT_EQ(s.tell(), 5u); // the position is kept

    std::vector<tiff::DirectoryEntry> entries;
    ASSERT_TRUE(tiff::readFirstDirectory(s, entries));
    ASSERT_EQ(entries.size(), 2u);
    EXPECT_EQ(entries[0].tag, 0x111);
    EXPECT_EQ(entries[0].type, 4);
    EXPECT_EQ(entries[0].count, 2u);
    EXPECT_EQ(entries[0].value, 8u);
    EXPECT_EQ(entries[1].tag, 0x117);

    const std::uint32_t offsets[] = {12, 8};
    const std::uint32_t counts[] = {4, 2};
    std::byte out[6] = {};
    ASSERT_TRUE(tiff::readStrips(s, offsets, counts, out));
    EXPECT_EQ(out[0], std::byte{0x88});
    EXPECT_EQ(out[3], std::byte{0x55});
    EXPECT_EQ(out[4], std::byte{0x44});
    EXPECT_EQ(out[5], std::byte{0x33});
    const std::uint32_t tooFar[] = {40};
    EXPECT_FALSE(tiff::readStrips(s, tooFar, counts, out));
    EXPECT_FALSE(tiff::readStrips(s, {}, counts, out));
    s.close();

    vfs::StreamIO pic;
    ASSERT_TRUE(pic.open(&files, "Z:\\pic.tif", vfs::StreamIO::kRead));
    EXPECT_FALSE(tiff::isTiffStream(pic));
    EXPECT_FALSE(tiff::readFirstDirectory(pic, entries));

    std::string path;
    ASSERT_TRUE(mem::heapPath(tiff::tiffHeap(), &path));
    EXPECT_EQ(path, "$\\mgCore\\Graphics\\Bitmap\\");

    Pixels px;
    tiff::swapRedBlue(px);
    EXPECT_EQ(px.p, (std::vector<std::uint32_t>{0xaaddccbb, 0x11443322, 0x000000ff, 0x00ff0000}));
    EXPECT_EQ(px.order, (std::vector<std::pair<int, int>>{{0, 0}, {1, 0}, {0, 1}, {1, 1}}));
}

namespace {

struct PlainDB : DBNodeDB {
    std::unique_ptr<RuntimeObj> instantiate(std::uint32_t) override { return std::make_unique<DBNode>(); }
};

} // namespace

// MA 0x0002c5b0 ObjectDB::LoadFile: opened for reading, read, loaded.
TEST(EngineObjectDB, LoadFile) {
    using namespace ma::moe::test;
    Bytes b;
    dbHeader(b, 1, crc32::hashString("DB"));
    dbObject(b, crc32::hashString("DBNode"), 1);
    dbProp(b, key("Description"), 4, 9).raw("Form");
    const test::TempDir dir("e01db");
    test::writeFile(dir.path() / "form.ggf", b.data());
    vfs::FileManager files;
    files.mapHostDrive('Z', dir.path());
    PlainDB db;
    SerializeObj* first = db.loadFile(&files, "Z:\\form.ggf");
    ASSERT_TRUE(first);
    EXPECT_EQ(static_cast<DBNode*>(first)->description(), "Form");
    EXPECT_EQ(db.loadFile(&files, "Z:\\missing.ggf"), nullptr);
}
