// Unit E02: SoundMgr, its voice pools and voices, sound resources and the
// wave banks on synthetic data (docs/parity/E02-sound.md). Each test names
// the original function whose rule it checks; reference values are worked
// from the rules by hand.
#include "SoundTestSupport.h"

#include "audio/Mixer.h"
#include "audio/Volume.h"
#include "core/Scalar.h"
#include "core/Transform.h"
#include "core/X87.h"
#include "engine/scene/Subject.h"
#include "engine/sound/MulDiv.h"
#include "engine/sound/SoundMgr.h"
#include "engine/sound/SoundResource.h"
#include "engine/sound/SoundVoice.h"
#include "engine/sound/WaveBank.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
namespace snd = ma::test::sound;

namespace {

const audio::WaveFormat kAdpcm22k = [] {
    audio::WaveFormat f;
    f.formatTag = audio::kFormatXboxAdpcm;
    f.channels = 1;
    f.samplesPerSec = 22050;
    f.avgBytesPerSec = 22050 * 36 / 64;
    f.blockAlign = 36;
    f.bitsPerSample = 4;
    f.cbSize = 2;
    return f;
}();
const audio::WaveFormat kPcm16Mono22k = audio::WaveFormat::pcm(1, 22050, 16);

// Counts what a Subject tells it.
struct Watcher : SceneObserver {
    int calls = 0;
    std::int32_t lastEvent = -1;
    bool notify(Subject*, std::int32_t event) override {
        ++calls;
        lastEvent = event;
        return true;
    }
};

// A sound manager on a synthetic disc: D:\Audio\Test.d1Bank with two
// resident entries (ADPCM and PCM) and a streamed one, the effects image
// and a loose WAV in the package.
struct SoundFixture : ::testing::Test {
    std::shared_ptr<audio::Mixer> mixer = std::make_shared<audio::Mixer>();
    std::unique_ptr<vfs::FileManager> files;
    std::unique_ptr<SoundMgr> mgr;

