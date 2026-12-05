#pragma once

// WAVEFORMATEX as the game's sound data stores it (.d1Bank entries, loose WAV
// files) and the formats the game plays: 16-bit (or 8-bit) PCM and Xbox ADPCM.

#include <cstddef>
#include <cstdint>
#include <string>

namespace ma::audio {

inline constexpr std::uint16_t kFormatPcm = 0x0001;
inline constexpr std::uint16_t kFormatXboxAdpcm = 0x0069;
// WAVE_FORMAT_EXTENSIBLE: only written by OpenMA's WAV export (channel masks
// for 5.1 music); the game never reads it.
inline constexpr std::uint16_t kFormatExtensible = 0xFFFE;

// Xbox ADPCM: 36 bytes per channel per block, 64 samples per channel per block.
inline constexpr std::uint32_t kAdpcmBlockBytesPerChannel = 36;
inline constexpr std::uint32_t kAdpcmSamplesPerBlock = 64;

// WAVEFORMATEX, 18 bytes little-endian: wFormatTag, nChannels, nSamplesPerSec,
// nAvgBytesPerSec, nBlockAlign, wBitsPerSample, cbSize.
struct WaveFormat {
    std::uint16_t formatTag = 0;
    std::uint16_t channels = 0;
    std::uint32_t samplesPerSec = 0;
    std::uint32_t avgBytesPerSec = 0;
    std::uint16_t blockAlign = 0;
    std::uint16_t bitsPerSample = 0;
    std::uint16_t cbSize = 0;

    static constexpr std::size_t kSize = 18;

    // Reads / writes the 18-byte record at p.
    static WaveFormat read(const std::byte* p);
    void write(std::byte* p) const;

    bool isPcm() const { return formatTag == kFormatPcm; }
    bool isXboxAdpcm() const { return formatTag == kFormatXboxAdpcm; }

    // Frames (samples per channel) held by `bytes` bytes of data in this
    // format; a trailing partial frame or ADPCM block is not counted.
    std::uint64_t framesIn(std::uint64_t bytes) const;

    // The XAudioCreatePcmFormat / XAudioCreateAdpcmFormat helpers the game
    // calls (MA 0x294abe, 0x294b08 in the XDK's DSOUND library): the fields
    // derived from channels, rate and sample size, as the library computes
    // them. PCM: block alignment channels * bits / 8, bytes per second rate *
    // alignment, cbSize 0. ADPCM: alignment 36 * channels, bytes per second
    // (rate >> 6) * 36 for any channel count (so it differs from the banks'
    // headers, which hold rate * alignment / 64), cbSize 2 and 64 samples per
    // block, which the 18-byte record cannot hold (the game rebuilds ADPCM
    // formats this way in MA 0x30d00 SoundVoice::BindResource).
    static WaveFormat pcm(std::uint16_t channels, std::uint32_t rate, std::uint16_t bits);
    static WaveFormat xboxAdpcm(std::uint16_t channels, std::uint32_t rate);

    friend bool operator==(const WaveFormat&, const WaveFormat&) = default;
};

// True when OpenMA can decode the format: PCM with 8 or 16 bits, or Xbox
// ADPCM with 4 bits and 36 bytes per channel per block, 1 to 8 channels and a
// rate of 1 Hz to 192 kHz, with a block alignment that matches. `error` says
// what is wrong otherwise.
bool isPlayableFormat(const WaveFormat& fmt, std::string* error = nullptr);

// "ADPCM 1ch 22050 Hz" style description for tools and logs.
std::string describe(const WaveFormat& fmt);

} // namespace ma::audio
