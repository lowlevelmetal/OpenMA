// Parity tests of the engine's file layer (docs/parity/files.md): the path
// rules, FileManager and StreamIO. Each test names the original function
// whose rule it checks.
#include "TestData.h"
#include "core/Crc32.h"
#include "vfs/FileCache.h"
#include "vfs/FileManager.h"
#include "vfs/MgfArchive.h"
#include "vfs/Path.h"
#include "vfs/StreamIO.h"
#include "vfs/XdvdfsImage.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::vfs;

namespace {

std::string text(const std::vector<std::byte>& data) {
    return {reinterpret_cast<const char*>(data.data()), data.size()};
}

// A disc image (in memory) holding `files`, as D:.
std::shared_ptr<const FileSystem> disc(const std::vector<test::DiscFile>& files) {
    auto image = XdvdfsImage::openImage(std::make_shared<MemoryFile>(test::makeXdvdfsImage(files)), "test");
    EXPECT_TRUE(image);
    return image;
}

std::vector<std::byte> readAll(StreamIO& s) {
    std::vector<std::byte> out(s.size());
    if (!out.empty()) {
        EXPECT_EQ(s.read(out), out.size());
    }
    return out;
}

} // namespace

// --- MA 0x00028720 Path::MakeAbsolute ---------------------------------------

TEST(ParityPath, MakeAbsoluteKeepsRootedAndDrivePaths) {
    EXPECT_EQ(path::makeAbsolute("\\Text\\English\\Credits.mgText", "\\Movie\\"),
              "\\Text\\English\\Credits.mgText");
    EXPECT_EQ(path::makeAbsolute("D:\\Common.mgf", "\\"), "D:\\Common.mgf");
    EXPECT_EQ(path::makeAbsolute("d:/Movie/NTSC/MAIntro.bik", "\\"), "d:\\Movie\\NTSC\\MAIntro.bik");
    // A drive with no folder stays as written.
    EXPECT_EQ(path::makeAbsolute("D:foo.txt", "\\a\\"), "D:foo.txt");
    // Only a letter makes a drive: "1:" is a folder name to the engine.
    EXPECT_EQ(path::makeAbsolute("1:\\x", "\\a\\"), "\\a\\1:\\x");
}

TEST(ParityPath, MakeAbsoluteResolvesAgainstTheCurrentDirectory) {
    // files.md section 3's example.
    EXPECT_EQ(path::makeAbsolute("Fonts/English/X.mgFont", "\\"), "\\Fonts\\English\\X.mgFont");
    EXPECT_EQ(path::makeAbsolute("X.mgFont", "\\Fonts\\"), "\\Fonts\\X.mgFont");
    EXPECT_EQ(path::makeAbsolute("English\\X.mgFont", "\\Fonts\\"), "\\Fonts\\English\\X.mgFont");
    // One leading ".\" is dropped.
    EXPECT_EQ(path::makeAbsolute(".\\X.mgFont", "\\Fonts\\"), "\\Fonts\\X.mgFont");
    EXPECT_EQ(path::makeAbsolute("./English/X.mgFont", "\\Fonts\\"), "\\Fonts\\English\\X.mgFont");
    // One leading "..\" goes up a level; nothing else is resolved.
    EXPECT_EQ(path::makeAbsolute("..\\x\\f.txt", "\\a\\b\\"), "\\a\\x\\f.txt");
    EXPECT_EQ(path::makeAbsolute("..\\..\\f.txt", "\\a\\b\\"), "\\a\\..\\f.txt");
    EXPECT_EQ(path::makeAbsolute("a\\..\\b\\f", "\\"), "\\a\\..\\b\\f");
    // The parent of "\" is "": the result is left relative.
    EXPECT_EQ(path::makeAbsolute("..\\f.txt", "\\"), "f.txt");
    // A folder alone keeps its trailing '\'.
    EXPECT_EQ(path::makeAbsolute("Movie\\", "\\"), "\\Movie\\");
    // Dots in folder names are not extensions.
    EXPECT_EQ(path::makeAbsolute("dir.d\\file", "\\"), "\\dir.d\\file");
    EXPECT_EQ(path::makeAbsolute("a.b.c", "\\"), "\\a.b.c");
}

