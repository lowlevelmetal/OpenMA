// Unit G30: the sound database's classes (docs/parity/G30-chatterbox.md):
// constructor defaults, LoadProperties/SaveProperties keys and types, the
// volume conversions, the fade table, IsValidChild and the factories. Each
// test names the original function whose rule it checks; reference values
// are worked from the rules by hand.
#include "engine/bootstrap/Registry.h"
#include "game/audio/ChatterObj.h"
#include "game/audio/ChatterObjEvent.h"
#include "game/audio/ChatterObjWav.h"
#include "game/bootstrap/RegisterAll.h"
#include "moe/PropertyBag.h"
#include "moe/Variant.h"

#include <gtest/gtest.h>

#include <bit>
#include <memory>

using namespace ma;
using namespace ma::game;
using moe::DBPropertyBag;
using moe::Variant;
using moe::VariantType;

namespace {

const Variant* find(const DBPropertyBag& bag, const char* key) {
    return bag.find(DBPropertyBag::hashKey(key));
}

void registerOnce() {
    static const bool done = [] {
        registerAll(engine::registry());
        return true;
    }();
    (void)done;
}

} // namespace

// MA 0x0017d820 ChatterObjWav::ChatterObjWav
TEST(ChatterObjects, WavDefaults) {
    ChatterObjWav wav;
    EXPECT_EQ(wav.path(), "");
    EXPECT_EQ(wav.source(), ChatterObjWav::kResidentInMemory);
    EXPECT_EQ(wav.volumeType(), 0);
    EXPECT_FALSE(wav.looping());
    EXPECT_FALSE(wav.lfe());
    EXPECT_FALSE(wav.localized());
    EXPECT_EQ(wav.startTime(), 0.0f);
    EXPECT_EQ(wav.flags(), 0x11u);
    EXPECT_STREQ(wav.typeDescription(), "WAVE Audio File");
    EXPECT_EQ(wav.className(), "ChatterObjWav");
    EXPECT_EQ(wav.classId(), engine::classId("ChatterObjWav"));
}

// MA 0x00180800 ChatterObjEvent::ChatterObjEvent and the four subclasses'.
TEST(ChatterObjects, EventDefaults) {
    ChatterObjEvent e;
    EXPECT_EQ(e.priority(), ChatterObjEvent::kPriorityMedium);
    EXPECT_EQ(e.maxDistance(), 1.0e9f);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(e.maxDistance()), 0x4e6e6b28u);
    EXPECT_EQ(e.minDistance(), 1.0f);
    EXPECT_EQ(e.maxVolume(), 100.0f);
    EXPECT_EQ(e.headroom(), -6.0f);
    EXPECT_FALSE(e.randomSelect());
    EXPECT_FALSE(e.autoMute());
    EXPECT_EQ(e.maxDuration(), 0.0f);
    EXPECT_EQ(e.flags(), 0x10u); // bit 0 cleared, bit 4 set
    EXPECT_STREQ(e.typeDescription(), "Generic Sound Event");

    ChatterObject2DEvent e2;
    EXPECT_EQ(e2.flags(), 0x11u);
    EXPECT_EQ(e2.leftLevel(), 100.0f);
    EXPECT_EQ(e2.rightLevel(), 100.0f);
    EXPECT_EQ(e2.centerLevel(), 100.0f);
    EXPECT_EQ(e2.rearLeftLevel(), 100.0f);
    EXPECT_EQ(e2.rearRightLevel(), 100.0f);
    EXPECT_STREQ(e2.typeDescription(), "2D Sound");

    ChatterObject3DEvent e3;
    EXPECT_EQ(e3.flags(), 0x11u);
    EXPECT_EQ(e3.parameters().insideCone, 360.0f);
    EXPECT_EQ(e3.parameters().outsideCone, 360.0f);
    EXPECT_EQ(e3.parameters().outsideVolume, 100.0f);
    EXPECT_EQ(e3.parameters().distanceFactor, 1.0f);
    EXPECT_EQ(e3.parameters().dopplerFactor, 1.0f);
    EXPECT_STREQ(e3.typeDescription(), "3D Sound");

    ChatterObject3DMixEvent mix;
    EXPECT_EQ(mix.flags(), 0x11u);
    EXPECT_EQ(mix.parameters().outsideVolume, 100.0f);
    EXPECT_STREQ(mix.typeDescription(), "3D Mix Buffer");

    ChatterObjectMusicEvent music;
    EXPECT_EQ(music.flags(), 0x11u);
    EXPECT_EQ(music.fadeRate(), ChatterObjectMusicEvent::kFadeNone);
    EXPECT_FALSE(music.interruptible());
    EXPECT_STREQ(music.typeDescription(), "Music Event");

    ChatterObj plain;
    EXPECT_STREQ(plain.typeDescription(), "Generic Chatter Object");
    EXPECT_EQ(plain.flags(), 0u);
}

