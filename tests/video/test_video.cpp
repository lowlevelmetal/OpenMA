// Unit tests of the video module that need no game data: the bit reader,
// the container parser on synthetic and malformed files, the float DCT
// against its definition, the audio decoder on synthetic packets, the
// colour conversion, the 5.1 mix and the movie player on a synthetic movie.

#include "SyntheticBink.h"
#include "core/File.h"
#include "core/Libm.h"
#include "video/BinkAudio.h"
#include "video/BinkFile.h"
#include "video/BinkVideo.h"
#include "video/BitReader.h"
#include "video/FloatDct.h"
#include "video/Movie.h"
#include "video/MovieAudio.h"
#include "video/YuvFrame.h"

#include <gtest/gtest.h>

#include <bit>
#include <cmath>
#include <limits>
#include <numbers>
#include <random>

using namespace ma;
using namespace ma::video;
using ma::test::buildBink;
using ma::test::fillVideoPacket;
using ma::test::silentAudioPacket;
using ma::test::SyntheticFrame;
using ma::test::SyntheticTrack;

namespace {

std::span<const std::uint8_t> asBytes(const std::vector<std::uint8_t>& v) {
    return v;
}

// A small movie: 16x16 at 10 fps, keyframes at 0 and 3, one mono audio
// track (id 7) with three silent blocks (5760 samples) per frame. Frame i
// fills Y with 10 (i + 1), Cb with 100 + i and Cr with 200 - i.
std::vector<std::byte> smallMovie(int frames = 6) {
    const SyntheticTrack tracks[] = {{7, 48000, 0x5000, 11520}};
    std::vector<SyntheticFrame> list(static_cast<std::size_t>(frames));
    for (int i = 0; i < frames; ++i) {
        auto& f = list[static_cast<std::size_t>(i)];
        f.keyframe = i == 0 || i == 3;
        f.audio.push_back(silentAudioPacket(1, 3, 5760));
        f.video = fillVideoPacket(static_cast<std::uint8_t>(10 * (i + 1)), static_cast<std::uint8_t>(100 + i),
                                  static_cast<std::uint8_t>(200 - i));
    }
    return buildBink(16, 16, 10, 1, tracks, list);
}

std::shared_ptr<const RandomAccessFile> memoryFile(std::vector<std::byte> data) {
    return std::make_shared<MemoryFile>(std::move(data));
}

} // namespace

// --- BitReader ---------------------------------------------------------------

TEST(BitReader, ReadsLowBitsFirst) {
    const std::vector<std::uint8_t> data = {0xB5, 0x3C, 0xFF, 0x01};
    detail::BitReader gb(asBytes(data));
    EXPECT_EQ(gb.get1(), 1u); // 0xB5 = 1011 0101
    EXPECT_EQ(gb.get(3), 0b010u);
    EXPECT_EQ(gb.get(4), 0xBu);
    EXPECT_EQ(gb.get(12), 0xF3Cu);
    EXPECT_EQ(gb.count(), 20);
    EXPECT_EQ(gb.left(), 12);
    EXPECT_EQ(gb.peek(12), 0x01Fu);
}

TEST(BitReader, ReadsZerosPastTheEndAndStopsEightBitsAfter) {
    const std::vector<std::uint8_t> data = {0xFF};
    detail::BitReader gb(asBytes(data));
    EXPECT_EQ(gb.get(8), 0xFFu);
    EXPECT_EQ(gb.get(32), 0u);
    EXPECT_EQ(gb.left(), -8); // FFmpeg's checked reader stops at size + 8 bits
    gb.skip(100);
    EXPECT_EQ(gb.count(), 16);
}

TEST(BitReader, ReadsThirtyTwoBits) {
    const std::vector<std::uint8_t> data = {0x78, 0x56, 0x34, 0x12, 0xAA};
    detail::BitReader gb(asBytes(data));
    gb.skip(4);
    EXPECT_EQ(gb.get(32), 0xA1234567u);
}

// --- BinkFile ------------------------------------------------------------------

