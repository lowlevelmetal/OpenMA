#pragma once

// The sound of a Bink movie as a stream the audio thread pulls: OpenMA's
// replacement for the sound output of RAD's Bink library (BinkSetSoundTrack,
// BinkSetMixBins, BinkSetVolume and the DirectSound voices Bink fed; class O,
// docs/parity/video.md). The decoding is the FFmpeg translation in
// BinkAudio.h; the stream, the speaker routing and the timing are OpenMA's.

#include "core/File.h"
#include "video/BinkAudio.h"
#include "video/BinkFile.h"

#include <cstdint>
#include <memory>
#include <mutex>
#include <span>
#include <string>
#include <vector>

namespace ma::video {

// Speakers of the 5.1 output, in the order MovieAudio::read interleaves
// them: the Xbox's DirectSound mix bins DSMIXBIN_FRONT_LEFT ..
// DSMIXBIN_BACK_RIGHT (0..5), which BinkSetMixBins takes. This is also the
// WAVE and SDL 5.1 order.
enum class Speaker : std::uint8_t { FrontLeft, FrontRight, Center, LowFrequency, BackLeft, BackRight };
inline constexpr int kSpeakerCount = 6;

// Bink's volume scale (BinkSetVolume): 0 is silent, 32768 the track as
// recorded (RAD's documentation of the call). The game passes at most
// 32767 (MA 0x00206c40 BinkMovie::SetVolume halves 0xffff).
inline constexpr int kBinkVolumeUnity = 32768;

// The gain Bink's DirectSound output gives a track volume: the volume is
// clamped to 32767 (so nothing is louder than recorded) and cut to one of
// 128 steps, step = volume * 127 / 32767 rounded down, which Bink hands
// DirectSound as an attenuation of 20 log10(step / 127) dB (to the 0.01 dB;
// step 0 is -100 dB, silence). The gain returned is step / 127: that
// attenuation without its rounding to 0.01 dB (under 0.005 dB). MA
// 0x002ccae0, Bink's DirectSound voice update (its volume table is in
// BINKDATA), and Bink's volume callback at 0x002cd030 (library code).
float binkVolumeGain(int binkVolume);

// The mix bins the game gives the four tracks of its 5.1 movies (AudioType
// "5.1" in a .mgv): track 0 (stereo) to front left and right, track 1
// (mono) to the centre, track 2 (mono) to the LFE, track 3 (stereo) to back
// left and right. MA 0x00206eb0 BinkMovie::SetupAudioTracks.
std::span<const Speaker> movie51MixBins(int track);

// One track's decoded samples, interleaved, and the speakers it feeds.
struct TrackMix {
    std::span<const float> samples; // frames * channels floats
    int channels = 0;
    std::span<const Speaker> bins;
    float gain = 1.0f;
};

// Mixes tracks into `frames` interleaved 5.1 sample frames (6 floats each,
// in Speaker order; `out` is overwritten). A mono track feeds each of its
// bins; a stereo track feeds its bins alternately left and right (inferred:
// the game routes a stereo track to two bins and a mono one to one). Tracks
// shorter than `frames` are silent past their end.
void mixTo51(std::span<const TrackMix> tracks, std::size_t frames, std::span<float> out);

// The game's 5.1 interleave: the four tracks of a movie (frames * channels
// floats each) with movie51MixBins() at unity gain.
void interleave51(std::span<const float> track0, std::span<const float> track1, std::span<const float> track2,
                  std::span<const float> track3, std::size_t frames, std::span<float> out);

class MovieAudio {
public:
    // The audio of `bink` for the tracks with the given ids (as
    // BinkSetSoundTrack takes them), timed for `fpsNum`/`fpsDen` frames per
    // second. Null with `error` when a track is missing or cannot be decoded
    // or the tracks' rates differ.
    static std::shared_ptr<MovieAudio> open(std::shared_ptr<const RandomAccessFile> file,
                                            std::shared_ptr<const BinkFile> bink,
                                            std::span<const std::uint32_t> trackIds, std::uint32_t fpsNum,
                                            std::uint32_t fpsDen, std::string* error = nullptr);
    ~MovieAudio();
    MovieAudio(const MovieAudio&) = delete;
    MovieAudio& operator=(const MovieAudio&) = delete;

