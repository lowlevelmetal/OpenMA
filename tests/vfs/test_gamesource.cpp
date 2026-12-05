// The game source (a folder of the disc's files or the disc image), its
// identification by the XBE certificate, and the file system stack.
#include "TestData.h"
#include "vfs/DirectoryFs.h"
#include "vfs/FileManager.h"
#include "vfs/Glob.h"
#include "vfs/PrefixFs.h"
#include "vfs/XbeIdentity.h"

#include <gtest/gtest.h>

#include <algorithm>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::vfs;

namespace {

std::string text(const std::shared_ptr<RandomAccessFile>& f) {
    if (!f)
        return "<none>";
    const auto data = f->readAll();
    return {reinterpret_cast<const char*>(data.data()), data.size()};
}

} // namespace

TEST(XbeIdentity, ReadsTheCertificate) {
    const auto xbe = test::makeXbe(kMechAssaultTitleId, "MechAssault");
    std::string error;
    const auto id = readXbeIdentity(xbe, &error);
    ASSERT_TRUE(id) << error;
    EXPECT_EQ(id->titleId, 0x4D530017u);
    EXPECT_EQ(id->titleName, "MechAssault");
    EXPECT_EQ(id->version, 1u);
    EXPECT_EQ(formatTitleId(id->titleId), "MS-023");
    EXPECT_FALSE(readXbeIdentity(std::span(xbe).first(0x100), &error)) << "cut before the certificate";
    auto bad = xbe;
    bad[0] = std::byte{'Z'};
    EXPECT_FALSE(readXbeIdentity(bad, &error));
    auto outside = xbe;
    outside[0x119] = std::byte{0x40}; // the certificate address far past the headers
    EXPECT_FALSE(readXbeIdentity(outside, &error));
    EXPECT_FALSE(readXbeIdentity({}, &error));
}

TEST(GameSource, IdentifiesAFolder) {
    const test::TempDir dir("source");
    std::string error;
    EXPECT_FALSE(probeGameSource(dir.path() / "missing", &error));
    test::writeMinimalDisc(dir.path());
    auto s = probeGameSource(dir.path(), &error);
    ASSERT_TRUE(s) << error;
    EXPECT_EQ(s->kind, GameSource::Kind::DiscFolder);
    EXPECT_TRUE(s->usable()) << s->problem();
    EXPECT_EQ(s->identityFile, "default.xbe");
    EXPECT_NE(s->describe().find("MechAssault"), std::string::npos) << s->describe();
    // Pointing at the executable means its folder.
    const auto viaXbe = probeGameSource(dir.path() / "default.xbe", &error);
    ASSERT_TRUE(viaXbe) << error;
    EXPECT_EQ(viaXbe->path, dir.path());
}

// default.bak, the original kept next to a media-patched default.xbe, is
// read in its place.
TEST(GameSource, PrefersDefaultBak) {
    const test::TempDir dir("source");
    test::writeMinimalDisc(dir.path());
    test::writeFile(dir.path() / "default.xbe", test::makeXbe(0x12340001, "Patched"));
    auto s = probeGameSource(dir.path());
    ASSERT_TRUE(s);
    EXPECT_FALSE(s->usable());
    EXPECT_NE(s->problem().find("Patched"), std::string::npos) << s->problem();
    test::writeFile(dir.path() / "DEFAULT.BAK", test::makeXbe(kMechAssaultTitleId, "MechAssault"));
    s = probeGameSource(dir.path());
    ASSERT_TRUE(s);
    EXPECT_TRUE(s->usable()) << s->problem();
    EXPECT_EQ(s->identityFile, "default.bak");
}

