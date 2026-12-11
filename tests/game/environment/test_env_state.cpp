// Unit G18: MAEnvState without game data (no shipped level holds one): the
// constructor's values, the properties, the copy, Approach, the rates with
// the sky-fog duration slip, and a whole transition under an environment.
// Each test names the original function whose rule it checks.
#include "core/Scalar.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "game/gui/ComponentColor.h"
#include "game/world/WorldTestSupport.h"
#include "game/world/environment/MAEnvState.h"
#include "game/world/environment/MAEnvironment.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::gameTimer;
using moe::Variant;

namespace {

class EnvStateTest : public game::test::WorldTest {
protected:
    void SetUp() override {
        WorldTest::SetUp();
        gameTimer().reset(0.0);
    }
    void TearDown() override {
        gameTimer().reset(0.0);
        WorldTest::TearDown();
    }
};

// The rate the original computes for one channel.
float rate(float target, float current, float duration) {
    const float difference = static_cast<float>(static_cast<X87>(target) - current);
    return static_cast<float>(math::abs(difference) / duration);
}

} // namespace

// MA 0x00134390 MAEnvState::MAEnvState, MA 0x00134260 (slot 4), MA 0x00133f40
// GetClassInfo
TEST_F(EnvStateTest, Constructor) {
    MAEnvState s;
    const EnvColour black{1.0f, 0.0f, 0.0f, 0.0f};
    const EnvColour grey{1.0f, 0.5f, 0.5f, 0.5f};
    EXPECT_EQ(s.timeToTransition(), 0.0f);
    EXPECT_EQ(s.startTime(), 0.0f);
    EXPECT_TRUE(s.active());
    EXPECT_TRUE(s.firstPass());
    EXPECT_EQ(s.ambient(), black);
    EXPECT_EQ(s.directional(), black);
    EXPECT_EQ(s.fogColour(), grey);
    EXPECT_EQ(s.skyFogColour(), grey);
    EXPECT_FALSE(s.fogOn());
    EXPECT_EQ(s.fogStart(), -10.0f);
    EXPECT_EQ(s.fogEnd(), 50.0f);
    EXPECT_EQ(s.fogStartRate(), 10.0f);
    EXPECT_EQ(s.fogEndRate(), 10.0f);
    EXPECT_TRUE(s.skyFogOn());
    EXPECT_EQ(s.skyFogDuration(), 50.0f);
    EXPECT_EQ(s.skyFogStart(), -100.0f);
    EXPECT_EQ(s.skyFogStartRate(), 5.0f);
    EXPECT_EQ(s.skyFogEnd(), 250.0f);
    EXPECT_EQ(s.skyFogEndRate(), 5.0f);
    EXPECT_EQ(s.ambientDuration(), 10.0f);
    EXPECT_EQ(s.directionalDuration(), 10.0f);
    EXPECT_EQ(s.fogDuration(), 10.0f);
    EXPECT_TRUE(s.precipEnable());
    EXPECT_EQ(s.precipDuration(), 15.0f);
    EXPECT_EQ(s.precipIntensity(), 0.0f);
    EXPECT_FALSE(s.lightningEnable());
    EXPECT_EQ(s.lightningDuration(), 10.0f);
    EXPECT_EQ(s.lightningIntensity(), 0.0f);
    EXPECT_EQ(s.flags() & 0x28u, 0x28u);
    EXPECT_STREQ(s.typeName(), "Environment Transition");
    EXPECT_EQ(s.classInfo()->name, "MAEnvState");
}

// MA 0x00135410 MAEnvState::Create through the registry.
TEST_F(EnvStateTest, Factory) {
    engine::MoeEntityLibrary lib;
    engine::MoeEntity* e = lib.createEntity(classId("MAEnvState"));
    ASSERT_NE(e, nullptr);
    EXPECT_TRUE(e->isExactly(classId("MAEnvState")));
}

