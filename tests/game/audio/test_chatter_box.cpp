// Unit G30: the ChatterBox, its event instances and samples on a synthetic
// sound database and a sound manager over a synthetic bank
// (docs/parity/G30-chatterbox.md). Each test names the original function
// whose rule it checks; reference values are worked from the rules by hand.
#include "audio/Mixer.h"
#include "core/Crc32.h"
#include "core/Random.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/sound/SoundMgr.h"
#include "engine/sound/SoundTestSupport.h"
#include "engine/sound/SoundVoice.h"
#include "game/audio/BlobShadowHandler.h"
#include "game/audio/ChatterBox.h"
#include "game/audio/ChatterObjEvent.h"
#include "game/audio/ChatterObjWav.h"
#include "game/audio/ChatterSample.h"
#include "game/audio/EventInstance.h"
#include "game/audio/MusicController.h"
#include "game/entity/MACorporal.h"
#include "game/world/World.h"
#include "game/world/WorldTestSupport.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::DBNode;
using engine::SoundMgr;
using engine::SoundVoice;
namespace snd = ma::test::sound;

namespace {

const audio::WaveFormat kPcm16Mono22k = audio::WaveFormat::pcm(1, 22050, 16);

// A ChatterBox over a sound manager with D:\Audio\Test.d1Bank (three
// resident waves) in a fresh World.
class ChatterTest : public ma::game::test::WorldTest {
protected:
    std::shared_ptr<audio::Mixer> mixer = std::make_shared<audio::Mixer>();
    std::unique_ptr<vfs::FileManager> files;
    std::unique_ptr<SoundMgr> sound;
    ChatterBox* chatter = nullptr;

    void SetUp() override {
        ma::game::test::WorldTest::SetUp();
        std::vector<snd::BankEntry> entries;
        for (const char* path : {"\\Sound\\Effects\\a.wav", "\\Sound\\Effects\\b.wav",
                                 "\\Sound\\Effects\\c.wav", "\\Sound\\Effects\\d.wav"})
            entries.push_back({path, false, kPcm16Mono22k, snd::constantPcm16(2205, 1000)});
        files = snd::filesWith({snd::effectsImage()}, {{"Audio/Test.d1Bank", snd::makeD1Bank(entries)}});
        ASSERT_TRUE(files);
        sound = std::make_unique<SoundMgr>();
        sound->setMixer(mixer);
        sound->setFileManager(files.get());
        sound->setStreamThreadEnabled(false);
        ASSERT_TRUE(sound->init());
        ASSERT_TRUE(sound->loadWaveBank("D:\\Audio\\Test.d1Bank"));
        ASSERT_TRUE(World::get().initSound(sound.get()));
        ASSERT_TRUE(ChatterBox::createInstance());
        chatter = ChatterBox::get();
        engine::gameTimer().reset(10.0);
    }
    void TearDown() override {
        ChatterBox::destroyInstance();
        ma::game::test::WorldTest::TearDown();
        sound.reset();
    }

    template <class T>
    T* node(const char* name, DBNode* parent) {
        auto* n = static_cast<T*>(chatter->database().createNode(T::staticClassId()));
        n->setDescription(name);
        if (parent != nullptr)
            n->attachTo(parent, true);
        return n;
    }
    ChatterObjWav* wav(const char* path, DBNode* parent) {
        ChatterObjWav* w = node<ChatterObjWav>("wave", parent);
        w->setPath(path);
        return w;
    }
    DBNode* makeRoot() {
        DBNode* root = node<ChatterObj>("SFX", nullptr);
        chatter->database().setRoot(root);
        return root;
    }
};

std::uint32_t hashOf(const char* name) {
    return crc32::hashName(name, true);
}

} // namespace

