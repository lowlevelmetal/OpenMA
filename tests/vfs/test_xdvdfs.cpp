// The Xbox disc file system reader (docs/formats/xdvdfs.md), on images made
// by the test.
#include "TestData.h"
#include "core/StringUtil.h"
#include "vfs/XdvdfsImage.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <format>
#include <memory>
#include <random>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::vfs;

namespace {

// An image placed `offset` bytes into an otherwise empty (all zero) file of
// `size` bytes, without holding the zeros: a full disc dump's layout.
class PlacedFile final : public RandomAccessFile {
public:
    PlacedFile(std::vector<std::byte> data, std::uint64_t offset, std::uint64_t size)
        : m_data(std::move(data)), m_offset(offset), m_size(size) {}
    std::uint64_t size() const override { return m_size; }
    std::size_t readAt(std::uint64_t offset, std::span<std::byte> out) const override {
        if (offset >= m_size)
            return 0;
        const std::size_t n = static_cast<std::size_t>(std::min<std::uint64_t>(out.size(), m_size - offset));
        for (std::size_t i = 0; i < n; ++i) {
            const std::uint64_t at = offset + i;
            out[i] = at >= m_offset && at - m_offset < m_data.size() ? m_data[at - m_offset] : std::byte{0};
        }
        return n;
    }

private:
    std::vector<std::byte> m_data;
    std::uint64_t m_offset, m_size;
};

std::shared_ptr<XdvdfsImage> open(std::vector<std::byte> image, std::string* error = nullptr) {
    return XdvdfsImage::openImage(std::make_shared<MemoryFile>(std::move(image)), "test", error);
}

std::string text(const std::shared_ptr<RandomAccessFile>& f) {
    if (!f)
        return "<none>";
    const auto data = f->readAll();
    return {reinterpret_cast<const char*>(data.data()), data.size()};
}

std::vector<test::DiscFile> sampleFiles() {
    return {
        {"default.xbe", test::bytesOf("xbe")},
        {"Audio/SFX.d1Bank", test::bytesOf("sfx")},
        {"Audio/Music.d1Bank", test::bytesOf("music")},
        {"Movie/NTSC/English/MAIntro.bik", test::bytesOf("intro")},
        {"Movie/PAL/MAIntro.bik", test::bytesOf("pal intro")},
        {"empty.txt", {}},
        {"Common.mgf", std::vector<std::byte>(5000, std::byte{0x5A})},
    };
}

} // namespace

TEST(Xdvdfs, ReadsTheTreeAndFiles) {
    std::string error;
    const auto image = open(test::makeXdvdfsImage(sampleFiles()), &error);
    ASSERT_TRUE(image) << error;
    EXPECT_EQ(image->partitionOffset(), 0u);
    EXPECT_EQ(image->fileCount(), 7u);
    EXPECT_EQ(image->directoryCount(), 5u); // Audio, Movie, NTSC, English, PAL
    EXPECT_EQ(text(image->open("default.xbe")), "xbe");
    EXPECT_EQ(text(image->open("movie/ntsc/english/maintro.bik")), "intro");
    // Names are matched without regard to case, with either slash.
    EXPECT_EQ(text(image->open("MOVIE\\PAL\\MAINTRO.BIK")), "pal intro");
    EXPECT_EQ(image->open("Common.mgf")->size(), 5000u);
    EXPECT_EQ(image->open("empty.txt")->size(), 0u);
    EXPECT_FALSE(image->open("Movie"));
    EXPECT_FALSE(image->open("missing"));
    EXPECT_TRUE(image->exists("audio/sfx.d1bank"));
    EXPECT_FALSE(image->exists("audio"));
    const auto dir = image->stat("Movie/NTSC");
    ASSERT_TRUE(dir);
    EXPECT_TRUE(dir->isDirectory);
    const auto file = image->stat("audio/music.d1bank");
    ASSERT_TRUE(file);
    EXPECT_EQ(file->size, 5u);
    EXPECT_GT(file->mtime, 0) << "every entry has the mastering time";
    std::vector<std::string> paths;
    image->forEachFile([&](const EntryInfo& e) { paths.push_back(e.path); });
    std::ranges::sort(paths);
    EXPECT_EQ(paths, (std::vector<std::string>{"audio/music.d1bank", "audio/sfx.d1bank", "common.mgf",
                                               "default.xbe", "empty.txt", "movie/ntsc/english/maintro.bik",
                                               "movie/pal/maintro.bik"}));
}