// MA 0x001368d0 / 0x00135a60: the keys and their types.
TEST_F(EnvStateTest, Properties) {
    MAEnvState s;
    moe::PropertyBag bag;
    bag.set("TimeToTransition", Variant::makeFloat(4.0f));
    bag.set("AmbientColor", Variant::makeUInt32(0xff808080u));
    bag.set("SkyFogOn", Variant::makeInt32(0));
    bag.set("SkyFogChangeDuration", Variant::makeFloat(0.0f));
    bag.set("PrecipIntensity", Variant::makeFloat(0.75f));
    bag.set("LightningEnable", Variant::makeInt32(1));
    ASSERT_TRUE(s.loadProperties(bag));
    EXPECT_EQ(s.timeToTransition(), 4.0f);
    const ColorF ambient = ColorF::fromPacked(0xff808080u);
    EXPECT_EQ(s.ambient(), (EnvColour{ambient.v[0], ambient.v[1], ambient.v[2], ambient.v[3]}));
    EXPECT_FALSE(s.skyFogOn());
    EXPECT_EQ(s.skyFogDuration(), 0.0f);
    EXPECT_EQ(s.precipIntensity(), 0.75f);
    EXPECT_TRUE(s.lightningEnable());
    EXPECT_EQ(s.fogEnd(), 50.0f) << "a missing key keeps the value";

    moe::PropertyBag out;
    ASSERT_TRUE(s.saveProperties(out));
    EXPECT_EQ(out.get("TimeToTransition", Variant()).asFloat(), 4.0f);
    EXPECT_EQ(out.get("AmbientColor", Variant()).type(), moe::VariantType::UInt32);
    EXPECT_EQ(out.get("AmbientColor", Variant()).asUInt32(), ambient.toPacked());
    EXPECT_EQ(out.get("SkyFogOn", Variant()).asInt32(), 0);
    EXPECT_EQ(out.get("LightningEnable", Variant()).type(), moe::VariantType::Int32);
    EXPECT_EQ(out.get("DirectionalColor", Variant()).asUInt32(), 0xff000000u);
    const ColorF grey{{1.0f, 0.5f, 0.5f, 0.5f}};
    EXPECT_EQ(out.get("FogColor", Variant()).asUInt32(), grey.toPacked());
}

// MA 0x00134270 MAEnvState::CopyFrom: the fog, sky fog and directional
// colours are not copied.
TEST_F(EnvStateTest, CopyFrom) {
    MAEnvState src;
    moe::PropertyBag bag;
    bag.set("TimeToTransition", Variant::makeFloat(3.0f));
    bag.set("FogColor", Variant::makeUInt32(0xff0000ffu));
    bag.set("DirectionalColor", Variant::makeUInt32(0xffff0000u));
    bag.set("LightningIntensity", Variant::makeFloat(0.5f));
    ASSERT_TRUE(src.loadProperties(bag));
    MAEnvState copy;
    copy.copyFrom(src, false);
    EXPECT_EQ(copy.timeToTransition(), 3.0f);
    EXPECT_EQ(copy.lightningIntensity(), 0.5f);
    EXPECT_EQ(copy.fogColour(), (EnvColour{1.0f, 0.5f, 0.5f, 0.5f}));
    EXPECT_EQ(copy.directional(), (EnvColour{1.0f, 0.0f, 0.0f, 0.0f}));
}

// MA 0x00135380 MAEnvState::Approach
TEST_F(EnvStateTest, Approach) {
    gameTimer().step(0.5, 0.0); // frameDt 0.5 s
    float v = 1.0f;
    EXPECT_TRUE(MAEnvState::approach(&v, 1.0f, 3.0f)) << "already there";
    v = 0.0f;
    EXPECT_FALSE(MAEnvState::approach(&v, 1.0f, 1.0f));
    EXPECT_EQ(v, 0.5f);
    EXPECT_FALSE(MAEnvState::approach(&v, 1.0f, 4.0f));
    EXPECT_EQ(v, 1.0f) << "never past the target";
    EXPECT_TRUE(MAEnvState::approach(&v, 1.0f, 4.0f)) << "done on the next frame";
    v = 2.0f;
    EXPECT_FALSE(MAEnvState::approach(&v, -1.0f, 2.0f));
    EXPECT_EQ(v, 1.0f);
    EXPECT_FALSE(MAEnvState::approach(&v, -1.0f, 0.0f));
    EXPECT_EQ(v, 1.0f) << "rate 0 never arrives";
    v = std::numeric_limits<float>::quiet_NaN();
    EXPECT_FALSE(MAEnvState::approach(&v, 1.0f, 1.0f));
    EXPECT_TRUE(std::isnan(v));
}

// MA 0x001354c0 MAEnvState::Activate and the six Compute*Rate(s): only under
// an MAEnvironment; every rate 0 when SkyFogChangeDuration is 0.
TEST_F(EnvStateTest, ActivateComputesTheRates) {
    MAEnvironment env;
    {
        MAEnvState orphan;
        EXPECT_FALSE(orphan.activate());
    }
    MAEnvState s;
    moe::PropertyBag bag;
    bag.set("AmbientColor", Variant::makeUInt32(0xff804020u));
    bag.set("PrecipIntensity", Variant::makeFloat(0.6f));
    ASSERT_TRUE(s.loadProperties(bag));
    s.attachTo(&env, true);
    ASSERT_TRUE(s.activate());
    const EnvColour now = env.ambientColor();
    for (int i = 0; i < 3; ++i)
        EXPECT_EQ(s.ambientRates()[i], rate(s.ambient()[i + 1], now[i + 1], 10.0f)) << i;
    EXPECT_EQ(s.fogStartRate(), rate(-10.0f, env.fogStart(), 10.0f));
    EXPECT_EQ(s.fogEndRate(), rate(50.0f, env.fogEnd(), 10.0f));
    EXPECT_EQ(s.precipRate(), rate(0.6f, 0.0f, 15.0f));
    // No sky: the sky fog starts from zeros (OpenMA) .
    EXPECT_EQ(s.skyFogStartRate(), rate(-100.0f, 0.0f, 50.0f));

    moe::PropertyBag zero;
    zero.set("SkyFogChangeDuration", Variant::makeFloat(0.0f));
    ASSERT_TRUE(s.loadProperties(zero));
    ASSERT_TRUE(s.activate());
    for (int i = 0; i < 3; ++i) {
        EXPECT_EQ(s.ambientRates()[i], 0.0f);
        EXPECT_EQ(s.fogColourRates()[i], 0.0f);
    }
    EXPECT_EQ(s.fogStartRate(), 0.0f);
    EXPECT_EQ(s.precipRate(), 0.0f);
    EXPECT_EQ(s.lightningRate(), 0.0f);
    s.unlink();
}

