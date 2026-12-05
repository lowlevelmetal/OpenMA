// The .mgf archive readers (docs/formats/mgf.md): plain "mgf " archives and
// the packed wrapper, on archives made by the test.
#include "TestData.h"
#include "core/Crc32.h"
#include "vfs/MgfArchive.h"
#include "vfs/PackedMgf.h"

#include <gtest/gtest.h>
#include <miniz.h>

#include <algorithm>
#include <format>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::vfs;

namespace {

// A zlib stream at best compression, as the disc's blocks are ("78 DA").
std::vector<std::byte> deflate(std::span<const std::byte> data) {
    mz_ulong size = mz_compressBound(static_cast<mz_ulong>(data.size()));
    std::vector<std::byte> out(size);
    EXPECT_EQ(mz_compress2(reinterpret_cast<unsigned char*>(out.data()), &size,
                           reinterpret_cast<const unsigned char*>(data.data()),
                           static_cast<mz_ulong>(data.size()), MZ_BEST_COMPRESSION),
              MZ_OK);
    out.resize(size);
    return out;
}

std::shared_ptr<MgfArchive> open(std::vector<std::byte> bytes, std::string* error = nullptr,
                                 bool tree = true) {
    return MgfArchive::openArchive(std::make_shared<MemoryFile>(std::move(bytes)), "test.mgf", error, tree);
}

std::string text(const std::shared_ptr<RandomAccessFile>& f) {
    if (!f)
        return "<none>";
    const auto data = f->readAll();
    return {reinterpret_cast<const char*>(data.data()), data.size()};
}

std::vector<test::MgfFile> sampleFiles() {
    std::vector<test::MgfFile> files = {
        {"\\Text\\English\\Credits.mgText", test::bytesOf("English credits")},
        {"\\Text\\French\\Credits.mgText", test::bytesOf("French credits")},
        {"\\Text\\German\\Credits.mgText", test::bytesOf("English credits")}, // shares the English data
        {"\\Missions\\campaign.ini", test::bytesOf("[Campaign]\r\n"), 0x3D000000},
        {"\\readme.txt", test::bytesOf("top")},
    };
    // Something larger than a few blocks, not too regular.
    std::vector<std::byte> big(300000);
    std::mt19937 rng(7);
    for (std::size_t i = 0; i < big.size(); ++i)
        big[i] = std::byte(i % 251 < 200 ? (i / 7) & 0xFF : rng() & 0xFF);
    files.push_back({"\\Models\\big.bin", std::move(big)});
    return files;
}

void checkSample(const MgfArchive& a) {
    EXPECT_EQ(a.header().fileCount, 6u);
    EXPECT_EQ(a.header().sharedCount, 1u);
    EXPECT_TRUE(a.hasTree());
    EXPECT_EQ(a.entryPath(0), "\\Text\\English\\Credits.mgText");
    EXPECT_EQ(a.entryPath(4), "\\readme.txt");
    EXPECT_EQ(text(a.open("text/english/credits.mgtext")), "English credits");
    EXPECT_EQ(text(a.open("TEXT\\GERMAN\\CREDITS.MGTEXT")), "English credits");
    EXPECT_EQ(text(a.open("readme.txt")), "top");
    const auto* e = a.findByHash(crc32::hashStringNoCase("\\Missions\\campaign.ini"));
    ASSERT_TRUE(e);
    EXPECT_EQ(e->mtime, 0x3D000000u);
    EXPECT_EQ(text(a.openEntry(*e)), "[Campaign]\r\n");
    const auto big = a.open("models/big.bin");
    ASSERT_TRUE(big);
    const auto expect = sampleFiles().back().data;
    EXPECT_EQ(big->readAll(), expect);
    // Reads that straddle the packed blocks.
    std::vector<std::byte> part(5000);
    ASSERT_TRUE(big->readExact(0x1F000, part));
    EXPECT_TRUE(std::ranges::equal(part, std::span(expect).subspan(0x1F000, 5000)));
    const auto dir = a.stat("text/french");
    ASSERT_TRUE(dir);
    EXPECT_TRUE(dir->isDirectory);
    EXPECT_FALSE(a.open("text"));
    std::size_t count = 0;
    a.forEachFile([&](const EntryInfo&) { ++count; });
    EXPECT_EQ(count, 6u);
    std::string error;
    EXPECT_TRUE(a.verify(&error)) << error;
}

} // namespace

