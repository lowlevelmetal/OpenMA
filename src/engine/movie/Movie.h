#pragma once

// The movies the front end and the HUD show (gameobj map 13): an abstract
// movie (vtable 0x31ad00, 23 slots, all pure but the destructor), a Bink
// movie (BinkMovie, vtable 0x31adc8, 0x50 bytes) and a sprite movie
// (SpriteMovie, vtable 0x31aec8, 0x58 bytes: a sequence of textures shown
// one after the other). MovieManager (MovieManager.h) makes them from .mgv
// descriptors (fmt/MovieDesc.h).
//
// A movie is drawn through the 2D layer (Sprite2DMgr::drawTexturedRect) into
// its rectangle, in its colour and blend mode. A Bink movie decodes into a
// texture of its ImageType on Bink's own clock (real time, see
// BinkMovie::setClockOverride; the video module's player stands in for
// RAD's library, docs/parity/video.md); a sprite movie steps its frames on
// the game clock (Timer's game time, 0x00364610). Frame rate (PLAN 4.11):
// both update in game frames and draw in drawn frames; a sprite movie's
// frame is the last game frame's.
//
// Textures are unit E04's: while they are pending, a Bink movie fails to
// open (it needs its texture) and a sprite movie's frames do not load.

#include "fmt/MovieDesc.h"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ma::video {
class Movie;
}
namespace ma {
class RandomAccessFile;
}

namespace ma::engine {

class MovieManager;
class mgTexture;

class Movie {
public:
    // MA 0x00206800
    Movie() = default;
    // slot 0: MA 0x00206810 (the base's deleting destructor).
    virtual ~Movie() = default;
    Movie(const Movie&) = delete;
    Movie& operator=(const Movie&) = delete;

    // slot 1 (+0x04): loads the movie from its descriptor. The original
    // reads its keys from the INI file here; OpenMA reads them with fmt's
    // reader (fmt::readMovieDesc, the same reads in the same order) and
    // hands the result over.
    virtual bool load(const fmt::MovieDesc& desc) = 0;
    // slot 2 (+0x08): leaves the manager and frees the movie's resources.
    virtual bool unload() = 0;
    // slot 3 (+0x0c): starts playing (looping or not).
    virtual bool play(bool loop) = 0;
    virtual bool pause() = 0;                       // slot 4 (+0x10)
    virtual bool resume() = 0;                      // slot 5 (+0x14)
    virtual bool stop() = 0;                        // slot 6 (+0x18)
    virtual bool gotoFrame(std::int32_t frame) = 0; // slot 7 (+0x1c)
    virtual std::int32_t currentFrame() const = 0;  // slot 8 (+0x20)
    virtual bool isPaused() const = 0;              // slot 9 (+0x24)
    virtual bool isLooping() const = 0;             // slot 10 (+0x28)
    virtual bool isPlaying() const = 0;             // slot 11 (+0x2c)
    virtual bool setRect(std::int32_t x, std::int32_t y, std::int32_t w,
                         std::int32_t h) = 0; // slot 12 (+0x30)
    // slot 13 (+0x34): the part of a frame shown (a sprite movie's texture
    // coordinates and size limits); Bink movies have none.
    virtual bool setSourceRect(std::int32_t u, std::int32_t v, std::int32_t maxW, std::int32_t maxH) = 0;
    // slot 14 (+0x38): the colour (bytes blue, green, red, alpha in memory).
    virtual void setColor(const std::array<std::uint8_t, 4>& color) = 0;
    virtual std::int32_t width() const = 0;      // slot 15 (+0x3c)
    virtual std::int32_t height() const = 0;     // slot 16 (+0x40)
    virtual std::int32_t frameCount() const = 0; // slot 17 (+0x44)
    // slot 18 (+0x48): the length in seconds (ST0, unrounded).
    virtual double duration() const = 0;
    // slot 19 (+0x4c): the volume, 0..0xffff.
    virtual bool setVolume(std::int32_t volume) = 0;
    // slot 20 (+0x50): one update (in game frames).
    virtual bool update() = 0;
    // slot 21 (+0x54): the blend mode it is drawn with.
    virtual void setBlend(std::int32_t mode) = 0;
    // slot 22 (+0x58): draws it (in drawn frames).
    virtual bool draw() = 0;
};

class BinkMovie : public Movie {
public:
    // MA 0x00206a30 BinkMovie::BinkMovie: kept by `manager`; not open, not
    // playing, copy format 10, blend 1, colour 0x80808080, every track's
    // volume 0xffff; the "Movie\Movies" heap made if missing.
    explicit BinkMovie(MovieManager* manager);
    // slot 0: MA 0x00207a50 (deleting), MA 0x00207850 BinkMovie::~BinkMovie:
    // off the manager's list, closed.
    ~BinkMovie() override;

