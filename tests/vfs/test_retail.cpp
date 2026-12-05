// The retail disc, when OPENMA_GAME_DATA names it (the disc image or a
// folder of its files): it mounts, every archive verifies, and the game's
// lookups find what files.md says they find.
#include "TestData.h"
#include "core/Crc32.h"
#include "core/StringUtil.h"
#include "vfs/FileManager.h"
#include "vfs/MgfArchive.h"
#include "vfs/StreamIO.h"
#include "vfs/XdvdfsImage.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <atomic>
#include <format>
#include <mutex>
#include <thread>
#include <vector>

using namespace ma;
using namespace ma::vfs;

TEST(Retail, SourceMounts) {
    MA_REQUIRE_GAME_DATA();
    const GameSource& s = *test::gameSource();
    EXPECT_TRUE(s.usable()) << s.problem();
    ASSERT_TRUE(s.identity);
    EXPECT_EQ(s.identity->titleId, kMechAssaultTitleId);
    // The disc's default.xbe is media-patched; default.bak is the original.
    EXPECT_EQ(s.identityFile, "default.bak");
    const Vfs& disc = *test::gameData();
    for (const char* name :
         {"default.xbe", "default.bak", "Common.mgf", "text.mgf", "movies.mgf", "Audio/SFX.d1Bank",
          "Audio/Music.d1Bank", "media/Sound.xsb", "Movie/NTSC/MAIntro.bik"})
        EXPECT_TRUE(disc.exists(name)) << name;
    if (s.kind == GameSource::Kind::DiscImage) {
        // files.md section 10: a game-partition-only image.
        EXPECT_EQ(s.partitionOffset, 0u);
        const auto* image = dynamic_cast<const XdvdfsImage*>(s.files.get());
        ASSERT_TRUE(image);
        EXPECT_EQ(image->rootSector(), 264u);
        EXPECT_EQ(image->rootSize(), 1736u);
        EXPECT_EQ(image->fileCount(), 2121u);
    }
}

// Every archive on the disc: the packed header CRC, every block's CRC and
// inflated size, every entry's content CRC, path hash and folder hash.
TEST(Retail, EveryArchiveVerifies) {
    MA_REQUIRE_GAME_DATA();
    const Vfs& disc = *test::gameData();
    const auto paths = packagePaths(*test::gameSource()->files);
    ASSERT_EQ(paths.size(), 53u);
    std::atomic<std::size_t> next = 0, packed = 0, entries = 0;
    std::mutex mutex;
    std::vector<std::string> failures;
    auto work = [&] {
        for (std::size_t i; (i = next++) < paths.size();) {
            const std::string name = paths[i].substr(3);
            std::string error;
            const auto archive = MgfArchive::openArchive(disc.open(name), name, &error);
            if (archive && archive->verify(&error)) {
                packed += archive->packed() ? 1 : 0;
                entries += archive->entries().size();
                continue;
            }
            const std::lock_guard lock(mutex);
            failures.push_back(std::format("{}: {}", name, error));
        }
    };
    std::vector<std::jthread> threads;
    const unsigned count = std::clamp(std::thread::hardware_concurrency(), 1u, 8u);
    for (unsigned t = 0; t < count; ++t)
        threads.emplace_back(work);
    threads.clear();
    for (const std::string& f : failures)
        ADD_FAILURE() << f;
    // census.md section 0: 51 packed and 2 plain archives, 1,222,442 entries.
    EXPECT_EQ(packed.load(), 51u);
    EXPECT_EQ(entries.load(), 1222442u);
}

// The boot packages as the game mounts them (MA 0x000c7710, 0x00011f40) and
// the lookups by path hash (files.md section 2).
TEST(Retail, FindsFilesByHash) {
    MA_REQUIRE_GAME_DATA();
    GameSource source = *test::gameSource();
    std::string error;
    const auto files = mountPackages(source, bootPackagePaths(), false, &error);
    ASSERT_TRUE(files) << error;
    const auto* credits = files->findFileByHash(0x87d7fe66);
    ASSERT_TRUE(credits);
    EXPECT_EQ(files->packages()[credits->package].name, "D:\\Text.mgf");
    EXPECT_EQ(files->findFile("\\text\\english\\credits.mgtext"), credits);
    EXPECT_TRUE(files->findFileByHash(0xd97b28ec)) << "\\Missions\\campaign.ini in Common.mgf";

    StreamIO s;
    ASSERT_TRUE(s.open(files.get(), "Text/English/Credits.mgText", StreamIO::kRead)) << s.lastError();
    EXPECT_EQ(s.size(), credits->size);
    std::vector<std::byte> data(s.size());
    ASSERT_EQ(s.read(data), data.size());
    EXPECT_EQ(crc32::update(data), credits->crc);
    // A ChunkIO file (census.md 4.1): 00 00 01 00 "MGIc".
    ASSERT_GE(data.size(), 8u);
    EXPECT_EQ(std::string(reinterpret_cast<const char*>(data.data()) + 4, 4), "MGIc");
    s.close();
    // Mission01.wdf lives in Common.mgf; its own archive mounts after it.
    EXPECT_TRUE(files->exists("\\Missions\\Mission01.wdf"));
    ASSERT_TRUE(files->addPackage("D:\\Mission01.mgf", &error)) << error;
    EXPECT_EQ(files->packages().size(), 4u);
}