// MA 0x0017dd90 ChatterObjWav::LoadProperties, MA 0x0017e100 SaveProperties
TEST(ChatterObjects, WavLoadAndSave) {
    ChatterObjWav wav;
    DBPropertyBag in;
    in.set("WavFile", Variant::makeString(std::string("\\Sound\\Effects\\a.wav\0junk", 26)));
    in.set("SoundSource", Variant::makeInt32(1));
    in.set("VolumeType", Variant::makeInt32(2));
    in.set("SoundLooping", Variant::makeInt32(7));
    in.set("Start Time", Variant::makeFloat(1.5f));
    in.set("LFE Effect", Variant::makeBool(true));
    in.set("Description", Variant::makeString("Wave"));
    ASSERT_TRUE(wav.loadProperties(in));
    EXPECT_EQ(wav.path(), "\\Sound\\Effects\\a.wav"); // up to the NUL
    EXPECT_EQ(wav.source(), 1);
    EXPECT_EQ(wav.volumeType(), 2);
    EXPECT_TRUE(wav.looping());
    EXPECT_EQ(wav.startTime(), 1.5f);
    EXPECT_TRUE(wav.lfe());
    EXPECT_FALSE(wav.localized()); // missing: the current value
    EXPECT_EQ(wav.description(), "Wave");

    DBPropertyBag out;
    ASSERT_TRUE(wav.saveProperties(out));
    ASSERT_NE(find(out, "SoundLooping"), nullptr);
    EXPECT_EQ(find(out, "SoundLooping")->type(), VariantType::Int32);
    EXPECT_EQ(find(out, "SoundLooping")->asInt32(), 1);
    EXPECT_EQ(find(out, "LFE Effect")->type(), VariantType::Bool);
    EXPECT_EQ(find(out, "Localized")->type(), VariantType::Bool);
    EXPECT_EQ(find(out, "Start Time")->type(), VariantType::Float);
    EXPECT_EQ(find(out, "WavFile")->asString(), "\\Sound\\Effects\\a.wav");
    EXPECT_NE(find(out, "Description"), nullptr); // DBNode's keys follow
}

// MA 0x00181090 ChatterObjEvent::LoadProperties, MA 0x00180a80 SaveProperties,
// MA 0x0017fda0 / 0x0017f8f0 (2D), MA 0x001804a0 / 0x00180310 (music).
TEST(ChatterObjects, EventLoadAndSave) {
    ChatterObject2DEvent e;
    DBPropertyBag in;
    in.set("MaxDuration", Variant::makeFloat(4.0f));
    in.set("RandomSelect", Variant::makeInt32(1));
    in.set("Auto Mute", Variant::makeInt32(0));
    in.set("Priority", Variant::makeInt32(3));
    in.set("Max Distance", Variant::makeFloat(300.0f));
    in.set("Min Distance", Variant::makeFloat(10.0f));
    in.set("Max Volume", Variant::makeFloat(50.0f));
    in.set("Headroom", Variant::makeFloat(-3.0f));
    in.set("Left Level", Variant::makeFloat(25.0f));
    in.set("Rear Right Level", Variant::makeFloat(0.0f));
    ASSERT_TRUE(e.loadProperties(in));
    EXPECT_EQ(e.maxDuration(), 4.0f);
    EXPECT_TRUE(e.randomSelect());
    EXPECT_FALSE(e.autoMute());
    EXPECT_EQ(e.priority(), 3);
    EXPECT_EQ(e.maxDistance(), 300.0f);
    EXPECT_EQ(e.minDistance(), 10.0f);
    EXPECT_EQ(e.maxVolume(), 50.0f);
    EXPECT_EQ(e.headroom(), -3.0f);
    EXPECT_EQ(e.leftLevel(), 25.0f);
    EXPECT_EQ(e.rightLevel(), 100.0f);
    EXPECT_EQ(e.rearRightLevel(), 0.0f);

    DBPropertyBag out;
    ASSERT_TRUE(e.saveProperties(out));
    EXPECT_EQ(find(out, "RandomSelect")->type(), VariantType::Int32);
    EXPECT_EQ(find(out, "RandomSelect")->asInt32(), 1);
    EXPECT_EQ(find(out, "Auto Mute")->type(), VariantType::Int32);
    EXPECT_EQ(find(out, "Priority")->asInt32(), 3);
    EXPECT_EQ(find(out, "Center Level")->asFloat(), 100.0f);

    ChatterObjectMusicEvent music;
    DBPropertyBag min;
    min.set("Fade Rate", Variant::makeInt32(2));
    min.set("Interruptible", Variant::makeInt32(1));
    ASSERT_TRUE(music.loadProperties(min));
    EXPECT_EQ(music.fadeRate(), 2);
    EXPECT_TRUE(music.interruptible());
    DBPropertyBag mout;
    ASSERT_TRUE(music.saveProperties(mout));
    EXPECT_EQ(find(mout, "Fade Rate")->type(), VariantType::Int32);
    EXPECT_EQ(find(mout, "Interruptible")->type(), VariantType::Bool); // saved as a bool, loaded as an int32

    ChatterObject3DEvent e3;
    DBPropertyBag in3;
    in3.set("Dopler Factor", Variant::makeFloat(2.0f));
    ASSERT_TRUE(e3.loadProperties(in3));
    EXPECT_EQ(e3.parameters().dopplerFactor, 2.0f);
    DBPropertyBag out3;
    ASSERT_TRUE(e3.saveProperties(out3));
    EXPECT_NE(find(out3, "Inside Cone"), nullptr);
    EXPECT_NE(find(out3, "Max Volume"), nullptr);
}