    int sampleRate() const { return m_rate; }
    int trackCount() const { return static_cast<int>(m_tracks.size()); }
    int channels(int track) const;
    std::uint32_t trackId(int track) const;
    // The tracks' channels side by side (2 + 1 + 1 + 2 = 6 for the game's
    // 5.1 movies).
    int totalChannels() const;

    // The speakers a track feeds (BinkSetMixBins; `track` is the track's
    // position in the ids open() was given, which for the game's 0, 1, 2, 3
    // is also the id Bink takes). Every track starts on movie51MixBins() of
    // its position when there are four tracks, else on front left and right
    // (a mono track on both). OpenMA's default: Bink's own, for a track
    // given no mix bins, is all six speakers at full volume (MA 0x002ccae0);
    // the game sets every track's (0x00206eb0).
    void setMixBins(int track, std::span<const Speaker> bins);
    // A track's volume on Bink's scale (BinkSetVolume, kBinkVolumeUnity),
    // applied as binkVolumeGain() does. Tracks start at unity.
    void setVolume(int track, int binkVolume);

    // Reads up to `frames` sample frames mixed to 5.1 (6 floats each, by
    // the mix bins and volumes). Returns the frames read; `out` holds
    // silence past them. Fewer than `frames` only at the end of a movie that
    // does not loop, and none while paused. A track that gives no sound for
    // a whole pass over the movie (damaged packets) ends the sound there,
    // looping or not.
    std::size_t read(std::span<float> out, std::size_t frames);
    // The same without mixing: the tracks' channels side by side
    // (totalChannels() floats a frame), volumes not applied.
    std::size_t readTracks(std::span<float> out, std::size_t frames);

    // Sample frames read since the start or the last seek(), which sets it
    // to the seek target: the audio clock. Across loops it keeps counting.
    std::uint64_t position() const;
    double positionSeconds() const;
    // True when everything has been read (never while looping, unless a
    // track gave no sound for a whole pass).
    bool finished() const;

    void setPaused(bool paused);
    bool paused() const;
    void setLooping(bool loop);
    // Restarts the audio at the time of video frame `frame`: decoding starts
    // at the Bink frame whose announced samples reach that time (frame 0:
    // the start, exactly; otherwise to the sample) with the decoders' overlap
    // reset, as FFmpeg's flush does (inferred for Bink's own BinkGoto).
    void seek(std::uint32_t frame);

private:
    struct Track {
        int index = 0; // in the file's track list
        std::uint32_t id = 0;
        int channels = 0;
        BinkAudioDecoder decoder;
        std::vector<float> fifo; // decoded and not yet read, interleaved
        std::size_t head = 0;    // floats of `fifo` already read
        std::uint64_t skip = 0;  // sample frames still to drop after a seek
        std::vector<Speaker> bins;
        float gain = 1.0f;
        // starts[k]: the sample frames announced by the packets before Bink
        // frame k (filled as far as a seek needs).
        std::vector<std::uint64_t> starts;

        std::size_t buffered() const { return (fifo.size() - head) / static_cast<std::size_t>(channels); }
    };

    MovieAudio() = default;
    bool demuxNext();
    std::size_t prepare(std::size_t frames);
    void consume(Track& t, std::size_t frames);
    bool scanStarts(std::uint32_t upToFrame);

    mutable std::mutex m_mutex;
    std::shared_ptr<const RandomAccessFile> m_file;
    std::shared_ptr<const BinkFile> m_bink;
    std::vector<Track> m_tracks;
    int m_rate = 0;
    std::uint32_t m_fpsNum = 1, m_fpsDen = 1;
    bool m_loop = false;
    bool m_paused = false;
    bool m_demuxEnded = false;     // no more packets (not looping)
    std::uint32_t m_nextFrame = 0; // the Bink frame whose audio is demuxed next
    std::uint64_t m_position = 0;
    std::vector<std::byte> m_frameData;
    BinkFramePackets m_packets;
    std::vector<float> m_decoded;
    std::vector<TrackMix> m_mixes;
    std::uint32_t m_errors = 0; // corrupt frames logged
};

} // namespace ma::video