TEST(BinkFile, ParsesASyntheticMovie) {
    const auto bytes = smallMovie();
    std::string err;
    const auto f = BinkFile::parse(bytes, &err);
    ASSERT_TRUE(f) << err;
    EXPECT_EQ(f->revision(), 'k');
    EXPECT_EQ(f->width(), 16);
    EXPECT_EQ(f->height(), 16);
    EXPECT_EQ(f->frameCount(), 6u);
    EXPECT_EQ(f->fpsNumerator(), 10u);
    EXPECT_EQ(f->fpsDenominator(), 1u);
    EXPECT_EQ(f->fileSize(), bytes.size());
    ASSERT_EQ(f->audioTracks().size(), 1u);
    EXPECT_EQ(f->audioTracks()[0].id, 7u);
    EXPECT_EQ(f->audioTracks()[0].sampleRate, 48000);
    EXPECT_EQ(f->audioTracks()[0].channels(), 1);
    EXPECT_TRUE(f->audioTracks()[0].usesDct());
    EXPECT_TRUE(f->frames()[0].keyframe);
    EXPECT_FALSE(f->frames()[1].keyframe);
    EXPECT_TRUE(f->frames()[3].keyframe);
    EXPECT_EQ(f->keyframeAtOrBefore(2), 0u);
    EXPECT_EQ(f->keyframeAtOrBefore(5), 3u);
    EXPECT_EQ(f->frames().back().offset + f->frames().back().size, bytes.size());

    MemoryFile file(bytes);
    const auto read = BinkFile::read(file, &err);
    ASSERT_TRUE(read) << err;
    std::vector<std::byte> frame;
    ASSERT_TRUE(read->readFrame(file, 4, frame, &err)) << err;
    BinkFramePackets packets;
    ASSERT_TRUE(read->splitFrame(frame, packets, &err)) << err;
    ASSERT_EQ(packets.audio.size(), 1u);
    EXPECT_EQ(binkAudioPacketSamples(packets.audio[0], 1), 5760u);
    EXPECT_EQ(packets.video.size(), 16u);
}

TEST(BinkFile, RejectsMalformedHeaders) {
    const auto good = smallMovie();
    std::string err;
    EXPECT_FALSE(BinkFile::parse(std::span(good).first(20), &err));
    EXPECT_FALSE(err.empty());

    auto bad = good;
    bad[0] = std::byte{'X'};
    EXPECT_FALSE(BinkFile::parse(bad, &err));
    EXPECT_EQ(err, "not a Bink file");

    bad = good;
    bad[0] = std::byte{'K'};
    bad[1] = std::byte{'B'};
    bad[2] = std::byte{'2'};
    EXPECT_FALSE(BinkFile::parse(bad, &err));
    EXPECT_EQ(err, "Bink 2 is not supported");

    bad = good;
    ma::test::putU32At(bad, 8, 1000001); // frames
    EXPECT_FALSE(BinkFile::parse(bad, &err));

    bad = good;
    ma::test::putU32At(bad, 40, 257); // audio tracks
    EXPECT_FALSE(BinkFile::parse(bad, &err));

    bad = good;
    ma::test::putU32At(bad, 32, 0); // fps denominator
    EXPECT_FALSE(BinkFile::parse(bad, &err));

    bad = good;
    ma::test::putU32At(bad, 20, 0); // width
    EXPECT_FALSE(BinkFile::parse(bad, &err));

    bad = good;
    ma::test::putU32At(bad, 12, static_cast<std::uint32_t>(good.size() + 1)); // largest frame > file size
    EXPECT_FALSE(BinkFile::parse(bad, &err));

    // A frame index that goes backwards.
    bad = good;
    const std::size_t index = 48 + 12;
    ma::test::putU32At(bad, index + 8, 64);
    EXPECT_FALSE(BinkFile::parse(bad, &err));
    EXPECT_EQ(err, "invalid frame index table");

    // The index cut short.
    EXPECT_FALSE(BinkFile::parse(std::span(good).first(index + 8), &err));
}

TEST(BinkFile, RejectsAudioPacketsLargerThanTheFrame) {
    const auto bytes = smallMovie();
    const auto f = BinkFile::parse(bytes);
    ASSERT_TRUE(f);
    std::vector<std::byte> frame(bytes.begin() + f->frames()[0].offset,
                                 bytes.begin() + f->frames()[0].offset + f->frames()[0].size);
    ma::test::putU32At(frame, 0, static_cast<std::uint32_t>(frame.size()));
    BinkFramePackets packets;
    std::string err;
    EXPECT_FALSE(f->splitFrame(frame, packets, &err));
    EXPECT_FALSE(f->splitFrame(std::span(frame).first(2), packets, &err));
}