TEST(ParityPath, MakeAbsoluteWithoutACurrentDirectory) {
    EXPECT_EQ(path::makeAbsolute("f", ""), "\\f");
    // The folders are dropped.
    EXPECT_EQ(path::makeAbsolute("x\\f", ""), "\\f");
    EXPECT_EQ(path::makeAbsolute("..\\x\\f", ""), "\\x\\f");
}

// MA 0x000285f0 Path::Split (the C runtime's _splitpath and _makepath).
TEST(ParityPath, SplitSeparatesFoldersFromTheName) {
    const auto s = path::split("D:/Movie/NTSC/MAIntro.bik");
    ASSERT_TRUE(s);
    EXPECT_EQ(s->dir, "D:\\Movie\\NTSC\\");
    EXPECT_EQ(s->file, "MAIntro.bik");
    EXPECT_FALSE(path::split(""));
    const auto bare = path::split("name");
    ASSERT_TRUE(bare);
    EXPECT_EQ(bare->dir, "");
    EXPECT_EQ(bare->file, "name");
}

// MA 0x000283e0 Path::GetParentDir
TEST(ParityPath, ParentDir) {
    EXPECT_EQ(path::parentDir("\\a\\b\\"), "\\a\\");
    EXPECT_EQ(path::parentDir("\\a\\b"), "\\a\\");
    EXPECT_EQ(path::parentDir("\\a\\"), "\\");
    EXPECT_EQ(path::parentDir("\\"), "");
    EXPECT_EQ(path::parentDir(""), "\\");
}

// The lookup key: Crc32::HashStrNoCase (MA 0x0001c280) of MakeAbsolute's
// result (files.md section 2's vectors).
TEST(ParityPath, HashesOfNormalisedPaths) {
    const auto key = [](std::string_view p) { return crc32::hashStringNoCase(path::makeAbsolute(p, "\\")); };
    EXPECT_EQ(key("\\"), 0x4f200dadu);
    EXPECT_EQ(key("text/english/credits.mgtext"), 0x87d7fe66u);
    EXPECT_EQ(key("\\Text\\English\\Credits.mgText"), 0x87d7fe66u);
    EXPECT_EQ(key("Missions/campaign.ini"), 0xd97b28ecu);
    EXPECT_EQ(key("D:\\Common.mgf"), 0xfbd13caau);
    EXPECT_EQ(key("d:/mission01.mgf"), 0xeace88b5u);
}

// MA 0x00028460 Path::SetCurrentDir, 0x00028f70 PushDir, 0x00028e00 PopDir
TEST(ParityPath, CurrentDirectoryStack) {
    CurrentDirectory cwd;
    EXPECT_EQ(cwd.get(), "\\");
    cwd.set("/Movie");
    EXPECT_EQ(cwd.get(), "\\Movie\\");
    cwd.set("NTSC");
    EXPECT_EQ(cwd.get(), "\\Movie\\NTSC\\");
    cwd.set("..\\PAL");
    EXPECT_EQ(cwd.get(), "\\Movie\\PAL\\");
    cwd.set(".\\English\\");
    EXPECT_EQ(cwd.get(), "\\Movie\\PAL\\English\\");
    EXPECT_EQ(cwd.makeAbsolute("x.bik"), "\\Movie\\PAL\\English\\x.bik");
    cwd.push("D:\\");
    EXPECT_EQ(cwd.get(), "D:\\");
    // An empty push saves the directory and keeps it.
    cwd.push("");
    EXPECT_EQ(cwd.get(), "D:\\");
    EXPECT_EQ(cwd.depth(), 2u);
    EXPECT_TRUE(cwd.pop());
    EXPECT_TRUE(cwd.pop());
    EXPECT_EQ(cwd.get(), "\\Movie\\PAL\\English\\");
    EXPECT_FALSE(cwd.pop());
}

// --- FileManager (MA 0x0001f650-0x00021160) ---------------------------------

