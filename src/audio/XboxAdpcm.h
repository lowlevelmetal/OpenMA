#pragma once

// Xbox ADPCM (WAVE_FORMAT 0x0069), the format of every sound effect and voice
// line on the disc. The Xbox decodes it in the audio hardware, so the
// executable holds no decoder; this one follows the block layout measured on
// the retail banks (docs/formats/d1bank.md) and the IMA ADPCM step and index
// tables.
//
// A block is 36 bytes per channel and decodes to 64 samples per channel:
//   * one 4-byte header per channel: int16 first sample, uint8 step index
//     (0..88), uint8 reserved (0);
//   * then 32 data bytes per channel, interleaved in 4-byte words (8 nibbles)
//     channel by channel, each byte low nibble first;
//   * the first output sample is the header's, followed by 63 decoded nibbles;
//     the 64th nibble of each channel is padding (0 throughout the retail
//     data) and is not decoded.
// Every block restarts from its own header, so blocks decode independently.

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace ma::audio::adpcm {

inline constexpr std::size_t kBlockBytesPerChannel = 36;
inline constexpr std::size_t kSamplesPerBlock = 64;
inline constexpr int kMaxStepIndex = 88;

// The IMA ADPCM tables.
extern const std::int16_t kStepTable[kMaxStepIndex + 1];
extern const std::int8_t kIndexTable[8];

// One IMA ADPCM step: updates the predictor and step index from one 4-bit code.
struct Decoder {
    std::int32_t predictor = 0;
    std::int32_t stepIndex = 0;
    std::int16_t step(std::uint8_t nibble);
};

// Whole blocks held by `bytes` bytes of `channels`-channel data.
std::size_t blockCount(std::size_t bytes, int channels);

// Decodes the whole blocks of `data` into interleaved 16-bit frames, 64 per
// block. `out` must hold blockCount() * 64 * channels samples. Returns the
// number of frames written; a trailing partial block is ignored. A step index
// above 88 is taken as 88 (inferred: the retail data never has one).
std::size_t decode(std::span<const std::byte> data, int channels, std::span<std::int16_t> out);
std::vector<std::int16_t> decode(std::span<const std::byte> data, int channels);

// Encodes interleaved 16-bit frames (a multiple of 64 per channel) into
// blocks this decoder reads back. Used by the tests and tools; the encoder's
// choices (each block's header step index carried over from the previous
// block, the padding nibble 0) are OpenMA's.
std::vector<std::byte> encode(std::span<const std::int16_t> frames, int channels);

} // namespace ma::audio::adpcm