TEST(GameSource, ReportsWhatIsMissing) {
    const test::TempDir dir("source");
    auto s = probeGameSource(dir.path());
    ASSERT_TRUE(s);
    EXPECT_FALSE(s->usable());
    EXPECT_NE(s->problem().find("default.xbe"), std::string::npos) << s->problem();
    test::writeMinimalDisc(dir.path());
    std::filesystem::remove(dir.path() / "Audio" / "SFX.d1Bank");
    std::filesystem::remove(dir.path() / "movies.mgf");
    s = probeGameSource(dir.path());
    ASSERT_TRUE(s);
    EXPECT_EQ(s->missing, (std::vector<std::string>{"movies.mgf", "Audio/SFX.d1Bank"}));
    EXPECT_NE(s->problem().find("movies.mgf"), std::string::npos);
    const auto check = checkGameSource(dir.path());
    EXPECT_FALSE(check.ok);
    // A boot archive that does not read is refused by the full check.
    test::writeMinimalDisc(dir.path());
    test::writeFile(dir.path() / "text.mgf", test::bytesOf("not an archive"));
    EXPECT_TRUE(probeGameSource(dir.path())->usable());
    const auto bad = checkGameSource(dir.path());
    EXPECT_FALSE(bad.ok);
    EXPECT_NE(bad.message.find("text.mgf"), std::string::npos) << bad.message;
}

TEST(GameSource, IdentifiesAnImage) {
    const test::TempDir dir("source");
    const auto iso = dir.path() / "MechAssault.iso";
    test::writeFile(iso, test::makeXdvdfsImage(test::minimalDiscFiles()));
    std::string error;
    auto s = probeGameSource(iso, &error);
    ASSERT_TRUE(s) << error;
    EXPECT_EQ(s->kind, GameSource::Kind::DiscImage);
    EXPECT_EQ(s->partitionOffset, 0u);
    EXPECT_TRUE(s->usable()) << s->problem();
    Vfs v;
    ASSERT_TRUE(mountGameSource(v, *s, &error)) << error;
    EXPECT_TRUE(v.exists("COMMON.MGF"));
    // Another title's disc is recognised as such and refused.
    auto files = test::minimalDiscFiles();
    files[0].data = test::makeXbe(0x41560002, "Other Game");
    test::writeFile(iso, test::makeXdvdfsImage(files));
    s = probeGameSource(iso, &error);
    ASSERT_TRUE(s);
    EXPECT_FALSE(s->usable());
    EXPECT_NE(s->problem().find("Other Game"), std::string::npos) << s->problem();
    // A file that is no image is no source.
    test::writeFile(iso, test::bytesOf("hello"));
    EXPECT_FALSE(probeGameSource(iso, &error));
    EXPECT_NE(error.find("not an Xbox disc image"), std::string::npos) << error;
}

TEST(GameSource, MountsThePackagesInBootOrder) {
    const test::TempDir dir("source");
    test::writeMinimalDisc(dir.path());
    test::writeFile(dir.path() / "Mission01.mgf", test::makePackedMgf(test::makeMgfArchive(
                                                      {{"\\Missions\\Mission01.wdf", test::bytesOf("m")}})));
    auto s = probeGameSource(dir.path());
    ASSERT_TRUE(s);
    const auto files = openGameSource(*s);
    ASSERT_TRUE(files);
    EXPECT_EQ(packagePaths(*files), (std::vector<std::string>{"D:\\Movies.mgf", "D:\\Text.mgf",
                                                              "D:\\Common.mgf", "D:\\mission01.mgf"}));
    std::string error;
    auto boot = mountPackages(*s, bootPackagePaths(), true, &error);
    ASSERT_TRUE(boot) << error;
    EXPECT_EQ(boot->packages().size(), 3u);
    const auto* credits = boot->findFile("\\text\\english\\credits.mgtext");
    ASSERT_TRUE(credits);
    EXPECT_EQ(credits->path, "\\Text\\English\\Credits.mgText") << "kept for tools";
    EXPECT_FALSE(boot->findFile("\\missions\\mission01.wdf"));
    auto level = mountPackages(*s, {"Mission01.mgf"}, false, &error);
    ASSERT_TRUE(level) << error;
    ASSERT_TRUE(level->findFile("\\missions\\mission01.wdf"));
    EXPECT_TRUE(level->findFile("\\missions\\mission01.wdf")->path.empty());
    EXPECT_FALSE(mountPackages(*s, {"Mission02.mgf"}, false, &error));
}

