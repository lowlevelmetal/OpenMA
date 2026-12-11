// Unit E06's movies on the retail data: every .mgv descriptor of Common.mgf
// and movies.mgf is read as MovieDesc::Load reads it (MA 0x002066b0, fmt's
// reader), every Bink descriptor's source path (MA 0x00207160, as
// BinkMovie::Load builds it on an NTSC display in English) exists and opens
// in the player BinkMovie::Open drives (MA 0x00207630), FE_bkg.bik plays
// 30 frames, and BinkMovie::Update measures its frames on the clock override
// while one gives readings. (The descriptors' textures are unit E04's, still
// pending, so the movies themselves do not load here.) Gated on
// OPENMA_GAME_DATA.
#include "TestData.h"
#include "core/StringUtil.h"
#include "engine/movie/Movie.h"
#include "engine/movie/MovieManager.h"
#include "fmt/IniFile.h"
#include "fmt/MovieDesc.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"
#include "vfs/StreamIO.h"
#include "video/Movie.h"

#include <gtest/gtest.h>

#include <chrono>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

using namespace ma;
using namespace ma::engine;

TEST(RetailMovie, EveryDescriptorAndItsBinkFile) {
    MA_REQUIRE_GAME_DATA();
    const vfs::GameSource* source = test::gameSource();
    ASSERT_TRUE(source && source->files);
    vfs::FileManager files;
    files.setKeepPaths(true);
    files.mapDrive('D', source->files);
    ASSERT_TRUE(files.addPackage("D:\\movies.mgf"));
    ASSERT_TRUE(files.addPackage("D:\\Common.mgf"));
    std::set<std::string> seen;
    int bink = 0;
    int sprites = 0;
    std::vector<std::string> missing;
    for (const vfs::FileManager::Record& record : files.records()) {
        if (!str::iendsWith(record.path, ".mgv") || !seen.insert(str::lower(record.path)).second)
            continue;
        SCOPED_TRACE(record.path);
        const auto file = files.openRecord(record);
        ASSERT_TRUE(file);
        fmt::IniFile ini;
        ini.parse(file->readAll());
        std::string error;
        const auto desc = fmt::readMovieDesc(ini, &error);
        ASSERT_TRUE(desc) << error;
        if (desc->sprite) {
            ++sprites;
            EXPECT_FALSE(desc->frames.empty());
            continue;
        }
        ++bink;
        // The descriptor's folder is the current directory while it loads.
        const auto slash = record.path.find_last_of('\\');
        files.currentDirectory().push(record.path.substr(0, slash + 1));
        const std::string path = desc->sourcePath(false, "English");
        if (!files.exists(path)) {
            // BinkMovie::Load fails on these: the data names a file the disc
            // lacks.
            missing.push_back(path);
            files.currentDirectory().pop();
            continue;
        }
        vfs::StreamIO stream;
        if (stream.open(&files, path, vfs::StreamIO::kRead | vfs::StreamIO::kUnbuffered)) {
            std::uint32_t flags = 0;
            EXPECT_NE(BinkMovie::copyFormatFor(desc->imageFormat, &flags), 0u);
            video::MovieOptions options;
            options.audioTrackIds = std::vector<std::uint32_t>{};
            const auto movie = video::Movie::open(stream.file(), options, &error);
            EXPECT_TRUE(movie) << error;
        }
        files.currentDirectory().pop();
    }
    // The Microsoft Game Studios logo's descriptor names a movie the disc
    // does not have: BinkMovie::Load fails for it.
    EXPECT_EQ(missing, (std::vector<std::string>{"D:\\Movie\\NTSC\\MSGameStudiosLogo.bik"}));
    EXPECT_GE(bink + sprites, 57);
    EXPECT_GT(bink, 20);
    EXPECT_GT(sprites, 20);
}

