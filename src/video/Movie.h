#pragma once

// A Bink movie player: what the game's movie glue (MA 0x00206550-0x00207a50,
// MovieManager and BinkMovie, to be ported in the game module) asked of
// RAD's Bink library, on OpenMA's own decoders. Class O: a replacement of
// the library (docs/parity/video.md). The calls map onto Bink's as
//
//   BinkOpen (+ BINKPRELOADALL)         Movie::open(file, {.preload})
//   BinkSetSoundTrack                   MovieOptions::audioTrackIds
//   BinkSetFrameRate + BINKFRAMERATE    MovieOptions::frameRateNum/Den
//   BinkWait == 0                       Movie::frameDue()
//   BinkDoFrame + BinkNextFrame         Movie::decodeNext()
//   BinkGoto                            Movie::gotoFrame()
//   BinkPause                           Movie::setPaused()
//   BinkCopyToBuffer                    Movie::picture() / pictureRgba()
//   Bink's sound (mix bins, volume)     MovieAudio, pulled by the mixer
//
// Frames are counted from 0 here; Bink counts them from 1.
//
// Time is the caller's: advance() moves the movie's clock on by the time
// that passed (nothing while paused), syncTo() sets it, for instance to
// the audio clock (MovieAudio::positionSeconds()), and both decode every
// frame that has become due. A Bink frame needs its predecessor, so a late
// movie decodes all the frames it missed rather than skipping them; only a
// looping movie more than two passes behind skips the whole passes (they
// would end on the same picture).

#include "core/File.h"
#include "video/BinkFile.h"
#include "video/BinkVideo.h"
#include "video/MovieAudio.h"
#include "video/YuvFrame.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace ma::video {

struct MovieOptions {
    // The audio tracks to decode, by track id (BinkSetSoundTrack). Unset:
    // every track; empty: none.
    std::optional<std::vector<std::uint32_t>> audioTrackIds;
    // A frame rate to play at instead of the file's (BinkSetFrameRate with
    // the BINKFRAMERATE open flag); 0 keeps the file's.
    std::uint32_t frameRateNum = 0, frameRateDen = 0;
    // Start over after the last frame (the game sets it per .mgv).
    bool loop = false;
    // Open paused (the game opens a movie paused unless its .mgv says play).
    bool paused = false;
    // Read the whole file into memory first (BINKPRELOADALL).
    bool preload = false;
};

class Movie {
public:
    // Opens a movie. A movie whose sound cannot be decoded opens silent
    // (audioError() says why).
    static std::unique_ptr<Movie> open(std::shared_ptr<const RandomAccessFile> file,
                                       const MovieOptions& options = {}, std::string* error = nullptr);
    ~Movie();
    Movie(const Movie&) = delete;
    Movie& operator=(const Movie&) = delete;

    const BinkFile& bink() const { return *m_bink; }
    int width() const { return m_bink->width(); }
    int height() const { return m_bink->height(); }
    int frameCount() const { return static_cast<int>(m_bink->frameCount()); }
    // The playback rate (the override, or the file's).
    std::uint32_t fpsNumerator() const { return m_fpsNum; }
    std::uint32_t fpsDenominator() const { return m_fpsDen; }
    double fps() const { return static_cast<double>(m_fpsNum) / static_cast<double>(m_fpsDen); }
    // When frame `frame` of the timeline (counted from the clock's origin,
    // across loops) is due, in seconds.
    double frameTime(std::int64_t frame) const;
    double duration() const { return frameTime(frameCount()); }

    // --- Clock-driven playback ----------------------------------------------
    // Moves the clock on by `seconds` unless paused, then decodes the due
    // frames. True when the picture changed.
    bool advance(double seconds, std::string* error = nullptr);
    // Sets the clock (seconds since the timeline's origin) and decodes the
    // due frames. True when the picture changed.
    bool syncTo(double seconds, std::string* error = nullptr);
    double clock() const { return m_clock; }
    // True when the next frame is due (BinkWait returning 0).
    bool frameDue() const;

    void setPaused(bool paused);
    bool paused() const { return m_paused; }
    void setLooping(bool loop);
    bool looping() const { return m_loop; }
    // True after the last frame when not looping.
    bool ended() const { return !m_loop && m_next >= frameCount(); }

    // --- Frame by frame -----------------------------------------------------
    // Decodes the next frame and moves on (to frame 0 after the last one
    // when looping). A frame that fails to read or decode keeps the previous
    // picture (`error` says why; playback goes on). False at the end.
    bool decodeNext(std::string* error = nullptr);
    // Shows frame `frame`: decodes from the keyframe at or before it (or on
    // from the current frame when that is on the way), resets the clock to
    // the frame's time and restarts the sound there.
    bool gotoFrame(int frame, std::string* error = nullptr);
    // The frame the picture shows, -1 before the first.
    int currentFrame() const { return m_current; }
    // The frame decodeNext() decodes (frameCount() at the end).
    int nextFrame() const { return m_next; }
    // Frames shown since the clock's origin, across loops (and whole passes
    // skipped by a looping movie far behind its clock).
    std::int64_t framesShown() const { return m_timeline; }

    // --- Picture ------------------------------------------------------------
    // The current picture (black before the first frame).
    const YuvFrame& picture() const;
    void pictureRgba(std::vector<std::uint8_t>& rgba) const { yuvToRgba(picture(), rgba); }
    const BinkVideoDecoder& decoder() const { return m_video; }

    // --- Sound --------------------------------------------------------------
    // Null when no track is decoded.
    std::shared_ptr<MovieAudio> audio() const { return m_audio; }
    const std::string& audioError() const { return m_audioError; }

private:
    Movie() = default;
    bool decodeFrame(int index, std::string* error);
    bool catchUp(std::string* error);

    std::shared_ptr<const RandomAccessFile> m_file;
    std::shared_ptr<const BinkFile> m_bink;
    BinkVideoDecoder m_video;
    std::shared_ptr<MovieAudio> m_audio;
    std::string m_audioError;
    mutable YuvFrame m_picture;
    mutable bool m_pictureStale = true;
    std::vector<std::byte> m_frameData;
    BinkFramePackets m_packets;
    std::uint32_t m_fpsNum = 1, m_fpsDen = 1;
    bool m_loop = false;
    bool m_paused = false;
    int m_next = 0;
    int m_current = -1;
    int m_decoderAt = -1; // the last frame given to the decoder
    std::int64_t m_timeline = 0;
    double m_clock = 0.0;
};

} // namespace ma::video