// --- The file system stack (adapted from OpenMM2) ---------------------------

TEST(DirectoryFs, MatchesNamesWithoutRegardToCase) {
    const test::TempDir dir("dirfs");
    test::writeFile(dir.path() / "Audio" / "SFX.d1Bank", test::bytesOf("sfx"));
    test::writeFile(dir.path() / "Movie" / "NTSC" / "MAIntro.bik", test::bytesOf("bik"));
    DirectoryFs fs(dir.path());
    EXPECT_EQ(text(fs.open("audio/sfx.d1bank")), "sfx");
    EXPECT_EQ(text(fs.open("MOVIE\\ntsc\\maintro.BIK")), "bik");
    EXPECT_TRUE(fs.exists("Audio/SFX.d1Bank"));
    EXPECT_FALSE(fs.exists("audio"));
    const auto d = fs.stat("movie/ntsc");
    ASSERT_TRUE(d);
    EXPECT_TRUE(d->isDirectory);
    const auto f = fs.stat("audio/sfx.d1bank");
    ASSERT_TRUE(f);
    EXPECT_EQ(f->size, 3u);
    EXPECT_GT(f->mtime, 0);
    EXPECT_EQ(fs.hostPath("audio/sfx.d1bank"), dir.path() / "Audio" / "SFX.d1Bank");
    std::size_t count = 0;
    fs.forEachFile([&](const EntryInfo&) { ++count; });
    EXPECT_EQ(count, 2u);
}

TEST(Vfs, LaterAndHigherMountsWin) {
    const test::TempDir a("vfs_a"), b("vfs_b");
    test::writeFile(a.path() / "x.txt", test::bytesOf("a"));
    test::writeFile(a.path() / "only_a.txt", test::bytesOf("a"));
    test::writeFile(b.path() / "x.txt", test::bytesOf("b"));
    Vfs v;
    v.mount(std::make_shared<DirectoryFs>(a.path()));
    v.mount(std::make_shared<DirectoryFs>(b.path()));
    EXPECT_EQ(text(v.open("x.txt")), "b");
    EXPECT_EQ(text(v.open("only_a.txt")), "a");
    v.clear();
    v.mount(std::make_shared<DirectoryFs>(a.path()), 1);
    v.mount(std::make_shared<DirectoryFs>(b.path()));
    EXPECT_EQ(text(v.open("x.txt")), "a");
    EXPECT_EQ(v.listFiles().size(), 2u);
    const auto data = v.readAll("ONLY_A.TXT");
    ASSERT_TRUE(data);
    EXPECT_EQ(data->size(), 1u);
}

TEST(PrefixFs, ServesATreeUnderAFolder) {
    const test::TempDir dir("prefix");
    test::writeFile(dir.path() / "f.txt", test::bytesOf("f"));
    PrefixFs fs(std::make_shared<DirectoryFs>(dir.path()), "Disc");
    EXPECT_EQ(text(fs.open("disc/f.txt")), "f");
    EXPECT_FALSE(fs.open("f.txt"));
    EXPECT_TRUE(fs.stat("disc"));
    std::vector<std::string> paths;
    fs.forEachFile([&](const EntryInfo& e) { paths.push_back(e.path); });
    EXPECT_EQ(paths, std::vector<std::string>{"disc/f.txt"});
}

TEST(Glob, MatchesWithoutRegardToCase) {
    EXPECT_TRUE(globMatch("*.mgf", "Common.MGF"));
    EXPECT_TRUE(globMatch("\\Text\\*\\Credits.mgText", "\\text\\english\\credits.mgtext"));
    EXPECT_TRUE(globMatch("Mission0?.mgf", "mission01.mgf"));
    EXPECT_FALSE(globMatch("Mission0?.mgf", "mission10.mgf"));
    EXPECT_TRUE(globMatch("*", ""));
    EXPECT_FALSE(globMatch("a", ""));
}