// The front end's looping background: 30 frames through the player as
// BinkMovie::Update advances it.
TEST(RetailMovie, FrontEndBackgroundPlays) {
    MA_REQUIRE_GAME_DATA();
    const vfs::GameSource* source = test::gameSource();
    ASSERT_TRUE(source && source->files);
    vfs::FileManager files;
    files.mapDrive('D', source->files);
    ASSERT_TRUE(files.addPackage("D:\\movies.mgf"));
    vfs::StreamIO stream;
    ASSERT_TRUE(stream.open(&files, "\\Movie\\Backgrounds\\FE_bkg.bik", vfs::StreamIO::kRead));
    video::MovieOptions options;
    options.loop = true;
    options.audioTrackIds = std::vector<std::uint32_t>{};
    std::string error;
    const auto movie = video::Movie::open(stream.file(), options, &error);
    ASSERT_TRUE(movie) << error;
    EXPECT_EQ(movie->width(), 320);
    EXPECT_EQ(movie->height(), 240);
    for (int i = 0; i < 30; ++i)
        ASSERT_TRUE(movie->decodeNext(&error)) << error;
    EXPECT_GE(movie->currentFrame(), 0);
    BinkMovie glue(nullptr);
    glue.setupAudioTracks(fmt::MovieAudio::None, true);
    EXPECT_EQ(glue.trackCount(), 0);
}

// The front end's background (30 frames a second, so Bink's clock decides its
// frames, MA 0x00206d90 BinkMovie::Update through BinkWait) while the clock
// override gives readings, as the game screen's does with an input recording's
// frame clock while one plays back: the movie shows the frames the readings
// make due, however much real time passes between the updates, so that a
// playback shows the same background at the same game frame in every run (it
// followed the real time before: Vulkan and OpenGL showed different frames).
// An update in which the clock read changes counts no time.
TEST(RetailMovie, BinkUpdateFollowsTheClockOverride) {
    MA_REQUIRE_GAME_DATA();
    const vfs::GameSource* source = test::gameSource();
    ASSERT_TRUE(source && source->files);
    vfs::FileManager files;
    files.mapDrive('D', source->files);
    ASSERT_TRUE(files.addPackage("D:\\movies.mgf"));
    vfs::StreamIO stream;
    ASSERT_TRUE(stream.open(&files, "\\Movie\\Backgrounds\\FE_bkg.bik", vfs::StreamIO::kRead));
    video::MovieOptions options;
    options.loop = true;
    options.audioTrackIds = std::vector<std::uint32_t>{};
    std::string error;
    std::unique_ptr<video::Movie> player = video::Movie::open(stream.file(), options, &error);
    ASSERT_TRUE(player) << error;
    ASSERT_EQ(player->fpsNumerator(), 30u);
    ASSERT_EQ(player->fpsDenominator(), 1u);

    struct Clear {
        ~Clear() { BinkMovie::setClockOverride({}); }
    } clear;
    std::optional<double> reading = 1000.0;
    BinkMovie::setClockOverride([&] { return reading; });
    BinkMovie glue(nullptr);
    glue.setPlayerForTest(std::move(player));
    const video::Movie* bink = glue.player();
    ASSERT_TRUE(glue.update());
    EXPECT_EQ(bink->framesShown(), 1) << "the first update counts no time";

    // 30 game frames of a recording (1001/30000 s each), with real time
    // passing unevenly between them.
    constexpr double kGameFrame = 1001.0 / 30000.0;
    for (int i = 1; i <= 30; ++i) {
        reading = 1000.0 + i * kGameFrame;
        if (i % 10 == 0)
            std::this_thread::sleep_for(std::chrono::milliseconds(60));
        ASSERT_TRUE(glue.update());
    }
    // Frames 0-30 are due at 30 * 1001/30000 = 1.001 s.
    EXPECT_EQ(bink->framesShown(), 31);
    EXPECT_NEAR(bink->clock(), 30 * kGameFrame, 1e-9);

    // The same reading again, after real time: nothing.
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    ASSERT_TRUE(glue.update());
    EXPECT_EQ(bink->framesShown(), 31);

    // The override gives no reading (the recording has ended): the steady
    // clock, from no time; and back to the override, from no time again.
    reading.reset();
    ASSERT_TRUE(glue.update());
    EXPECT_EQ(bink->framesShown(), 31);
    reading = 5000.0;
    ASSERT_TRUE(glue.update());
    EXPECT_EQ(bink->framesShown(), 31);
    reading = 5000.0 + 10 * kGameFrame;
    ASSERT_TRUE(glue.update());
    EXPECT_EQ(bink->framesShown(), 41);
    // A reading that steps back counts no time either.
    reading = 4000.0;
    ASSERT_TRUE(glue.update());
    EXPECT_EQ(bink->framesShown(), 41);
}
