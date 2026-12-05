#include "audio/XboxAdpcm.h"

#include "core/File.h"

#include <algorithm>

namespace ma::audio::adpcm {

const std::int16_t kStepTable[kMaxStepIndex + 1] = {
    7,    8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,   28,
    31,   34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,  118,
    130,  143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,  494,
    544,  598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878, 2066,
    2272, 2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845, 8630,
    9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};

const std::int8_t kIndexTable[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

std::int16_t Decoder::step(std::uint8_t nibble) {
    const std::int32_t stepSize = kStepTable[stepIndex];
    std::int32_t diff = stepSize >> 3;
    if (nibble & 4)
        diff += stepSize;
    if (nibble & 2)
        diff += stepSize >> 1;
    if (nibble & 1)
        diff += stepSize >> 2;
    predictor = (nibble & 8) ? predictor - diff : predictor + diff;
    predictor = std::clamp(predictor, -32768, 32767);
    stepIndex = std::clamp(stepIndex + kIndexTable[nibble & 7], 0, kMaxStepIndex);
    return static_cast<std::int16_t>(predictor);
}

std::size_t blockCount(std::size_t bytes, int channels) {
    if (channels <= 0)
        return 0;
    return bytes / (kBlockBytesPerChannel * static_cast<std::size_t>(channels));
}

std::size_t decode(std::span<const std::byte> data, int channels, std::span<std::int16_t> out) {
    const std::size_t blocks = blockCount(data.size(), channels);
    const auto ch = static_cast<std::size_t>(channels);
    if (blocks == 0 || out.size() < blocks * kSamplesPerBlock * ch)
        return 0;
    const std::size_t blockBytes = kBlockBytesPerChannel * ch;
    for (std::size_t b = 0; b < blocks; ++b) {
        const std::byte* block = data.data() + b * blockBytes;
        std::int16_t* frames = out.data() + b * kSamplesPerBlock * ch;
        for (std::size_t c = 0; c < ch; ++c) {
            Decoder d;
            d.predictor = loadLE<std::int16_t>(block + 4 * c);
            d.stepIndex = std::min(static_cast<std::int32_t>(block[4 * c + 2]), kMaxStepIndex);
            frames[c] = static_cast<std::int16_t>(d.predictor);
            // 8 words of 4 bytes per channel, interleaved channel by channel
            // after the headers; nibbles 1..63 follow the header sample.
            std::size_t sample = 1;
            for (std::size_t word = 0; word < 8; ++word) {
                const std::byte* p = block + 4 * ch + (word * ch + c) * 4;
                for (std::size_t i = 0; i < 4; ++i) {
                    const auto byte = static_cast<std::uint8_t>(p[i]);
                    for (const std::uint8_t nibble :
                         {static_cast<std::uint8_t>(byte & 0x0F), static_cast<std::uint8_t>(byte >> 4)}) {
                        if (sample < kSamplesPerBlock)
                            frames[sample * ch + c] = d.step(nibble);
                        ++sample;
                    }
                }
            }
        }
    }
    return blocks * kSamplesPerBlock;
}

std::vector<std::int16_t> decode(std::span<const std::byte> data, int channels) {
    std::vector<std::int16_t> out(blockCount(data.size(), channels) * kSamplesPerBlock *
                                  static_cast<std::size_t>(std::max(channels, 0)));
    decode(data, channels, out);
    return out;
}

std::vector<std::byte> encode(std::span<const std::int16_t> frames, int channels) {
    if (channels <= 0)
        return {};
    const auto ch = static_cast<std::size_t>(channels);
    const std::size_t blocks = frames.size() / ch / kSamplesPerBlock;
    std::vector<std::byte> out(blocks * kBlockBytesPerChannel * ch);
    std::vector<std::int32_t> stepIndex(ch, 0);
    for (std::size_t b = 0; b < blocks; ++b) {
        std::byte* block = out.data() + b * kBlockBytesPerChannel * ch;
        const std::int16_t* in = frames.data() + b * kSamplesPerBlock * ch;
        for (std::size_t c = 0; c < ch; ++c) {
            Decoder d;
            d.predictor = in[c];
            d.stepIndex = stepIndex[c];
            const auto first = static_cast<std::uint16_t>(in[c]);
            block[4 * c] = static_cast<std::byte>(first & 0xFF);
            block[4 * c + 1] = static_cast<std::byte>(first >> 8);
            block[4 * c + 2] = static_cast<std::byte>(d.stepIndex);
            block[4 * c + 3] = std::byte{0};
            std::uint8_t nibbles[kSamplesPerBlock] = {};
            for (std::size_t s = 1; s < kSamplesPerBlock; ++s) {
                std::int32_t diff = in[s * ch + c] - d.predictor;
                std::uint8_t nibble = 0;
                if (diff < 0) {
                    nibble = 8;
                    diff = -diff;
                }
                std::int32_t stepSize = kStepTable[d.stepIndex];
                for (std::uint8_t bit : {std::uint8_t{4}, std::uint8_t{2}, std::uint8_t{1}}) {
                    if (diff >= stepSize) {
                        nibble |= bit;
                        diff -= stepSize;
                    }
                    stepSize >>= 1;
                }
                nibbles[s - 1] = nibble;
                d.step(nibble);
            }
            stepIndex[c] = d.stepIndex;
            for (std::size_t word = 0; word < 8; ++word) {
                std::byte* p = block + 4 * ch + (word * ch + c) * 4;
                for (std::size_t i = 0; i < 4; ++i) {
                    const std::size_t n = (word * 4 + i) * 2;
                    p[i] = static_cast<std::byte>(nibbles[n] | (nibbles[n + 1] << 4));
                }
            }
        }
    }
    return out;
}

} // namespace ma::audio::adpcm
