#include "audio/PcmBuffer.h"
#include "audio/XboxAdpcm.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

using namespace ma;
using namespace ma::audio;

namespace {

std::vector<std::byte> monoBlock(std::int16_t sample, std::uint8_t index) {
    std::vector<std::byte> b(36);
    const auto s = static_cast<std::uint16_t>(sample);
    b[0] = static_cast<std::byte>(s & 0xFF);
    b[1] = static_cast<std::byte>(s >> 8);
    b[2] = static_cast<std::byte>(index);
    return b;
}

} // namespace

// The worked example: header 1000 at step index 0, nibbles 7, 8, then zeros.
TEST(XboxAdpcm, DecodesHeaderSampleThen63Nibbles) {
    auto block = monoBlock(1000, 0);
    block[4] = std::byte{0x87}; // low nibble (7) first, then 8
    const auto out = adpcm::decode(block, 1);
    ASSERT_EQ(out.size(), 64u);
    const std::int16_t expected[] = {1000, 1011, 1009, 1010, 1011, 1012, 1013, 1014, 1015, 1016, 1016};
    for (std::size_t i = 0; i < std::size(expected); ++i)
        EXPECT_EQ(out[i], expected[i]) << "sample " << i;
    for (std::size_t i = std::size(expected); i < 64; ++i)
        EXPECT_EQ(out[i], 1016) << "sample " << i;
}

TEST(XboxAdpcm, The64thNibbleIsPadding) {
    auto block = monoBlock(1000, 0);
    const auto plain = adpcm::decode(block, 1);
    block[35] = std::byte{0xF0}; // high nibble of the last byte
    EXPECT_EQ(adpcm::decode(block, 1), plain);
    block[35] = std::byte{0x07}; // the 63rd nibble is decoded: last sample
    const auto out = adpcm::decode(block, 1);
    EXPECT_EQ(out[62], 1000);
    EXPECT_EQ(out[63], 1011);
}

TEST(XboxAdpcm, StereoInterleavesFourByteWords) {
    std::vector<std::byte> block(72);
    // Headers: channel 0 = 1000 at index 0, channel 1 = -500 at index 10.
    block[0] = std::byte{0xE8};
    block[1] = std::byte{0x03};
    block[4] = std::byte{0x0C};
    block[5] = std::byte{0xFE};
    block[6] = std::byte{10};
    block[12] = std::byte{0x07}; // word 0 of channel 1: its first nibble
    block[16] = std::byte{0x07}; // word 1 of channel 0: its 9th nibble
    const auto out = adpcm::decode(block, 2);
    ASSERT_EQ(out.size(), 128u);
    EXPECT_EQ(out[0], 1000);
    EXPECT_EQ(out[1], -500);
    EXPECT_EQ(out[2 * 1 + 0], 1000);
    EXPECT_EQ(out[2 * 1 + 1], -466); // step 19: 2 + 19 + 9 + 4
    EXPECT_EQ(out[2 * 8 + 0], 1000);
    EXPECT_EQ(out[2 * 9 + 0], 1011);
}

TEST(XboxAdpcm, PredictorSaturatesAndIndexClamps) {
    auto block = monoBlock(32767, 200); // an index above 88 is taken as 88
    block[4] = std::byte{0xF7};         // +max, then -max
    block[5] = std::byte{0x0F};         // -max again
    const auto out = adpcm::decode(block, 1);
    EXPECT_EQ(out[1], 32767);
    EXPECT_EQ(out[2], 32767 - (4095 + 32767 + 16383 + 8191));
    EXPECT_EQ(out[3], -32768);
}

TEST(XboxAdpcm, IgnoresATrailingPartialBlock) {
    auto data = monoBlock(5, 0);
    data.resize(36 + 20);
    EXPECT_EQ(adpcm::blockCount(data.size(), 1), 1u);
    EXPECT_EQ(adpcm::decode(data, 1).size(), 64u);
    EXPECT_TRUE(adpcm::decode(std::span<const std::byte>(data.data(), 35), 1).empty());
    EXPECT_TRUE(adpcm::decode(data, 0).empty());
}