// A header whose file size is far beyond the file's makes the last frame
// that long: reading it fails before allocating its size.
TEST(BinkFile, RefusesFramesPastTheEndOfTheFile) {
    auto bytes = smallMovie();
    ma::test::putU32At(bytes, 4, 0xFFFFFF00u);
    std::string err;
    const auto f = BinkFile::parse(bytes, &err);
    ASSERT_TRUE(f) << err;
    EXPECT_GT(f->frames().back().size, 0xF0000000u);
    MemoryFile file(bytes);
    std::vector<std::byte> frame;
    EXPECT_TRUE(f->readFrame(file, 4, frame, &err)) << err;
    EXPECT_FALSE(f->readFrame(file, 5, frame, &err));
    EXPECT_TRUE(frame.empty());
    EXPECT_NE(err.find("past the end"), std::string::npos) << err;
}

TEST(BinkFile, SurvivesRandomData) {
    std::mt19937 rng(1234);
    const auto good = smallMovie();
    for (int i = 0; i < 2000; ++i) {
        auto bytes = good;
        const int flips = 1 + static_cast<int>(rng() % 8);
        for (int k = 0; k < flips; ++k)
            bytes[rng() % bytes.size()] = static_cast<std::byte>(rng());
        bytes.resize(rng() % (bytes.size() + 1));
        const auto f = BinkFile::parse(bytes);
        if (!f)
            continue;
        MemoryFile file(bytes);
        std::vector<std::byte> frame;
        BinkFramePackets packets;
        for (std::uint32_t k = 0; k < f->frameCount(); ++k)
            if (f->readFrame(file, k, frame))
                (void)f->splitFrame(frame, packets);
    }
}

// --- Video decoder ---------------------------------------------------------------

TEST(BinkVideo, FillsPlanesAndSwapsChroma) {
    BinkVideoDecoder dec;
    std::string err;
    ASSERT_TRUE(dec.init(0x6B4B4942, 0, 16, 16, &err)) << err;
    EXPECT_EQ(dec.range(), ColorRange::Full);
    YuvFrame pic;
    dec.picture(pic);
    EXPECT_FALSE(dec.hasPicture());
    EXPECT_EQ(pic.y[0], 0); // black, full range

    ASSERT_TRUE(dec.decode(fillVideoPacket(50, 60, 70), &err)) << err;
    dec.picture(pic);
    ASSERT_EQ(pic.y.size(), 256u);
    ASSERT_EQ(pic.u.size(), 64u);
    EXPECT_EQ(pic.y[0], 50);
    EXPECT_EQ(pic.y[255], 50);
    EXPECT_EQ(pic.u[0], 60);
    EXPECT_EQ(pic.v[63], 70);
}

TEST(BinkVideo, RejectsUnsupportedRevisions) {
    BinkVideoDecoder dec;
    std::string err;
    EXPECT_FALSE(dec.init(0x624B4942, 0, 16, 16, &err)); // 'BIKb'
    EXPECT_FALSE(dec.init(0x6932424B, 0, 16, 16, &err)); // 'KB2i'
    EXPECT_FALSE(dec.init(0x694B4942, 0, 0, 16, &err));
    EXPECT_FALSE(dec.decode({}, &err)); // not initialised
}

TEST(BinkVideo, SurvivesRandomPackets) {
    std::mt19937 rng(99);
    for (std::uint32_t fourcc : {0x694B4942u, 0x6B4B4942u, 0x664B4942u}) {
        BinkVideoDecoder dec;
        ASSERT_TRUE(dec.init(fourcc, 0, 72, 40));
        std::vector<std::byte> packet;
        for (int i = 0; i < 3000; ++i) {
            packet.resize(rng() % 600);
            for (auto& b : packet)
                b = static_cast<std::byte>(rng() & (i % 2 ? 0xFF : 0x0F));
            (void)dec.decode(packet);
        }
        YuvFrame pic;
        dec.picture(pic);
        EXPECT_EQ(pic.y.size(), 72u * 40u);
    }
}

// --- Float DCT -------------------------------------------------------------------