// MA 0x000d2140 BuildEventMap, MA 0x000d1f90 RegisterEvent, MA 0x000d1670
// HasEvent, MA 0x000d1620 GetEventName: every event of the tree by its name
// without case; the first of a name in the walk keeps it.
TEST_F(ChatterTest, EventMap) {
    DBNode* root = makeRoot();
    auto* first = node<ChatterObject2DEvent>("Dup", root);
    wav("\\Sound\\Effects\\a.wav", first);
    auto* folder = node<ChatterObj>("Folder", root);
    auto* nested = node<ChatterObject3DEvent>("Nested", folder);
    node<ChatterObject3DEvent>("Dup", root);
    chatter->buildEventMap();
    EXPECT_EQ(chatter->eventCount(), 2u);
    EXPECT_EQ(chatter->findEvent(hashOf("dup")), first);
    EXPECT_EQ(chatter->findEvent(hashOf("NESTED")), nested);
    EXPECT_TRUE(chatter->hasEvent("nested"));
    EXPECT_FALSE(chatter->hasEvent("Folder")); // not an event
    EXPECT_STREQ(chatter->eventName(hashOf("Dup")), "Dup");
    EXPECT_STREQ(chatter->eventName(12345), "");
}

// MA 0x000d1410 / 0x000d14c0: "<none>" first, then the events (each root
// child's subtree post-order, the root last), through slot 2 (A) or 1 (B).
TEST_F(ChatterTest, EnumEventNames) {
    struct Sink : EventChoiceSink {
        std::vector<std::string> names;
        int slot1 = 0, slot2 = 0;
        void addChoice1(std::uintptr_t, const char* name, std::uint32_t) override {
            names.emplace_back(name);
            ++slot1;
        }
        void addChoice2(std::uintptr_t, const char* name, std::uint32_t) override {
            names.emplace_back(name);
            ++slot2;
        }
    };
    DBNode* root = makeRoot();
    auto* outer = node<ChatterObjEvent>("Outer", root);
    node<ChatterObjEvent>("Inner", outer);
    node<ChatterObj>("NotEvent", root);
    node<ChatterObjEvent>("Last", root);
    Sink a;
    chatter->enumEventNamesA(a, 0, true);
    EXPECT_EQ(a.names, (std::vector<std::string>{"<none>", "Inner", "Outer", "Last"}));
    EXPECT_EQ(a.slot2, 4);
    Sink b;
    chatter->enumEventNamesB(b, 0, false);
    EXPECT_EQ(b.names, (std::vector<std::string>{"Inner", "Outer", "Last"}));
    EXPECT_EQ(b.slot1, 3);
}

// MA 0x000d1220 Path::StripLastDirectory, MA 0x000d2310 LocalizeWavPaths and
// MA 0x000d2240 LocalizeWavCallback: a localized wave moves to the
// language's folder; others stay.
TEST_F(ChatterTest, Localization) {
    EXPECT_EQ(stripLastDirectory("\\Sound\\Voice\\English\\"), "\\Sound\\Voice\\");
    EXPECT_EQ(stripLastDirectory("\\a\\b"), "\\a\\");
    EXPECT_EQ(stripLastDirectory(""), "\\");
    EXPECT_EQ(stripLastDirectory("abc\\"), "abc");

    DBNode* root = makeRoot();
    auto* e = node<ChatterObjEvent>("VO", root);
    ChatterObjWav* voice = wav("\\Sound\\Voice\\English\\M06V01.wav", e);
    voice->setLocalized(true);
    ChatterObjWav* effect = wav("\\Sound\\Effects\\a.wav", e);
    EXPECT_TRUE(chatter->localizeWavPaths(4)); // French
    EXPECT_EQ(voice->path(), "\\Sound\\Voice\\French\\M06V01.wav");
    EXPECT_EQ(effect->path(), "\\Sound\\Effects\\a.wav");
    chatter->localizeWavPaths(3);
    EXPECT_EQ(voice->path(), "\\Sound\\Voice\\German\\M06V01.wav");
    chatter->localizeWavPaths(9); // out of range: "Undefined"
    EXPECT_EQ(voice->path(), "\\Sound\\Voice\\Undefined\\M06V01.wav");
}

