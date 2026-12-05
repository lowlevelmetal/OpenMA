// Unit E02 on the retail data (docs/parity/E02-sound.md): the seven .d1Bank
// files through SoundMgr::LoadWaveBank, every SFX entry bound to a voice of
// the mixer (no output device), and the front end's music streamed. Gated on
// OPENMA_GAME_DATA.
#include "TestData.h"

#include "audio/D1Bank.h"
#include "audio/Mixer.h"
#include "core/Crc32.h"
#include "engine/sound/MulDiv.h"
#include "engine/sound/SoundMgr.h"
#include "engine/sound/SoundResource.h"
#include "engine/sound/SoundVoice.h"
#include "engine/sound/WaveBank.h"
#include "engine/sound/WaveBankStream.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"

#include <gtest/gtest.h>

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;

namespace {

// The banks in the order MAGame::LoadGlobalData (MA 0x000c8100) loads them,
// with the language banks after them.
const std::vector<std::pair<std::string, std::uint32_t>> kBanks = {
    {"D:\\Audio\\SFX.d1Bank", 148},        {"D:\\Audio\\SFX_English.d1Bank", 275},
    {"D:\\Audio\\Music.d1Bank", 11},       {"D:\\Audio\\MusicB.d1Bank", 7},
    {"D:\\Audio\\MusicC.d1Bank", 7},       {"D:\\Audio\\SFX_French.d1Bank", 275},
    {"D:\\Audio\\SFX_German.d1Bank", 275},
};

std::unique_ptr<vfs::FileManager> retailFiles() {
    const vfs::GameSource* source = test::gameSource();
    if (!source || !source->files)
        return nullptr;
    auto files = std::make_unique<vfs::FileManager>();
    files->mapDrive('D', source->files);
    // The effects image is in movies.mgf.
    if (!files->addPackage("D:\\movies.mgf"))
        return nullptr;
    return files;
}

// MA 0x0002f920 SoundMgr::LoadWaveBank on every bank: the entry counts, one
// resource per distinct name hash (the first bank to have a hash keeps it),
// every resident SFX entry with its data in the bank's resident block.
TEST(RetailSound, EveryBankLoads) {
    MA_REQUIRE_GAME_DATA();
    auto files = retailFiles();
    ASSERT_TRUE(files);
    SoundMgr mgr;
    mgr.setMixer(std::make_shared<audio::Mixer>());
    mgr.setFileManager(files.get());
    mgr.setStreamThreadEnabled(false);
    ASSERT_TRUE(mgr.init());
    std::set<std::uint32_t> hashes;
    for (const auto& [path, count] : kBanks) {
        SCOPED_TRACE(path);
        ASSERT_TRUE(mgr.loadWaveBank(path));
        const auto* bank = static_cast<const WaveBank*>(mgr.waveBanks().back());
        EXPECT_EQ(bank->entryCount(), count);
        for (const WaveBankEntry& e : bank->entries()) {
            hashes.insert(e.entry.nameHash);
            if (!e.entry.streamed()) {
                EXPECT_EQ(e.data.size(), e.entry.size);
                EXPECT_GE(e.data.data(), bank->residentBlock().data());
            }
        }
    }
    EXPECT_EQ(mgr.resourceCount(), hashes.size());
    EXPECT_TRUE(mgr.shutdown());
    EXPECT_EQ(mgr.resourceCount(), 0u);
}

// MA 0x00030d00 SoundVoice::BindResource on every SFX.d1Bank entry: each
// binds to a 2D voice and a 3D voice, its format as the audio map counts them
// (Xbox ADPCM mono: 128 at 22050 Hz, 2 at 11025 Hz, 18 at 2000 Hz), its
// duration size * 8000 / (4 * 1 * rate) ms and its data decoded to 64 frames
// per 36-byte block.
TEST(RetailSound, EverySfxEntryBindsToAVoice) {
    MA_REQUIRE_GAME_DATA();
    auto files = retailFiles();
    ASSERT_TRUE(files);
    SoundMgr mgr;
    mgr.setMixer(std::make_shared<audio::Mixer>());
    mgr.setFileManager(files.get());
    mgr.setStreamThreadEnabled(false);
    ASSERT_TRUE(mgr.init());
    ASSERT_TRUE(mgr.loadWaveBank("D:\\Audio\\SFX.d1Bank"));
    const auto* bank = static_cast<const WaveBank*>(mgr.waveBanks().back());
    std::map<std::uint32_t, int> rates;
    for (const WaveBankEntry& e : bank->entries()) {
        SoundResource* res = mgr.findResource(e.entry.nameHash);
        ASSERT_NE(res, nullptr);
        const audio::WaveFormat& f = *res->format();
        EXPECT_EQ(f.formatTag, audio::kFormatXboxAdpcm);
        EXPECT_EQ(f.channels, 1);
        ++rates[f.samplesPerSec];
        for (const std::int32_t type : {SoundMgr::kVoice2D, SoundMgr::kVoice3D}) {
            SoundVoice* voice = nullptr;
            ASSERT_TRUE(mgr.allocVoice(type, 1, &voice));
            ASSERT_TRUE(voice->bindResource(res));
            EXPECT_EQ(voice->durationMs(),
                      mulDiv(static_cast<std::int32_t>(res->size()), 8000, static_cast<std::int32_t>(4 * f.samplesPerSec)));
            EXPECT_NE(voice->flags() & SoundVoice::kAdpcm, 0u);
            voice->release();
        }
        const auto pcm = res->decoded(*res->format());
        ASSERT_TRUE(pcm);
        EXPECT_EQ(pcm->frames(), res->size() / 36 * 64);
    }
    EXPECT_EQ(rates[22050], 128);
    EXPECT_EQ(rates[11025], 2);
    EXPECT_EQ(rates[2000], 18);
}

// MA 0x0002ede0 SoundMgr::CreateStream and the WAVEBank stream on the front
// end's music (\Music\Wrapper.wav, 5.1 PCM at 48 kHz): packets of 86016
// bytes, four read and then submitted.
TEST(RetailSound, FrontEndMusicStreams) {
    MA_REQUIRE_GAME_DATA();
    auto files = retailFiles();
    ASSERT_TRUE(files);
    auto mixer = std::make_shared<audio::Mixer>();
    SoundMgr mgr;
    mgr.setMixer(mixer);
    mgr.setFileManager(files.get());
    mgr.setStreamThreadEnabled(false);
    ASSERT_TRUE(mgr.init());
    ASSERT_TRUE(mgr.loadWaveBank("D:\\Audio\\Music.d1Bank"));
    SoundStream* stream = nullptr;
    ASSERT_TRUE(mgr.createStream("\\Music\\Wrapper.wav", SoundMgr::kVolumeMusic, &stream));
    auto* music = static_cast<WaveBankStream*>(stream);
    EXPECT_EQ(music->packetSize(), 86016u);
    ASSERT_TRUE(music->fadeTo(0xffff, 0.5f, false));
    ASSERT_TRUE(music->play(true));
    mgr.runStreamUpdates();
    mgr.runStreamUpdates();
    for (int i = 0; i < 4; ++i)
        EXPECT_EQ(music->packet(i).status->load(), audio::kPacketPending);
    EXPECT_NE(mixer->getStatus(music->dsStream()) & audio::kStreamStatusPlaying, 0u);
    std::vector<float> out(4800 * 6);
    mixer->mix(out.data(), 4800, audio::OutputLayout::Surround51);
    delete stream;
}

} // namespace
