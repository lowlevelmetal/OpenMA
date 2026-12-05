// The software mixer's DirectSound semantics: millibel volumes, headroom,
// mix bins, one-shot and looping buffers, resampling, packet-fed streams,
// 3D voices (the game's rolloff curve, deferred settings, doppler) and
// mix-in submixes. Rendered into memory only: no audio device is opened.
#include "audio/Ds3d.h"
#include "audio/Mixer.h"
#include "audio/Volume.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <memory>
#include <vector>

using namespace ma;
using namespace ma::audio;

namespace {

constexpr int kBlock = 256;
constexpr float kScale = 1.0f / 32768.0f;
constexpr float kHalf = 0.5f; // a sample of 16384
constexpr float kDownmix = 0.70710678f;

enum Speaker { FL, FR, FC, LFE, BL, BR };

std::shared_ptr<const PcmBuffer> constant(int channels, int rate, std::size_t frames, std::int16_t value) {
    auto b = std::make_shared<PcmBuffer>();
    b->channels = channels;
    b->sampleRate = rate;
    b->samples.assign(frames * static_cast<std::size_t>(channels), value);
    return b;
}

std::vector<float> render(Mixer& m, OutputLayout layout, int frames = kBlock) {
    std::vector<float> out(static_cast<std::size_t>(frames) * outputChannels(layout), -99.0f);
    m.mix(out.data(), frames, layout);
    return out;
}

// One block to let the gains ramp to their new values.
void settle(Mixer& m) {
    render(m, OutputLayout::Surround51);
}

VoiceHandle monoBuffer(Mixer& m, std::uint32_t flags = 0, int rate = Mixer::kSampleRate,
                       std::size_t frames = 48000, std::int16_t value = 16384) {
    BufferDesc d;
    d.flags = flags;
    d.format = WaveFormat::pcm(1, static_cast<std::uint32_t>(rate), 16);
    const VoiceHandle h = m.createBuffer(d);
    EXPECT_NE(h, 0u);
    EXPECT_TRUE(m.setBufferData(h, constant(1, rate, frames, value)));
    return h;
}

float speaker(const std::vector<float>& out51, int frame, Speaker s) {
    return out51[static_cast<std::size_t>(frame) * 6 + s];
}

// The game's 3D mix bins (MA 0x30d00 SoundVoice::BindResource).
const MixBinVolume kGame3DBins[] = {{mixbin::k3DFrontLeft, 0},  {mixbin::k3DBackLeft, 0},
                                    {mixbin::k3DFrontRight, 0}, {mixbin::k3DBackRight, 0},
                                    {mixbin::kFrontCenter, 0},  {mixbin::kI3DL2, 0}};

} // namespace

// A 2D buffer starts on the front pair at 0 mB with 600 mB of headroom.
TEST(Mixer, TwoDBufferPlaysOnTheFrontPairAtTheDefaultHeadroom) {
    Mixer m;
    const VoiceHandle h = monoBuffer(m);
    EXPECT_EQ(m.getStatus(h), 0u);
    ASSERT_TRUE(m.play(h, 0));
    EXPECT_EQ(m.getStatus(h), kStatusPlaying);
    const float g = kHalf * millibelsToGain(-600);
    const auto st = render(m, OutputLayout::Stereo);
    for (int i = 0; i < kBlock; ++i) {
        EXPECT_FLOAT_EQ(st[2 * i], g) << i;
        EXPECT_FLOAT_EQ(st[2 * i + 1], g) << i;
    }
    const auto s = render(m, OutputLayout::Surround51);
    EXPECT_FLOAT_EQ(speaker(s, 7, FL), g);
    EXPECT_FLOAT_EQ(speaker(s, 7, FR), g);
    for (Speaker sp : {FC, LFE, BL, BR})
        EXPECT_EQ(speaker(s, 7, sp), 0.0f);
}