// A folder whose table spans several sectors: entries never cross a sector,
// the gap is 0xFF, and the search tree links them across sectors.
TEST(Xdvdfs, ReadsATableOfSeveralSectors) {
    std::vector<test::DiscFile> files;
    for (int i = 0; i < 300; ++i)
        files.push_back(
            {std::format("Dir/A_long_file_name_number_{:03}.txt", i), test::bytesOf(std::to_string(i))});
    const auto bytes = test::makeXdvdfsImage(files);
    std::string error;
    const auto image = open(bytes, &error);
    ASSERT_TRUE(image) << error;
    EXPECT_EQ(image->fileCount(), 300u);
    // 300 entries of 52 bytes: a table of 8 sectors.
    for (int i = 0; i < 300; i += 37)
        EXPECT_EQ(text(image->open(std::format("dir/a_long_file_name_number_{:03}.txt", i))),
                  std::to_string(i));
    EXPECT_EQ(text(image->open("dir/a_long_file_name_number_299.txt")), "299");
}

TEST(Xdvdfs, ParseDirectoryWalksTheTreeInOrder) {
    const auto bytes = test::makeXdvdfsImage({{"b", {}}, {"C", {}}, {"a", {}}, {"D", {}}, {"e", {}}});
    // The root table is the first one after the volume descriptor.
    const std::size_t root = 33 * 2048;
    const std::uint32_t size = loadLE<std::uint32_t>(bytes.data() + 32 * 2048 + 0x18);
    std::vector<XdvdfsImage::DirectoryEntry> entries;
    std::string error;
    ASSERT_TRUE(XdvdfsImage::parseDirectory(std::span(bytes).subspan(root, size), entries, &error)) << error;
    std::vector<std::string> names;
    for (const auto& e : entries)
        names.push_back(e.name);
    EXPECT_EQ(names, (std::vector<std::string>{"a", "b", "C", "D", "e"}));
    // An empty table, or one of padding only, is an empty folder.
    EXPECT_TRUE(XdvdfsImage::parseDirectory({}, entries));
    EXPECT_TRUE(entries.empty());
    const std::vector<std::byte> padding(2048, std::byte{0xFF});
    EXPECT_TRUE(XdvdfsImage::parseDirectory(padding, entries));
    EXPECT_TRUE(entries.empty());
}

// The game partition of a full disc dump starts further in: the descriptor
// is probed at each base the Xbox disc formats use.
TEST(Xdvdfs, ProbesThePartitionBases) {
    const auto bytes = test::makeXdvdfsImage(sampleFiles());
    for (const std::uint64_t base : XdvdfsImage::kPartitionOffsets) {
        auto placed = std::make_shared<PlacedFile>(bytes, base, base + bytes.size() + 0x10000);
        EXPECT_EQ(XdvdfsImage::probe(*placed), base);
        std::string error;
        const auto image = XdvdfsImage::openImage(placed, "dump", &error);
        ASSERT_TRUE(image) << std::format("0x{:x}: {}", base, error);
        EXPECT_EQ(image->partitionOffset(), base);
        EXPECT_EQ(text(image->open("Movie/PAL/MAIntro.bik")), "pal intro");
    }
}

TEST(Xdvdfs, RefusesWhatIsNoXboxDisc) {
    std::string error;
    EXPECT_FALSE(open({}, &error));
    EXPECT_FALSE(error.empty());
    EXPECT_FALSE(open(std::vector<std::byte>(0x20000), &error));
    // Both copies of the magic are needed.
    auto bytes = test::makeXdvdfsImage(sampleFiles());
    bytes[32 * 2048 + 0x7EC] = std::byte{'m'};
    EXPECT_FALSE(open(bytes, &error));
    EXPECT_FALSE(XdvdfsImage::openImage(std::filesystem::path("/no/such/image.iso"), &error));
}