// MA 0x00182de0 GetVoiceTypeForEvent: by the exact class.
TEST_F(ChatterTest, VoiceTypes) {
    ChatterObject3DMixEvent mix;
    ChatterObject3DEvent e3;
    ChatterObject2DEvent e2;
    ChatterObjectMusicEvent music;
    ChatterObjEvent generic;
    EXPECT_EQ(ChatterBox::voiceTypeForEvent(&mix), 3);
    EXPECT_EQ(ChatterBox::voiceTypeForEvent(&e3), 2);
    EXPECT_EQ(ChatterBox::voiceTypeForEvent(&e2), 1);
    EXPECT_EQ(ChatterBox::voiceTypeForEvent(&music), 1);
    EXPECT_EQ(ChatterBox::voiceTypeForEvent(&generic), 1);
}

// MA 0x000d2060 PlayEvent, MA 0x000d1da0 PlayEventObject, MA 0x000d1ae0
// NewInstanceForOwner, MA 0x00183cc0 / 0x00183750 / 0x001832a0 (the waves
// played at once), MA 0x000d13a0 Update, MA 0x00183880 EventInstance::Update,
// MA 0x00182ca0 Start: a 2D event plays its waves on 2D voices with the
// event's volume, headroom and speaker levels; they start on the next update;
// the instance ends when they stop.
TEST_F(ChatterTest, PlayA2DEvent) {
    DBNode* root = makeRoot();
    auto* click = node<ChatterObject2DEvent>("UI-Click", root);
    click->setLevels(100.0f, 50.0f, 0.0f, 10.0f, 20.0f);
    click->setPriority(ChatterObjEvent::kPriorityHigh);
    wav("\\Sound\\Effects\\a.wav", click);
    wav("\\Sound\\Effects\\b.wav", click);
    chatter->buildEventMap();

    EXPECT_EQ(chatter->playEvent("nothing", nullptr, false), 0u);
    EXPECT_EQ(chatter->nextHandle(), 1u);
    const std::uint32_t handle = chatter->playEvent("ui-click", nullptr, false);
    EXPECT_EQ(handle, 1u);
    EXPECT_EQ(chatter->nextHandle(), 2u);
    ASSERT_EQ(chatter->instances().size(), 1u);
    EventInstance* instance = chatter->instances()[0];
    EXPECT_EQ(instance->handle(), 1u);
    EXPECT_EQ(instance->startTime(), 10.0f);
    EXPECT_TRUE(chatter->isEventPlaying(1));
    ASSERT_EQ(instance->samples().size(), 2u);
    for (ChatterSample* s : instance->samples()) {
        SoundVoice* v = s->voice();
        ASSERT_NE(v, nullptr);
        EXPECT_EQ(v->type(), SoundMgr::kVoice2D);
        EXPECT_EQ(v->priority(), ChatterObjEvent::kPriorityHigh);
        EXPECT_EQ(v->volume(), 65534);
        EXPECT_EQ(s->volume(), 65534);
        EXPECT_EQ(v->masterVolume(), sound->masterVolume(SoundMgr::kVolumeSfx));
        EXPECT_EQ(v->mixBinLevel(0), 65534); // left
        EXPECT_EQ(v->mixBinLevel(1), 32767); // right
        EXPECT_EQ(v->mixBinLevel(2), 0);     // centre
        EXPECT_EQ(v->mixBinLevel(3), 0);     // LFE
        EXPECT_EQ(v->mixBinLevel(4), 6553);  // back left
        EXPECT_EQ(v->mixBinLevel(5), 13106); // back right
        EXPECT_TRUE(v->isPendingStart());
        EXPECT_FALSE(s->started());
        EXPECT_FALSE(v->isPlaying());
    }
    EXPECT_EQ(instance->samples()[0]->wav()->path(), "\\Sound\\Effects\\a.wav");

    chatter->update();
    ASSERT_EQ(chatter->instances().size(), 1u);
    for (ChatterSample* s : instance->samples()) {
        EXPECT_TRUE(s->started());
        EXPECT_TRUE(s->voice()->isPlaying());
    }
    chatter->update(); // still playing
    ASSERT_EQ(instance->samples().size(), 2u);

    // MA 0x000d1290 StopEvent stops the voices; the next update ends the
    // samples and the instance.
    chatter->stopEvent(handle);
    chatter->update();
    EXPECT_TRUE(chatter->instances().empty());
    EXPECT_FALSE(chatter->isEventPlaying(handle));
}