    void SetUp() override {
        std::vector<snd::BankEntry> entries;
        entries.push_back({"\\Sound\\Effects\\boom.wav", false, kAdpcm22k, snd::silentAdpcm(10)});
        entries.push_back({"\\Sound\\Effects\\click.wav", false, kPcm16Mono22k, snd::constantPcm16(441, 1000), 4, 8});
        entries.push_back({"\\Sound\\Voice\\line.wav", true, kPcm16Mono22k, snd::constantPcm16(30000, 500)});
        files = snd::filesWith({snd::effectsImage(),
                                {"\\Sound\\Loose\\loose.wav",
                                 snd::makeWave(kPcm16Mono22k, snd::constantPcm16(100, 7), true, 10, 50, 2)}},
                               {{"Audio/Test.d1Bank", snd::makeD1Bank(entries)}});
        ASSERT_TRUE(files);
        mgr = std::make_unique<SoundMgr>();
        mgr->setMixer(mixer);
        mgr->setFileManager(files.get());
        mgr->setStreamThreadEnabled(false);
    }
};

// MA 0x0002f9d0 SoundMgr::SoundMgr: the default master volumes and the
// listener's frame; nothing works before Init (no DirectSound).
TEST(SoundMgrBasics, ConstructorDefaults) {
    SoundMgr mgr;
    EXPECT_EQ(mgr.masterVolume(SoundMgr::kVolumeSfx), 0xc000);
    EXPECT_EQ(mgr.masterVolume(SoundMgr::kVolumeSpeech), 0xffff);
    EXPECT_EQ(mgr.masterVolume(SoundMgr::kVolumeMusic), 0x8000);
    EXPECT_EQ(mgr.masterVolume(7), 0); // MA 0x0002e6e0: 0 for a type never set
    EXPECT_EQ(mgr.listenerFront().z, 1.0f);
    EXPECT_EQ(mgr.listenerTop().y, 1.0f);
    EXPECT_EQ(mgr.distanceFactor(), 1.0f);
    EXPECT_EQ(mgr.rolloffFactor(), 1.0f);
    EXPECT_EQ(mgr.dopplerFactor(), 1.0f);
    EXPECT_EQ(mgr.unknown68(), 0x11u);
    EXPECT_EQ(mgr.directSound(), nullptr);
    EXPECT_FALSE(mgr.setDopplerFactor(0.33f));
    Vec3 p;
    EXPECT_FALSE(mgr.getListenerPosition(&p));
    SoundVoice* voice = nullptr;
    EXPECT_FALSE(mgr.playSample("x.wav", 0, 1, 1, &voice));
}

// MA 0x0002f4f0 SoundMgr::Init: fails (and shuts down) without DirectSound
// or without the effects image.
TEST(SoundMgrBasics, InitNeedsTheMixerAndTheEffectsImage) {
    SoundMgr noMixer;
    EXPECT_FALSE(noMixer.init());
    EXPECT_EQ(noMixer.directSound(), nullptr);

    auto files = snd::filesWith({}, {});
    ASSERT_TRUE(files);
    SoundMgr noImage;
    noImage.setMixer(std::make_shared<audio::Mixer>());
    noImage.setFileManager(files.get());
    noImage.setStreamThreadEnabled(false);
    EXPECT_FALSE(noImage.init());
    EXPECT_EQ(noImage.directSound(), nullptr);
    // Shutdown forgot the master volumes.
    EXPECT_EQ(noImage.masterVolume(SoundMgr::kVolumeSfx), 0);
}

// MA 0x0002f4f0 SoundMgr::Init, 0x0002e090 SetGlobalHeadroom, 0x0002d8e0
// CreateVoicePools: -6 dB (one 6 dB step) on the six speaker bins, the three
// pools with their buffers; the digital output only for surround or AC3 on
// a SCART, HDTV or S-Video pack.
TEST_F(SoundFixture, InitMakesThePools) {
    mgr->setXboxAudioConfig(0x10000, 1); // AC3, HDTV
    ASSERT_TRUE(mgr->init());
    EXPECT_TRUE(mgr->init()); // a second Init does nothing
    EXPECT_EQ(mgr->directSound(), mixer.get());
    EXPECT_EQ(mgr->globalHeadroom(), -6);
    for (std::uint32_t bin = 0; bin < 6; ++bin)
        EXPECT_EQ(mixer->mixBinHeadroom(bin), 1u) << bin;
    EXPECT_TRUE(mgr->digitalOutput());
    for (int i = 0; i < SoundMgr::kMixVoices; ++i)
        EXPECT_EQ(mgr->poolVoice(SoundMgr::kVoiceMix, i)->type(), SoundMgr::kVoiceMix);
    for (int i = 0; i < SoundMgr::k3DVoices; ++i)
        EXPECT_EQ(mgr->poolVoice(SoundMgr::kVoice3D, i)->type(), SoundMgr::kVoice3D);
    for (int i = 0; i < SoundMgr::k2DVoices; ++i)
        EXPECT_EQ(mgr->poolVoice(SoundMgr::kVoice2D, i)->type(), SoundMgr::kVoice2D);
    EXPECT_EQ(mgr->poolVoice(SoundMgr::kVoice2D, SoundMgr::k2DVoices), nullptr);
    EXPECT_NE(mgr->poolVoice(SoundMgr::kVoice2D, 0)->buffer(), 0u);
    EXPECT_FALSE(mgr->streamThreadRunning());

    SoundMgr stereo;
    stereo.setMixer(mixer);
    stereo.setFileManager(files.get());
    stereo.setStreamThreadEnabled(false);
    stereo.setXboxAudioConfig(0x10000, 6); // AC3 on the standard pack: no digital output
    ASSERT_TRUE(stereo.init());
    EXPECT_FALSE(stereo.digitalOutput());
}

// MA 0x0002e030 SoundMgr::SetDopplerFactor, 0x0002e090 SetGlobalHeadroom:
// the accepted ranges.
TEST_F(SoundFixture, DopplerAndHeadroomRanges) {
    ASSERT_TRUE(mgr->init());
    EXPECT_TRUE(mgr->setDopplerFactor(0.33f));
    EXPECT_EQ(mgr->dopplerFactor(), 0.33f);
    EXPECT_FALSE(mgr->setDopplerFactor(0.0f));
    EXPECT_FALSE(mgr->setDopplerFactor(10.0f));
    EXPECT_FALSE(mgr->setDopplerFactor(-1.0f));
    EXPECT_EQ(mgr->dopplerFactor(), 0.33f);
    EXPECT_TRUE(mgr->setGlobalHeadroom(-42));
    EXPECT_EQ(mgr->globalHeadroom(), -42);
    EXPECT_EQ(mixer->mixBinHeadroom(3), 7u);
    EXPECT_TRUE(mgr->setGlobalHeadroom(-11)); // -11 / -6 = 1 step
    EXPECT_EQ(mgr->globalHeadroom(), -6);
    EXPECT_FALSE(mgr->setGlobalHeadroom(-43));
    EXPECT_FALSE(mgr->setGlobalHeadroom(1));
}

// MA 0x0002de90, 0x0002df10, 0x0002df90: the listener (the orientation from
// the transform's direction/up form).
TEST_F(SoundFixture, Listener) {
    ASSERT_TRUE(mgr->init());
    const Vec3 position(1.0f, 2.0f, 3.0f);
    const Vec3 velocity(4.0f, 0.0f, -1.0f);
    EXPECT_TRUE(mgr->setListenerPosition(&position));
    EXPECT_TRUE(mgr->setListenerVelocity(&velocity));
    EXPECT_FALSE(mgr->setListenerPosition(nullptr));
    Transform t;
    t.setDirectionUp(Vec3(1.0f, 0.0f, 0.0f), Vec3(0.0f, 1.0f, 0.0f));
    EXPECT_TRUE(mgr->setListenerOrientation(t));
    Vec3 out;
    EXPECT_TRUE(mgr->getListenerPosition(&out));
    EXPECT_EQ(out.z, 3.0f);
    EXPECT_TRUE(mgr->getListenerVelocity(&out));
    EXPECT_EQ(out.x, 4.0f);
    EXPECT_EQ(mgr->listenerFront().x, 1.0f);
    EXPECT_EQ(mgr->listenerTop().y, 1.0f);
}

// MA 0x0002f920 SoundMgr::LoadWaveBank, 0x0002f7f0 RegisterBankEntry,
// 0x0002fd30 SoundResource::InitFromBankEntry, 0x00033040 WaveBank::Open,
// 0x00032f50 BuildIndex: every entry becomes a resource with one reference
// on the bank; resident entries point into the resident block.
TEST_F(SoundFixture, LoadWaveBankRegistersEveryEntry) {
    ASSERT_TRUE(mgr->init());
    EXPECT_FALSE(mgr->loadWaveBank("D:\\Audio\\Missing.d1Bank"));
    EXPECT_TRUE(mgr->waveBanks().empty()); // the failed bank was deleted
    ASSERT_TRUE(mgr->loadWaveBank("D:\\Audio\\Test.d1Bank"));
    ASSERT_EQ(mgr->waveBanks().size(), 1u);
    EXPECT_EQ(mgr->resourceCount(), 3u);
    auto* bank = static_cast<WaveBank*>(mgr->waveBanks().front());
    EXPECT_EQ(bank->entryCount(), 3u);
    EXPECT_EQ(bank->refCount(), 3u);
    EXPECT_EQ(bank->alignment(), 0x800u);
    EXPECT_EQ(bank->residentBlock().size(), 360u + 882u);
    const WaveBankEntry* boom = bank->findEntry("\\SOUND\\effects\\Boom.wav");
    ASSERT_NE(boom, nullptr);
    EXPECT_EQ(boom->data.data(), bank->residentBlock().data());
    const WaveBankEntry* click = bank->findEntry(crc32::hashStringNoCase("\\sound\\effects\\click.wav"));
    ASSERT_NE(click, nullptr);
    EXPECT_EQ(click->data.data(), bank->residentBlock().data() + 360);
    const WaveBankEntry* line = bank->findEntry("\\sound\\voice\\line.wav");
    ASSERT_NE(line, nullptr);
    EXPECT_TRUE(line->entry.streamed());
    EXPECT_TRUE(line->data.empty());

    SoundResource* res = mgr->findResource(crc32::hashStringNoCase("\\sound\\effects\\click.wav"));
    ASSERT_NE(res, nullptr);
    EXPECT_EQ(res->bank(), bank);
    EXPECT_EQ(res->size(), 882u);
    EXPECT_EQ(res->loopStart(), 4u);
    EXPECT_EQ(res->loopEnd(), 12u); // loop start + loop length
    EXPECT_EQ(res->format()->samplesPerSec, 22050u);
    EXPECT_EQ(mgr->findResource(0), nullptr);

    // A second load of the same bank: its entries already have resources.
    ASSERT_TRUE(mgr->loadWaveBank("D:\\Audio\\Test.d1Bank"));
    EXPECT_EQ(mgr->resourceCount(), 3u);
    EXPECT_EQ(static_cast<WaveBank*>(mgr->waveBanks().back())->refCount(), 0u);
}

// MA 0x0002f610 SoundMgr::PlaySample, 0x00030d00 SoundVoice::BindResource,
// 0x00030130 Play, 0x0002d880 EndFrameStats: a 2D voice with the entry
// bound, pending its first Play, the SFX master volume; its duration
// size * 8000 / (bits * channels * rate).
TEST_F(SoundFixture, PlaySampleBindsAVoice) {
    ASSERT_TRUE(mgr->init());
    ASSERT_TRUE(mgr->loadWaveBank("D:\\Audio\\Test.d1Bank"));
    SoundVoice* voice = nullptr;
    EXPECT_FALSE(mgr->playSample("\\sound\\effects\\boom.wav", 0, 0, 1, &voice)); // voice type 0
    EXPECT_FALSE(mgr->playSample("", 0, 1, 1, &voice));
    ASSERT_TRUE(mgr->playSample("\\sound\\effects\\boom.wav", SoundMgr::kVolumeSfx, SoundMgr::kVoice2D, 1, &voice));
    ASSERT_NE(voice, nullptr);
    EXPECT_EQ(voice->type(), SoundMgr::kVoice2D);
    EXPECT_EQ(voice->flags(), SoundVoice::kAllocated | SoundVoice::kPendingStart | SoundVoice::kAdpcm);
    EXPECT_EQ(voice->masterVolume(), 0xc000);
    EXPECT_EQ(voice->sampleRate(), 22050u);
    EXPECT_EQ(voice->durationMs(), mulDiv(360, 8000, 4 * 1 * 22050));
    EXPECT_EQ(voice->resource()->refCount(), 1);
    EXPECT_EQ(mgr->activeVoices().size(), 1u);
    EXPECT_EQ(mgr->highWaterMarks()[2], 1);
    // The volume: 0 (Reset) x 0xc000 -> table[0] = -10000 mB.
    EXPECT_EQ(voice->lastMillibels(), -10000);

    EXPECT_TRUE(voice->play());
    EXPECT_FALSE(voice->isPendingStart());
    EXPECT_TRUE(voice->isPlaying());
    EXPECT_EQ(mgr->plays2D(), 1);
    mgr->endFrameStats();
    EXPECT_EQ(mgr->plays2D(), 0);
    EXPECT_EQ(mgr->lastPlays2D(), 1);

    // The PCM entry has loop points: flag 0x200.
    SoundVoice* click = nullptr;
    ASSERT_TRUE(mgr->playSample("\\sound\\effects\\click.wav", 0, SoundMgr::kVoice3D, 1, &click));
    EXPECT_EQ(click->flags() & (SoundVoice::kLoopRegion | SoundVoice::kPcm),
              SoundVoice::kLoopRegion | SoundVoice::kPcm);
    EXPECT_TRUE(click->play());
    EXPECT_EQ(mgr->plays3D(), 1);
}

// MA 0x0002fed0 SoundResource::LoadFile, 0x0002fdf0 LoadFromWaveFile,
// 0x0002fbe0 LoadPCM, WaveFile 0x00033270-0x00033530: a path no bank has is
// loaded as a loose WAV from the game's files, the smpl loop with it, and
// registered under its hash.
TEST_F(SoundFixture, PlaySampleLoadsALooseWave) {
    ASSERT_TRUE(mgr->init());
    SoundVoice* voice = nullptr;
    EXPECT_FALSE(mgr->playSample("\\sound\\loose\\missing.wav", 0, 1, 1, &voice));
    EXPECT_EQ(mgr->resourceCount(), 0u);
    ASSERT_TRUE(mgr->playSample("\\Sound\\Loose\\loose.wav", 1, 1, 2, &voice));
    SoundResource* res = mgr->findResource(crc32::hashStringNoCase("\\sound\\loose\\loose.wav"));
    ASSERT_NE(res, nullptr);
    EXPECT_EQ(res->bank(), nullptr);
    EXPECT_EQ(res->size(), 200u);
    EXPECT_EQ(res->loopStart(), 10u);
    EXPECT_EQ(res->loopEnd(), 50u);
    EXPECT_EQ(res->loopCount(), 2u);
    EXPECT_EQ(res->nameHash(), crc32::hashStringNoCase("\\sound\\loose\\loose.wav"));
    EXPECT_EQ(voice->priority(), 2);
    EXPECT_EQ(voice->masterVolume(), 0xffff); // Speech
    // The data as read: 100 samples of 7.
    EXPECT_EQ(std::to_integer<int>(res->data()[0]), 7);
    EXPECT_EQ(std::to_integer<int>(res->data()[199]), 0);
}

// MA 0x0002dbc0 SoundMgr::Alloc2DVoice (and its twins): the high mark first,
// then the first free voice, then the first voice of no higher priority,
// whose holder is told it is released.
TEST_F(SoundFixture, VoiceAllocationAndStealing) {
    ASSERT_TRUE(mgr->init());
    std::vector<SoundVoice*> voices;
    for (int i = 0; i < SoundMgr::k2DVoices; ++i) {
        SoundVoice* v = nullptr;
        ASSERT_TRUE(mgr->allocVoice(SoundMgr::kVoice2D, 2, &v));
        EXPECT_EQ(v, mgr->poolVoice(SoundMgr::kVoice2D, i));
        voices.push_back(v);
    }
    EXPECT_EQ(mgr->highWaterMarks()[2], SoundMgr::k2DVoices);

    // Free voice 5: past the mark, the first free voice is taken and the
    // mark set to its index (not one past it).
    voices[5]->reset();
    SoundVoice* v = nullptr;
    ASSERT_TRUE(mgr->allocVoice(SoundMgr::kVoice2D, 2, &v));
    EXPECT_EQ(v, voices[5]);
    EXPECT_EQ(mgr->highWaterMarks()[2], SoundMgr::k2DVoices);

    // All taken at priority 2: a request of priority 1 finds none.
    EXPECT_FALSE(mgr->allocVoice(SoundMgr::kVoice2D, 1, &v));
    Watcher watcher;
    voices[0]->attachObserver(&watcher);
    voices[3]->setPriority(1);
    // Priority 1 steals the first voice whose priority is at most 1.
    ASSERT_TRUE(mgr->allocVoice(SoundMgr::kVoice2D, 1, &v));
    EXPECT_EQ(v, voices[3]);
    EXPECT_EQ(watcher.calls, 0);
    // Priority 2 steals voice 0, telling its holder.
    ASSERT_TRUE(mgr->allocVoice(SoundMgr::kVoice2D, 2, &v));
    EXPECT_EQ(v, voices[0]);
    EXPECT_EQ(watcher.calls, 1);
    EXPECT_EQ(watcher.lastEvent, 0);
    EXPECT_EQ(v->priority(), 2);
    EXPECT_EQ(v->flags(), SoundVoice::kAllocated);
    voices[0]->detachObserver(&watcher);

    EXPECT_FALSE(mgr->allocVoice(4, 1, &v)); // no such type
}

// MA 0x0002dab0 Alloc3DVoice and the high mark from the start: the voice at
// the mark when free, the mark moved on.
TEST_F(SoundFixture, HighWaterMarkOrder) {
    ASSERT_TRUE(mgr->init());
    SoundVoice* a = nullptr;
    SoundVoice* b = nullptr;
    ASSERT_TRUE(mgr->allocVoice(SoundMgr::kVoice3D, 1, &a));
    ASSERT_TRUE(mgr->allocVoice(SoundMgr::kVoice3D, 1, &b));
    EXPECT_EQ(a, mgr->poolVoice(SoundMgr::kVoice3D, 0));
    EXPECT_EQ(b, mgr->poolVoice(SoundMgr::kVoice3D, 1));
    EXPECT_EQ(mgr->highWaterMarks()[1], 2);
    // Voice 0 freed: the mark (2) is still free, so voice 2 comes next.
    a->reset();
    SoundVoice* c = nullptr;
    ASSERT_TRUE(mgr->allocVoice(SoundMgr::kVoice3D, 1, &c));
    EXPECT_EQ(c, mgr->poolVoice(SoundMgr::kVoice3D, 2));
    // MA 0x0002e2e0 SoundMgr::Update recomputes the marks: one past the last
    // allocated voice of each pool.
    EXPECT_TRUE(mgr->update());
    EXPECT_EQ(mgr->highWaterMarks()[1], 3);
    c->reset();
    EXPECT_TRUE(mgr->update());
    EXPECT_EQ(mgr->highWaterMarks()[1], 2);
}

// MA 0x00030610 SoundVoice::SetVolume, 0x00030690 SetMasterVolume,
// 0x00030ca0 Duck, 0x0002f730 SoundMgr::SetMasterVolume, 0x0002e4b0
// DuckAll, 0x0002e540 UnduckAll: volume x master / 0xffff, halved while
// ducked, through the game's millibel table.
TEST_F(SoundFixture, VoiceVolumeModel) {
    ASSERT_TRUE(mgr->init());
    ASSERT_TRUE(mgr->loadWaveBank("D:\\Audio\\Test.d1Bank"));
    SoundVoice* voice = nullptr;
    ASSERT_TRUE(mgr->playSample("\\sound\\effects\\boom.wav", SoundMgr::kVolumeSfx, 1, 1, &voice));
    EXPECT_FALSE(voice->setVolume(-1));
    EXPECT_FALSE(voice->setVolume(0x10000));
    ASSERT_TRUE(voice->setVolume(40000));
    EXPECT_EQ(voice->lastMillibels(), audio::volumeToMillibels(mulDiv(40000, 0xc000, 0xffff)));

    // A new master volume for SFX reaches the voice.
    mgr->setMasterVolume(SoundMgr::kVolumeSfx, 0x4000);
    EXPECT_EQ(voice->masterVolume(), 0x4000);
    EXPECT_EQ(voice->lastMillibels(), audio::volumeToMillibels(mulDiv(40000, 0x4000, 0xffff)));
    mgr->setMasterVolume(SoundMgr::kVolumeMusic, 0x1000); // another type: untouched
    EXPECT_EQ(voice->masterVolume(), 0x4000);

    // Ducking nests; the first duck halves, the last unduck restores.
    EXPECT_FALSE(mgr->duckAll()); // returns false, as the original
    EXPECT_FALSE(mgr->duckAll());
    EXPECT_EQ(mgr->duckCount(), 2);
    EXPECT_NE(voice->flags() & SoundVoice::kDucked, 0u);
    EXPECT_EQ(voice->lastMillibels(), audio::volumeToMillibels(mulDiv(40000, 0x4000, 0xffff) >> 1));
    EXPECT_TRUE(mgr->unduckAll());
    EXPECT_NE(voice->flags() & SoundVoice::kDucked, 0u);
    EXPECT_TRUE(mgr->unduckAll());
    EXPECT_EQ(voice->flags() & SoundVoice::kDucked, 0u);
    EXPECT_EQ(voice->lastMillibels(), audio::volumeToMillibels(mulDiv(40000, 0x4000, 0xffff)));
    EXPECT_FALSE(mgr->unduckAll());

    // A voice bound while ducked starts ducked.
    mgr->duckAll();
    SoundVoice* second = nullptr;
    ASSERT_TRUE(mgr->playSample("\\sound\\effects\\boom.wav", SoundMgr::kVolumeSfx, 1, 1, &second));
    EXPECT_NE(second->flags() & SoundVoice::kDucked, 0u);
}

// MA 0x00030a50 SoundVoice::UpdateManualAttenuation: the volume over the
// FastLength3 distance; silent beyond the maximum measured from the
// listener, full inside the minimum, unchanged for a range of 1 or less.
TEST(SoundVoiceAttenuation, ManualAttenuationRule) {
    const Vec3 listener(0.0f, 0.0f, 0.0f);
    const std::int32_t full = mulDiv(0xffff, 0xffff, 0xffff);
    // 10 units along x: FastLength3 = 10 * 0.9398f; past the minimum 2.
    const Vec3 at10(10.0f, 0.0f, 0.0f);
    const auto d = static_cast<float>(math::fastLength3(10.0f, 0.0f, 0.0f) - 2.0);
    const X87 range = 100.0 - 2.0;
    const std::int32_t expected = ftol32((range - static_cast<X87>(d)) * static_cast<X87>(full) / range);
    EXPECT_EQ(SoundVoice::attenuatedVolume(at10, listener, 2.0f, 100.0f, 0xffff, 0xffff), expected);
    EXPECT_LT(expected, full);
    // Inside the minimum: the full volume.
    EXPECT_EQ(SoundVoice::attenuatedVolume(Vec3(1.0f, 0.0f, 0.0f), listener, 2.0f, 100.0f, 0xffff, 0xffff), full);
    // Past the maximum (the distance minus the minimum compared with the
    // maximum): silent.
    EXPECT_EQ(SoundVoice::attenuatedVolume(Vec3(200.0f, 0.0f, 0.0f), listener, 2.0f, 100.0f, 0xffff, 0xffff), 0);
    // A range of 1: not faded.
    EXPECT_EQ(SoundVoice::attenuatedVolume(at10, listener, 2.0f, 3.0f, 0xffff, 0xffff), 0);
    EXPECT_EQ(SoundVoice::attenuatedVolume(Vec3(2.5f, 0.0f, 0.0f), listener, 2.0f, 3.0f, 0xffff, 0xffff), full);
    // With the master volume in it.
    EXPECT_EQ(SoundVoice::attenuatedVolume(Vec3(1.0f, 0.0f, 0.0f), listener, 2.0f, 100.0f, 0x8000, 0x8000),
              mulDiv(0x8000, 0x8000, 0xffff));
}

// MA 0x0002e2e0 SoundMgr::Update with MA 0x00030a50: a playing 2D voice with
// manual attenuation follows the listener; one that stopped after a
// release request is released.
TEST_F(SoundFixture, UpdateAttenuatesAndReleases) {
    ASSERT_TRUE(mgr->init());
    ASSERT_TRUE(mgr->loadWaveBank("D:\\Audio\\Test.d1Bank"));
    SoundVoice* voice = nullptr;
    ASSERT_TRUE(mgr->playSample("\\sound\\effects\\boom.wav", SoundMgr::kVolumeSfx, 1, 1, &voice));
    ASSERT_TRUE(voice->setVolume(0xffff));
    ASSERT_TRUE(voice->enableManualAttenuation());
    ASSERT_TRUE(voice->setMinDistance(1.0f));
    ASSERT_TRUE(voice->setMaxDistance(50.0f));
    ASSERT_TRUE(voice->setPosition(Vec3(20.0f, 0.0f, 0.0f)));
    voice->setLooping();
    ASSERT_TRUE(voice->play());
    EXPECT_TRUE(mgr->update());
    const Vec3 origin;
    EXPECT_EQ(voice->lastMillibels(), audio::volumeToMillibels(SoundVoice::attenuatedVolume(
                                          Vec3(20.0f, 0.0f, 0.0f), origin, 1.0f, 50.0f, 0xffff, 0xc000)));
    // SetVolume leaves the volume to the attenuation.
    const std::int32_t before = voice->lastMillibels();
    ASSERT_TRUE(voice->setVolume(0x100));
    EXPECT_EQ(voice->lastMillibels(), before);

    // Stopped with a release requested: released by Update.
    SoundVoice* other = nullptr;
    ASSERT_TRUE(mgr->playSample("\\sound\\effects\\click.wav", SoundMgr::kVolumeSfx, 1, 1, &other));
    other->setFlags(other->flags() | SoundVoice::kReleaseRequested);
    EXPECT_EQ(mgr->activeVoices().size(), 2u);
    EXPECT_TRUE(mgr->update());
    EXPECT_FALSE(other->isAllocated());
    EXPECT_EQ(mgr->activeVoices().size(), 1u);
    EXPECT_EQ(other->lastMillibels(), -10000);
}

// MA 0x00030340 SoundVoice::Release: before allocation only the request is
// marked; otherwise the holder is told, the voice leaves the active list,
// stops, gets the default distances and headroom back and is reset; the
// resource loses a reference.
TEST_F(SoundFixture, ReleaseResetsTheVoice) {
    ASSERT_TRUE(mgr->init());
    ASSERT_TRUE(mgr->loadWaveBank("D:\\Audio\\Test.d1Bank"));
    SoundVoice* idle = mgr->poolVoice(SoundMgr::kVoice2D, 100);
    EXPECT_TRUE(idle->release());
    EXPECT_EQ(idle->flags(), SoundVoice::kReleaseRequested);

    SoundVoice* voice = nullptr;
    ASSERT_TRUE(mgr->playSample("\\sound\\effects\\boom.wav", 0, SoundMgr::kVoice3D, 1, &voice));
    SoundResource* res = voice->resource();
    ASSERT_TRUE(voice->setMinDistance(3.0f));
    ASSERT_TRUE(voice->setMaxDistance(30.0f));
    ASSERT_TRUE(voice->set3DMode(2));
    EXPECT_FALSE(voice->set3DMode(3));
    voice->setLooping();
    ASSERT_TRUE(voice->play());
    Watcher watcher;
    voice->attachObserver(&watcher);
    EXPECT_TRUE(voice->release());
    EXPECT_EQ(watcher.calls, 1);
    EXPECT_FALSE(voice->isAllocated());
    EXPECT_FALSE(voice->isPlaying());
    EXPECT_EQ(voice->minDistance(), 1.0f);
    EXPECT_EQ(voice->maxDistance(), 1.0e9f);
    EXPECT_EQ(voice->mode3D(), 1);
    EXPECT_EQ(voice->resource(), nullptr);
    EXPECT_EQ(res->refCount(), 0);
    EXPECT_TRUE(mgr->activeVoices().empty());
    voice->detachObserver(&watcher);
}

// MA 0x00030740 SetOutputMixVoice (only into a mix voice), 0x000304f0
// SetMixBinLevels (2D only), 0x000304c0 SetHeadroom (0..10000), 0x00030c40
// Pause, 0x000301e0 Stop.
TEST_F(SoundFixture, VoiceControls) {
    ASSERT_TRUE(mgr->init());
    ASSERT_TRUE(mgr->loadWaveBank("D:\\Audio\\Test.d1Bank"));
    SoundVoice* mix = nullptr;
    ASSERT_TRUE(mgr->playSample(nullptr, 0, SoundMgr::kVoiceMix, 1, &mix));
    EXPECT_TRUE(mix->isPlaying()); // a mix voice always plays
    EXPECT_FALSE(mix->play());
    EXPECT_FALSE(mix->stop());
    SoundVoice* voice = nullptr;
    ASSERT_TRUE(mgr->playSample("\\sound\\effects\\boom.wav", 0, SoundMgr::kVoice3D, 1, &voice));
    SoundVoice* flat = nullptr;
    ASSERT_TRUE(mgr->playSample("\\sound\\effects\\click.wav", 0, SoundMgr::kVoice2D, 1, &flat));
    EXPECT_FALSE(voice->setOutputMixVoice(flat));
    EXPECT_TRUE(voice->setOutputMixVoice(mix));
    EXPECT_NE(voice->flags() & SoundVoice::kRoutedToMix, 0u);
    EXPECT_FALSE(voice->setMixBinLevels(1, 2, 3, 4, 5, 6));
    EXPECT_TRUE(flat->setMixBinLevels(0xffff, 0x8000, 0, 0x100, 0x200, 0x300));
    EXPECT_EQ(flat->mixBinLevel(1), 0x8000);
    EXPECT_EQ(flat->mixBinLevel(3), 0x100);
    EXPECT_FALSE(flat->setHeadroom(10001));
    EXPECT_FALSE(flat->setHeadroom(-1));
    EXPECT_TRUE(flat->setHeadroom(600));
    flat->setLooping();
    ASSERT_TRUE(flat->play());
    EXPECT_FALSE(flat->pause(false)); // not paused
    EXPECT_TRUE(flat->pause(true));
    EXPECT_TRUE(flat->isPaused());
    EXPECT_FALSE(flat->pause(true));
    EXPECT_TRUE(flat->pause(false));
    EXPECT_TRUE(flat->stop());
    EXPECT_NE(flat->flags() & SoundVoice::kStopIssued, 0u);
    EXPECT_TRUE(flat->stop()); // already stopped
    // PauseAll pauses the allocated active voices.
    ASSERT_TRUE(voice->play());
    EXPECT_TRUE(mgr->pauseAll(true, SoundMgr::kPauseVoices));
    EXPECT_TRUE(voice->isPaused());
    EXPECT_TRUE(mgr->pauseAll(false, SoundMgr::kPauseVoices));
    EXPECT_FALSE(voice->isPaused());
}

// MA 0x0002f230 SoundMgr::Shutdown, 0x0002e7f0 DestroyVoicePools,
// 0x0002e780 FreeAllResources, 0x0002e250 DestroyWaveBanks.
TEST_F(SoundFixture, ShutdownFreesEverything) {
    ASSERT_TRUE(mgr->init());
    ASSERT_TRUE(mgr->loadWaveBank("D:\\Audio\\Test.d1Bank"));
    SoundVoice* voice = nullptr;
    ASSERT_TRUE(mgr->playSample("\\Sound\\Loose\\loose.wav", 0, 1, 1, &voice));
    EXPECT_EQ(mgr->resourceCount(), 4u);
    EXPECT_TRUE(mgr->shutdown());
    EXPECT_EQ(mgr->directSound(), nullptr);
    EXPECT_EQ(mgr->resourceCount(), 0u);
    EXPECT_TRUE(mgr->waveBanks().empty());
    EXPECT_TRUE(mgr->activeVoices().empty());
    EXPECT_EQ(mgr->poolVoice(SoundMgr::kVoice2D, 0), nullptr);
    EXPECT_EQ(mixer->activeVoices(), 0);
}

// MA 0x00033360 WaveFile::Open and its readers on a file that is not RIFF.
TEST_F(SoundFixture, WaveFileRefusesOtherFiles) {
    ASSERT_TRUE(mgr->init());
    SoundResource res(mgr.get());
    EXPECT_FALSE(res.loadFile("\\Sound\\Images\\DsMinFX.bin"));
    EXPECT_FALSE(res.loadFile(nullptr));
    EXPECT_FALSE(res.loadFile(""));
}

} // namespace
