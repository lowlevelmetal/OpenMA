// Unit E06's movies (MA 0x002063f0-0x00208330): the sprite movie's frame
// stepping on the game time, its play/pause/stop and getters, the Bink
// movie's copy formats, sound tracks and fitted rect, the manager's list.
// Textures are unit E04's (pending): frames are given to the sprite movie
// directly, and a Bink movie's Open stops at its texture.
#include "engine/movie/Movie.h"
#include "engine/movie/MovieManager.h"
#include "video/Movie.h"

#include <gtest/gtest.h>

#include <optional>

using namespace ma;
using namespace ma::engine;

// MA 0x00207e40, 0x00207fb0: the next frame is due one period after play;
// a late update skips the frames it missed (ftol(elapsed / period)) and the
// next time keeps the phase (period + now - fmod(elapsed, period)).
TEST(SpriteMovieTest, StepsOnTheGameTime) {
    SpriteMovie::setGameTimeForTest(10.0);
    SpriteMovie movie(nullptr);
    movie.setFramesForTest(std::vector<SpriteMovie::Frame>(5));
    movie.setPeriodForTest(0.25f);
    ASSERT_TRUE(movie.play(false));
    EXPECT_TRUE(movie.isPlaying());
    EXPECT_DOUBLE_EQ(movie.nextTime(), 10.25);
    SpriteMovie::setGameTimeForTest(10.2);
    EXPECT_TRUE(movie.update());
    EXPECT_EQ(movie.frameIndex(), 0);
    SpriteMovie::setGameTimeForTest(10.25);
    movie.update();
    EXPECT_EQ(movie.frameIndex(), 1);
    EXPECT_DOUBLE_EQ(movie.nextTime(), 10.5);
    // 0.6 s late: one frame and two skipped.
    SpriteMovie::setGameTimeForTest(11.1);
    movie.update();
    EXPECT_EQ(movie.frameIndex(), 4);
    EXPECT_NEAR(movie.nextTime(), 11.1 + 0.25 - 0.1, 1e-6);
    // Past the last frame without looping: back to 0, stopped.
    SpriteMovie::setGameTimeForTest(12.0);
    movie.update();
    EXPECT_EQ(movie.frameIndex(), 0);
    EXPECT_FALSE(movie.isPlaying());
    SpriteMovie::setGameTimeForTest(-1.0);
}

// MA 0x00207e40: FLD the period, FADD the game time's double; the sum is
// stored as a double, the game time never rounded to float.
TEST(SpriteMovieTest, PlayKeepsTheGameTimeDouble) {
    const double now = 1000.1; // not a float
    SpriteMovie::setGameTimeForTest(now);
    SpriteMovie movie(nullptr);
    movie.setFramesForTest(std::vector<SpriteMovie::Frame>(2));
    movie.setPeriodForTest(0.25f);
    ASSERT_TRUE(movie.play(false));
    EXPECT_EQ(movie.nextTime(), static_cast<double>(0.25f) + now);
    EXPECT_NE(movie.nextTime(), static_cast<double>(0.25f) + static_cast<double>(static_cast<float>(now)));
    SpriteMovie::setGameTimeForTest(-1.0);
}

// MA 0x00207fb0: a looping movie wraps; noskipframes steps one at a time.
TEST(SpriteMovieTest, LoopsAndPauses) {
    SpriteMovie::setGameTimeForTest(0.0);
    SpriteMovie movie(nullptr);
    movie.setFramesForTest(std::vector<SpriteMovie::Frame>(3));
    movie.setPeriodForTest(1.0f);
    movie.play(true);
    EXPECT_TRUE(movie.isLooping());
    SpriteMovie::setGameTimeForTest(4.5);
    movie.update();
    EXPECT_EQ(movie.frameIndex(), (1 + 3) % 3);
    EXPECT_TRUE(movie.pause());
    EXPECT_TRUE(movie.isPaused());
    SpriteMovie::setGameTimeForTest(9.0);
    movie.update();
    EXPECT_EQ(movie.frameIndex(), 1);
    EXPECT_TRUE(movie.resume());
    EXPECT_TRUE(movie.stop());
    EXPECT_FALSE(movie.isPlaying());
    // MA 0x00207e70: in range, set; always false.
    EXPECT_FALSE(movie.gotoFrame(2));
    EXPECT_EQ(movie.currentFrame(), 2);
    EXPECT_FALSE(movie.gotoFrame(3));
    EXPECT_EQ(movie.currentFrame(), 2);
    EXPECT_DOUBLE_EQ(movie.duration(), 3.0);
    SpriteMovie::setGameTimeForTest(-1.0);
}

// MA 0x00207bd0 and the getters' guards: nothing without frames.
TEST(SpriteMovieTest, EmptyMovie) {
    SpriteMovie movie(nullptr);
    EXPECT_FALSE(movie.play(false));
    EXPECT_FALSE(movie.update());
    EXPECT_FALSE(movie.draw());
    EXPECT_FALSE(movie.setRect(0, 0, 1, 1));
    EXPECT_TRUE(movie.setSourceRect(1, 2, 3, 4));
    EXPECT_EQ(movie.width(), 0);
    EXPECT_EQ(movie.duration(), 0.0);
    EXPECT_TRUE(movie.setVolume(5));
    EXPECT_TRUE(movie.freeFrames());
}

