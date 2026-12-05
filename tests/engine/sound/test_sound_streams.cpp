// Unit E02: the sound streams on synthetic banks (docs/parity/E02-sound.md):
// the WAVEBank stream's packets, fades, pause and end, the pool of
// DirectSound streams, and the WMA stream's refusals. The stream thread is
// replaced by explicit passes (SoundMgr::runStreamUpdates); the mixer is
// drained by rendering into a buffer. Each test names the original function
// whose rule it checks.
#include "SoundTestSupport.h"

#include "audio/Mixer.h"
#include "audio/Volume.h"
#include "core/X87.h"
#include "engine/sound/FileMediaObject.h"
#include "engine/sound/MulDiv.h"
#include "engine/sound/SoundMgr.h"
#include "engine/sound/WMAStream.h"
#include "engine/sound/WaveBankStream.h"

#include <gtest/gtest.h>

#include <chrono>
#include <memory>
#include <thread>
#include <vector>

using namespace ma;
using namespace ma::engine;
namespace snd = ma::test::sound;

namespace {

const audio::WaveFormat kPcm16Mono22k = audio::WaveFormat::pcm(1, 22050, 16);

// 30000 samples of mono 16-bit PCM at 22050 Hz: 60000 bytes, packets of
// 6144 bytes (see ComputePacketSize below), so 9 full packets and 4704 bytes.
constexpr std::uint32_t kLineBytes = 60000;

struct StreamFixture : ::testing::Test {
    std::shared_ptr<audio::Mixer> mixer = std::make_shared<audio::Mixer>();
    std::unique_ptr<vfs::FileManager> files;
    std::unique_ptr<SoundMgr> mgr;
    std::vector<float> out;

    void SetUp() override {
        std::vector<snd::BankEntry> entries;
        entries.push_back({"\\Sound\\Effects\\boom.wav", false, kPcm16Mono22k, snd::constantPcm16(100, 1)});
        entries.push_back({"\\Sound\\Voice\\line.wav", true, kPcm16Mono22k, snd::constantPcm16(30000, 500)});
        entries.push_back({"\\Music\\theme.wav", true, audio::WaveFormat::pcm(2, 48000, 16),
                           snd::constantPcm16(48000 * 2, 300)});
        files = snd::filesWith({snd::effectsImage(), {"\\Sound\\riff.wav", snd::makeWave(kPcm16Mono22k, {})},
                                {"\\Sound\\song.wma", test::bytesOf("not an asf file")}},
                               {{"Audio/Test.d1Bank", snd::makeD1Bank(entries)}});
        ASSERT_TRUE(files);
        mgr = std::make_unique<SoundMgr>();
        mgr->setMixer(mixer);
        mgr->setFileManager(files.get());
        mgr->setStreamThreadEnabled(false);
        ASSERT_TRUE(mgr->init());
        ASSERT_TRUE(mgr->loadWaveBank("D:\\Audio\\Test.d1Bank"));
    }

    // Plays `frames` output frames (48 kHz) out of the mixer.
    void render(int frames) {
        out.assign(static_cast<std::size_t>(frames) * 2, 0.0f);
        mixer->mix(out.data(), frames, audio::OutputLayout::Stereo);
    }