// MA 0x001832a0 PlayWav: the voice kind comes from the event the instance
// plays, the speaker levels (MA 0x0017f570 GetMixLevels) from the wave's own
// event whatever its kind: a 3D event nested in a 2D event gives its cones,
// outside volume and factors (the floats at +0x64..+0x74) as the levels; a
// generic event gets the 2D defaults (OpenMA: the original reads past it).
TEST_F(ChatterTest, LevelsOfANested3DEvent) {
    DBNode* root = makeRoot();
    auto* outer = node<ChatterObject2DEvent>("Outer", root);
    auto* inner = node<ChatterObject3DEvent>("Inner", outer);
    Chatter3DParameters& p = inner->parameters();
    p.insideCone = 50.0f;
    p.outsideCone = 25.0f;
    p.outsideVolume = 100.0f;
    p.distanceFactor = 10.0f;
    p.dopplerFactor = 20.0f;
    wav("\\Sound\\Effects\\a.wav", inner);
    auto* generic = node<ChatterObjEvent>("Generic", outer);
    wav("\\Sound\\Effects\\b.wav", generic);
    chatter->buildEventMap();

    ASSERT_NE(chatter->playEvent("Outer", nullptr, false), 0u);
    ASSERT_EQ(chatter->instances().size(), 1u);
    const EventInstance* instance = chatter->instances()[0];
    ASSERT_EQ(instance->samples().size(), 2u);
    const SoundVoice* v = instance->samples()[0]->voice();
    ASSERT_NE(v, nullptr);
    EXPECT_EQ(v->type(), SoundMgr::kVoice2D); // the instance's event is a 2D event
    EXPECT_EQ(v->mixBinLevel(0), 32767);      // inside cone 50
    EXPECT_EQ(v->mixBinLevel(1), 16383);      // outside cone 25
    EXPECT_EQ(v->mixBinLevel(2), 65534);      // outside volume 100
    EXPECT_EQ(v->mixBinLevel(3), 0);
    EXPECT_EQ(v->mixBinLevel(4), 6553);  // distance factor 10
    EXPECT_EQ(v->mixBinLevel(5), 13106); // doppler factor 20
    const SoundVoice* g = instance->samples()[1]->voice();
    ASSERT_NE(g, nullptr);
    for (int bin : {0, 1, 2, 4, 5})
        EXPECT_EQ(g->mixBinLevel(bin), 65534) << bin;
}

// MA 0x000d1da0: handles count up from 1 (one per PlayEvent, also for an
// event without waves).
TEST_F(ChatterTest, HandlesCountUp) {
    DBNode* root = makeRoot();
    node<ChatterObject2DEvent>("Silent", root);
    chatter->buildEventMap();
    EXPECT_EQ(chatter->playEvent("Silent", nullptr, false), 1u);
    EXPECT_EQ(chatter->playEvent("Silent", nullptr, false), 2u);
    // An event without waves ends at its first update.
    chatter->update();
    EXPECT_TRUE(chatter->instances().empty());
}