    // slot 1 MA 0x002078b0 BinkMovie::Load: false when open already; the
    // source path (MA 0x00207160) must exist; ImageType, AudioType,
    // FrameRate/Rate, loop, play, preload, noskipframes (fmt's reader), then
    // the file opened read-unbuffered (0x41) and Open.
    bool load(const fmt::MovieDesc& desc) override;
    // slot 2 MA 0x00207830 BinkMovie::Unload: off the list, closed. True.
    bool unload() override;
    // slot 3 MA 0x00206b10 BinkMovie::Play: back to the first frame (slot
    // 7), unpaused, playing, `loop` kept; false when not open.
    bool play(bool loop) override;
    bool pause() override;  // slot 4 MA 0x00206b50
    bool resume() override; // slot 5 MA 0x00206b80
    bool stop() override;   // slot 6 MA 0x00206bb0
    // slot 7 MA 0x00206bd0 BinkMovie::GotoFrame: Bink's frames count from
    // 1; frame 0 and frames at or past the count are refused.
    bool gotoFrame(std::int32_t frame) override;
    std::int32_t currentFrame() const override; // slot 8 MA 0x00206830
    bool isPaused() const override;             // slot 9 MA 0x00206840
    bool isLooping() const override;            // slot 10 MA 0x00206860
    bool isPlaying() const override;            // slot 11 MA 0x00206870
    // slot 12 MA 0x00206c10 BinkMovie::SetRect (false when not open).
    bool setRect(std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h) override;
    // slot 13 MA 0x00207620 (an /OPT:ICF `return false`).
    bool setSourceRect(std::int32_t, std::int32_t, std::int32_t, std::int32_t) override { return false; }
    void setColor(const std::array<std::uint8_t, 4>& color) override; // slot 14 MA 0x00206af0
    std::int32_t width() const override;                              // slot 15 MA 0x00206880
    std::int32_t height() const override;                             // slot 16 MA 0x00206890
    std::int32_t frameCount() const override;                         // slot 17 MA 0x002068a0
    // slot 18 MA 0x002068b0: frames * rate divisor / rate (unsigned), 0
    // when not open.
    double duration() const override;
    // slot 19 MA 0x00206c40 BinkMovie::SetVolume: 0..0xffff scaled by the
    // sound manager's speech master volume (type 1), then each track's own
    // volume, halved (Bink's 0..32768).
    bool setVolume(std::int32_t volume) override;
    // slot 20 MA 0x00206d90 BinkMovie::Update: the frames due on Bink's
    // clock decoded into the texture; a movie that is not looping stops at
    // its last frame. False when not open.
    bool update() override;
    // slot 21 MA 0x0021b0c0 (an /OPT:ICF setter of +0x24).
    void setBlend(std::int32_t mode) override { m_blend = mode; }
    // slot 22 MA 0x00206cd0 BinkMovie::Draw: the texture over the rect
    // (texture coordinates in texels), when playing. False when not open.
    bool draw() override;

    // MA 0x00207630 BinkMovie::Open: the Bink file opened on the video
    // module's player with the tracks of `audio` (MA 0x00206eb0, first
    // pass), the copy format of `imageFormat`, the frame-rate override of a
    // `framePeriod` above 0 (1000 / period per 1000 s), paused unless
    // playing; then the texture (renderer slot 15, `imageFormat`, one
    // level), the every-update decode of a 29.97 fps movie on a display
    // synchronised to it, the tracks' speakers and volumes (second pass)
    // and the rect fitted to the display (MA 0x002068f0). On failure all is
    // released.
    bool open(std::shared_ptr<const RandomAccessFile> file, std::uint32_t imageFormat, fmt::MovieAudio audio,
              bool preload, bool noSkipFrames, float framePeriod);
    // MA 0x00206e40 BinkMovie::Close: paused (when playing), the player,
    // the texture and the file released, everything reset. True.
    bool close();
    // MA 0x002068f0 BinkMovie::FitRect: the movie's size, scaled down
    // keeping its aspect (ftol) while it does not fit the screen, centred.
    void fitRect(std::int32_t screenWidth, std::int32_t screenHeight);
    // MA 0x00206eb0 BinkMovie::SetupAudioTracks(type, first): the first pass
    // picks the track ids (5.1: 0-3, 4.1: 0-2, 4.0: 0-1, otherwise 0; none:
    // no track) and returns Bink's sound-track open flag 0x4000 (0 for
    // none); the second routes each track to its speakers, lowers the
    // centre and back channels when the output is not digital, and sets the
    // volume to 0xffff when there are tracks.
    std::uint32_t setupAudioTracks(fmt::MovieAudio audio, bool first);