// MA 0x00020970 FileManager::LoadMgfDirectory: a known hash is replaced only
// by a strictly newer entry.
TEST(ParityFileManager, NewerEntriesReplaceOlderOnes) {
    auto mgf = [](std::string_view content, std::uint32_t mtime) {
        return test::makeMgfArchive(
            {{"\\Shared\\file.txt", test::bytesOf(content), mtime},
             {"\\Own\\" + std::string(content) + ".txt", test::bytesOf(content), mtime}});
    };
    FileManager files;
    files.mapDrive('D', disc({{"base.mgf", mgf("base", 100)},
                              {"older.mgf", mgf("older", 99)},
                              {"same.mgf", mgf("same", 100)},
                              {"newer.mgf", mgf("newer", 101)}}));
    auto content = [&] {
        const auto* r = files.findFile("\\shared\\file.txt");
        return r ? text(files.openRecord(*r)->readAll()) : std::string();
    };
    ASSERT_TRUE(files.addPackage("D:\\base.mgf"));
    EXPECT_EQ(content(), "base");
    ASSERT_TRUE(files.addPackage("D:\\older.mgf"));
    EXPECT_EQ(content(), "base");
    ASSERT_TRUE(files.addPackage("D:\\same.mgf"));
    EXPECT_EQ(content(), "base");
    ASSERT_TRUE(files.addPackage("d:/newer.mgf"));
    EXPECT_EQ(content(), "newer");
    EXPECT_EQ(files.packages().size(), 4u);
    EXPECT_EQ(files.packages()[3].name, "d:\\newer.mgf");
    EXPECT_EQ(files.fileCount(), 5u);
    EXPECT_TRUE(files.findFile("\\own\\older.txt"));
}

// MA 0x00020f10 FileManager::AddPackage, 0x00020190 FindFile: a package is
// opened raw from its drive, and files are found by the hash of the
// lower-cased absolute path only.
TEST(ParityFileManager, FindsFilesByPathHash) {
    FileManager files;
    files.mapDrive('D', disc(test::minimalDiscFiles()));
    EXPECT_FALSE(files.addPackage("Text.mgf")) << "a package path without a drive names no disc file";
    std::string error;
    EXPECT_FALSE(files.addPackage("D:\\missing.mgf", &error));
    EXPECT_FALSE(error.empty());
    ASSERT_TRUE(files.addPackage("D:\\Text.mgf"));
    ASSERT_TRUE(files.addPackage("D:\\Common.mgf")) << "a packed archive mounts as the archive it holds";
    const auto* credits = files.findFileByHash(0x87d7fe66);
    ASSERT_TRUE(credits);
    EXPECT_EQ(files.findFile("\\TEXT\\english\\Credits.mgText"), credits);
    // FindFile hashes what it is given: callers pass MakeAbsolute's result.
    EXPECT_FALSE(files.findFile("text\\english\\credits.mgtext"));
    EXPECT_TRUE(files.findFileByHash(0xd97b28ec));
    EXPECT_EQ(text(files.openRecord(*credits)->readAll()), "credits");
}

// MA 0x00024920 File::Exists, 0x00024320 File::GetTime, 0x0001f900
// FileManager::SetPackagesEnabled.
TEST(ParityFileManager, ExistsAndTimesFollowThePackageSwitch) {
    FileManager files;
    files.mapDrive('D', disc(test::minimalDiscFiles()));
    ASSERT_TRUE(files.addPackage("D:\\Text.mgf"));
    files.currentDirectory().set("\\Text");
    EXPECT_TRUE(files.exists("English\\Credits.mgText"));
    EXPECT_TRUE(files.exists("\\text\\english\\credits.mgtext"));
    EXPECT_FALSE(files.exists("text.mgf")) << "a relative path is looked for in the packages only";
    EXPECT_TRUE(files.exists("D:\\text.mgf")) << "a drive path asks the drive";
    EXPECT_TRUE(files.exists("D:\\Audio")) << "folders exist too, as FindFirstFile finds them";
    EXPECT_FALSE(files.exists(""));
    EXPECT_EQ(files.getTime("English\\Credits.mgText"), 0x3D6DD9DCu);
    EXPECT_EQ(files.getTime("D:\\text.mgf"), 0u)
        << "with the packages on, even a drive path is a package lookup";

    files.setPackagesEnabled(false);
    EXPECT_FALSE(files.packagesEnabled());
    // The root directory captured at construction ("\") is the current one.
    EXPECT_EQ(files.currentDirectory().get(), "\\");
    EXPECT_FALSE(files.exists("\\text\\english\\credits.mgtext"));
    EXPECT_TRUE(files.exists("D:\\Common.mgf"));
    EXPECT_GT(files.getTime("D:\\text.mgf"), 0u);
    files.setPackagesEnabled(true);
    EXPECT_EQ(files.currentDirectory().get(), "\\Text\\");
    EXPECT_TRUE(files.exists("English\\Credits.mgText"));
}