// MA 0x00180620 ChatterObjEvent::GetVolume, MA 0x0017f570 GetMixLevels:
// ftol(v * 65535.0f * 0.01f). 0.01f is 0.0099999998, so 100 gives 65534.
TEST(ChatterObjects, VolumeConversions) {
    ChatterObjEvent e;
    EXPECT_EQ(e.volume(), 65534);
    e.setMaxVolume(50.0f);
    EXPECT_EQ(e.volume(), 32767); // 3276750 * 0.0099999998 = 32767.499...
    e.setMaxVolume(0.0f);
    EXPECT_EQ(e.volume(), 0);
    e.setMaxVolume(1.0f);
    EXPECT_EQ(e.volume(), 655);

    ChatterObject2DEvent e2;
    e2.setLevels(100.0f, 50.0f, 10.0f, 0.0f, 20.0f);
    const auto m = e2.mixLevels();
    EXPECT_EQ(m.left, 65534);
    EXPECT_EQ(m.right, 32767);
    EXPECT_EQ(m.center, 6553);
    EXPECT_EQ(m.rearLeft, 0);
    EXPECT_EQ(m.rearRight, 13106);
}

// MA 0x00180080 ChatterObjectMusicEvent::GetFadeSeconds
TEST(ChatterObjects, MusicFadeSeconds) {
    ChatterObjectMusicEvent music;
    const float expected[] = {0.0f, 5.0f, 3.0f, 1.0f, 0.0f};
    for (int rate = 0; rate < 5; ++rate) {
        music.setFadeRate(rate);
        EXPECT_EQ(music.fadeSeconds(), expected[rate]) << rate;
    }
    music.setFadeRate(-1);
    EXPECT_EQ(music.fadeSeconds(), 0.0f);
}

// MA 0x0017d7d0 ChatterObjWav::IsValidChild, MA 0x00180790
// ChatterObjEvent::IsValidChild (an event or exactly a ChatterObj).
TEST(ChatterObjects, ValidChildren) {
    ChatterObjWav wav;
    ChatterObjEvent event;
    ChatterObject3DEvent e3;
    ChatterObj plain;
    ChatterObjWav otherWav;

    EXPECT_FALSE(wav.isValidChild(nullptr));
    EXPECT_TRUE(wav.isValidChild(&event));
    EXPECT_TRUE(wav.isValidChild(&e3));
    EXPECT_TRUE(wav.isValidChild(&otherWav));
    EXPECT_FALSE(wav.isValidChild(&plain));

    EXPECT_FALSE(event.isValidChild(nullptr));
    EXPECT_TRUE(event.isValidChild(&e3));
    EXPECT_TRUE(event.isValidChild(&plain));
    EXPECT_FALSE(event.isValidChild(&wav)); // a wave is no ChatterObj exactly
}

// MA 0x002355d0 and 0x00236530-0x002365d0 (the registrations) with the
// factories MA 0x00116830, 0x0017d920, 0x0017e4d0, 0x0017ef60, 0x0017f740,
// 0x001801d0, 0x00180880.
TEST(ChatterObjects, FactoriesAreRegistered) {
    registerOnce();
    for (const char* name : {"ChatterObj", "ChatterObjWav", "ChatterObjEvent", "ChatterObject2DEvent",
                             "ChatterObject3DEvent", "ChatterObject3DMixEvent", "ChatterObjectMusicEvent"}) {
        const engine::RuntimeFactory factory = engine::registry().runtimeFactory(engine::classId(name));
        ASSERT_NE(factory, nullptr) << name;
        std::unique_ptr<engine::RuntimeObj> obj = factory();
        ASSERT_NE(obj, nullptr) << name;
        EXPECT_EQ(obj->className(), name);
        EXPECT_TRUE(obj->isKindOf(engine::classId("ChatterObj"))) << name;
        EXPECT_TRUE(obj->isKindOf(engine::classId("DBNode"))) << name;
    }
    std::unique_ptr<engine::RuntimeObj> music =
        engine::registry().runtimeFactory(engine::classId("ChatterObjectMusicEvent"))();
    EXPECT_TRUE(music->isKindOf(engine::classId("ChatterObjEvent")));
    EXPECT_NE(chatterObjHeap(), nullptr);
}
