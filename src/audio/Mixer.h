// Adapted from OpenMM2 (GPL-3.0-or-later, same author).
// From OpenMM2: the software mixer's structure (handles, fixed-point
// resampling, gain ramps); its DirectSound model is OpenMA's.
#pragma once

// A software mixer with the semantics of the Xbox DirectSound the game uses
// (class O: it replaces the XDK's DSOUND library and the MCPX audio
// hardware). Every IDirectSound / IDirectSoundBuffer / IDirectSoundStream
// call the game makes has one method here (docs/parity/audio.md lists the
// mapping), so the game's sound code ports one-to-one.
//
// The model, from the DSOUND library in the retail executable (cited
// "DSOUND 0x...") and the XDK's documented semantics:
//
//   * A voice is a buffer (static data, played once or looping), a stream
//     (fed with packets) or a mix-in buffer (DSBCAPS_MIXIN: a 3D submix that
//     other voices are routed into with setOutputBuffer).
//   * A voice sends its channels to up to 8 mix bins. With N bins and C
//     channels, channel c feeds bins [c*N/C, (c+1)*N/C) (DSOUND 0x296fc9).
//     Bins 0..5 are the speakers (front left, front right, centre, LFE, back
//     left, back right), 6..9 the 3D bins (rendered on the four corner
//     speakers), 10 the I3DL2 reverb send and 11..30 the effect sends
//     (stored, not rendered).
//   * Levels are millibels: per bin, volume - headroom + the bin's volume
//     (+ the 3D attenuation), turned into the hardware's 1/64 dB code
//     (Volume.h). Headroom defaults to 600 (2D buffers and streams) or 0 (3D
//     and mix-in buffers) (DSOUND 0x294019).
//   * 3D voices add the distance attenuation, the doppler shift and a pan
//     over the 3D bins (Ds3d.h); 3D settings and the listener take effect at
//     once (Apply::Immediate) or at commitDeferredSettings
//     (Apply::Deferred).
//   * The output is 48 kHz (the MCPX's rate), stereo or 5.1; stereo is a
//     downmix of the six speakers.
//
// All methods are thread-safe; mix() runs on the audio device's thread.

#include "audio/Ds3d.h"
#include "audio/PcmBuffer.h"
#include "audio/WaveFormat.h"
#include "core/Math.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <vector>