TEST(Mixer, VolumeAndHeadroomAreMillibels) {
    Mixer m;
    const VoiceHandle h = monoBuffer(m);
    ASSERT_TRUE(m.play(h, kPlayLooping));
    settle(m);
    const float before = kHalf * millibelsToGain(-600);

    // The change ramps over one block, then holds.
    ASSERT_TRUE(m.setHeadroom(h, 0));
    const auto rampBlock = render(m, OutputLayout::Surround51);
    EXPECT_GT(speaker(rampBlock, 0, FL), before);
    EXPECT_LT(speaker(rampBlock, 0, FL), kHalf);
    EXPECT_NEAR(speaker(rampBlock, kBlock - 1, FL), kHalf, 1e-5f);
    EXPECT_FLOAT_EQ(speaker(render(m, OutputLayout::Surround51), 0, FL), kHalf);

    // Volume and headroom add: -600 of volume sounds like 600 of headroom.
    ASSERT_TRUE(m.setVolume(h, -600));
    settle(m);
    EXPECT_FLOAT_EQ(speaker(render(m, OutputLayout::Surround51), 0, FL), before);
    ASSERT_TRUE(m.setVolume(h, kMinMillibels));
    settle(m);
    EXPECT_EQ(speaker(render(m, OutputLayout::Surround51), 0, FL), 0.0f);
    // DSOUND 0x29260a stores any headroom, past the documented 10000 too.
    ASSERT_TRUE(m.setVolume(h, 0));
    EXPECT_TRUE(m.setHeadroom(h, 12000));
    settle(m);
    EXPECT_EQ(speaker(render(m, OutputLayout::Surround51), 0, FL), 0.0f);
}

TEST(Mixer, MixBinsChooseTheSpeakers) {
    Mixer m;
    const VoiceHandle h = monoBuffer(m);
    ASSERT_TRUE(m.setHeadroom(h, 0));
    ASSERT_TRUE(m.play(h, kPlayLooping));

    const MixBinVolume centre[] = {{mixbin::kFrontCenter, 0}};
    ASSERT_TRUE(m.setMixBins(h, centre));
    settle(m);
    auto s = render(m, OutputLayout::Surround51);
    EXPECT_FLOAT_EQ(speaker(s, 0, FC), kHalf);
    for (Speaker sp : {FL, FR, LFE, BL, BR})
        EXPECT_EQ(speaker(s, 0, sp), 0.0f);
    auto st = render(m, OutputLayout::Stereo);
    EXPECT_FLOAT_EQ(st[0], kDownmix * kHalf);
    EXPECT_FLOAT_EQ(st[1], kDownmix * kHalf);

    // LFE plays on the 5.1 LFE channel and is left out of the stereo downmix.
    const MixBinVolume lfe[] = {{mixbin::kLowFrequency, 0}};
    ASSERT_TRUE(m.setMixBins(h, lfe));
    settle(m);
    EXPECT_FLOAT_EQ(speaker(render(m, OutputLayout::Surround51), 0, LFE), kHalf);
    st = render(m, OutputLayout::Stereo);
    EXPECT_EQ(st[0], 0.0f);
    EXPECT_EQ(st[1], 0.0f);

    // The I3DL2 send is stored, not rendered.
    const MixBinVolume reverb[] = {{mixbin::kI3DL2, 0}};
    ASSERT_TRUE(m.setMixBins(h, reverb));
    settle(m);
    for (float v : render(m, OutputLayout::Surround51))
        EXPECT_EQ(v, 0.0f);

    // Two bins for one channel: both carry it, each at its own level.
    const MixBinVolume two[] = {{mixbin::kBackLeft, 0}, {mixbin::kFrontRight, -600}};
    ASSERT_TRUE(m.setMixBins(h, two));
    settle(m);
    s = render(m, OutputLayout::Surround51);
    EXPECT_FLOAT_EQ(speaker(s, 0, BL), kHalf);
    EXPECT_FLOAT_EQ(speaker(s, 0, FR), kHalf * millibelsToGain(-600));
    st = render(m, OutputLayout::Stereo);
    EXPECT_FLOAT_EQ(st[0], kDownmix * kHalf);
    EXPECT_FLOAT_EQ(st[1], kHalf * millibelsToGain(-600));

    const MixBinVolume quieter[] = {{mixbin::kBackLeft, -600}};
    ASSERT_TRUE(m.setMixBinVolumes(h, quieter));
    settle(m);
    EXPECT_FLOAT_EQ(speaker(render(m, OutputLayout::Surround51), 0, BL), kHalf * millibelsToGain(-600));

    const MixBinVolume invalid[] = {{mixbin::kCount, 0}};
    EXPECT_FALSE(m.setMixBins(h, invalid));
    EXPECT_FALSE(m.setMixBinVolumes(h, invalid));
    const std::vector<MixBinVolume> nine(9, MixBinVolume{mixbin::kFrontLeft, 0});
    EXPECT_FALSE(m.setMixBins(h, nine));
}