// MA 0x000d1da0 with walk: an instance for every event below the event
// (post-order) and for the event, all under one handle.
TEST_F(ChatterTest, PlayEventWalk) {
    DBNode* root = makeRoot();
    auto* outer = node<ChatterObject2DEvent>("Outer", root);
    auto* inner = node<ChatterObject2DEvent>("Inner", outer);
    wav("\\Sound\\Effects\\a.wav", inner);
    chatter->buildEventMap();
    const std::uint32_t handle = chatter->playEvent("Outer", nullptr, true);
    ASSERT_EQ(chatter->instances().size(), 2u);
    EXPECT_EQ(chatter->instances()[0]->event(), inner);
    EXPECT_EQ(chatter->instances()[1]->event(), outer);
    EXPECT_EQ(chatter->instances()[0]->handle(), handle);
    EXPECT_EQ(chatter->instances()[1]->handle(), handle);
    // The outer instance starts the nested event too (StartChildren).
    EXPECT_EQ(chatter->instances()[1]->samples().size(), 1u);
}

// MA 0x00183750 StartChildren with Random Select: one wave or event picked
// with the shared rand() stream, rand() % count.
TEST_F(ChatterTest, RandomSelect) {
    DBNode* root = makeRoot();
    auto* pick = node<ChatterObject2DEvent>("Pick", root);
    pick->setRandomSelect(true);
    wav("\\Sound\\Effects\\a.wav", pick);
    node<ChatterObj>("not counted", pick);
    wav("\\Sound\\Effects\\b.wav", pick);
    wav("\\Sound\\Effects\\c.wav", pick);
    chatter->buildEventMap();
    const char* paths[] = {"\\Sound\\Effects\\a.wav", "\\Sound\\Effects\\b.wav", "\\Sound\\Effects\\c.wav"};
    crtRand().seed(1);
    CrtRand reference;
    for (int round = 0; round < 6; ++round) {
        chatter->stopAll();
        chatter->playEvent("Pick", nullptr, false);
        const int expected = reference.next() % 3;
        ASSERT_EQ(chatter->instances().size(), 1u);
        ASSERT_EQ(chatter->instances()[0]->samples().size(), 1u) << round;
        EXPECT_EQ(chatter->instances()[0]->samples()[0]->wav()->path(), paths[expected]) << round;
    }
    EXPECT_EQ(crtRand().state(), reference.state());
}

// MA 0x00183880: a wave waits for its Start Time; when a wave ends, its own
// wave children start (sequencing).
TEST_F(ChatterTest, StartTimeAndSequencing) {
    DBNode* root = makeRoot();
    auto* seq = node<ChatterObject2DEvent>("Seq", root);
    ChatterObjWav* first = wav("\\Sound\\Effects\\a.wav", seq);
    first->setStartTime(0.5f);
    wav("\\Sound\\Effects\\b.wav", first); // played when the first ends
    chatter->buildEventMap();
    chatter->playEvent("Seq", nullptr, false);
    EventInstance* instance = chatter->instances()[0];
    ASSERT_EQ(instance->samples().size(), 1u);
    ChatterSample* sample = instance->samples()[0];
    EXPECT_EQ(sample->startDelay(), 0.5f);

    engine::gameTimer().reset(10.25);
    chatter->update();
    EXPECT_FALSE(sample->started());
    engine::gameTimer().reset(10.5);
    chatter->update();
    EXPECT_TRUE(sample->started());
    EXPECT_TRUE(sample->voice()->isPlaying());

    sample->voice()->stop();
    chatter->update();
    // The first sample is gone and its child plays in its place (started in
    // the same walk: appended and visited, but its start frame is the next).
    ASSERT_EQ(chatter->instances().size(), 1u);
    ASSERT_EQ(instance->samples().size(), 1u);
    EXPECT_EQ(instance->samples()[0]->wav()->path(), "\\Sound\\Effects\\b.wav");
}