namespace ma::audio {

// DSMIXBIN_*
namespace mixbin {
inline constexpr std::uint32_t kFrontLeft = 0;
inline constexpr std::uint32_t kFrontRight = 1;
inline constexpr std::uint32_t kFrontCenter = 2;
inline constexpr std::uint32_t kLowFrequency = 3;
inline constexpr std::uint32_t kBackLeft = 4;
inline constexpr std::uint32_t kBackRight = 5;
inline constexpr std::uint32_t k3DFrontLeft = 6; // DSMIXBIN_XTLK_FRONT_LEFT
inline constexpr std::uint32_t k3DFrontRight = 7;
inline constexpr std::uint32_t k3DBackLeft = 8;
inline constexpr std::uint32_t k3DBackRight = 9;
inline constexpr std::uint32_t kI3DL2 = 10;
inline constexpr std::uint32_t kFxSend0 = 11; // .. 30
inline constexpr std::uint32_t kCount = 31;
// The input bin of a mix-in buffer, which setOutputBuffer puts in a routed
// voice's bin list (OpenMA's number; the hardware's submix bins are not
// visible to the game).
inline constexpr std::uint32_t kSubmix = 31;
inline constexpr std::size_t kMaxPerVoice = 8;
} // namespace mixbin

// DSMIXBINVOLUMEPAIR
struct MixBinVolume {
    std::uint32_t bin = 0;
    std::int32_t volume = 0; // millibels
};

// DSBCAPS_*
inline constexpr std::uint32_t kCapsCtrl3D = 0x00000010;
inline constexpr std::uint32_t kCapsMixIn = 0x00002000;
inline constexpr std::uint32_t kCapsMute3DAtMaxDistance = 0x00020000;
// DSBPLAY_*
inline constexpr std::uint32_t kPlayLooping = 0x1;
inline constexpr std::uint32_t kPlayFromStart = 0x2;
// DSBPAUSE_* / DSSTREAMPAUSE_*
inline constexpr std::uint32_t kPauseResume = 0;
inline constexpr std::uint32_t kPausePause = 1;
// DSBSTATUS_*
inline constexpr std::uint32_t kStatusPlaying = 0x1;
inline constexpr std::uint32_t kStatusPaused = 0x2;
inline constexpr std::uint32_t kStatusLooping = 0x4;
// DSSTREAMSTATUS_*
inline constexpr std::uint32_t kStreamStatusReady = 0x00000001;
inline constexpr std::uint32_t kStreamStatusPlaying = 0x00010000;
inline constexpr std::uint32_t kStreamStatusPaused = 0x00020000;
inline constexpr std::uint32_t kStreamStatusStarved = 0x00040000;
// XMEDIAPACKET_STATUS_*: the status word DirectSound writes for a packet.
inline constexpr std::uint32_t kPacketSuccess = 0x00000000;
inline constexpr std::uint32_t kPacketPending = 0x8000000A; // E_PENDING
inline constexpr std::uint32_t kPacketFlushed = 0x80004004; // E_ABORT

// DS3D_IMMEDIATE / DS3D_DEFERRED
enum class Apply : std::uint32_t { Immediate = 0, Deferred = 1 };

enum class OutputLayout : std::uint8_t { Stereo, Surround51 };
inline constexpr int outputChannels(OutputLayout layout) {
    return layout == OutputLayout::Stereo ? 2 : 6;
}

// DSBUFFERDESC: flags, format, mix bins (empty: the defaults by channel
// count, or the 3D set for DSBCAPS_CTRL3D, DSOUND 0x2924d3).
struct BufferDesc {
    std::uint32_t flags = 0;
    std::optional<WaveFormat> format;
    std::vector<MixBinVolume> mixBins;
};

// DSSTREAMDESC
struct StreamDesc {
    std::uint32_t flags = 0;
    std::uint32_t maxAttachedPackets = 4;
    WaveFormat format;
    std::vector<MixBinVolume> mixBins;
};

// A voice id; 0 is never valid, and stale handles are ignored (calls fail).
using VoiceHandle = std::uint32_t;
// The status word of a submitted packet (XMEDIAPACKET::pdwStatus).
using PacketStatus = std::atomic<std::uint32_t>;

class Mixer {
public:
    static constexpr int kSampleRate = 48000;
    static constexpr int kMaxVoices = 1024;

    Mixer();
    ~Mixer();
    Mixer(const Mixer&) = delete;
    Mixer& operator=(const Mixer&) = delete;

    // --- IDirectSound --------------------------------------------------
    VoiceHandle createBuffer(const BufferDesc& desc); // CreateSoundBuffer
    VoiceHandle createStream(const StreamDesc& desc); // CreateSoundStream
    void release(VoiceHandle voice);                  // IDirectSoundBuffer/Stream_Release

    // SetMixBinHeadroom (in 6 dB steps): stored, not rendered (inferred: the
    // effects image's output stage is not modelled; the game sets 1 on the
    // six speaker bins).
    bool setMixBinHeadroom(std::uint32_t bin, std::uint32_t headroom);
    std::uint32_t mixBinHeadroom(std::uint32_t bin) const;

    void setListenerPosition(const Vec3& position, Apply apply);
    void setListenerVelocity(const Vec3& velocity, Apply apply);
    void setListenerOrientation(const Vec3& front, const Vec3& top, Apply apply);
    void setDistanceFactor(float factor, Apply apply);
    void setRolloffFactor(float factor, Apply apply);
    void setDopplerFactor(float factor, Apply apply);
    void commitDeferredSettings();
    // DirectSoundDoWork: nothing to do, the mixer runs on the device thread.
    void doWork() {}
    ds3d::Listener listener() const;