// DSOUND 0x296fc9: channel c of C feeds bins [c*N/C, (c+1)*N/C).
TEST(Mixer, ChannelsShareTheBinsInOrder) {
    Mixer m;
    BufferDesc d;
    d.format = WaveFormat::pcm(6, 48000, 16);
    const VoiceHandle six = m.createBuffer(d); // default bins: the six speakers
    auto data = std::make_shared<PcmBuffer>();
    data->channels = 6;
    data->sampleRate = 48000;
    for (int f = 0; f < 1000; ++f)
        for (int c = 0; c < 6; ++c)
            data->samples.push_back(static_cast<std::int16_t>((c + 1) * 1000));
    ASSERT_TRUE(m.setBufferData(six, data));
    ASSERT_TRUE(m.play(six, 0));
    const float g = millibelsToGain(-600);
    const auto s = render(m, OutputLayout::Surround51);
    for (int c = 0; c < 6; ++c)
        EXPECT_FLOAT_EQ(s[static_cast<std::size_t>(c)], static_cast<float>((c + 1) * 1000) * kScale * g) << c;
    m.release(six);

    d.format = WaveFormat::pcm(2, 48000, 16);
    d.mixBins = {
        {mixbin::kFrontLeft, 0}, {mixbin::kFrontRight, 0}, {mixbin::kBackLeft, 0}, {mixbin::kBackRight, 0}};
    const VoiceHandle two = m.createBuffer(d);
    auto stereo = std::make_shared<PcmBuffer>();
    stereo->channels = 2;
    stereo->sampleRate = 48000;
    for (int f = 0; f < 1000; ++f) {
        stereo->samples.push_back(8192);
        stereo->samples.push_back(16384);
    }
    ASSERT_TRUE(m.setBufferData(two, stereo));
    ASSERT_TRUE(m.setHeadroom(two, 0));
    ASSERT_TRUE(m.play(two, 0));
    const auto q = render(m, OutputLayout::Surround51);
    EXPECT_FLOAT_EQ(speaker(q, 0, FL), 0.25f);
    EXPECT_FLOAT_EQ(speaker(q, 0, FR), 0.25f);
    EXPECT_FLOAT_EQ(speaker(q, 0, BL), 0.5f);
    EXPECT_FLOAT_EQ(speaker(q, 0, BR), 0.5f);
    EXPECT_EQ(speaker(q, 0, FC), 0.0f);
}

TEST(Mixer, OneShotBuffersStopAtTheEndAndLoopingOnesWrap) {
    Mixer m;
    const VoiceHandle h = monoBuffer(m, 0, Mixer::kSampleRate, 100);
    ASSERT_TRUE(m.setHeadroom(h, 0));
    ASSERT_TRUE(m.play(h, 0));
    auto s = render(m, OutputLayout::Surround51);
    EXPECT_FLOAT_EQ(speaker(s, 99, FL), kHalf);
    EXPECT_EQ(speaker(s, 100, FL), 0.0f);
    EXPECT_EQ(speaker(s, kBlock - 1, FL), 0.0f);
    EXPECT_EQ(m.getStatus(h), 0u);
    EXPECT_EQ(m.position(h), 0u);

    ASSERT_TRUE(m.play(h, kPlayLooping));
    EXPECT_EQ(m.getStatus(h), kStatusPlaying | kStatusLooping);
    s = render(m, OutputLayout::Surround51);
    for (int i = 0; i < kBlock; ++i)
        ASSERT_FLOAT_EQ(speaker(s, i, FL), kHalf) << i;
    EXPECT_EQ(m.position(h), static_cast<std::uint64_t>(kBlock % 100));

    // Stop keeps the position; Play resumes there unless FROMSTART.
    ASSERT_TRUE(m.stop(h));
    EXPECT_EQ(m.getStatus(h), 0u);
    s = render(m, OutputLayout::Surround51);
    EXPECT_EQ(speaker(s, 0, FL), 0.0f);
    EXPECT_EQ(m.position(h), static_cast<std::uint64_t>(kBlock % 100));
    ASSERT_TRUE(m.play(h, kPlayLooping));
    EXPECT_EQ(m.position(h), static_cast<std::uint64_t>(kBlock % 100));
    ASSERT_TRUE(m.play(h, kPlayFromStart | kPlayLooping));
    EXPECT_EQ(m.position(h), 0u);
}