// OpenMA: unmountAll for the relaunch between levels (the original
// rebooted; MA 0x000205e0 FileManager::RemoveAllPackages ran at shutdown).
TEST(ParityFileManager, UnmountAllForgetsEveryPackage) {
    FileManager files;
    files.mapDrive('D', disc(test::minimalDiscFiles()));
    ASSERT_TRUE(files.addPackage("D:\\Text.mgf"));
    ASSERT_TRUE(files.findFileByHash(0x87d7fe66));
    files.unmountAll();
    EXPECT_FALSE(files.findFileByHash(0x87d7fe66));
    EXPECT_TRUE(files.packages().empty());
    EXPECT_EQ(files.fileCount(), 0u);
    ASSERT_TRUE(files.addPackage("D:\\Text.mgf"));
    EXPECT_TRUE(files.findFileByHash(0x87d7fe66));
}

// MA 0x00021bc0 FileCache::Request and its queries, in the original's
// cache-disabled form: the packed archives are read in place.
TEST(ParityFileCache, EverySourceIsCachedAtOnce) {
    FileCache cache;
    EXPECT_TRUE(cache.request("D:\\Common.mgf", true));
    EXPECT_TRUE(cache.isCached("D:\\Mission01.mgf"));
    EXPECT_EQ(cache.getProgress("D:\\Common.mgf"), 100.0f);
    EXPECT_EQ(cache.getCachedPath("D:\\Common.mgf"), "D:\\Common.mgf");
}

// --- StreamIO (MA 0x00024240-0x00026a10) ------------------------------------

// MA 0x00025f00 StreamIO::Open: package members by hash, drive paths from the
// drive, no fallback from the packages to the disc.
TEST(ParityStreamIO, OpenLooksInThePackagesFirst) {
    FileManager files;
    files.mapDrive('D', disc(test::minimalDiscFiles()));
    ASSERT_TRUE(files.addPackage("D:\\Text.mgf"));

    StreamIO s;
    ASSERT_TRUE(s.open(&files, "text/english/credits.mgtext", StreamIO::kRead));
    EXPECT_EQ(s.name(), "D:\\Text.mgf::\\text\\english\\credits.mgtext");
    EXPECT_EQ(text(readAll(s)), "credits");
    EXPECT_TRUE(s.close());
    EXPECT_FALSE(s.close());

    // In the packages' place nothing else is tried.
    EXPECT_FALSE(s.open(&files, "Common.mgf", StreamIO::kRead));
    EXPECT_EQ(s.lastError(), StreamIO::kErrorOpenFailed);
    // A raw open skips the packages (and MakeAbsolute).
    EXPECT_FALSE(s.open(&files, "\\Text\\English\\Credits.mgText", StreamIO::kRead | StreamIO::kRaw));
    ASSERT_TRUE(s.open(&files, "D:/Audio/SFX.d1Bank", StreamIO::kRead | StreamIO::kRaw));
    EXPECT_EQ(s.name(), "D:\\Audio\\SFX.d1Bank");
    EXPECT_EQ(text(readAll(s)), "bank");
    s.close();
    // Drive paths never come from the packages.
    ASSERT_TRUE(s.open(&files, "D:\\audio\\sfx.d1bank", StreamIO::kRead));
    s.close();
    // With the packages off, a relative path is the drive root's.
    files.setPackagesEnabled(false);
    EXPECT_FALSE(s.open(&files, "text/english/credits.mgtext", StreamIO::kRead));
    files.setPackagesEnabled(true);
}