// MA 0x00183880: an Auto Mute event ducks every other sound while it plays.
TEST_F(ChatterTest, AutoMute) {
    DBNode* root = makeRoot();
    auto* mute = node<ChatterObject2DEvent>("Mute", root);
    mute->setAutoMute(true);
    wav("\\Sound\\Effects\\a.wav", mute);
    chatter->buildEventMap();
    chatter->playEvent("Mute", nullptr, false);
    chatter->update();
    EXPECT_EQ(sound->duckCount(), 1);
    SoundVoice* v = chatter->instances()[0]->samples()[0]->voice();
    EXPECT_EQ(v->flags() & SoundVoice::kDucked, 0u); // the event itself is not ducked
    v->stop();
    chatter->update();
    EXPECT_EQ(sound->duckCount(), 0);
    EXPECT_TRUE(chatter->instances().empty());
}

// MA 0x00183880: the maximum duration ends the instance (game time as a
// double minus the float start, strictly greater).
TEST_F(ChatterTest, MaximumDuration) {
    DBNode* root = makeRoot();
    auto* e = node<ChatterObject2DEvent>("Short", root);
    e->setMaxDuration(1.0f);
    wav("\\Sound\\Effects\\a.wav", e);
    chatter->buildEventMap();
    chatter->playEvent("Short", nullptr, false);
    chatter->update();
    engine::gameTimer().reset(11.0); // exactly 1 s: not over
    chatter->update();
    EXPECT_EQ(chatter->instances().size(), 1u);
    engine::gameTimer().reset(11.001);
    chatter->update();
    EXPECT_TRUE(chatter->instances().empty());
}

// MA 0x000d12c0 SetEventVolumeScale, MA 0x00182e50, MA 0x00182d30: the
// voice's current volume scaled, ftol, clamped.
TEST_F(ChatterTest, VolumeScale) {
    DBNode* root = makeRoot();
    auto* e = node<ChatterObject2DEvent>("Step", root);
    wav("\\Sound\\Effects\\a.wav", e);
    chatter->buildEventMap();
    const std::uint32_t handle = chatter->playEvent("Step", nullptr, false);
    SoundVoice* v = chatter->instances()[0]->samples()[0]->voice();
    chatter->setEventVolumeScale(handle, 0.6352f);
    EXPECT_EQ(v->volume(), 41627);                 // ftol(65534 * 0.63520002) = ftol(41627.198)
    chatter->setEventVolumeScale(handle, 0.6352f); // compounds: the current volume is scaled
    EXPECT_EQ(v->volume(), 26441);                 // ftol(41627 * 0.63520002) = ftol(26441.47)
    chatter->setEventVolumeScale(handle, 4.0f);    // clamped
    EXPECT_EQ(v->volume(), 0xffff);
    chatter->setEventVolumeScale(handle, -1.0f);
    EXPECT_EQ(v->volume(), 0);
}

// MA 0x00183c20 / 0x000d1bd0 / 0x000d20d0 PlayEventAt: a 3D event at a
// position; its voices get the event's distances and the position on the
// next update.
TEST_F(ChatterTest, PlayA3DEventAtAPosition) {
    DBNode* root = makeRoot();
    auto* boom = node<ChatterObject3DEvent>("Boom", root);
    boom->setMaxDistance(200.0f);
    boom->setMinDistance(5.0f);
    boom->setHeadroom(-3.0f);
    wav("\\Sound\\Effects\\c.wav", boom);
    chatter->buildEventMap();
    const Vec3 at{1.0f, 2.0f, 3.0f};
    chatter->playEventAt("BOOM", at, false);
    EventInstance* instance = chatter->instances()[0];
    EXPECT_EQ(instance->position().x, 1.0f);
    SoundVoice* v = instance->samples()[0]->voice();
    ASSERT_NE(v, nullptr);
    EXPECT_EQ(v->type(), SoundMgr::kVoice3D);
    EXPECT_EQ(v->maxDistance(), 200.0f);
    EXPECT_EQ(v->minDistance(), 5.0f);
    chatter->update();
    EXPECT_EQ(v->position().x, 1.0f);
    EXPECT_EQ(v->position().y, 2.0f);
    EXPECT_EQ(v->position().z, 3.0f);
}