TEST(Mixer, ResamplesToTheOutputRate) {
    Mixer m;
    BufferDesc d;
    d.format = WaveFormat::pcm(1, 24000, 16);
    const VoiceHandle h = m.createBuffer(d);
    auto data = std::make_shared<PcmBuffer>();
    data->channels = 1;
    data->sampleRate = 24000;
    for (int i = 0; i < 1000; ++i)
        data->samples.push_back(static_cast<std::int16_t>(i * 10));
    ASSERT_TRUE(m.setBufferData(h, data));
    ASSERT_TRUE(m.setHeadroom(h, 0));
    ASSERT_TRUE(m.play(h, 0));
    const auto s = render(m, OutputLayout::Surround51);
    EXPECT_EQ(m.position(h), static_cast<std::uint64_t>(kBlock / 2));
    EXPECT_FLOAT_EQ(speaker(s, 0, FL), 0.0f);
    EXPECT_FLOAT_EQ(speaker(s, 1, FL), 5.0f * kScale); // halfway between 0 and 10
    EXPECT_FLOAT_EQ(speaker(s, 2, FL), 10.0f * kScale);
}

TEST(Mixer, PauseHoldsThePosition) {
    Mixer m;
    const VoiceHandle h = monoBuffer(m);
    ASSERT_TRUE(m.play(h, 0));
    settle(m);
    const std::uint64_t pos = m.position(h);
    EXPECT_EQ(pos, static_cast<std::uint64_t>(kBlock));
    ASSERT_TRUE(m.pause(h, kPausePause));
    EXPECT_EQ(m.getStatus(h), kStatusPlaying | kStatusPaused);
    for (float v : render(m, OutputLayout::Surround51))
        EXPECT_EQ(v, 0.0f);
    EXPECT_EQ(m.position(h), pos);
    ASSERT_TRUE(m.pause(h, kPauseResume));
    EXPECT_GT(speaker(render(m, OutputLayout::Surround51), 0, FL), 0.0f);
    EXPECT_EQ(m.position(h), pos + kBlock);
}