TEST(ParityStreamIO, OpenRefusesBadArguments) {
    FileManager files;
    files.mapDrive('D', disc(test::minimalDiscFiles()));
    StreamIO s;
    EXPECT_FALSE(s.open(&files, "", StreamIO::kRead));
    EXPECT_EQ(s.lastError(), StreamIO::kErrorBadArgument);
    EXPECT_FALSE(s.open(&files, "D:\\default.xbe", StreamIO::kText));
    EXPECT_EQ(s.lastError(), StreamIO::kErrorBadArgument) << "neither read nor write";
    ASSERT_TRUE(s.open(&files, "D:\\default.xbe", StreamIO::kRead));
    EXPECT_FALSE(s.open(&files, "D:\\default.xbe", StreamIO::kRead));
    EXPECT_EQ(s.lastError(), StreamIO::kErrorAlreadyOpen);
}

// MA 0x00025f00: the flags are added to the state word as they are read, and
// a failed open leaves them there (MA 0x000253b0 StreamIO::Close clears the
// word only for an open stream), so the next open counts them.
TEST(ParityStreamIO, AFailedOpenLeavesItsFlags) {
    FileManager files;
    files.mapDrive('D', disc({{"big.bin", std::vector<std::byte>(0x2000, std::byte{7})},
                              {"p.mgf", test::makeMgfArchive({{"\\a.txt", test::bytesOf("aaa")}})}}));
    ASSERT_TRUE(files.addPackage("D:\\p.mgf"));
    constexpr std::uint32_t kConstructed = StreamIO::kStateConstructed;
    StreamIO s;
    EXPECT_FALSE(s.open(&files, "missing.txt", StreamIO::kRead | StreamIO::kWholeFile));
    EXPECT_EQ(s.flags(), kConstructed | StreamIO::kRead | StreamIO::kWholeFile);
    EXPECT_FALSE(s.close());
    EXPECT_EQ(s.flags(), kConstructed | StreamIO::kRead | StreamIO::kWholeFile)
        << "not open: nothing cleared";
    // The failed open's kWholeFile buffers this one whole.
    ASSERT_TRUE(s.open(&files, "D:\\big.bin", StreamIO::kRead));
    EXPECT_EQ(s.flags(), kConstructed | StreamIO::kStateOpen | StreamIO::kRead | StreamIO::kWholeFile);
    EXPECT_TRUE(s.close());
    EXPECT_EQ(s.flags(), kConstructed);

    // A read bit left behind opens a package member with no flags given...
    EXPECT_FALSE(s.open(&files, "missing.txt", StreamIO::kRead));
    ASSERT_TRUE(s.open(&files, "a.txt", 0));
    EXPECT_EQ(text(readAll(s)), "aaa");
    EXPECT_TRUE(s.close());
    // ...but not a drive file: the drive is asked for neither reading nor writing.
    EXPECT_FALSE(s.open(&files, "missing.txt", StreamIO::kRead));
    EXPECT_FALSE(s.open(&files, "D:\\big.bin", 0));
    EXPECT_EQ(s.lastError(), StreamIO::kErrorOpenFailed);

    // A write bit left behind keeps a read out of the packages.
    StreamIO w;
    EXPECT_FALSE(w.open(&files, "D:\\new.bin", StreamIO::kWrite));
    EXPECT_FALSE(w.open(&files, "a.txt", StreamIO::kRead));
    EXPECT_EQ(w.lastError(), StreamIO::kErrorOpenFailed);
    EXPECT_EQ(w.flags(), kConstructed | StreamIO::kRead | StreamIO::kWrite);
    // A drive file still opens for reading.
    ASSERT_TRUE(w.open(&files, "D:\\big.bin", StreamIO::kRead));
    EXPECT_EQ(w.size(), 0x2000u);
}