TEST(Mgf, ReadsAPlainArchive) {
    for (const std::uint32_t align : {16u, 0u}) {
        std::string error;
        const auto a = open(test::makeMgfArchive(sampleFiles(), align), &error);
        ASSERT_TRUE(a) << error;
        EXPECT_FALSE(a->packed());
        EXPECT_EQ(a->header().dataAlign, align);
        checkSample(*a);
    }
}

// MA 0x00020970 FileManager::LoadMgfDirectory reads the tree only in its
// directory-tree mode; retail reads the header and file table alone.
TEST(Mgf, ReadsTheFileTableWithoutTheTree) {
    const auto a = open(test::makeMgfArchive(sampleFiles()), nullptr, false);
    ASSERT_TRUE(a);
    EXPECT_FALSE(a->hasTree());
    EXPECT_EQ(a->entries().size(), 6u);
    EXPECT_EQ(a->entries()[0].node, -1);
    EXPECT_EQ(a->entryPath(0), "");
    EXPECT_TRUE(a->findByHash(0x87d7fe66u));
    EXPECT_FALSE(a->open("readme.txt"));
}

TEST(Mgf, ReadsAPackedArchive) {
    const auto plain = test::makeMgfArchive(sampleFiles());
    for (const std::uint32_t blockSize : {0x20000u, 0x1000u}) {
        for (const bool compressed : {false, true}) {
            // A stored 128 KiB block is larger than the original's 128 KiB
            // reads, so it cannot occur.
            if (!compressed && blockSize == 0x20000)
                continue;
            SCOPED_TRACE(std::format("block size 0x{:x}, {}", blockSize, compressed ? "deflated" : "stored"));
            std::string error;
            const auto a = open(
                test::makePackedMgf(plain, blockSize, compressed ? deflate : test::ZlibCompressor{}), &error);
            ASSERT_TRUE(a) << error;
            ASSERT_TRUE(a->packed());
            EXPECT_EQ(a->packed()->header().unpackedSize, plain.size());
            EXPECT_EQ(a->packed()->blocks().size(), (plain.size() + blockSize - 1) / blockSize);
            EXPECT_EQ(a->data()->readAll(), plain);
            checkSample(*a);
        }
    }
}

// MA 0x0002d2c0 Zip::ParsePackedHeader: the magic, then the CRC over the
// header's tail and the block table.
TEST(Mgf, PackedHeaderIsChecked) {
    const auto plain = test::makeMgfArchive(sampleFiles());
    const auto good = test::makePackedMgf(plain, 0x1000, deflate);
    ASSERT_TRUE(PackedMgf::isPacked(good));
    EXPECT_FALSE(PackedMgf::isPacked(plain));
    std::string error;
    for (const std::size_t at : {std::size_t(0), std::size_t(0x0C), std::size_t(0x24)}) {
        auto bytes = good;
        bytes[at] ^= std::byte{1};
        EXPECT_FALSE(open(bytes, &error)) << at;
        EXPECT_NE(error.find("CRC"), std::string::npos) << error;
    }
    EXPECT_FALSE(PackedMgf::open(std::make_shared<MemoryFile>(plain), &error));
    EXPECT_FALSE(PackedMgf::open(
        std::make_shared<MemoryFile>(std::vector<std::byte>(good.begin(), good.begin() + 0x30)), &error));
}