TEST(Xdvdfs, RefusesDamagedTables) {
    const auto good = test::makeXdvdfsImage(sampleFiles());
    const std::size_t vd = 32 * 2048;
    const std::size_t root = loadLE<std::uint32_t>(good.data() + vd + 0x14) * std::size_t(2048);
    std::string error;
    {
        // The root table past the end of the image.
        auto bytes = good;
        bytes[vd + 0x14] = std::byte{0xFF};
        bytes[vd + 0x15] = std::byte{0xFF};
        bytes[vd + 0x16] = std::byte{0xFF};
        EXPECT_FALSE(open(bytes, &error));
    }
    {
        // A cycle in the search tree: a leaf's child link pointing back at
        // its parent.
        auto bytes = good;
        const auto entryAt = [&](std::string_view name) {
            const auto it = std::search(bytes.begin() + static_cast<std::ptrdiff_t>(root),
                                        bytes.begin() + static_cast<std::ptrdiff_t>(root + 2048),
                                        reinterpret_cast<const std::byte*>(name.data()),
                                        reinterpret_cast<const std::byte*>(name.data() + name.size()));
            return static_cast<std::size_t>(it - bytes.begin()) - root - 14;
        };
        // AUDIO is COMMON.MGF's left child (the root is DEFAULT.XBE).
        const std::size_t audio = entryAt("Audio"), common = entryAt("Common.mgf");
        ASSERT_EQ(loadLE<std::uint16_t>(bytes.data() + root + common) * 4u, audio);
        bytes[root + audio] = std::byte(common / 4);
        bytes[root + audio + 1] = std::byte{0};
        EXPECT_FALSE(open(bytes, &error));
        EXPECT_NE(error.find("twice"), std::string::npos) << error;
    }
    {
        // A folder whose table is the root's own: a loop.
        auto bytes = test::makeXdvdfsImage({{"Loop/file", test::bytesOf("x")}});
        const std::size_t r = loadLE<std::uint32_t>(bytes.data() + vd + 0x14) * std::size_t(2048);
        const std::uint32_t rootSector = loadLE<std::uint32_t>(bytes.data() + vd + 0x14);
        const std::uint32_t rootSize = loadLE<std::uint32_t>(bytes.data() + vd + 0x18);
        std::memcpy(bytes.data() + r + 4, &rootSector, 4);
        std::memcpy(bytes.data() + r + 8, &rootSize, 4);
        EXPECT_FALSE(open(bytes, &error));
        EXPECT_NE(error.find("loop"), std::string::npos) << error;
    }
    {
        // An entry running across the end of its sector: a root table of two
        // sectors whose second entry starts 12 bytes before the boundary.
        auto bytes = test::makeXdvdfsImage({{"f", {}}});
        const std::size_t r = loadLE<std::uint32_t>(bytes.data() + vd + 0x14) * std::size_t(2048);
        bytes.resize(r + 2 * 2048, std::byte{0xFF});
        auto entry = [&](std::size_t at, std::uint16_t right, std::string_view name) {
            const std::uint16_t left = 0;
            const std::uint32_t sector = 0, size = 0;
            std::memcpy(bytes.data() + r + at, &left, 2);
            std::memcpy(bytes.data() + r + at + 2, &right, 2);
            std::memcpy(bytes.data() + r + at + 4, &sector, 4);
            std::memcpy(bytes.data() + r + at + 8, &size, 4);
            bytes[r + at + 12] = std::byte{0x20};
            bytes[r + at + 13] = std::byte(name.size());
            std::memcpy(bytes.data() + r + at + 14, name.data(), name.size());
        };
        entry(0, 2036 / 4, "a");
        entry(2036, 0, "bbbbbbbbbb");
        const std::uint32_t tableSize = 2036 + 24;
        std::memcpy(bytes.data() + vd + 0x18, &tableSize, 4);
        EXPECT_FALSE(open(bytes, &error));
        EXPECT_NE(error.find("malformed"), std::string::npos) << error;
        // The same entry 12 bytes earlier is fine.
        entry(0, 2024 / 4, "a");
        entry(2024, 0, "bbbbbbbbbb");
        EXPECT_TRUE(open(bytes, &error)) << error;
    }
}

// Damaged images are refused or read, never crash or hang.
TEST(Xdvdfs, SurvivesRandomDamage) {
    const auto good = test::makeXdvdfsImage(sampleFiles());
    std::mt19937 rng(1234);
    const std::size_t vd = 32 * 2048;
    const std::size_t tablesEnd = 40 * 2048;
    for (int round = 0; round < 500; ++round) {
        auto bytes = good;
        const int flips = 1 + static_cast<int>(rng() % 8);
        for (int i = 0; i < flips; ++i) {
            const std::size_t at = vd + 0x14 + rng() % (tablesEnd - vd - 0x14);
            bytes[at] = std::byte(rng());
        }
        std::string error;
        if (const auto image = open(bytes, &error))
            image->forEachFile([&](const EntryInfo& e) { (void)image->open(e.path); });
    }
    for (std::size_t cut = 0; cut < good.size(); cut += 509) {
        std::string error;
        (void)open(std::vector<std::byte>(good.begin(), good.begin() + static_cast<std::ptrdiff_t>(cut)),
                   &error);
    }
}