// MA 0x00025f00: the read buffer is the whole file for one under 4 KiB, or
// with kWholeFile; the flag shows in the state (MA 0x000245b0 GetFlags).
TEST(ParityStreamIO, SmallFilesAreBufferedWhole) {
    std::vector<std::byte> big(0x2000, std::byte{7});
    FileManager files;
    files.mapDrive('D', disc({{"small.bin", test::bytesOf("abc")},
                              {"big.bin", big},
                              {"page.bin", std::vector<std::byte>(0x1000)}}));
    StreamIO s;
    ASSERT_TRUE(s.open(&files, "D:\\small.bin", StreamIO::kRead));
    EXPECT_EQ(s.flags(),
              StreamIO::kStateConstructed | StreamIO::kStateOpen | StreamIO::kRead | StreamIO::kWholeFile);
    s.close();
    EXPECT_EQ(s.flags(), StreamIO::kStateConstructed);
    ASSERT_TRUE(s.open(&files, "D:\\page.bin", StreamIO::kRead));
    EXPECT_EQ(s.flags() & StreamIO::kWholeFile, 0u) << "exactly 4 KiB gets the 4 KiB buffer";
    s.close();
    ASSERT_TRUE(s.open(&files, "D:\\big.bin", StreamIO::kRead));
    EXPECT_EQ(s.flags() & StreamIO::kWholeFile, 0u);
    s.close();
    ASSERT_TRUE(s.open(&files, "D:\\big.bin", StreamIO::kRead | StreamIO::kWholeFile));
    EXPECT_NE(s.flags() & StreamIO::kWholeFile, 0u);
    s.close();
    ASSERT_TRUE(s.open(&files, "D:\\small.bin", StreamIO::kRead | StreamIO::kUnbuffered));
    EXPECT_EQ(s.flags() & StreamIO::kWholeFile, 0u) << "an unbuffered stream keeps its flags";
}

// MA 0x00025f00: an empty disc file does not open for reading; an empty
// package member does.
TEST(ParityStreamIO, EmptyFiles) {
    FileManager files;
    files.mapDrive(
        'D',
        disc({{"empty.bin", {}},
              {"p.mgf", test::makeMgfArchive({{"\\empty.txt", {}}, {"\\full.txt", test::bytesOf("x")}})}}));
    StreamIO s;
    EXPECT_FALSE(s.open(&files, "D:\\empty.bin", StreamIO::kRead));
    EXPECT_EQ(s.lastError(), StreamIO::kErrorEmpty);
    ASSERT_TRUE(files.addPackage("D:\\p.mgf"));
    ASSERT_TRUE(s.open(&files, "empty.txt", StreamIO::kRead));
    EXPECT_EQ(s.size(), 0u);
    EXPECT_TRUE(s.isEof());
}

// MA 0x00024d90 StreamIO::Read: all or nothing; 0x000254a0 StreamIO::Seek.
TEST(ParityStreamIO, ReadAndSeek) {
    FileManager files;
    files.mapDrive('D', disc({{"abc.txt", test::bytesOf("abcdefghij")}}));
    StreamIO s;
    std::vector<std::byte> buf(4);
    EXPECT_EQ(s.read(buf), 0u);
    EXPECT_EQ(s.lastError(), StreamIO::kErrorNotOpen);
    EXPECT_EQ(s.size(), 0u);
    EXPECT_EQ(s.lastError(), StreamIO::kErrorNotOpen);
    ASSERT_TRUE(s.open(&files, "D:\\abc.txt", StreamIO::kRead));
    EXPECT_EQ(s.size(), 10u);
    EXPECT_EQ(s.read(buf), 4u);
    EXPECT_EQ(text(buf), "abcd");
    EXPECT_EQ(s.tell(), 4u);
    EXPECT_EQ(s.read(std::span<std::byte>()), 0u);
    EXPECT_EQ(s.lastError(), StreamIO::kErrorBadArgument);
    ASSERT_TRUE(s.seek(8));
    EXPECT_EQ(s.read(buf), 0u) << "a read past the end reads nothing";
    EXPECT_EQ(s.lastError(), StreamIO::kErrorReadPastEnd);
    EXPECT_EQ(s.tell(), 8u);
    ASSERT_TRUE(s.seek(-6, StreamIO::Origin::Current));
    EXPECT_EQ(s.tell(), 2u);
    // The original's End origin counts back from the end.
    ASSERT_TRUE(s.seek(3, StreamIO::Origin::End));
    EXPECT_EQ(s.tell(), 7u);
    EXPECT_FALSE(s.isEof());
    ASSERT_TRUE(s.seek(10));
    EXPECT_TRUE(s.isEof());
    EXPECT_FALSE(s.seek(-1));
    EXPECT_EQ(s.lastError(), StreamIO::kErrorSeekNegative);
    EXPECT_FALSE(s.seek(11));
    EXPECT_EQ(s.lastError(), StreamIO::kErrorSeekPastEnd);
    // Current and End wrap in 32 bits: never "negative", only past the end.
    EXPECT_FALSE(s.seek(-20, StreamIO::Origin::Current));
    EXPECT_EQ(s.lastError(), StreamIO::kErrorSeekPastEnd);
    EXPECT_EQ(s.tell(), 10u);
    EXPECT_EQ(s.write(test::bytesOf("x")), 0u);
    EXPECT_EQ(s.lastError(), StreamIO::kErrorNotWritable);
}