TEST(Mixer, StreamsPlayQueuedPacketsInOrder) {
    Mixer m;
    StreamDesc d;
    d.format = WaveFormat::pcm(1, 48000, 16);
    d.maxAttachedPackets = 2;
    const VoiceHandle h = m.createStream(d);
    ASSERT_NE(h, 0u);
    ASSERT_TRUE(m.setHeadroom(h, 0));
    EXPECT_EQ(m.getStatus(h), kStreamStatusReady);

    const auto packet = [](std::int16_t value, std::size_t frames) {
        std::vector<std::byte> p(frames * 2);
        for (std::size_t i = 0; i < frames; ++i) {
            p[2 * i] = static_cast<std::byte>(static_cast<std::uint16_t>(value) & 0xFF);
            p[2 * i + 1] = static_cast<std::byte>(static_cast<std::uint16_t>(value) >> 8);
        }
        return p;
    };
    auto s1 = std::make_shared<PacketStatus>(0xFFFFFFFFu);
    auto s2 = std::make_shared<PacketStatus>(0xFFFFFFFFu);
    auto s3 = std::make_shared<PacketStatus>(0xFFFFFFFFu);
    ASSERT_TRUE(m.process(h, packet(1000, 100), s1));
    ASSERT_TRUE(m.process(h, packet(2000, 100), s2));
    EXPECT_FALSE(m.process(h, packet(3000, 100), s3)); // maxAttachedPackets
    EXPECT_EQ(s1->load(), kPacketPending);
    EXPECT_EQ(s2->load(), kPacketPending);
    EXPECT_EQ(m.getStatus(h), kStreamStatusPlaying);

    auto s = render(m, OutputLayout::Surround51, 150);
    EXPECT_FLOAT_EQ(speaker(s, 0, FL), 1000.0f * kScale);
    EXPECT_FLOAT_EQ(speaker(s, 99, FR), 1000.0f * kScale);
    EXPECT_FLOAT_EQ(speaker(s, 100, FL), 2000.0f * kScale);
    EXPECT_EQ(s1->load(), kPacketSuccess);
    EXPECT_EQ(s2->load(), kPacketPending);
    EXPECT_EQ(m.getStatus(h), kStreamStatusReady | kStreamStatusPlaying);

    s = render(m, OutputLayout::Surround51, 100);
    EXPECT_FLOAT_EQ(speaker(s, 49, FL), 2000.0f * kScale);
    EXPECT_EQ(speaker(s, 50, FL), 0.0f);
    EXPECT_EQ(s2->load(), kPacketSuccess);
    EXPECT_EQ(m.getStatus(h), kStreamStatusReady | kStreamStatusStarved);

    // FlushEx: queued packets are returned unplayed.
    ASSERT_TRUE(m.process(h, packet(3000, 100), s3));
    ASSERT_TRUE(m.flush(h));
    EXPECT_EQ(s3->load(), kPacketFlushed);
    EXPECT_EQ(m.getStatus(h), kStreamStatusReady);
    // Buffer calls do not apply to streams.
    EXPECT_FALSE(m.play(h, 0));
    EXPECT_FALSE(m.setBufferData(h, constant(1, 48000, 10, 0)));
}

// A queued packet keeps the format it was submitted in when the stream is
// re-formatted (the game re-formats pooled streams after flushing them).
TEST(Mixer, StreamPacketsKeepTheirChannelCount) {
    Mixer m;
    StreamDesc d;
    d.format = WaveFormat::pcm(1, 48000, 16);
    const VoiceHandle h = m.createStream(d);
    ASSERT_NE(h, 0u);
    ASSERT_TRUE(m.setHeadroom(h, 0));
    std::vector<std::byte> mono(2 * 64);
    for (std::size_t i = 0; i < 64; ++i)
        mono[2 * i + 1] = std::byte{0x40}; // 16384
    auto status = std::make_shared<PacketStatus>(0u);
    ASSERT_TRUE(m.process(h, mono, status));
    ASSERT_TRUE(m.setFormat(h, WaveFormat::pcm(6, 48000, 16)));
    // Two bins for six channels leave every channel without one (DSOUND
    // 0x296fc9: 2 / 6 = 0 bins per channel); one bin per speaker then.
    const MixBinVolume six[] = {{0, 0}, {1, 0}, {2, 0}, {3, 0}, {4, 0}, {5, 0}};
    ASSERT_TRUE(m.setMixBins(h, six));
    const auto s = render(m, OutputLayout::Surround51, 100);
    // The packet's one channel on the six-channel stream's first bin (front
    // left), the rest silent, and no more than its 64 frames.
    EXPECT_FLOAT_EQ(speaker(s, 0, FL), kHalf);
    EXPECT_EQ(speaker(s, 0, FR), 0.0f);
    EXPECT_EQ(speaker(s, 64, FL), 0.0f);
    EXPECT_EQ(status->load(), kPacketSuccess);
}

TEST(Mixer, StreamsDecodeAdpcmPackets) {
    Mixer m;
    StreamDesc d;
    d.format = WaveFormat::xboxAdpcm(1, 48000);
    const VoiceHandle h = m.createStream(d);
    ASSERT_NE(h, 0u);
    ASSERT_TRUE(m.setHeadroom(h, 0));
    std::vector<std::byte> block(36);
    block[0] = std::byte{0xE8}; // 1000, step index 0, all nibbles 0: 64 frames of 1000
    block[1] = std::byte{0x03};
    auto status = std::make_shared<PacketStatus>(0u);
    ASSERT_TRUE(m.process(h, block, status));
    const auto s = render(m, OutputLayout::Surround51, 100);
    EXPECT_FLOAT_EQ(speaker(s, 63, FL), 1000.0f * kScale);
    EXPECT_EQ(speaker(s, 64, FL), 0.0f);
    EXPECT_EQ(status->load(), kPacketSuccess);
}