TEST(XboxAdpcm, RoundTripsThroughTheEncoder) {
    constexpr int kFrames = 64 * 40;
    std::vector<std::int16_t> pcm(kFrames * 2);
    for (int i = 0; i < kFrames; ++i) {
        pcm[2 * i] = static_cast<std::int16_t>(10000.0 * std::sin(i * 0.12));
        pcm[2 * i + 1] = static_cast<std::int16_t>(6000.0 * std::sin(i * 0.031 + 1.0));
    }
    const auto encoded = adpcm::encode(pcm, 2);
    ASSERT_EQ(encoded.size(), 40u * 72u);
    const auto decoded = adpcm::decode(encoded, 2);
    ASSERT_EQ(decoded.size(), pcm.size());
    double signal = 0, noise = 0;
    for (std::size_t i = 0; i < pcm.size(); ++i) {
        signal += static_cast<double>(pcm[i]) * pcm[i];
        const double e = static_cast<double>(decoded[i]) - pcm[i];
        noise += e * e;
    }
    EXPECT_GT(10.0 * std::log10(signal / noise), 25.0);
    // Each block's header holds its first sample exactly.
    for (int b = 0; b < 40; ++b) {
        EXPECT_EQ(decoded[b * 128], pcm[b * 128]);
        EXPECT_EQ(decoded[b * 128 + 1], pcm[b * 128 + 1]);
    }
}

TEST(PcmBuffer, DecodesPcmAndAdpcm) {
    const std::vector<std::byte> pcm16 = {std::byte{0x01}, std::byte{0x00}, std::byte{0xFF},
                                          std::byte{0xFF}, std::byte{0x00}, std::byte{0x80}};
    auto b = PcmBuffer::decode(WaveFormat::pcm(1, 22050, 16), pcm16);
    ASSERT_TRUE(b);
    EXPECT_EQ(b->samples, (std::vector<std::int16_t>{1, -1, -32768}));
    EXPECT_EQ(b->sampleRate, 22050);

    const std::vector<std::byte> pcm8 = {std::byte{0x80}, std::byte{0xFF}, std::byte{0x00}};
    b = PcmBuffer::decode(WaveFormat::pcm(1, 8000, 8), pcm8);
    ASSERT_TRUE(b);
    EXPECT_EQ(b->samples, (std::vector<std::int16_t>{0, 127 * 256, -128 * 256}));

    b = PcmBuffer::decode(WaveFormat::xboxAdpcm(1, 22050), monoBlock(42, 0));
    ASSERT_TRUE(b);
    EXPECT_EQ(b->frames(), 64u);
    EXPECT_EQ(b->samples[0], 42);

    std::string error;
    WaveFormat bad = WaveFormat::xboxAdpcm(1, 22050);
    bad.blockAlign = 34;
    EXPECT_FALSE(PcmBuffer::decode(bad, monoBlock(0, 0), &error));
    EXPECT_FALSE(error.empty());
    bad = WaveFormat::pcm(2, 44100, 16);
    bad.formatTag = 0x0002; // MS ADPCM
    EXPECT_FALSE(PcmBuffer::decode(bad, pcm16));
}

// DSOUND 0x294b08 / 0x294abe: the XAudioCreate*Format helpers as the library
// computes them.
TEST(WaveFormat, HelpersMatchTheLibrary) {
    // SFX.d1Bank's 22 kHz mono ADPCM: the bank stores 12403 bytes per second
    // (rate * 36 / 64); the library helper gives (rate >> 6) * 36.
    const auto adpcm = WaveFormat::xboxAdpcm(1, 22050);
    EXPECT_EQ(adpcm.blockAlign, 36);
    EXPECT_EQ(adpcm.avgBytesPerSec, 344u * 36u);
    EXPECT_EQ(adpcm.bitsPerSample, 4);
    EXPECT_EQ(adpcm.cbSize, 2);
    const auto stereo = WaveFormat::xboxAdpcm(2, 48000);
    EXPECT_EQ(stereo.blockAlign, 72);
    EXPECT_EQ(stereo.avgBytesPerSec, 750u * 36u); // not doubled for two channels
    // The music's 5.1 PCM as stored in the banks.
    const auto music = WaveFormat::pcm(6, 48000, 16);
    EXPECT_EQ(music.blockAlign, 12);
    EXPECT_EQ(music.avgBytesPerSec, 576000u);
    EXPECT_EQ(adpcm.framesIn(36 * 10 + 5), 640u);
    EXPECT_EQ(music.framesIn(25), 2u);
}