// MA 0x00207630: the copy format and open flags of each ImageType.
TEST(BinkMovieTest, CopyFormats) {
    std::uint32_t flags = 0;
    EXPECT_EQ(BinkMovie::copyFormatFor(18, &flags), 13u);
    EXPECT_EQ(flags, 0u);
    EXPECT_EQ(BinkMovie::copyFormatFor(7, &flags), 3u);
    EXPECT_EQ(BinkMovie::copyFormatFor(6, &flags), 5u);
    EXPECT_EQ(flags, 0x100000u);
    flags = 0;
    EXPECT_EQ(BinkMovie::copyFormatFor(11, &flags), 7u);
    EXPECT_EQ(flags, 0x100000u);
    EXPECT_EQ(BinkMovie::copyFormatFor(8, &flags), 0xbu);
    EXPECT_EQ(BinkMovie::copyFormatFor(9, &flags), 10u);
    EXPECT_EQ(BinkMovie::copyFormatFor(10, &flags), 8u);
    EXPECT_EQ(BinkMovie::copyFormatFor(0, &flags), 0u);
}

// MA 0x00206eb0 (first pass): the tracks each AudioType opens.
TEST(BinkMovieTest, AudioTracks) {
    BinkMovie movie(nullptr);
    EXPECT_EQ(movie.setupAudioTracks(fmt::MovieAudio::Surround51, true), 0x4000u);
    EXPECT_EQ(movie.trackCount(), 4);
    EXPECT_EQ(movie.trackIds(), (std::vector<std::uint32_t>{0, 1, 2, 3}));
    EXPECT_EQ(movie.setupAudioTracks(fmt::MovieAudio::Quad, true), 0x4000u);
    EXPECT_EQ(movie.trackCount(), 2);
    EXPECT_EQ(movie.setupAudioTracks(fmt::MovieAudio::Mono, true), 0x4000u);
    EXPECT_EQ(movie.trackCount(), 1);
    EXPECT_EQ(movie.setupAudioTracks(fmt::MovieAudio::None, true), 0u);
    EXPECT_EQ(movie.trackCount(), 0);
    // The second pass without a sound manager: analogue output, the centre
    // and back channels lowered.
    movie.setupAudioTracks(fmt::MovieAudio::Surround51, true);
    movie.setupAudioTracks(fmt::MovieAudio::Surround51, false);
    EXPECT_EQ(movie.trackVolumes()[0], 0xffff);
    EXPECT_EQ(movie.trackVolumes()[1], 0xc000);
    EXPECT_EQ(movie.trackVolumes()[2], 0);
    EXPECT_EQ(movie.trackVolumes()[3], 0xc000);
}

// MA 0x00206a30 and the guards of a movie that is not open.
TEST(BinkMovieTest, ClosedMovie) {
    BinkMovie movie(nullptr);
    EXPECT_EQ(movie.copyFormat(), 10);
    EXPECT_FALSE(movie.play(true));
    EXPECT_FALSE(movie.update());
    EXPECT_FALSE(movie.draw());
    EXPECT_FALSE(movie.gotoFrame(1));
    EXPECT_FALSE(movie.setVolume(100));
    EXPECT_FALSE(movie.setSourceRect(0, 0, 0, 0));
    EXPECT_EQ(movie.duration(), 0.0);
    EXPECT_TRUE(movie.close());
}

// OpenMA: Bink's clock (RADTimerRead's place, MA 0x002cde80) is the steady
// clock unless an override gives a reading (the game screen's: an input
// recording's frame clock while one plays back).
TEST(BinkMovieTest, ClockOverride) {
    struct Clear {
        ~Clear() { BinkMovie::setClockOverride({}); }
    } clear;
    bool overridden = true;
    const double a = BinkMovie::clockSeconds(&overridden);
    EXPECT_FALSE(overridden);
    EXPECT_GE(BinkMovie::clockSeconds(), a) << "the steady clock";
    std::optional<double> reading = 12.5;
    BinkMovie::setClockOverride([&] { return reading; });
    EXPECT_EQ(BinkMovie::clockSeconds(&overridden), 12.5);
    EXPECT_TRUE(overridden);
    reading.reset();
    EXPECT_GE(BinkMovie::clockSeconds(&overridden), a);
    EXPECT_FALSE(overridden);
    BinkMovie::setClockOverride({});
    reading = 3.0;
    EXPECT_NE(BinkMovie::clockSeconds(&overridden), 3.0);
    EXPECT_FALSE(overridden);
}

// MA 0x00206500, the list, and the descriptor loader on a missing file.
TEST(MovieManagerTest, ListAndMissingDescriptor) {
    MovieManager manager(nullptr);
    Movie* sprite = manager.createSpriteMovie();
    manager.add(sprite);
    EXPECT_EQ(manager.movies().size(), 1u);
    EXPECT_TRUE(manager.unregister(sprite));
    EXPECT_FALSE(manager.unregister(sprite));
    delete sprite;
    Movie* out = nullptr;
    EXPECT_FALSE(manager.loadDescriptor("missing.mgv", &out));
    EXPECT_EQ(out, nullptr);
    // MA 0x00206640: one singleton.
    MovieManager* a = MovieManager::get(nullptr);
    EXPECT_EQ(MovieManager::get(nullptr), a);
    EXPECT_EQ(MovieManager::current(), a);
    MovieManager::destroy();
    EXPECT_EQ(MovieManager::current(), nullptr);
}