// MA 0x30d00 SoundVoice::BindResource gives every 3D voice the 16-point
// curve; DSOUND 0x295120 spreads it from min to max distance.
TEST(Mixer, ThreeDVoicesFollowTheGameRolloffCurve) {
    Mixer m;
    const VoiceHandle h = monoBuffer(m, kCapsCtrl3D);
    ASSERT_TRUE(m.setMixBins(h, kGame3DBins));
    ASSERT_TRUE(m.setRolloffCurve(h, ds3d::kGameRolloffCurve, Apply::Immediate));
    ASSERT_TRUE(m.setMinDistance(h, 1.0f, Apply::Immediate));
    ASSERT_TRUE(m.setMaxDistance(h, 17.0f, Apply::Immediate));
    ASSERT_TRUE(m.setPosition(h, {0.0f, 0.0f, 3.0f}, Apply::Immediate));
    ASSERT_TRUE(m.play(h, kPlayLooping));

    ds3d::Source src;
    src.minDistance = 1.0f;
    src.maxDistance = 17.0f;
    src.rolloffCurve = ds3d::kGameRolloffCurve;
    const std::int32_t pan = ds3d::gainToMillibels(std::sqrt(0.5f)); // straight ahead: front pair
    const auto front = [&](float distance) {
        return kHalf * millibelsToGain(ds3d::distanceAttenuation(distance, src, 1.0f) + pan);
    };
    // 3D voices have no headroom by default.
    auto s = render(m, OutputLayout::Surround51);
    EXPECT_FLOAT_EQ(speaker(s, 0, FL), front(3.0f));
    EXPECT_FLOAT_EQ(speaker(s, 0, FR), front(3.0f));
    EXPECT_EQ(speaker(s, 0, BL), 0.0f);
    EXPECT_EQ(speaker(s, 0, BR), 0.0f);
    EXPECT_EQ(speaker(s, 0, FC), 0.0f); // OpenMA leaves the 3D centre feed out (inferred)
    EXPECT_EQ(speaker(s, 0, LFE), 0.0f);

    // Deferred settings wait for CommitDeferredSettings.
    ASSERT_TRUE(m.setPosition(h, {0.0f, 0.0f, 13.0f}, Apply::Deferred));
    EXPECT_FLOAT_EQ(speaker(render(m, OutputLayout::Surround51), 0, FL), front(3.0f));
    m.commitDeferredSettings();
    settle(m);
    EXPECT_FLOAT_EQ(speaker(render(m, OutputLayout::Surround51), 0, FL), front(13.0f));

    // At and beyond the maximum distance the curve's last point (0): silence.
    ASSERT_TRUE(m.setPosition(h, {0.0f, 0.0f, 100.0f}, Apply::Immediate));
    settle(m);
    for (float v : render(m, OutputLayout::Surround51))
        EXPECT_EQ(v, 0.0f);

    // To the right: the right-hand 3D bins.
    ASSERT_TRUE(m.setPosition(h, {3.0f, 0.0f, 0.0f}, Apply::Immediate));
    settle(m);
    s = render(m, OutputLayout::Surround51);
    EXPECT_EQ(speaker(s, 0, FL), 0.0f);
    EXPECT_EQ(speaker(s, 0, BL), 0.0f);
    EXPECT_GT(speaker(s, 0, FR), 0.0f);
    EXPECT_FLOAT_EQ(speaker(s, 0, FR), speaker(s, 0, BR));

    // 3D calls are refused on 2D voices.
    const VoiceHandle flat = monoBuffer(m);
    EXPECT_FALSE(m.setPosition(flat, {}, Apply::Immediate));
    EXPECT_FALSE(m.setRolloffCurve(flat, ds3d::kGameRolloffCurve, Apply::Immediate));
}

