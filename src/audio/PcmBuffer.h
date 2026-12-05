#pragma once

// Decoded sound data: interleaved signed 16-bit frames at the source's rate.
// This is what the mixer plays: buffer data (IDirectSoundBuffer_SetBufferData)
// is decoded once into a PcmBuffer, stream packets are decoded as they arrive.

#include "audio/WaveFormat.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace ma::audio {

struct PcmBuffer {
    int channels = 0;
    int sampleRate = 0;
    std::vector<std::int16_t> samples; // interleaved, channels per frame

    std::size_t frames() const {
        return channels > 0 ? samples.size() / static_cast<std::size_t>(channels) : 0;
    }

    // Decodes `data` in `format` (8/16-bit PCM or Xbox ADPCM; see
    // isPlayableFormat). Only whole frames (PCM) or whole blocks (ADPCM) are
    // decoded. Fails, filling `error`, on a format OpenMA cannot play.
    static std::optional<PcmBuffer> decode(const WaveFormat& format, std::span<const std::byte> data,
                                           std::string* error = nullptr);
};

// Appends the decoded samples of `data` (whole frames or blocks only) to
// `out`. Returns false for a format OpenMA cannot play.
bool decodeAppend(const WaveFormat& format, std::span<const std::byte> data, std::vector<std::int16_t>& out,
                  std::string* error = nullptr);

} // namespace ma::audio