// MA 0x00025f00 / 0x00025100 StreamIO::Write: writes go to a host drive (the
// original's U:, T: and Z:); OPEN_ALWAYS keeps a file, CREATE_ALWAYS
// truncates it; a writable stream may seek past its end.
TEST(ParityStreamIO, WritesGoToHostDrives) {
    const test::TempDir dir("streamio");
    FileManager files;
    files.mapHostDrive('Z', dir.path());
    StreamIO s;
    ASSERT_TRUE(s.open(&files, "Z:\\Control.cache", StreamIO::kWrite | StreamIO::kCreateAlways));
    EXPECT_EQ(s.write(test::bytesOf("hello")), 5u);
    EXPECT_EQ(s.size(), 5u);
    ASSERT_TRUE(s.close());
    ASSERT_TRUE(s.open(&files, "z:/control.CACHE", StreamIO::kRead | StreamIO::kWrite));
    ASSERT_TRUE(s.seek(7));
    EXPECT_EQ(s.write(test::bytesOf("!")), 1u);
    ASSERT_TRUE(s.seek(0));
    std::vector<std::byte> buf(5);
    EXPECT_EQ(s.read(buf), 5u);
    EXPECT_EQ(text(buf), "hello");
    s.close();
    const auto written = file::readBinary(dir.path() / "Control.cache");
    ASSERT_TRUE(written);
    EXPECT_EQ(written->size(), 8u);
    ASSERT_TRUE(s.open(&files, "Z:\\Control.cache", StreamIO::kWrite | StreamIO::kCreateAlways));
    s.close();
    EXPECT_EQ(file::readBinary(dir.path() / "Control.cache")->size(), 0u);
    // Writes never go to the packages or the disc.
    files.mapDrive('D', disc(test::minimalDiscFiles()));
    EXPECT_FALSE(s.open(&files, "D:\\new.bin", StreamIO::kWrite));
    EXPECT_FALSE(s.open(&files, "\\new.bin", StreamIO::kWrite));
    EXPECT_FALSE(s.open(&files, "Z:\\..\\escape.bin", StreamIO::kWrite));
}

// MA 0x00025f00 with 0x00025820 StreamIO::ComputeCrc: the first open of a
// member whose record has no content CRC computes it, unless kNoCrc.
TEST(ParityStreamIO, FirstOpenComputesAMissingContentCrc) {
    auto archive =
        test::makeMgfArchive({{"\\a.txt", test::bytesOf("aaa")}, {"\\b.txt", test::bytesOf("bbb")}});
    for (std::size_t entry : {0u, 1u})
        for (std::size_t i = 0; i < 4; ++i)
            archive[0x40 + entry * 28 + 0x0C + i] = std::byte{0}; // the content CRCs
    FileManager files;
    files.mapDrive('D', disc({{"p.mgf", archive}}));
    ASSERT_TRUE(files.addPackage("D:\\p.mgf"));
    StreamIO s;
    ASSERT_TRUE(s.open(&files, "a.txt", StreamIO::kRead));
    EXPECT_EQ(files.findFile("\\a.txt")->crc, crc32::update(std::string_view("aaa")));
    s.close();
    ASSERT_TRUE(s.open(&files, "b.txt", StreamIO::kRead | StreamIO::kNoCrc));
    EXPECT_EQ(files.findFile("\\b.txt")->crc, 0u);
}