    // The copy format Open picks for each ImageType (+0x18; Bink's
    // BinkCopyToBuffer surface type), and the open flags (Bink's) it adds:
    // 0 when the format is not one a movie can use.
    static std::uint32_t copyFormatFor(std::uint32_t imageFormat, std::uint32_t* openFlags);

    // OpenMA: Bink's clock, the time BinkWait measures a movie's frames by
    // (RADTimerRead, MA 0x002cde80: the console's performance counter in
    // whole milliseconds, which never steps back; the game's own clock,
    // MA 0x0001f070 Clock::Seconds behind FrameClock::Now, reads the same
    // counter). OpenMA's is the process's steady clock, unless a clock set
    // here gives a reading (seconds): then movies follow that. The game
    // screen sets one that gives the input recording's frame clock while a
    // recording plays back (OPENMA_DEBUG_INPUT_PLAYBACK), as GetTickCount
    // does then (game::World::tickCount), so that a playback shows the same
    // movie frames and ends its movies at the same game frames in every run
    // and on every backend (a development aid: the original's Bink went on
    // reading the counter during a /Si playback). A movie counts no time
    // over an update in which the clock it reads changes. An empty function
    // clears it.
    using ClockOverride = std::function<std::optional<double>()>;
    static void setClockOverride(ClockOverride clock);
    // The clock update() reads now (seconds); `overridden` tells whose.
    static double clockSeconds(bool* overridden = nullptr);

    // OpenMA: state for tests and the HUD.
    video::Movie* player() const { return m_bink.get(); }
    mgTexture* texture() const { return m_texture; }
    std::int32_t copyFormat() const { return m_copyFormat; }
    std::int32_t trackCount() const { return m_trackCount; }
    const std::array<std::uint16_t, 8>& trackVolumes() const { return m_trackVolumes; }
    const std::vector<std::uint32_t>& trackIds() const { return m_trackIds; }
    std::array<std::int32_t, 4> rect() const { return {m_x, m_y, m_w, m_h}; }
    bool decodesEveryUpdate() const { return m_decodeEveryUpdate; }
    // OpenMA, for tests: plays on `player` without a texture (Open without
    // the renderer's part).
    void setPlayerForTest(std::unique_ptr<video::Movie> player);

private:
    MovieManager* m_manager;                                     // +0x04
    mgTexture* m_texture = nullptr;                              // +0x08
    std::unique_ptr<video::Movie> m_bink;                        // +0x14 (HBINK)
    std::int32_t m_copyFormat = 10;                              // +0x18
    std::shared_ptr<const RandomAccessFile> m_file;              // +0x1c (the StreamIO)
    bool m_playing = false;                                      // +0x20
    bool m_paused = false;                                       // +0x21
    bool m_looping = false;                                      // +0x22
    bool m_decodeEveryUpdate = false;                            // +0x23
    std::int32_t m_blend = 1;                                    // +0x24
    std::int32_t m_x = 0;                                        // +0x28
    std::int32_t m_y = 0;                                        // +0x2c
    std::int32_t m_w = 0;                                        // +0x30
    std::int32_t m_h = 0;                                        // +0x34
    std::int32_t m_trackCount = 0;                               // +0x38
    std::array<std::uint16_t, 8> m_trackVolumes;                 // +0x3c
    std::array<std::uint8_t, 4> m_color{0x80, 0x80, 0x80, 0x80}; // +0x4c
    // OpenMA: the track ids of the first pass (Bink keeps them), and Bink's
    // clock at the last update (none yet after Open and Play) and whether it
    // was the override's (setClockOverride).
    std::vector<std::uint32_t> m_trackIds;
    std::optional<double> m_lastUpdateSeconds;
    bool m_lastUpdateOverridden = false;
};

class SpriteMovie : public Movie {
public:
    // One frame (12 bytes): its texture and its offset.
    struct Frame {
        mgTexture* texture = nullptr;
        std::int32_t dx = 0;
        std::int32_t dy = 0;
    };

    // MA 0x00207d30 SpriteMovie::SpriteMovie: kept by `manager`; no frames,
    // not playing, blend 1, colour 0x80808080; the "Movie\Sprites" heap made
    // if missing.
    explicit SpriteMovie(MovieManager* manager);
    // slot 0: MA 0x00208330 (deleting), MA 0x002081f0: off the manager's
    // list, the frames freed.
    ~SpriteMovie() override;