// DS3DMODE_DISABLE skips every 3D term (DSOUND 0x296fc9); head-relative
// positions are already the listener's.
TEST(Mixer, ThreeDModes) {
    Mixer m;
    const VoiceHandle h = monoBuffer(m, kCapsCtrl3D);
    ASSERT_TRUE(m.setMixBins(h, kGame3DBins));
    ASSERT_TRUE(m.setPosition(h, {0.0f, 0.0f, 3.0f}, Apply::Immediate));
    ASSERT_TRUE(m.setMode(h, ds3d::Mode::Disable, Apply::Immediate));
    ASSERT_TRUE(m.play(h, kPlayLooping));
    auto s = render(m, OutputLayout::Surround51);
    for (Speaker sp : {FL, FR, FC, BL, BR})
        EXPECT_FLOAT_EQ(speaker(s, 0, sp), kHalf) << sp;

    ASSERT_TRUE(m.setMode(h, ds3d::Mode::HeadRelative, Apply::Immediate));
    m.setListenerPosition({100.0f, 0.0f, 0.0f}, Apply::Immediate);
    m.setListenerOrientation({1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, Apply::Immediate);
    settle(m);
    s = render(m, OutputLayout::Surround51);
    ds3d::Source src; // the default inverse-distance rolloff from 1 m
    const float expected = kHalf * millibelsToGain(ds3d::distanceAttenuation(3.0f, src, 1.0f) +
                                                   ds3d::gainToMillibels(std::sqrt(0.5f)));
    EXPECT_FLOAT_EQ(speaker(s, 0, FL), expected);
    EXPECT_FLOAT_EQ(speaker(s, 0, FR), expected);
}

TEST(Mixer, DopplerShiftsThePitch) {
    Mixer m;
    const VoiceHandle h = monoBuffer(m, kCapsCtrl3D);
    ASSERT_TRUE(m.setPosition(h, {0.0f, 0.0f, 3.0f}, Apply::Immediate));
    ASSERT_TRUE(m.setVelocity(h, {0.0f, 0.0f, 171.5f}, Apply::Immediate)); // away at half the speed of sound
    ASSERT_TRUE(m.play(h, kPlayLooping));
    settle(m);
    EXPECT_EQ(m.position(h), static_cast<std::uint64_t>(kBlock / 2)); // an octave down

    // MA 0x2e030 SoundMgr::SetDopplerFactor(0.33f), deferred like every 3D call.
    m.setDopplerFactor(0.33f, Apply::Deferred);
    EXPECT_EQ(m.listener().dopplerFactor, 1.0f);
    m.commitDeferredSettings();
    EXPECT_EQ(m.listener().dopplerFactor, 0.33f);
    ASSERT_TRUE(m.play(h, kPlayFromStart | kPlayLooping));
    settle(m);
    const double pitch = ds3d::dopplerPitch(171.5 * static_cast<double>(0.33f));
    EXPECT_NEAR(static_cast<double>(m.position(h)), kBlock * std::exp2(pitch / 4096.0), 1.0);

    // The listener moving along with the source cancels the shift.
    m.setListenerVelocity({0.0f, 0.0f, 171.5f}, Apply::Immediate);
    ASSERT_TRUE(m.play(h, kPlayFromStart | kPlayLooping));
    settle(m);
    EXPECT_EQ(m.position(h), static_cast<std::uint64_t>(kBlock));
}

// The game routes an entity's sounds into its 3D mix buffer (MA 0x30740
// SoundVoice::SetOutputBuffer); the mix-in buffer is positioned instead.
TEST(Mixer, MixInBuffersSubmixRoutedVoices) {
    Mixer m;
    BufferDesc d;
    d.flags = kCapsCtrl3D | kCapsMixIn;
    const VoiceHandle mixIn = m.createBuffer(d);
    ASSERT_NE(mixIn, 0u);
    ASSERT_TRUE(m.setPosition(mixIn, {0.0f, 0.0f, 2.0f}, Apply::Immediate));
    EXPECT_FALSE(m.setBufferData(mixIn, constant(1, 48000, 10, 0)));

    const VoiceHandle v = monoBuffer(m);
    ASSERT_TRUE(m.setHeadroom(v, 0));
    ASSERT_TRUE(m.setOutputBuffer(v, mixIn));
    ASSERT_TRUE(m.play(v, kPlayLooping));
    // The mix-in buffer: no headroom, the default 3D bins, inverse-distance
    // rolloff from 1 m (no curve): -602 mB at 2 m.
    const float expected = kHalf * millibelsToGain(-602 + ds3d::gainToMillibels(std::sqrt(0.5f)));
    auto s = render(m, OutputLayout::Surround51);
    EXPECT_FLOAT_EQ(speaker(s, 0, FL), expected);
    EXPECT_FLOAT_EQ(speaker(s, 0, FR), expected);
    EXPECT_EQ(speaker(s, 0, BL), 0.0f);

    // Leaving the mix-in buffer leaves the voice with no bins until SetMixBins.
    ASSERT_TRUE(m.setOutputBuffer(v, 0));
    settle(m);
    for (float x : render(m, OutputLayout::Surround51))
        EXPECT_EQ(x, 0.0f);
    const MixBinVolume front[] = {{mixbin::kFrontLeft, 0}};
    ASSERT_TRUE(m.setMixBins(v, front));
    settle(m);
    EXPECT_FLOAT_EQ(speaker(render(m, OutputLayout::Surround51), 0, FL), kHalf);

    const VoiceHandle other = monoBuffer(m);
    EXPECT_FALSE(m.setOutputBuffer(v, other)); // not a mix-in buffer
    EXPECT_FALSE(m.setOutputBuffer(mixIn, mixIn));
}

TEST(Mixer, StaleHandlesAreIgnored) {
    Mixer m;
    const VoiceHandle h = monoBuffer(m);
    m.release(h);
    m.release(h);
    EXPECT_FALSE(m.setVolume(h, 0));
    EXPECT_FALSE(m.play(h, 0));
    EXPECT_EQ(m.getStatus(h), 0u);
    EXPECT_FALSE(m.setVolume(0, 0));
    const VoiceHandle again = monoBuffer(m);
    EXPECT_NE(again, h); // the slot is reused under a new generation
    EXPECT_TRUE(m.setVolume(again, 0));
    EXPECT_FALSE(m.setVolume(h, 0));
}

TEST(Mixer, ListenerAndMixBinHeadroomSettings) {
    Mixer m;
    m.setListenerPosition({1.0f, 2.0f, 3.0f}, Apply::Deferred);
    EXPECT_EQ(m.listener().position, (Vec3{}));
    m.commitDeferredSettings();
    EXPECT_EQ(m.listener().position, (Vec3{1.0f, 2.0f, 3.0f}));
    EXPECT_EQ(m.listener().distanceFactor, 1.0f);
    EXPECT_EQ(m.listener().rolloffFactor, 1.0f);

    // MA 0x2e090: SetMixBinHeadroom(1) on the six speaker bins is stored only.
    const VoiceHandle h = monoBuffer(m);
    ASSERT_TRUE(m.play(h, kPlayLooping));
    const float before = speaker(render(m, OutputLayout::Surround51), 0, FL);
    for (std::uint32_t bin = 0; bin < 6; ++bin)
        ASSERT_TRUE(m.setMixBinHeadroom(bin, 1));
    EXPECT_EQ(m.mixBinHeadroom(mixbin::kBackRight), 1u);
    EXPECT_FALSE(m.setMixBinHeadroom(mixbin::kCount, 1));
    EXPECT_EQ(speaker(render(m, OutputLayout::Surround51), 0, FL), before);
}

TEST(Mixer, OutputIsClamped) {
    Mixer m;
    for (int i = 0; i < 4; ++i) {
        const VoiceHandle h = monoBuffer(m, 0, Mixer::kSampleRate, 48000, 32767);
        ASSERT_TRUE(m.setHeadroom(h, 0));
        ASSERT_TRUE(m.play(h, 0));
    }
    EXPECT_EQ(m.activeVoices(), 4);
    const auto st = render(m, OutputLayout::Stereo);
    EXPECT_EQ(st[0], 1.0f);
    EXPECT_EQ(st[1], 1.0f);
}