// The transform against its definition: av_tx's inverse DCT of N points
// with scale s is x[n] = 2 s (X[0] / 2 + sum_k>0 X[k] cos(pi (2n + 1) k / 2N)).
// Computed in double; the float transform is within float rounding of it.
TEST(FloatDct, MatchesTheDefinition) {
    for (int half : {16, 64, 1024}) {
        detail::FloatDct3 dct;
        const float scale = 1.0f / static_cast<float>(2 * half);
        ASSERT_TRUE(dct.init(half, scale));
        const int n = dct.length();
        std::mt19937 rng(static_cast<unsigned>(half));
        std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
        std::vector<float> in(static_cast<std::size_t>(n + 1)), work(static_cast<std::size_t>(n + 1)),
            out(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i)
            in[static_cast<std::size_t>(i)] = dist(rng);
        work = in;
        dct.transform(out.data(), work.data());
        double maxErr = 0, sumAbs = 0;
        for (float v : in)
            sumAbs += std::abs(v);
        for (int x = 0; x < n; ++x) {
            double sum = in[0] * 0.5;
            for (int k = 1; k < n; ++k)
                sum += in[static_cast<std::size_t>(k)] *
                       std::cos(std::numbers::pi * (2 * x + 1) * k / (2.0 * n));
            const double ref = sum * 2.0 * scale;
            maxErr = std::max(maxErr, std::abs(ref - out[static_cast<std::size_t>(x)]));
        }
        // Float rounding, growing with the number of terms.
        EXPECT_LT(maxErr, 1e-5 * 2.0 * scale * sumAbs) << "length " << n;
    }
    detail::FloatDct3 bad;
    EXPECT_FALSE(bad.init(100, 1.0f));
    EXPECT_FALSE(bad.init(8, 1.0f));
}

#ifdef __GLIBC__
// FFmpeg computes its tables with the C runtime's cos, sin and expf; OpenMA
// with its own libm (the same on every platform). Bit-identical output
// needs the two to agree on every entry the Bink audio decoder uses, which
// they do against glibc (the C runtime of the FFmpeg the retail comparison
// runs).
TEST(FloatDct, TablesEqualTheCRuntimes) {
    for (int n = 8; n <= 2048; n *= 2) {
        const auto tab = detail::splitRadixCosTable(n);
        ASSERT_EQ(tab.size(), static_cast<std::size_t>(n / 4 + 1));
        const double freq = 2 * std::numbers::pi / n;
        for (int i = 0; i < n / 4; ++i)
            EXPECT_EQ(std::bit_cast<std::uint32_t>(tab[static_cast<std::size_t>(i)]),
                      std::bit_cast<std::uint32_t>(static_cast<float>(std::cos(i * freq))))
                << "n " << n << " i " << i;
        EXPECT_EQ(tab[static_cast<std::size_t>(n / 4)], 0.0f);
    }
    for (int half : {256, 512, 1024}) { // Bink audio below 22.05 kHz, below 44.1 kHz, above
        detail::FloatDct3 dct;
        ASSERT_TRUE(dct.init(half, 1.0f / static_cast<float>(2 * half)));
        const int len = dct.length();
        const auto exp = dct.dctTable();
        const double freq = std::numbers::pi / (len * 2);
        for (int i = 0; i < len; ++i)
            EXPECT_EQ(exp[static_cast<std::size_t>(i)], static_cast<float>(std::cos(i * freq) * 1));
        for (int i = 0; i < len / 2; ++i)
            EXPECT_EQ(exp[static_cast<std::size_t>(len + i)],
                      static_cast<float>(0.5 / std::sin((2 * i + 1) * freq)));
        const auto rdft = dct.rdftTable();
        const int len4 = len / 4;
        const double f = 2 * std::numbers::pi / len;
        for (int i = 0; i < len4; ++i) {
            EXPECT_EQ(rdft[static_cast<std::size_t>(8 + i)], static_cast<float>(std::cos(i * f)));
            EXPECT_EQ(rdft[static_cast<std::size_t>(8 + len4 + i)],
                      static_cast<float>(std::cos(((len - i * 4) / 4.0) * f) * 1));
        }
    }
    for (int i = 0; i < 96; ++i) {
        const float x = static_cast<float>(i) * 0.15289164787221953823f;
        EXPECT_EQ(libm::exp(x), std::exp(x)) << i; // binkaudio.c's quant_table (expf)
    }
}
#endif

// --- Audio decoder ---------------------------------------------------------------

