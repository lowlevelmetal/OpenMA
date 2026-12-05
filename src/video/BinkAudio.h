// Bink audio decoder (the DCT codec, mono or stereo tracks).
//
// A C++ translation of FFmpeg n7.1's decoder (libavcodec/binkaudio.c with
// the band table of wma_freqs.c), keeping its float operations in order, so
// the samples are bit-identical to FFmpeg's with its C transforms (see
// FloatDct.h). FFmpeg's files are LGPL-2.1-or-later; their notices are in
// BinkAudio.cpp and OpenMA distributes the translation under
// GPL-3.0-or-later as LGPL-2.1 section 3 permits (packaging/licenses/ffmpeg.txt).
// See docs/formats/bink.md.
#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

namespace ma::video {

class BinkAudioDecoder {
public:
    BinkAudioDecoder();
    ~BinkAudioDecoder();
    BinkAudioDecoder(const BinkAudioDecoder&) = delete;
    BinkAudioDecoder& operator=(const BinkAudioDecoder&) = delete;
    BinkAudioDecoder(BinkAudioDecoder&&) noexcept;
    BinkAudioDecoder& operator=(BinkAudioDecoder&&) noexcept;

    // A track as BinkFile lists it: its rate and flags, and the file's
    // revision (the fourth fourcc byte; 'b' changes the coefficient coding).
    // Only the DCT codec is supported (every MechAssault track uses it).
    bool init(int sampleRate, std::uint16_t trackFlags, char revision, std::string* error = nullptr);

    int sampleRate() const;
    int channels() const;
    // Samples per channel each decoded block yields (the transform length
    // minus the overlap: 1920 at 44.1 kHz and above).
    int blockSamples() const;

    // Decodes one audio packet (as BinkFile::splitFrame gives it) and appends
    // its blocks to `out` as interleaved float samples (nominally -1..1).
    // Returns false when the packet is corrupt: as FFmpeg does, the blocks
    // decoded before the damage are kept and the rest of the packet is
    // dropped.
    bool decodePacket(std::span<const std::byte> packet, std::vector<float>& out,
                      std::string* error = nullptr);

    // Forgets the overlap with the previous block (FFmpeg's flush), for a seek.
    void flush();

private:
    struct Impl;
    std::unique_ptr<Impl> m;
};

// Float to 16-bit PCM as FFmpeg's sample converter does it (libswresample:
// scaled by 32768, rounded to nearest with ties to even, then clipped).
std::int16_t floatToS16(float sample);
void floatToS16(std::span<const float> in, std::span<std::int16_t> out);

} // namespace ma::video