    // slot 1 MA 0x00208250 SpriteMovie::Load: false when loaded already; the
    // frames (MA 0x00208080), the period (1/15 s, framerate, rate), the size
    // (MA 0x00207ce0), loop, play, noskipframes; a playing sprite starts
    // (slot 3); then frame 0 (slot 7).
    bool load(const fmt::MovieDesc& desc) override;
    // slot 2 MA 0x00207e20: off the list, the frames freed. True.
    bool unload() override;
    // slot 3 MA 0x00207e40: unpaused, playing, `loop` kept, the next frame
    // due one period after the game time (a double sum).
    bool play(bool loop) override;
    bool pause() override;  // slot 4 MA 0x00207a70
    bool resume() override; // slot 5 MA 0x00207a90
    bool stop() override;   // slot 6 MA 0x00207ab0
    // slot 7 MA 0x00207e70: the frame when in range; always false.
    bool gotoFrame(std::int32_t frame) override;
    std::int32_t currentFrame() const override; // slot 8 MA 0x00207ad0
    bool isPaused() const override;             // slot 9 MA 0x00207ae0
    bool isLooping() const override;            // slot 10 MA 0x00207b00
    bool isPlaying() const override;            // slot 11 MA 0x00207b10
    bool setRect(std::int32_t x, std::int32_t y, std::int32_t w,
                 std::int32_t h) override; // slot 12 MA 0x00207b20
    // slot 13 MA 0x00207b50: always true.
    bool setSourceRect(std::int32_t u, std::int32_t v, std::int32_t maxW, std::int32_t maxH) override;
    void setColor(const std::array<std::uint8_t, 4>& color) override; // slot 14 MA 0x00207e00
    std::int32_t width() const override;                              // slot 15 MA 0x00207b80
    std::int32_t height() const override;                             // slot 16 MA 0x00207b90
    std::int32_t frameCount() const override;                         // slot 17 MA 0x00207ba0
    double duration() const override;                                 // slot 18 MA 0x00207bb0
    // slot 19 MA 0x00071750 (an /OPT:ICF `return true`).
    bool setVolume(std::int32_t) override { return true; }
    // slot 20 MA 0x00207fb0 SpriteMovie::Update (on the game time).
    bool update() override;
    // slot 21 MA 0x00207df0 (+0x3c).
    void setBlend(std::int32_t mode) override { m_blend = mode; }
    // slot 22 MA 0x00207e90 SpriteMovie::Draw.
    bool draw() override;

    // MA 0x00208080 SpriteMovie::LoadFrames: each `file` line's texture
    // found through the renderer (slot 16); the size taken from the first
    // frame. All freed and false when a frame does not load.
    bool loadFrames(const std::vector<fmt::SpriteFrame>& frames);
    // MA 0x00207bd0: every frame's texture released, everything reset.
    bool freeFrames();
    // The game time the frames step on (OpenMA: tests may set it; by
    // default the game timer's, 0x00364610).
    static double gameTime();
    // OpenMA, for tests: a game time to use instead (a negative one clears it).
    static void setGameTimeForTest(double seconds);

    // OpenMA: state for tests.
    const std::vector<Frame>& frames() const { return m_frames; }
    float period() const { return m_period; }
    double nextTime() const { return m_next; }
    void setPeriodForTest(float period) { m_period = period; }
    void setFramesForTest(std::vector<Frame> frames) { m_frames = std::move(frames); }
    std::int32_t frameIndex() const { return m_current; }

private:
    MovieManager* m_manager;                                     // +0x04
    std::int32_t m_current = 0;                                  // +0x0c
    std::vector<Frame> m_frames;                                 // +0x08 count, +0x10 the array
    float m_period = 0.0f;                                       // +0x14
    double m_next = 0.0;                                         // +0x18
    std::int32_t m_srcU = 0;                                     // +0x20
    std::int32_t m_srcV = 0;                                     // +0x24
    std::int32_t m_srcMaxW = 0;                                  // +0x28
    std::int32_t m_srcMaxH = 0;                                  // +0x2c
    std::int32_t m_width = 0;                                    // +0x30
    std::int32_t m_height = 0;                                   // +0x34
    bool m_playing = false;                                      // +0x38
    bool m_paused = false;                                       // +0x39
    bool m_looping = false;                                      // +0x3a
    bool m_noSkipFrames = false;                                 // +0x3b
    std::int32_t m_blend = 1;                                    // +0x3c
    std::int32_t m_x = 0;                                        // +0x40
    std::int32_t m_y = 0;                                        // +0x44
    std::int32_t m_w = 0;                                        // +0x48
    std::int32_t m_h = 0;                                        // +0x4c
    std::array<std::uint8_t, 4> m_color{0x80, 0x80, 0x80, 0x80}; // +0x50
};

} // namespace ma::engine