TEST(BinkAudio, DecodesSilentBlocks) {
    for (int channels : {1, 2}) {
        BinkAudioDecoder dec;
        std::string err;
        ASSERT_TRUE(dec.init(48000, static_cast<std::uint16_t>(channels == 2 ? 0x7000 : 0x5000), 'i', &err))
            << err;
        EXPECT_EQ(dec.channels(), channels);
        EXPECT_EQ(dec.blockSamples(), 1920);
        std::vector<float> out;
        ASSERT_TRUE(dec.decodePacket(silentAudioPacket(channels, 3, 5760), out, &err)) << err;
        ASSERT_EQ(out.size(), 3u * 1920u * static_cast<std::size_t>(channels));
        for (float s : out)
            ASSERT_EQ(s, 0.0f);
    }
}

TEST(BinkAudio, BlockLengthFollowsTheRate) {
    BinkAudioDecoder dec;
    ASSERT_TRUE(dec.init(22050, 0x5000, 'i'));
    EXPECT_EQ(dec.blockSamples(), 1024 - 64);
    ASSERT_TRUE(dec.init(11025, 0x5000, 'i'));
    EXPECT_EQ(dec.blockSamples(), 512 - 32);
}

TEST(BinkAudio, KeepsTheBlocksBeforeDamage) {
    BinkAudioDecoder dec;
    ASSERT_TRUE(dec.init(48000, 0x5000, 'i'));
    auto packet = silentAudioPacket(1, 2, 3840);
    packet.resize(4 + 196 + 5); // the size, one block, 40 bits of the second
    std::vector<float> out;
    std::string err;
    EXPECT_FALSE(dec.decodePacket(packet, out, &err));
    EXPECT_EQ(out.size(), 1920u);
    EXPECT_FALSE(dec.decodePacket(std::span(packet).first(3), out, &err));
}

TEST(BinkAudio, RejectsTheRdftCodec) {
    BinkAudioDecoder dec;
    std::string err;
    EXPECT_FALSE(dec.init(48000, 0x6000, 'i', &err));
    EXPECT_FALSE(err.empty());
}

TEST(BinkAudio, SurvivesRandomPackets) {
    std::mt19937 rng(7);
    BinkAudioDecoder dec;
    ASSERT_TRUE(dec.init(48000, 0x7000, 'i'));
    std::vector<std::byte> packet;
    std::vector<float> out;
    for (int i = 0; i < 2000; ++i) {
        packet.resize(rng() % 3000);
        for (auto& b : packet)
            b = static_cast<std::byte>(rng());
        out.clear();
        (void)dec.decodePacket(packet, out);
        for (float s : out)
            ASSERT_TRUE(std::isfinite(s));
    }
}

TEST(BinkAudio, ConvertsToS16AsFFmpegDoes) {
    EXPECT_EQ(floatToS16(0.0f), 0);
    EXPECT_EQ(floatToS16(1.0f), 32767);
    EXPECT_EQ(floatToS16(-1.0f), -32768);
    EXPECT_EQ(floatToS16(2.5f), 32767);
    EXPECT_EQ(floatToS16(-7.0f), -32768);
    EXPECT_EQ(floatToS16(0.5f / 32768.0f), 0); // ties to even
    EXPECT_EQ(floatToS16(1.5f / 32768.0f), 2);
    EXPECT_EQ(floatToS16(-2.5f / 32768.0f), -2);
    EXPECT_EQ(floatToS16(std::numeric_limits<float>::quiet_NaN()), -32768);
    const float in[3] = {0.25f, -0.25f, 0.0f};
    std::int16_t out[3];
    floatToS16(in, out);
    EXPECT_EQ(out[0], 8192);
    EXPECT_EQ(out[1], -8192);
}

// --- Colour conversion --------------------------------------------------------------