    // --- IDirectSoundBuffer and IDirectSoundStream ------------------------
    bool setFormat(VoiceHandle voice, const WaveFormat& format);
    bool setVolume(VoiceHandle voice, std::int32_t millibels);
    bool setHeadroom(VoiceHandle voice, std::uint32_t millibels); // unchecked, as the library
    bool setMixBins(VoiceHandle voice, std::span<const MixBinVolume> bins);
    bool setMixBinVolumes(VoiceHandle voice, std::span<const MixBinVolume> bins);
    // Routes the voice into a mix-in buffer (0: back to no bins at all, as
    // DSOUND 0x2934a2 leaves it until the next setMixBins).
    bool setOutputBuffer(VoiceHandle voice, VoiceHandle mixIn);
    bool setMode(VoiceHandle voice, ds3d::Mode mode, Apply apply);
    bool setPosition(VoiceHandle voice, const Vec3& position, Apply apply);
    bool setVelocity(VoiceHandle voice, const Vec3& velocity, Apply apply);
    bool setMinDistance(VoiceHandle voice, float distance, Apply apply);
    bool setMaxDistance(VoiceHandle voice, float distance, Apply apply);
    bool setRolloffCurve(VoiceHandle voice, std::span<const float> points, Apply apply);
    bool pause(VoiceHandle voice, std::uint32_t pause);
    // Buffers: DSBSTATUS_*; streams: DSSTREAMSTATUS_*; 0 for a stale handle.
    std::uint32_t getStatus(VoiceHandle voice) const;

    // --- IDirectSoundBuffer --------------------------------------------
    // SetBufferData with the data decoded (PcmBuffer::decode); the mixer
    // keeps a reference, as the hardware reads the game's memory.
    bool setBufferData(VoiceHandle voice, std::shared_ptr<const PcmBuffer> data);
    bool play(VoiceHandle voice, std::uint32_t flags);
    bool stop(VoiceHandle voice);
    // The play position in source frames (GetCurrentPosition, for tests).
    std::uint64_t position(VoiceHandle voice) const;

    // --- IDirectSoundStream --------------------------------------------
    // Process: queues a packet of data in the stream's format (whole frames
    // or ADPCM blocks); `status` reads kPacketPending until the packet has
    // played (kPacketSuccess) or was flushed (kPacketFlushed). Fails when
    // maxAttachedPackets are queued already or the data cannot be decoded.
    bool process(VoiceHandle stream, std::span<const std::byte> packet, std::shared_ptr<PacketStatus> status);
    // FlushEx (async or not, it completes at once): every queued packet is
    // flushed and the stream stops.
    bool flush(VoiceHandle stream);
    // Discontinuity: the queued packets end the continuous data; nothing to do.
    bool discontinuity(VoiceHandle stream);

    // --- Output ----------------------------------------------------------
    // Renders `frames` frames of interleaved float samples, replacing out's
    // contents: L R for Stereo, FL FR FC LFE BL BR for Surround51.
    void mix(float* out, int frames, OutputLayout layout);

    // Voices producing sound (playing buffers, streams with packets).
    int activeVoices() const;

private:
    struct Voice;

    Voice* lookup(VoiceHandle h);
    const Voice* lookup(VoiceHandle h) const;
    VoiceHandle allocate();
    static void applyDefaultBins(Voice& v);
    static bool assignMixBins(Voice& v, std::span<const MixBinVolume> bins);
    void computeGains(Voice& v, const ds3d::Listener& listener);
    void renderVoice(Voice& v, int frames, float* speakers);

    mutable std::mutex m_mutex;
    std::vector<std::unique_ptr<Voice>> m_voices;
    ds3d::Listener m_listener;
    ds3d::Listener m_pendingListener;
    std::array<std::uint32_t, mixbin::kCount> m_binHeadroom{};
    std::vector<float> m_speakers; // 6 per frame
    std::vector<float> m_scratch;  // one voice's source frames
};

} // namespace ma::audio