// MA 0x00135970 MAEnvState::Update with the Step functions (MA 0x00135510,
// 0x00135640, 0x00135770, 0x00135810, 0x001358b0, 0x00135910): nothing until
// TimeToTransition has passed, then each frame every channel moves towards
// its target (the transition ends the frame after all have arrived, which
// the sky fog never does without an MASky).
TEST_F(EnvStateTest, TransitionRunsToItsEnd) {
    MAEnvironment env;
    MAEnvState s;
    moe::PropertyBag bag;
    bag.set("TimeToTransition", Variant::makeFloat(2.0f));
    bag.set("AmbientColor", Variant::makeUInt32(0xff804020u));
    bag.set("FogOn", Variant::makeInt32(1));
    bag.set("PrecipIntensity", Variant::makeFloat(0.6f));
    bag.set("LightningIntensity", Variant::makeFloat(1.0f));
    bag.set("LightningEnable", Variant::makeInt32(1));
    ASSERT_TRUE(s.loadProperties(bag));
    s.attachTo(&env, true);

    gameTimer().reset(10.0);
    s.update(33);
    EXPECT_EQ(s.startTime(), 12.0f);
    EXPECT_TRUE(s.firstPass());
    gameTimer().reset(12.0);
    s.update(33);
    EXPECT_TRUE(s.firstPass()) << "the start time must be passed";

    // 60 frames of 1 s: every channel arrives (the precipitation, 15 s, is
    // the slowest), but without a sky the sky fog reads 0 again each frame
    // (the original reads unset locals) and never arrives, so the
    // transition stays active.
    for (int frame = 0; frame < 60; ++frame) {
        gameTimer().step(1.0, 0.0);
        s.update(1000);
        EXPECT_FALSE(s.firstPass());
    }
    EXPECT_TRUE(s.active());
    const EnvColour ambient = env.ambientColor();
    for (int i = 1; i < 4; ++i)
        EXPECT_EQ(ambient[i], s.ambient()[i]) << i;
    EXPECT_EQ(ambient[0], 1.0f) << "the alpha does not move";
    EXPECT_TRUE(env.fogOn());
    EXPECT_EQ(env.fogStart(), -10.0f);
    EXPECT_EQ(env.fogEnd(), 50.0f);
    EXPECT_EQ(env.precipIntensity(), 0.6f);
    EXPECT_EQ(env.lightningIntensity(), 1.0f);
    EXPECT_TRUE(env.enableLightning());
    EXPECT_TRUE(env.enableRain());
    env.setPrecipEnabled(false);
    env.setPrecipIntensity(0.0f);
    s.unlink();
}

// MA 0x00135970 MAEnvState::Update: with sky fog targets the missing sky's
// zeros already meet, the transition ends the frame after the slowest
// channel (the precipitation, 15 s at 1 s a frame) arrives.
TEST_F(EnvStateTest, TransitionEndsWhenEveryChannelArrives) {
    MAEnvironment env;
    MAEnvState s;
    moe::PropertyBag bag;
    bag.set("TimeToTransition", Variant::makeFloat(1.0f));
    bag.set("PrecipIntensity", Variant::makeFloat(0.6f));
    bag.set("SkyFogColor", Variant::makeUInt32(0xff000000u));
    bag.set("SkyFogStart", Variant::makeFloat(0.0f));
    bag.set("SkyFogEnd", Variant::makeFloat(0.0f));
    ASSERT_TRUE(s.loadProperties(bag));
    s.attachTo(&env, true);
    gameTimer().reset(5.0);
    s.update(33);
    int frames = 0;
    while (s.active() && frames < 100) {
        gameTimer().step(1.0, 0.0);
        s.update(1000);
        ++frames;
    }
    EXPECT_FALSE(s.active());
    EXPECT_EQ(frames, 17) << "15 steps to arrive, then one to report it, after the first second";
    EXPECT_EQ(env.precipIntensity(), 0.6f);
    env.setPrecipEnabled(false);
    env.setPrecipIntensity(0.0f);
    s.unlink();
}