    WaveBankStream* open(std::string_view name) {
        SoundStream* stream = nullptr;
        if (!mgr->createStream(name, SoundMgr::kVolumeMusic, &stream))
            return nullptr;
        return static_cast<WaveBankStream*>(stream);
    }
};

// MA 0x00031b20 WaveBankStream::ComputePacketSize: the audio map's two
// retail cases and the small-frame rule.
TEST(SoundStreamPackets, PacketSizes) {
    // 5.1 music, 16-bit at 48 kHz: unit 12 * 512 = 6144, 150 ms = 86400
    // bytes, rounded down to 86016.
    EXPECT_EQ(WaveBankStream::computePacketSize(audio::WaveFormat::pcm(6, 48000, 16)), 86016u);
    // Mono ADPCM at 22050 Hz: unit 36 * 512 = 18432, 150 ms is less: one unit.
    EXPECT_EQ(WaveBankStream::computePacketSize(audio::WaveFormat::xboxAdpcm(1, 22050)), 18432u);
    // Mono 16-bit at 22050 Hz: unit 1024 becomes 0x800; 150 ms = 6615 bytes
    // -> 3 units.
    EXPECT_EQ(WaveBankStream::computePacketSize(audio::WaveFormat::pcm(1, 22050, 16)), 6144u);
    // 4-byte frames (stereo 16-bit) use 0x800 too: 48000 * 4 * 0.15 = 28800
    // -> 14 units.
    EXPECT_EQ(WaveBankStream::computePacketSize(audio::WaveFormat::pcm(2, 48000, 16)), 28672u);
}

// The OpenMA reader standing in for XFileCreateMediaObjectAsync: reads
// complete at the next DoWork.
TEST(SoundStreamPackets, FileMediaObjectCompletesAtDoWork) {
    auto file = std::make_shared<MemoryFile>(test::bytesOf("0123456789"));
    auto media = FileMediaObject::create(file, 2);
    ASSERT_TRUE(media);
    EXPECT_FALSE(FileMediaObject::create(nullptr, 2));
    std::vector<std::byte> a(4), b(4), c(4);
    auto sa = std::make_shared<audio::PacketStatus>(0u);
    auto sb = std::make_shared<audio::PacketStatus>(0u);
    ASSERT_TRUE(media->seek(2));
    EXPECT_EQ(media->process(a, sa), FileMediaObject::kPending);
    EXPECT_EQ(media->process(b, sb), FileMediaObject::kPending);
    EXPECT_EQ(media->process(c, nullptr), FileMediaObject::kFail); // two at most
    EXPECT_EQ(sa->load(), audio::kPacketPending);
    media->doWork();
    EXPECT_EQ(sa->load(), audio::kPacketSuccess);
    EXPECT_EQ(std::to_integer<char>(a[0]), '2');
    EXPECT_EQ(std::to_integer<char>(b[3]), '9');
    media->process(c, sa);
    media->flush();
    EXPECT_EQ(sa->load(), audio::kPacketFlushed);
}

// MA 0x0002ede0 SoundMgr::CreateStream, 0x00032610 WaveBankStream::Open,
// 0x0002f070 AcquireDSStream, 0x00031d60 the constructor: a bank entry's
// stream on a pooled DirectSound stream, listed, at volume 0 with the
// volume type's master volume.
TEST_F(StreamFixture, CreateStreamFromABankEntry) {
    SoundStream* stream = nullptr;
    EXPECT_FALSE(mgr->createStream("\\sound\\voice\\missing.wav", 2, &stream));
    WaveBankStream* line = open("\\Sound\\Voice\\line.wav");
    ASSERT_NE(line, nullptr);
    EXPECT_EQ(mgr->streams().size(), 1u);
    EXPECT_EQ(mgr->dsStreamPoolSize(), 1u);
    EXPECT_EQ(line->flags(), WaveBankStream::kOpen);
    EXPECT_EQ(line->packetSize(), 6144u);
    EXPECT_EQ(line->remaining(), kLineBytes);
    EXPECT_EQ(line->volumeType(), SoundMgr::kVolumeMusic);
    EXPECT_EQ(line->masterVolume(), 0x8000);
    std::int32_t volume = -1;
    EXPECT_TRUE(line->getVolume(&volume));
    EXPECT_EQ(volume, 0);
    for (int i = 0; i < 4; ++i) {
        EXPECT_EQ(line->packet(i).state, kPacketFree);
        EXPECT_EQ(line->packet(i).size, 6144u);
    }
    // MA 0x000327a0 WaveBankStream::Close: unlisted, the DirectSound stream
    // back to the pool, which the next stream of the same shape reuses.
    const audio::VoiceHandle ds = line->dsStream();
    EXPECT_TRUE(line->close());
    EXPECT_FALSE(line->close());
    EXPECT_TRUE(mgr->streams().empty());
    delete line;
    WaveBankStream* again = open("\\Sound\\Voice\\line.wav");
    ASSERT_NE(again, nullptr);
    EXPECT_EQ(again->dsStream(), ds);
    EXPECT_EQ(mgr->dsStreamPoolSize(), 1u);
    // Another channel count gets a stream of its own.
    WaveBankStream* theme = open("\\Music\\theme.wav");
    ASSERT_NE(theme, nullptr);
    EXPECT_NE(theme->dsStream(), ds);
    EXPECT_EQ(mgr->dsStreamPoolSize(), 2u);
    delete again;
    delete theme;
}

// MA 0x00032830 WaveBankStream::Update, 0x00031bc0 FindReadyPacket,
// 0x00031c30 ReadPacket, 0x00032550 SubmitPacket: free packets are read
// (the reads complete at the next update), read packets submitted; the last
// packet holds the bytes left; once DirectSound has played it all the
// stream stops and is back to just open.
TEST_F(StreamFixture, StreamsAnEntryToTheEnd) {
    WaveBankStream* line = open("\\Sound\\Voice\\line.wav");
    ASSERT_NE(line, nullptr);
    EXPECT_FALSE(line->isPlaying());
    mgr->runStreamUpdates(); // not playing: nothing read
    EXPECT_EQ(line->remaining(), kLineBytes);
    ASSERT_TRUE(line->play(false));
    EXPECT_TRUE(line->isPlaying());

    mgr->runStreamUpdates(); // four reads issued
    EXPECT_EQ(line->remaining(), kLineBytes - 4 * 6144);
    for (int i = 0; i < 4; ++i) {
        EXPECT_EQ(line->packet(i).state, kPacketRead);
        EXPECT_EQ(line->packet(i).status->load(), audio::kPacketPending);
    }
    mgr->runStreamUpdates(); // the reads done: all four submitted
    for (int i = 0; i < 4; ++i) {
        EXPECT_EQ(line->packet(i).state, kPacketFree);
        EXPECT_EQ(line->packet(i).status->load(), audio::kPacketPending) << "in DirectSound";
    }
    EXPECT_NE(line->flags() & WaveBankStream::kSubmitted, 0u);
    EXPECT_NE(mixer->getStatus(line->dsStream()) & audio::kStreamStatusPlaying, 0u);

    // Play everything: 60000 bytes of 22050 Hz mono are 30000 frames, about
    // 65306 output frames.
    for (int round = 0; round < 40 && (line->flags() & WaveBankStream::kPlaying) != 0; ++round) {
        render(4800);
        mgr->runStreamUpdates();
    }
    EXPECT_EQ(line->flags(), WaveBankStream::kOpen);
    EXPECT_EQ(line->remaining(), 0u);
    EXPECT_EQ(line->position(), kLineBytes);
    EXPECT_FALSE(line->isPlaying());
    delete line;
}

// MA 0x00031c30 ReadPacket with the looping flag: at the end of the data the
// reader goes back to the entry's start and the stream goes on.
TEST_F(StreamFixture, LoopingStreamStartsAgain) {
    WaveBankStream* line = open("\\Sound\\Voice\\line.wav");
    ASSERT_NE(line, nullptr);
    ASSERT_TRUE(line->play(true));
    for (int round = 0; round < 60; ++round) {
        render(4800);
        mgr->runStreamUpdates();
    }
    EXPECT_NE(line->flags() & WaveBankStream::kPlaying, 0u);
    EXPECT_EQ(line->flags() & WaveBankStream::kEndOfData, 0u);
    // MA 0x00031e40 Stop: the flush, then Update sees it stopped.
    EXPECT_TRUE(line->stop());
    mgr->runStreamUpdates();
    EXPECT_EQ(line->flags(), WaveBankStream::kOpen);
    EXPECT_FALSE(line->stop());
    delete line;
}

// MA 0x00031e90 WaveBankStream::FadeTo, 0x00032320 UpdateFade: the fade
// lasts 0.5 s of game time whatever it is asked; the volume between is
// ftol(target + (start - target) * (0.5 - elapsed) / 0.5) times the master
// volume; at the end the volume is the target.
TEST_F(StreamFixture, FadeLastsHalfASecond) {
    WaveBankStream* line = open("\\Sound\\Voice\\line.wav");
    ASSERT_NE(line, nullptr);
    ASSERT_TRUE(line->play(true));
    mgr->publishStreamClock(10.0);
    EXPECT_FALSE(line->fadeTo(0x10000, 3.0f, false));
    ASSERT_TRUE(line->fadeTo(0xffff, 3.0f, false));
    mgr->runStreamUpdates();
    EXPECT_NE(line->flags() & WaveBankStream::kFading, 0u);
    EXPECT_EQ(line->fadeStart(), 10.0f);
    EXPECT_EQ(line->fadeEnd(), 10.5f);
    EXPECT_EQ(line->effectiveVolume(), 0); // the start: volume 0
    mgr->publishStreamClock(10.25);
    mgr->runStreamUpdates();
    // 65535 + (0 - 65535) * 0.25 / 0.5 = 32767.5 -> 32767; x 0x8000 / 0xffff
    const std::int32_t half = mulDiv(32767, 0x8000, 0xffff);
    EXPECT_EQ(line->effectiveVolume(), half);
    EXPECT_EQ(line->lastMillibels(), audio::volumeToMillibels(half));
    std::int32_t volume = 0;
    line->getVolume(&volume);
    EXPECT_EQ(volume, half); // the faded volume while fading
    mgr->runStreamUpdates(); // the same time: nothing
    mgr->publishStreamClock(10.5);
    mgr->runStreamUpdates();
    EXPECT_EQ(line->flags() & WaveBankStream::kFading, 0u);
    EXPECT_EQ(line->currentVolume(), 0xffff);
    EXPECT_EQ(line->effectiveVolume(), mulDiv(0xffff, 0x8000, 0xffff));

    // Fading to the volume it has does nothing; to silence when silent stops.
    ASSERT_TRUE(line->fadeTo(0xffff, 1.0f, false));
    EXPECT_EQ(line->flags() & WaveBankStream::kFadeRequested, 0u);
    // A fade to silence that stops the stream at the end.
    ASSERT_TRUE(line->fadeTo(0, 1.0f, true));
    mgr->publishStreamClock(11.0);
    mgr->runStreamUpdates();
    mgr->publishStreamClock(11.5);
    mgr->runStreamUpdates();
    EXPECT_EQ(line->currentVolume(), 0);
    EXPECT_NE(line->flags() & WaveBankStream::kStopRequested, 0u);
    // Nothing more is read; once the packets queued have played, it stops.
    const std::uint32_t remaining = line->remaining();
    render(48000);
    mgr->runStreamUpdates();
    EXPECT_EQ(line->flags(), WaveBankStream::kOpen);
    EXPECT_EQ(line->remaining(), remaining);
    delete line;
}

// MA 0x00031e90 FadeTo with no time: at once, the fade forgotten; and
// MA 0x00031fb0 SetMasterVolume, MA 0x00032020 Duck: the halving waits for
// the next update's dirty pass.
TEST_F(StreamFixture, ImmediateVolumeAndDuck) {
    WaveBankStream* line = open("\\Sound\\Voice\\line.wav");
    ASSERT_NE(line, nullptr);
    ASSERT_TRUE(line->play(true));
    ASSERT_TRUE(line->fadeTo(0x8000, 0.0f, false));
    EXPECT_EQ(line->currentVolume(), 0x8000);
    EXPECT_EQ(line->lastMillibels(), audio::volumeToMillibels(mulDiv(0x8000, 0x8000, 0xffff)));
    ASSERT_TRUE(line->setMasterVolume(0xffff));
    EXPECT_EQ(line->lastMillibels(), audio::volumeToMillibels(0x8000));
    EXPECT_FALSE(line->setMasterVolume(-1));
    // Duck through the manager: halved at the next update, and every update
    // after while ducked.
    mgr->duckAll();
    EXPECT_NE(line->flags() & (WaveBankStream::kDucked | WaveBankStream::kVolumeDirty), 0u);
    mgr->runStreamUpdates();
    EXPECT_EQ(line->lastMillibels(), audio::volumeToMillibels(0x8000 >> 1));
    mgr->unduckAll();
    mgr->runStreamUpdates();
    EXPECT_EQ(line->lastMillibels(), audio::volumeToMillibels(0x8000));
    EXPECT_EQ(line->flags() & WaveBankStream::kVolumeDirty, 0u);
    // SoundMgr::SetMasterVolume reaches the streams of the type.
    mgr->setMasterVolume(SoundMgr::kVolumeMusic, 0x4000);
    EXPECT_EQ(line->masterVolume(), 0x4000);
    delete line;
}

// MA 0x00032080 Pause and Update: the DirectSound stream paused at the next
// update; nothing is read while paused.
TEST_F(StreamFixture, Pause) {
    WaveBankStream* line = open("\\Sound\\Voice\\line.wav");
    ASSERT_NE(line, nullptr);
    EXPECT_FALSE(line->pause(true)); // not playing
    ASSERT_TRUE(line->play(false));
    EXPECT_TRUE(mgr->pauseAll(true, SoundMgr::kPauseStreams));
    EXPECT_FALSE(line->isPaused());
    mgr->runStreamUpdates();
    EXPECT_TRUE(line->isPaused());
    EXPECT_EQ(line->remaining(), kLineBytes);
    EXPECT_NE(mixer->getStatus(line->dsStream()) & audio::kStreamStatusPaused, 0u);
    ASSERT_TRUE(line->pause(false));
    mgr->runStreamUpdates();
    EXPECT_FALSE(line->isPaused());
    EXPECT_LT(line->remaining(), kLineBytes);
    delete line;
}

// The ASF header object's GUID, as a WMA file starts.
std::vector<std::byte> asfHeader() {
    return {std::byte{0x30}, std::byte{0x26}, std::byte{0xb2}, std::byte{0x75}, std::byte{0x8e}, std::byte{0x66},
            std::byte{0xcf}, std::byte{0x11}, std::byte{0xa6}, std::byte{0xd9}, std::byte{0x00}, std::byte{0xaa},
            std::byte{0x00}, std::byte{0x62}, std::byte{0xce}, std::byte{0x6c}};
}

// MA 0x0002ede0 CreateStream for a loose file: a file of the packages is
// not opened directly (CreateFileA finds no drive file), and a drive file is
// tried as a WAVEBank stream (which the port refuses without a format; the
// original reads through the null pointer CreateStream passes), then as a
// WMA stream, which wants an ASF file; and MA 0x00031000 IsAsfFile.
TEST_F(StreamFixture, LooseStreams) {
    auto discFiles = snd::filesWith({snd::effectsImage()}, {{"Sound/song.wma", asfHeader()},
                                                            {"Sound/riff.wav", snd::makeWave(kPcm16Mono22k, {})}});
    ASSERT_TRUE(discFiles);
    mgr->setFileManager(discFiles.get());
    SoundStream* stream = nullptr;
    EXPECT_FALSE(mgr->createStream("\\Sound\\riff.wav", 2, &stream)); // the package's
    EXPECT_FALSE(mgr->createStream("D:\\Sound\\riff.wav", 2, &stream));
    EXPECT_TRUE(mgr->streams().empty());
    ASSERT_TRUE(mgr->createStream("D:\\Sound\\song.wma", 2, &stream));
    EXPECT_EQ(mgr->streams().size(), 1u);
    EXPECT_FALSE(stream->update()); // no WMA decoder: the stream never plays
    delete stream;
    EXPECT_TRUE(mgr->streams().empty());
    mgr->setFileManager(files.get());

    std::vector<std::byte> asf = asfHeader();
    const MemoryFile asfFile(asf);
    EXPECT_TRUE(WMAStream::isAsfFile(&asfFile));
    asf[15] = std::byte{0};
    const MemoryFile notAsf(asf);
    EXPECT_FALSE(WMAStream::isAsfFile(&notAsf));

    // A WMA stream opens on an ASF file, but without a WMA decoder its
    // update fails and it never plays.
    WMAStream wma(mgr.get());
    asf[15] = std::byte{0x6c};
    ASSERT_TRUE(wma.open(std::make_shared<MemoryFile>(asf), 0, 0, nullptr));
    EXPECT_FALSE(wma.open(std::make_shared<MemoryFile>(asf), 0, 0, nullptr));
    EXPECT_TRUE(wma.play(false));
    EXPECT_FALSE(wma.update());
    EXPECT_FALSE(wma.isPlaying());
    EXPECT_TRUE(wma.fadeTo(0x1000, 1.0f, false));
    std::int32_t volume = 0;
    EXPECT_TRUE(wma.getVolume(&volume));
    EXPECT_EQ(volume, 0xffff);
    EXPECT_TRUE(wma.close());
}

// MA 0x0002e5e0 DestroyAllStreams and MA 0x0002f230 Shutdown: open streams
// are deleted, the pooled DirectSound streams released.
TEST_F(StreamFixture, ShutdownDestroysStreams) {
    ASSERT_NE(open("\\Sound\\Voice\\line.wav"), nullptr);
    ASSERT_NE(open("\\Music\\theme.wav"), nullptr);
    EXPECT_EQ(mgr->streams().size(), 2u);
    EXPECT_TRUE(mgr->shutdown());
    EXPECT_TRUE(mgr->streams().empty());
    EXPECT_EQ(mgr->dsStreamPoolSize(), 0u);
}

// MA 0x0002e6a0 StartStreamThread, 0x0002e630 StreamThreadProc: the thread
// feeds a stream on its own; Shutdown stops it.
TEST_F(StreamFixture, StreamThread) {
    SoundMgr threaded;
    threaded.setMixer(mixer);
    threaded.setFileManager(files.get());
    ASSERT_TRUE(threaded.init());
    EXPECT_TRUE(threaded.streamThreadRunning());
    ASSERT_TRUE(threaded.loadWaveBank("D:\\Audio\\Test.d1Bank"));
    SoundStream* stream = nullptr;
    ASSERT_TRUE(threaded.createStream("\\Sound\\Voice\\line.wav", 2, &stream));
    ASSERT_TRUE(stream->play(false));
    auto* line = static_cast<WaveBankStream*>(stream);
    for (int i = 0; i < 200; ++i) {
        threaded.lock();
        const bool submitted = (line->flags() & WaveBankStream::kSubmitted) != 0;
        threaded.unlock();
        if (submitted)
            break;
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    threaded.lock();
    EXPECT_NE(line->flags() & WaveBankStream::kSubmitted, 0u);
    threaded.unlock();
    EXPECT_TRUE(threaded.shutdown());
    EXPECT_FALSE(threaded.streamThreadRunning());
}

} // namespace