TEST(YuvFrame, ConvertsToRgba) {
    YuvFrame f;
    f.setBlack(4, 2, ColorRange::Limited, false);
    std::vector<std::uint8_t> rgba;
    yuvToRgba(f, rgba);
    ASSERT_EQ(rgba.size(), 4u * 2u * 4u);
    EXPECT_EQ(rgba[0], 0);
    EXPECT_EQ(rgba[3], 255);
    std::fill(f.y.begin(), f.y.end(), 235);
    yuvToRgba(f, rgba);
    EXPECT_EQ(rgba[0], 255);
    EXPECT_EQ(rgba[1], 255);
    EXPECT_EQ(rgba[2], 255);
    f.range = ColorRange::Full;
    std::fill(f.y.begin(), f.y.end(), 128);
    yuvToRgba(f, rgba);
    EXPECT_EQ(rgba[0], 128);
    // Pure red in full range: Y 76, Cb 85, Cr 255.
    std::fill(f.y.begin(), f.y.end(), 76);
    std::fill(f.u.begin(), f.u.end(), 85);
    std::fill(f.v.begin(), f.v.end(), 255);
    yuvToRgba(f, rgba);
    EXPECT_GE(rgba[0], 253);
    EXPECT_LE(rgba[1], 2);
    EXPECT_LE(rgba[2], 2);
    // An odd size has a chroma sample for the last column and row.
    YuvFrame odd;
    odd.setBlack(5, 3, ColorRange::Limited, true);
    EXPECT_EQ(odd.chromaWidth, 3);
    EXPECT_EQ(odd.chromaHeight, 2);
    yuvToRgba(odd, rgba);
    EXPECT_EQ(rgba.size(), 5u * 3u * 4u);
    // Chroma planes too small for the picture are not read past their end.
    YuvFrame bad = odd;
    bad.chromaWidth = 1;
    bad.chromaHeight = 1;
    bad.u.resize(1);
    bad.v.resize(1);
    yuvToRgba(bad, rgba);
    EXPECT_EQ(rgba.size(), 5u * 3u * 4u);
}

// --- 5.1 mix ---------------------------------------------------------------------------

TEST(MovieAudio, InterleavesTheGames51Tracks) {
    const float front[4] = {0.1f, 0.2f, 0.3f, 0.4f}; // two stereo frames
    const float centre[2] = {0.5f, 0.6f};
    const float lfe[1] = {0.7f}; // one frame short
    const float back[4] = {0.8f, 0.9f, 1.0f, 1.1f};
    float out[12];
    interleave51(front, centre, lfe, back, 2, out);
    const float expect[12] = {0.1f, 0.2f, 0.5f, 0.7f, 0.8f, 0.9f, 0.3f, 0.4f, 0.6f, 0.0f, 1.0f, 1.1f};
    for (int i = 0; i < 12; ++i)
        EXPECT_EQ(out[i], expect[i]) << i;

    EXPECT_EQ(movie51MixBins(0).size(), 2u);
    EXPECT_EQ(movie51MixBins(1)[0], Speaker::Center);
    EXPECT_EQ(movie51MixBins(2)[0], Speaker::LowFrequency);
    EXPECT_EQ(movie51MixBins(3)[1], Speaker::BackRight);
    EXPECT_TRUE(movie51MixBins(4).empty());
}

TEST(MovieAudio, MixesMonoToEveryBinWithGain) {
    const float mono[2] = {0.5f, -0.5f};
    const Speaker bins[2] = {Speaker::FrontLeft, Speaker::FrontRight};
    const TrackMix tracks[1] = {{mono, 1, bins, 0.5f}};
    float out[12];
    mixTo51(tracks, 2, out);
    EXPECT_EQ(out[0], 0.25f);
    EXPECT_EQ(out[1], 0.25f);
    EXPECT_EQ(out[2], 0.0f);
    EXPECT_EQ(out[6], -0.25f);
    EXPECT_EQ(out[7], -0.25f);
}

// MA 0x002ccae0 (Bink's DirectSound voice update): volumes clamp at 32767
// and fall to 128 steps of 1/127 in amplitude.
TEST(MovieAudio, AppliesBinksVolumeSteps) {
    EXPECT_EQ(binkVolumeGain(kBinkVolumeUnity), 1.0f);
    EXPECT_EQ(binkVolumeGain(32767), 1.0f); // the game's 0xffff, halved
    EXPECT_EQ(binkVolumeGain(65536), 1.0f); // no louder than recorded
    EXPECT_EQ(binkVolumeGain(0), 0.0f);
    EXPECT_EQ(binkVolumeGain(-5), 0.0f);
    EXPECT_EQ(binkVolumeGain(258), 0.0f); // 258 * 127 / 32767 = 0
    EXPECT_EQ(binkVolumeGain(259), 1.0f / 127.0f);
    // 0xc000 halved: the centre and back tracks without digital output
    // (MA 0x00206eb0), 95/127 rather than 3/4.
    EXPECT_EQ(binkVolumeGain(0xc000 >> 1), 95.0f / 127.0f);
    EXPECT_EQ(binkVolumeGain(16384), 63.0f / 127.0f);
}

// --- Movie -------------------------------------------------------------------------------