// MA 0x00183880: an owner entity is followed by UID; when it is gone the
// sample is stopped and ends.
TEST_F(ChatterTest, OwnerFollowedAndLost) {
    DBNode* root = makeRoot();
    auto* e = node<ChatterObject3DEvent>("Engine", root);
    wav("\\Sound\\Effects\\a.wav", e);
    chatter->buildEventMap();
    engine::MoeEntityLibrary library;
    World::get().setLevelLibrary(&library);
    MACorporal tpl;
    engine::MoeEntity* owner = library.cloneEntity(tpl);
    ASSERT_NE(owner, nullptr);
    ASSERT_NE(asCorporal(owner), nullptr);
    chatter->playEvent("Engine", owner, false);
    EventInstance* instance = chatter->instances()[0];
    EXPECT_EQ(instance->ownerUid(), owner->uid());
    chatter->update();
    SoundVoice* v = instance->samples()[0]->voice();
    EXPECT_TRUE(v->isPlaying());
    const Vec3 p = asCorporal(owner)->position();
    EXPECT_EQ(v->position().x, p.x);
    EXPECT_EQ(v->position().z, p.z);

    library.destroyEntity(*owner);
    chatter->update(); // stopped, visited again, ended
    EXPECT_TRUE(chatter->instances().empty());
    World::get().setLevelLibrary(nullptr);
}

// MA 0x001832a0: a sound of an event below a 3D Mix event plays on a 2D voice
// routed into its owner's mix voice (+0xc4), made the first time with the
// mix event's distances and volume; the mix voice follows the owner.
TEST_F(ChatterTest, MixVoiceRouting) {
    DBNode* root = makeRoot();
    auto* mix = node<ChatterObject3DMixEvent>("Mech", root);
    mix->setMaxDistance(150.0f);
    mix->setMinDistance(8.0f);
    mix->setMaxVolume(50.0f);
    auto* step = node<ChatterObject2DEvent>("Mech-Step", mix);
    wav("\\Sound\\Effects\\d.wav", step);
    chatter->buildEventMap();
    engine::MoeEntityLibrary library;
    World::get().setLevelLibrary(&library);
    MACorporal tpl;
    engine::MoeEntity* owner = library.cloneEntity(tpl);
    MACorporal* corporal = asCorporal(owner);
    ASSERT_NE(corporal, nullptr);
    EXPECT_EQ(corporal->mixVoice(), nullptr);

    chatter->playEvent("Mech-Step", owner, false);
    SoundVoice* mixVoice = corporal->mixVoice();
    ASSERT_NE(mixVoice, nullptr);
    EXPECT_EQ(mixVoice->type(), SoundMgr::kVoiceMix);
    EXPECT_EQ(mixVoice->priority(), ChatterObjEvent::kPriorityDedicated);
    EXPECT_EQ(mixVoice->maxDistance(), 150.0f);
    EXPECT_EQ(mixVoice->minDistance(), 8.0f);
    EXPECT_EQ(mixVoice->volume(), 32767);
    EXPECT_EQ(mixVoice->mode3D(), 1); // not a player's vehicle
    SoundVoice* v = chatter->instances()[0]->samples()[0]->voice();
    EXPECT_EQ(v->type(), SoundMgr::kVoice2D);
    EXPECT_NE(v->flags() & SoundVoice::kRoutedToMix, 0u);
    EXPECT_EQ(v->volume(), 65534);

    // A second sound reuses the owner's mix voice.
    chatter->playEvent("Mech-Step", owner, false);
    EXPECT_EQ(corporal->mixVoice(), mixVoice);

    chatter->update();
    const Vec3 p = corporal->position();
    EXPECT_EQ(mixVoice->position().x, p.x);
    EXPECT_EQ(mixVoice->position().y, p.y);
    chatter->stopAll();
    library.destroyEntity(*owner); // releases the mix voice (MACorporal's OnRemove)
    World::get().setLevelLibrary(nullptr);
}