// MA 0x00029190 FileCopy::DecompressAndWrite: each block's CRC is checked
// before it is inflated.
TEST(Mgf, DamagedBlocksAreFound) {
    const auto plain = test::makeMgfArchive(sampleFiles());
    const auto good = test::makePackedMgf(plain, 0x1000, deflate);
    const auto packed = PackedMgf::open(std::make_shared<MemoryFile>(good));
    ASSERT_TRUE(packed);
    std::string error;
    EXPECT_TRUE(packed->verify(&error)) << error;
    // Damage the middle of the last full block.
    const auto& blocks = packed->blocks();
    ASSERT_GT(blocks.size(), 10u);
    const std::size_t victim = blocks.size() - 2;
    auto bytes = good;
    bytes[blocks[victim].offset + blocks[victim].packedSize / 2] ^= std::byte{0x40};
    const auto damaged = PackedMgf::open(std::make_shared<MemoryFile>(bytes));
    ASSERT_TRUE(damaged) << "the header and table are intact";
    EXPECT_FALSE(damaged->verify(&error));
    EXPECT_NE(error.find(std::format("block {} CRC", victim)), std::string::npos) << error;
    std::vector<std::byte> out;
    EXPECT_FALSE(damaged->decodeBlock(victim, out, &error));
    EXPECT_TRUE(damaged->decodeBlock(0, out, &error)) << error;
    // A read through the damaged block stops short.
    std::vector<std::byte> all(damaged->size());
    EXPECT_EQ(damaged->readAt(0, all), victim * 0x1000);
    // The archive opens (its tables are in the first blocks) but does not verify.
    const auto a = open(bytes, &error);
    ASSERT_TRUE(a) << error;
    EXPECT_FALSE(a->verify(&error));
}

TEST(Mgf, VerifyFindsWrongCrcsAndHashes) {
    std::string error;
    {
        auto bytes = test::makeMgfArchive(sampleFiles());
        bytes[0x40 + 28 * 1 + 0x0C] ^= std::byte{1}; // file 1's content CRC
        const auto a = open(bytes);
        ASSERT_TRUE(a);
        EXPECT_FALSE(a->verify(&error));
        EXPECT_NE(error.find("content CRC"), std::string::npos) << error;
    }
    {
        auto bytes = test::makeMgfArchive(sampleFiles());
        bytes[0x40 + 28 * 4 + 0x10] ^= std::byte{1}; // file 4's path hash
        const auto a = open(bytes);
        ASSERT_TRUE(a);
        EXPECT_FALSE(a->verify(&error));
        EXPECT_NE(error.find("path hash"), std::string::npos) << error;
    }
}

TEST(Mgf, RefusesMalformedHeaders) {
    const auto good = test::makeMgfArchive(sampleFiles());
    std::string error;
    EXPECT_FALSE(open({}, &error));
    EXPECT_FALSE(open(std::vector<std::byte>(0x40), &error));
    {
        auto bytes = good;
        bytes[4] = std::byte{3}; // the version is checked exactly
        EXPECT_FALSE(open(bytes, &error));
        EXPECT_NE(error.find("version"), std::string::npos) << error;
    }
    {
        auto bytes = good;
        bytes[0x10] ^= std::byte{4}; // fileTableBytes != fileCount * 28
        EXPECT_FALSE(open(bytes, &error));
    }
    {
        auto bytes = good;
        bytes[0x1C] ^= std::byte{4}; // nodeTableBytes != nodeCount * 24
        EXPECT_FALSE(open(bytes, &error));
        EXPECT_TRUE(open(bytes, &error, false)) << "only checked when the tree is read";
    }
}

// Damaged and cut archives are refused or read, never crash.
TEST(Mgf, SurvivesRandomDamage) {
    const auto plain = test::makeMgfArchive(sampleFiles());
    const auto packed = test::makePackedMgf(plain, 0x1000, deflate);
    std::mt19937 rng(99);
    for (const auto* good : {&plain, &packed}) {
        for (int round = 0; round < 300; ++round) {
            auto bytes = *good;
            const int flips = 1 + static_cast<int>(rng() % 6);
            for (int i = 0; i < flips; ++i)
                bytes[rng() % std::min<std::size_t>(bytes.size(), 0x800)] = std::byte(rng());
            std::string error;
            if (const auto a = open(bytes, &error)) {
                (void)a->verify(&error);
                a->forEachFile([&](const EntryInfo& e) { (void)text(a->open(e.path)); });
            }
        }
        for (std::size_t cut = 0; cut < good->size(); cut += 397) {
            std::string error;
            if (const auto a = open(
                    std::vector<std::byte>(good->begin(), good->begin() + static_cast<std::ptrdiff_t>(cut)),
                    &error))
                (void)a->verify(&error);
        }
    }
}