TEST(Movie, PlaysBySeconds) {
    std::string err;
    auto movie = Movie::open(memoryFile(smallMovie()), {}, &err);
    ASSERT_TRUE(movie) << err;
    EXPECT_EQ(movie->frameCount(), 6);
    EXPECT_DOUBLE_EQ(movie->duration(), 0.6);
    EXPECT_EQ(movie->currentFrame(), -1);
    EXPECT_EQ(movie->picture().y[0], 0);
    EXPECT_TRUE(movie->frameDue());

    EXPECT_TRUE(movie->advance(0.0, &err)) << err;
    EXPECT_EQ(movie->currentFrame(), 0);
    EXPECT_EQ(movie->picture().y[0], 10);
    EXPECT_FALSE(movie->frameDue());
    EXPECT_FALSE(movie->advance(0.05));

    EXPECT_TRUE(movie->advance(0.2)); // 0.25 s: frames 1 and 2
    EXPECT_EQ(movie->currentFrame(), 2);
    EXPECT_EQ(movie->picture().y[0], 30);
    EXPECT_EQ(movie->picture().u[0], 102);
    EXPECT_EQ(movie->picture().v[0], 198);

    movie->setPaused(true);
    EXPECT_FALSE(movie->advance(1.0));
    EXPECT_EQ(movie->currentFrame(), 2);
    movie->setPaused(false);
    EXPECT_TRUE(movie->advance(1.0));
    EXPECT_EQ(movie->currentFrame(), 5);
    EXPECT_TRUE(movie->ended());
    EXPECT_FALSE(movie->decodeNext());
    EXPECT_EQ(movie->framesShown(), 6);
}

TEST(Movie, LoopsAndSeeks) {
    std::string err;
    MovieOptions opt;
    opt.loop = true;
    opt.preload = true;
    opt.frameRateNum = 20; // override: 20 fps
    opt.frameRateDen = 1;
    auto movie = Movie::open(memoryFile(smallMovie()), opt, &err);
    ASSERT_TRUE(movie) << err;
    EXPECT_DOUBLE_EQ(movie->fps(), 20.0);
    EXPECT_TRUE(movie->syncTo(0.40)); // frames 0..8: 6 then 0, 1, 2
    EXPECT_EQ(movie->framesShown(), 9);
    EXPECT_EQ(movie->currentFrame(), 2);
    EXPECT_FALSE(movie->ended());

    ASSERT_TRUE(movie->gotoFrame(4, &err)) << err;
    EXPECT_EQ(movie->currentFrame(), 4);
    EXPECT_EQ(movie->picture().y[0], 50);
    EXPECT_DOUBLE_EQ(movie->clock(), 0.2);
    EXPECT_TRUE(movie->advance(0.05));
    EXPECT_EQ(movie->currentFrame(), 5);
    ASSERT_TRUE(movie->gotoFrame(1, &err)) << err; // from the keyframe 0
    EXPECT_EQ(movie->picture().v[0], 199);
    EXPECT_FALSE(movie->gotoFrame(6, &err));
    EXPECT_FALSE(movie->gotoFrame(-1, &err));
}

// A looping movie whose clock jumps far ahead (or whose frame rate is
// absurd) skips whole passes rather than decoding every frame in between.
TEST(Movie, SkipsWholePassesOfALoopFarBehind) {
    std::string err;
    MovieOptions opt;
    opt.loop = true;
    opt.audioTrackIds = std::vector<std::uint32_t>{};
    auto movie = Movie::open(memoryFile(smallMovie()), opt, &err);
    ASSERT_TRUE(movie) << err;
    EXPECT_TRUE(movie->advance(1000.0, &err)) << err; // frames 0..10000 due
    EXPECT_EQ(movie->framesShown(), 10001);
    EXPECT_EQ(movie->currentFrame(), 10000 % 6);
    EXPECT_EQ(movie->picture().y[0], 10 * (10000 % 6 + 1));
    EXPECT_FALSE(movie->frameDue());

    opt.frameRateNum = 4000000000u; // a damaged rate: 4e9 frames a second
    opt.frameRateDen = 1;
    movie = Movie::open(memoryFile(smallMovie()), opt, &err);
    ASSERT_TRUE(movie) << err;
    EXPECT_TRUE(movie->advance(1.0 / 60.0, &err)) << err;
    EXPECT_FALSE(movie->frameDue());
    EXPECT_GT(movie->framesShown(), 60000000);
}