// MA 0x00181480 MusicController::MusicController, MA 0x00181670 SwitchTo:
// "%cLevel%d" by theme, the minimum play time by level.
TEST_F(ChatterTest, MusicSwitch) {
    DBNode* root = makeRoot();
    for (const char* name : {"GLevel1", "GLevel2", "ALevel3", "WLevel1"})
        node<ChatterObjectMusicEvent>(name, root);
    chatter->buildEventMap();
    MusicController music;
    EXPECT_EQ(music.radius(), 400.0f);
    EXPECT_TRUE(music.dynamic());
    EXPECT_TRUE(music.enabled());
    EXPECT_EQ(music.level(), 0);
    EXPECT_EQ(music.currentTheme(), -1);
    EXPECT_EQ(music.theme(), -1);

    engine::gameTimer().reset(100.0);
    EXPECT_TRUE(music.switchTo(0, 0)); // GLevel1
    EXPECT_NE(music.handle(), 0u);
    EXPECT_EQ(music.minimumPlayMs(), 5000u);
    EXPECT_EQ(music.switchTimeMs(), 100000u);
    EXPECT_FALSE(music.switchTo(0, 0)); // the same
    EXPECT_FALSE(music.switchTo(1, 0)); // too soon
    engine::gameTimer().reset(105.0);
    EXPECT_TRUE(music.switchTo(2, 1)); // ALevel3
    EXPECT_EQ(music.minimumPlayMs(), 30000u);
    EXPECT_EQ(music.level(), 2);
    EXPECT_EQ(music.currentTheme(), 1);
    ASSERT_FALSE(chatter->instances().empty());
    EXPECT_EQ(chatter->instances().back()->event()->description(), "ALevel3");
    engine::gameTimer().reset(135.0);
    EXPECT_TRUE(music.switchTo(0, 2)); // WLevel1
    EXPECT_EQ(chatter->instances().back()->event()->description(), "WLevel1");

    // MA 0x001817c0 Update: disabled, the music stops.
    music.setEnabled(false);
    music.update();
    EXPECT_EQ(music.handle(), 0u);
}

// MA 0x00181730 ComputeThreatLevel: no local player (G03 pending), level 0.
TEST_F(ChatterTest, ThreatLevelWithoutPlayer) {
    MusicController music;
    std::vector<void*> none;
    EXPECT_EQ(music.computeThreatLevel(none), 0);
    EXPECT_EQ(music.gatherNearbyObjects(none), 0);
}

// MA 0x00116a20 (BlobShadowHandler::ShadowOrigin): raised by 0.8 * top and
// moved along the light by that much.
TEST(BlobShadowHandler, ShadowOrigin) {
    const Vec3 o = BlobShadowHandler::shadowOrigin(Vec3{10.0f, 2.0f, -4.0f}, 5.0f, Vec3{0.5f, -1.0f, 0.25f});
    // h = 5 * 0.80000001 = 4.0000000596; x = 10 + 2.0000000298 -> 12;
    // y = (2 + 4.0000000596) + (float)(-4.0000000596) -> 2; z = -4 + 1 -> -3.
    EXPECT_EQ(o.x, 12.0f);
    EXPECT_EQ(o.y, 2.0f);
    EXPECT_EQ(o.z, -3.0f);

    // Inputs where each rounding point shows (worked in double and float by
    // hand from the listing's order): x adds the unrounded h * dx (rounding
    // it first gives 67.36799621582031); y adds the float h * dy to the
    // unrounded h + y (all unrounded, or h + y rounded first, gives
    // 71.82599639892578); z adds the float h * dz (unrounded gives
    // 43.29600143432617).
    const Vec3 p =
        BlobShadowHandler::shadowOrigin(Vec3{73.5f, 60.0f, 57.75f}, 18.25f, Vec3{-0.42f, -0.19f, -0.99f});
    EXPECT_EQ(p.x, 67.36800384521484f);
    EXPECT_EQ(p.y, 71.82600402832031f);
    EXPECT_EQ(p.z, 43.295997619628906f);
}