TEST(Movie, PullsTheSound) {
    std::string err;
    auto movie = Movie::open(memoryFile(smallMovie()), {}, &err);
    ASSERT_TRUE(movie) << err;
    auto audio = movie->audio();
    ASSERT_TRUE(audio);
    EXPECT_EQ(audio->sampleRate(), 48000);
    EXPECT_EQ(audio->trackCount(), 1);
    EXPECT_EQ(audio->trackId(0), 7u);
    EXPECT_EQ(audio->totalChannels(), 1);

    std::vector<float> buf(6 * 4096, 1.0f);
    std::size_t total = 0;
    for (int i = 0; i < 100 && !audio->finished(); ++i)
        total += audio->read(buf, 4096);
    EXPECT_EQ(total, 6u * 5760u);
    EXPECT_EQ(audio->position(), total);
    EXPECT_TRUE(audio->finished());
    EXPECT_EQ(audio->read(buf, 16), 0u);

    // 0.3 s in is sample 14400: from frame 2 (11520 announced before it),
    // dropping 2880.
    movie->gotoFrame(3);
    EXPECT_EQ(audio->position(), 14400u);
    EXPECT_FALSE(audio->finished());
    total = 0;
    for (int i = 0; i < 100 && !audio->finished(); ++i)
        total += audio->readTracks(buf, 1000);
    EXPECT_EQ(total, 6u * 5760u - 14400u);

    movie->gotoFrame(0);
    EXPECT_EQ(audio->position(), 0u);
    movie->setPaused(true);
    EXPECT_EQ(audio->read(buf, 100), 0u);
    movie->setPaused(false);
    EXPECT_EQ(audio->read(buf, 100), 100u);
}

// A looping movie whose sound packets decode to nothing (here: only their
// size field) ends its sound after one pass instead of demuxing forever;
// so does one where a single track is damaged.
TEST(Movie, EndsTheSoundOfALoopWhoseTrackGivesNothing) {
    for (const bool oneTrackOnly : {false, true}) {
        const SyntheticTrack tracks[] = {{0, 48000, 0x5000, 3840}, {1, 48000, 0x5000, 3840}};
        std::vector<SyntheticFrame> list(4);
        for (int i = 0; i < 4; ++i) {
            auto& f = list[static_cast<std::size_t>(i)];
            f.keyframe = i == 0;
            std::vector<std::byte> damaged;
            ma::test::putU32(damaged, 1920u * 2u);
            f.audio.push_back(oneTrackOnly ? silentAudioPacket(1, 1, 1920) : damaged);
            f.audio.push_back(damaged);
            f.video = fillVideoPacket(16, 128, 128);
        }
        MovieOptions opt;
        opt.loop = true;
        std::string err;
        auto movie = Movie::open(memoryFile(buildBink(16, 16, 10, 1, tracks, list)), opt, &err);
        ASSERT_TRUE(movie) << err;
        auto audio = movie->audio();
        ASSERT_TRUE(audio) << movie->audioError();
        std::vector<float> buf(6 * 4096);
        std::size_t total = 0;
        for (int i = 0; i < 8; ++i)
            total += audio->read(buf, 4096);
        // The intact track's pass plays out over the silent one.
        EXPECT_EQ(total, oneTrackOnly ? 4u * 1920u : 0u);
        EXPECT_TRUE(audio->finished());
        EXPECT_EQ(audio->read(buf, 4096), 0u);
    }
}

TEST(Movie, OpensWithoutSoundWhenAsked) {
    MovieOptions opt;
    opt.audioTrackIds = std::vector<std::uint32_t>{};
    auto movie = Movie::open(memoryFile(smallMovie()), opt);
    ASSERT_TRUE(movie);
    EXPECT_FALSE(movie->audio());

    opt.audioTrackIds = std::vector<std::uint32_t>{3}; // no such track
    movie = Movie::open(memoryFile(smallMovie()), opt);
    ASSERT_TRUE(movie);
    EXPECT_FALSE(movie->audio());
    EXPECT_FALSE(movie->audioError().empty());
}

TEST(Movie, RejectsWhatIsNotAMovie) {
    std::string err;
    EXPECT_FALSE(Movie::open(nullptr, {}, &err));
    EXPECT_FALSE(Movie::open(memoryFile(std::vector<std::byte>(100)), {}, &err));
    EXPECT_FALSE(err.empty());
}
