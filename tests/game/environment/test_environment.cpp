// Unit G18: MAEnvironment without game data: the constructor's values, the
// properties, the copy, the lightning state machine against a seeded game
// RNG, activation without a scene, the effect handles. Each test names the
// original function whose rule it checks.
#include "core/Pending.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/moe/MoeEntityLibrary.h"
#include "engine/scene/LightNode.h"
#include "engine/scene/SceneNode.h"
#include "game/gui/ComponentColor.h"
#include "game/world/GameRandom.h"
#include "game/world/MAGameState.h"
#include "game/world/WorldTestSupport.h"
#include "game/world/environment/MAEnvironment.h"
#include "game/world/sky/MASky.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <bit>
#include <optional>

using namespace ma;
using namespace ma::game;
using engine::classId;
using engine::gameTimer;
using moe::Variant;

namespace {

// An environment whose lights and effect handles the tests give it.
struct TestEnvironment : MAEnvironment {
    void giveLights(engine::LightNode* directional, engine::LightNode* lightning) {
        m_directionalLight = directional;
        m_lightningLight = lightning;
    }
    void forgetLights() {
        m_directionalLight = nullptr;
        m_lightningLight = nullptr;
    }
    void addWatcher(engine::SceneNode* node) {
        m_effects.push_back(std::make_unique<EffectWatcher>(node));
        ++m_effectCount;
    }
};

// The game clock at exactly `ms` (Timer::Reset truncates seconds * 1000).
void setMs(std::uint32_t ms) {
    gameTimer().reset((static_cast<double>(ms) + 0.5) / 1000.0);
}

class EnvironmentTest : public game::test::WorldTest {
protected:
    void SetUp() override {
        WorldTest::SetUp();
        setMs(0);
    }
    void TearDown() override {
        GameRandom::destroy();
        GameRandom::setSeedOverride(std::nullopt);
        setMs(0);
        WorldTest::TearDown();
    }
};

bool visible(const engine::SceneNode& node) {
    return (node.flags() & engine::node_flags::kVisible) != 0;
}

} // namespace

// MA 0x000d6e60 MAEnvironment::MAEnvironment, MA 0x000d4c90 (slot 4), MA
// 0x000d4490 GetClassInfo
TEST_F(EnvironmentTest, Constructor) {
    MAEnvironment env;
    const EnvColour black{1.0f, 0.0f, 0.0f, 0.0f};
    const EnvColour grey{1.0f, 0.5f, 0.5f, 0.5f};
    EXPECT_EQ(env.ambientColor(), black);
    EXPECT_EQ(env.directionalColor(), black);
    EXPECT_EQ(env.fogColour(), grey);
    EXPECT_FALSE(env.fogOn());
    EXPECT_EQ(env.fogStart(), 30.0f);
    EXPECT_EQ(env.fogEnd(), 200.0f);
    EXPECT_TRUE(env.shadowsEnabled());
    EXPECT_FALSE(env.enableRain());
    EXPECT_FALSE(env.enableLightning());
    EXPECT_FALSE(env.precipActive());
    EXPECT_EQ(env.precipEffectId(), 0u);
    EXPECT_EQ(env.maxFlashes(), 4u);
    EXPECT_EQ(env.flashTimeMax(), 15000u);
    EXPECT_EQ(env.flashTimeMin(), 3000u);
    EXPECT_EQ(env.instanceTimeMin(), 350u);
    EXPECT_EQ(env.instanceTimeMax(), 300u);
    EXPECT_TRUE(env.skyFlash());
    EXPECT_TRUE(env.lightFlash());
    EXPECT_EQ(env.lightningColour(), 0x00ffffffu);
    EXPECT_EQ(env.maxShadowType(), 2);
    EXPECT_EQ(env.blinnDistance(), 350.0f);
    EXPECT_EQ(env.noShadowDistance(), 500.0f);
    const float ten = std::bit_cast<float>(0x3d20a0a1u);
    EXPECT_EQ(env.shadowColour(), (EnvColour{1.0f, ten, ten, ten}));
    EXPECT_EQ(std::bit_cast<std::uint32_t>(env.shadowAlpha()), 0x3df0f0f1u);
    EXPECT_EQ(env.maxShadowAngle(), 30.0f);
    EXPECT_EQ(env.windDirection(), (Vec3{1.0f, 0.0f, 0.0f}));
    EXPECT_EQ(env.windSpeed(), 2.0f);
    EXPECT_EQ(env.aiRange(), 500.0f);
    EXPECT_FALSE(env.isNightTime());
    for (int z = 0; z < MAEnvironment::kZoneCount; ++z) {
        EXPECT_EQ(env.zoneCooling(z), 0.0f);
        EXPECT_EQ(env.zoneDamage(z), 0.0f);
        EXPECT_EQ(env.zoneJump(z), 100.0f);
        EXPECT_EQ(env.zoneSpeed(z), 100.0f);
    }
    EXPECT_TRUE(env.directionalLightOn());
    EXPECT_EQ(env.directionalLight(), nullptr);
    EXPECT_EQ(env.effectCount(), 0);
    EXPECT_EQ(env.flags() & 0x28u, 0x28u);
    Transform rotation = env.directionalRotation();
    Vec3 dir{}, up{};
    rotation.getDirectionUp(&dir, &up);
    EXPECT_EQ(dir, (Vec3{1.0f, -1.0f, 1.0f}));
    EXPECT_EQ(up, (Vec3{0.0f, 1.0f, 0.0f}));
    EXPECT_STREQ(env.typeName(), "Game Environment");
    EXPECT_EQ(env.classInfo()->name, "MAEnvironment");
    EXPECT_TRUE(env.isKindOf(classId("MAEntity")));
    EXPECT_EQ(MAEnvironment::get(), nullptr);
}

// MA 0x000d7160 MAEnvironment::Create through the registry (unit G18's
// registration).
TEST_F(EnvironmentTest, Factory) {
    engine::MoeEntityLibrary lib;
    engine::MoeEntity* e = lib.createEntity(classId("MAEnvironment"));
    ASSERT_NE(e, nullptr);
    EXPECT_TRUE(e->isExactly(classId("MAEnvironment")));
}

// MA 0x000da690 / 0x000d8350: the keys, their types, the current values as
// defaults, the colours as packed integers, the lightning colour bytes, the
// zone tables, the globals.
TEST_F(EnvironmentTest, Properties) {
    MAEnvironment env;
    moe::PropertyBag bag;
    bag.set("LightAmbientColor", Variant::makeUInt32(0xff336699u));
    bag.set("FogOn", Variant::makeInt32(1));
    bag.set("FogStart", Variant::makeFloat(12.5f));
    bag.set("FogColor", Variant::makeUInt32(0x80102030u));
    bag.set("EnvironmentMapName", Variant::makeString("Env\\cube.dds"));
    bag.set("LightMapName", Variant::makeString(std::string("Light\0junk", 10)));
    bag.set("EnableShadows", Variant::makeInt32(1));
    bag.set("EnvironmentMaxShadowType", Variant::makeInt32(0));
    bag.set("EnableRain", Variant::makeInt32(1));
    bag.set("PrecipEffectID", Variant::makeUInt32(0x2e5u));
    bag.set("MaxFlashes", Variant::makeUInt32(3u));
    bag.set("LightningColorRed", Variant::makeUInt8(0x10));
    bag.set("LightningColorBlue", Variant::makeUInt8(0x30));
    bag.set("WindDirection", Variant::makeVec3(Vec3{0.0f, 0.0f, 1.0f}));
    bag.set("RainEffect", Variant::makeInt32(1));
    bag.set("EnableMechDarken", Variant::makeInt32(0));
    bag.set("CoolingLava", Variant::makeFloat(-4.0f));
    bag.set("SpeedShallow", Variant::makeFloat(80.0f));
    bag.set("AIRange", Variant::makeFloat(300.0f));
    ASSERT_TRUE(env.loadProperties(bag));

    const ColorF ambient = ColorF::fromPacked(0xff336699u);
    EXPECT_EQ(env.ambientColor(), (EnvColour{ambient.v[0], ambient.v[1], ambient.v[2], ambient.v[3]}));
    EXPECT_TRUE(env.fogOn());
    EXPECT_EQ(env.fogStart(), 12.5f);
    EXPECT_EQ(env.fogEnd(), 200.0f) << "a missing key keeps the value";
    EXPECT_EQ(env.environmentMapName(), "Env\\cube.dds");
    EXPECT_EQ(env.lightMapName(), "Light") << "up to the first NUL";
    EXPECT_EQ(env.maxShadowType(), 2) << "EnableShadows with type 0 becomes type 2";
    EXPECT_TRUE(env.enableRain());
    EXPECT_EQ(env.precipEffectId(), 0x2e5u);
    EXPECT_EQ(env.maxFlashes(), 3u);
    EXPECT_EQ(env.lightningColour(), 0x0010ff30u) << "red and blue replaced, green kept";
    EXPECT_EQ(env.windDirection(), (Vec3{0.0f, 0.0f, 1.0f}));
    EXPECT_TRUE(MAEnvironment::rainEffect());
    EXPECT_FALSE(MAEnvironment::mechDarken());
    EXPECT_EQ(env.zoneCooling(MAEnvironment::kZoneLava), -4.0f);
    EXPECT_EQ(env.zoneSpeed(MAEnvironment::kZoneShallow), 80.0f);
    EXPECT_EQ(env.zoneSpeed(MAEnvironment::kZoneDeep), 100.0f);
    EXPECT_EQ(env.aiRange(), 300.0f);
    Transform rotation = env.directionalRotation();
    Vec3 dir{}, up{};
    rotation.getDirectionUp(&dir, &up);
    EXPECT_EQ(dir, (Vec3{1.0f, -1.0f, 1.0f})) << "the direction's default is (1, -1, 1)";

    moe::PropertyBag out;
    ASSERT_TRUE(env.saveProperties(out));
    EXPECT_EQ(out.get("LightAmbientColor", Variant()).type(), moe::VariantType::UInt32);
    // Packed again from the floats: ftol(channel * 255) of the unpacked
    // channels, which need not give the bytes back exactly.
    EXPECT_EQ(out.get("LightAmbientColor", Variant()).asUInt32(), ColorF::fromPacked(0xff336699u).toPacked());
    EXPECT_EQ(out.get("FogColor", Variant()).asUInt32(), ColorF::fromPacked(0x80102030u).toPacked());
    EXPECT_EQ(out.get("FogOn", Variant()).type(), moe::VariantType::Int32);
    EXPECT_EQ(out.get("DirectionalLightOn", Variant()).type(), moe::VariantType::UInt32);
    EXPECT_EQ(out.get("LightningColorGreen", Variant()).type(), moe::VariantType::UInt8);
    EXPECT_EQ(out.get("LightningColorRed", Variant()).asUInt8(), 0x10);
    EXPECT_EQ(out.get("LightMapName", Variant()).asString(), "Light");
    EXPECT_EQ(out.get("DirectionalLightDirection", Variant()).asVec3(), (Vec3{1.0f, -1.0f, 1.0f}));
    EXPECT_EQ(out.get("RainEffect", Variant()).asInt32(), 1);
    EXPECT_EQ(out.get("CoolingLava", Variant()).asFloat(), -4.0f);
    EXPECT_EQ(out.get("SpeedDeepLava", Variant()).asFloat(), 100.0f);

    // The globals back to the executable's values for the other tests.
    moe::PropertyBag reset;
    reset.set("RainEffect", Variant::makeInt32(0));
    reset.set("EnableMechDarken", Variant::makeInt32(1));
    MAEnvironment().loadProperties(reset);
    EXPECT_FALSE(MAEnvironment::rainEffect());
    EXPECT_TRUE(MAEnvironment::mechDarken());
}

// MA 0x000d7f40 MAEnvironment::CopyFrom: the zone tables only with
// keepIdentity; the lightmap and the wind never.
TEST_F(EnvironmentTest, CopyFrom) {
    MAEnvironment src;
    moe::PropertyBag bag;
    bag.set("FogEnd", Variant::makeFloat(900.0f));
    bag.set("LightMapName", Variant::makeString("Lightmap.tif"));
    bag.set("WindSpeed", Variant::makeFloat(9.0f));
    bag.set("JumpDeep", Variant::makeFloat(50.0f));
    bag.set("FlashTimeMin", Variant::makeUInt32(1000u));
    ASSERT_TRUE(src.loadProperties(bag));

    MAEnvironment a;
    a.copyFrom(src, false);
    EXPECT_EQ(a.fogEnd(), 900.0f);
    EXPECT_EQ(a.flashTimeMin(), 1000u);
    EXPECT_EQ(a.lightMapName(), "");
    EXPECT_EQ(a.windSpeed(), 2.0f);
    EXPECT_EQ(a.zoneJump(MAEnvironment::kZoneDeep), 100.0f);

    MAEnvironment b;
    b.copyFrom(src, true);
    EXPECT_EQ(b.zoneJump(MAEnvironment::kZoneDeep), 50.0f);
}

// MA 0x000d4cc0 / 0x000d4d10 SetFog / GetFog, MA 0x000d4e30 / 0x000d4e60 the
// precipitation setters and their globals, MA 0x000d4eb0 GetWind.
TEST_F(EnvironmentTest, Accessors) {
    MAEnvironment env;
    env.setFog(true, EnvColour{1.0f, 0.25f, 0.5f, 0.75f}, 5.0f, 60.0f);
    bool on = false;
    EnvColour colour{};
    float start = 0.0f, end = 0.0f;
    env.getFog(&on, &colour, &start, &end);
    EXPECT_TRUE(on);
    EXPECT_EQ(colour, (EnvColour{1.0f, 0.25f, 0.5f, 0.75f}));
    EXPECT_EQ(start, 5.0f);
    EXPECT_EQ(end, 60.0f);
    env.setPrecipIntensity(0.5f);
    env.setPrecipEnabled(true);
    EXPECT_EQ(env.precipIntensity(), 0.5f);
    EXPECT_EQ(MAEnvironment::precipIntensityGlobal(), 0.5f);
    EXPECT_TRUE(env.enableRain());
    EXPECT_TRUE(MAEnvironment::precipEnabledGlobal());
    env.setPrecipIntensity(0.0f);
    env.setPrecipEnabled(false);
    EXPECT_FALSE(MAEnvironment::precipEnabledGlobal());
    Vec3 wind{};
    float speed = 0.0f;
    env.getWind(&wind, &speed);
    EXPECT_EQ(wind, (Vec3{1.0f, 0.0f, 0.0f}));
    EXPECT_EQ(speed, 2.0f);
}

// MA 0x000d5e70 MAEnvironment::Activate without a scene or a renderer: the
// level's MASky found among the root's children, AIRange given to
// MAGameState, the environment published (MA 0x000d4ee0 Get), the
// precipitation intensity zeroed; MA 0x000d44a0 Deactivate.
TEST_F(EnvironmentTest, ActivateFindsTheSkyAndPublishesItself) {
    engine::MoeEntityLibrary lib;
    game::test::FakeTree tree;
    engine::MoeEntity* root = tree.add("MARoot", "root", nullptr);
    lib.setRoot(root);
    engine::MoeEntity* other = tree.add("MASky2", "sky2", root);
    // A real MASky (unit G19): the lightning's flash reaches its fog.
    MASky realSky;
    realSky.attachTo(root, true);
    engine::MoeEntity* sky = &realSky;
    for (engine::MoeEntity* e : {root, other, sky}) {
        e->setLibrary(&lib);
        e->setUid(lib.allocateUid());
        lib.registerUid(*e);
    }
    TestEnvironment env;
    env.setLibrary(&lib);
    moe::PropertyBag bag;
    bag.set("AIRange", Variant::makeFloat(275.0f));
    ASSERT_TRUE(env.loadProperties(bag));
    env.setPrecipIntensity(0.5f);
    ASSERT_TRUE(env.activate());
    EXPECT_EQ(env.skyUid(), sky->uid());
    EXPECT_EQ(MAEnvironment::get(), &env);
    EXPECT_EQ(MAGameState::get().cameraRadius(), 275.0f);
    EXPECT_EQ(env.precipIntensity(), 0.0f);
    EXPECT_EQ(MAEnvironment::precipIntensityGlobal(), 0.0f);

    // The lightning's sky flash keeps the sky's packed fog colour (MA
    // 0x0012e200) and gives the sky the lightning's (MA 0x0012e290).
    const std::uint32_t before = std::bit_cast<std::uint32_t>(realSky.fogColorPacked());
    env.startLightningFlash();
    EXPECT_EQ(env.savedSkyFogColour(), before);
    env.onRemove();
    env.setLibrary(nullptr);
    realSky.setParent(nullptr); // the fake tree detaches its own entities only
    realSky.setSibling(nullptr);
    lib.setRoot(nullptr); // the fake tree is not the library's
    MAGameState::get().setCameraRadius(500.0f);
}

// MA 0x000d7210 MAEnvironment::Validate
TEST_F(EnvironmentTest, Validate) {
    game::test::FakeTree tree;
    engine::MoeEntity* root = tree.add("MARoot", "root", nullptr);
    engine::MoeEntity* group = tree.add("MAGroup", "group", nullptr);
    std::string error;
    {
        MAEnvironment env;
        EXPECT_FALSE(env.validate(nullptr, error));
        EXPECT_EQ(error, "MAEnvironment needs a parent!");
    }
    {
        MAEnvironment env;
        env.attachTo(group, true);
        error.clear();
        EXPECT_FALSE(env.validate(nullptr, error));
        EXPECT_EQ(error, "MAEnvironment parent must be root of database!");
        env.unlink();
    }
    {
        MAEnvironment first;
        MAEnvironment second;
        first.attachTo(root, true);
        error.clear();
        EXPECT_TRUE(first.validate(nullptr, error)) << error;
        second.attachTo(root, true);
        EXPECT_FALSE(second.validate(nullptr, error));
        EXPECT_EQ(error, "You can only have one environment per level database!");
        second.unlink();
        first.unlink();
    }
    {
        // A lightmap needs the renderer's overlay material (none here).
        MAEnvironment env;
        env.attachTo(root, true);
        moe::PropertyBag bag;
        bag.set("LightMapName", Variant::makeString("Terrain\\lightmap.tif"));
        ASSERT_TRUE(env.loadProperties(bag));
        error.clear();
        EXPECT_FALSE(env.validate(nullptr, error));
        EXPECT_TRUE(error.empty());
        env.unlink();
    }
}

// MA 0x000d58e0 StartLightningFlash and MA 0x000d60c0 EndLightningFlash,
// driven by MA 0x000d6be0 Update: the draws of the game RNG (seeded) in the
// original's order, the integer-ms timers compared strictly, bursts of
// MaxFlashes + 1 flashes, the second of a burst the long one, the light on
// during a flash and given a new direction (c, b - 1, a) after each burst.
TEST_F(EnvironmentTest, LightningStateMachineFollowsTheSeededDraws) {
    constexpr std::uint32_t kSeed = 0x5eed1234u;
    GameRandom::destroy();
    GameRandom::setSeedOverride(kSeed);
    MTRandom ref(kSeed);
    engine::DirectionalLightNode lightning(nullptr);
    TestEnvironment env;
    env.giveLights(nullptr, &lightning);

    // Next flash at 0: nothing at 0 (0 < 0 is false).
    setMs(0);
    env.update(33);
    EXPECT_FALSE(env.inFlash());

    std::uint32_t remaining = 0;
    std::uint32_t next = 0;
    int thunders = 0;
    int longFlashes = 0;
    for (int flash = 0; flash < 11; ++flash) {
        SCOPED_TRACE(flash);
        // Not yet at `next`.
        setMs(next);
        env.update(33);
        EXPECT_FALSE(env.inFlash());
        // The flash starts.
        std::uint32_t now = next + 1;
        setMs(now);
        env.update(33);
        const bool isLong = remaining == env.maxFlashes() - 1;
        const std::int32_t duration = isLong ? ref.randRange(200, 250) : ref.randRange(40, 80);
        longFlashes += isLong ? 1 : 0;
        const std::int32_t coin = ref.randRange(0, 1);
        if (remaining == 0) {
            ++thunders;
            (void)ref.randFloatRange(-100.0f, 100.0f);
            (void)ref.randFloatRange(-100.0f, 100.0f);
        }
        ASSERT_TRUE(env.inFlash());
        EXPECT_EQ(env.flashEndMs(), now + static_cast<std::uint32_t>(duration));
        EXPECT_EQ(env.flashRandom(), coin);
        EXPECT_TRUE(visible(lightning));
        // Still in the flash at its end time.
        const std::uint32_t end = env.flashEndMs();
        setMs(end);
        env.update(33);
        EXPECT_TRUE(env.inFlash());
        // The flash ends.
        now = end + 1;
        setMs(now);
        env.update(33);
        EXPECT_FALSE(env.inFlash());
        EXPECT_FALSE(visible(lightning));
        if (remaining == 0) {
            next = now + static_cast<std::uint32_t>(ref.randRange(3000, 15000));
            remaining = env.maxFlashes();
            const float a = static_cast<float>(ref.randFloatRange(-1.0f, 1.0f));
            const float b = static_cast<float>(ref.randFloatRange(-0.1f, 0.1f) - 1.0f);
            const float c = static_cast<float>(ref.randFloatRange(-1.0f, 1.0f));
            Transform rotation = lightning.rotation();
            Vec3 dir{}, up{};
            rotation.getDirectionUp(&dir, &up);
            EXPECT_EQ(dir, (Vec3{c, b, a}));
            EXPECT_EQ(up, (Vec3{0.0f, 1.0f, 0.0f}));
        } else {
            const std::int32_t wait =
                remaining == env.maxFlashes() ? ref.randRange(300, 350) : ref.randRange(10, 350);
            next = now + static_cast<std::uint32_t>(wait);
            --remaining;
        }
        EXPECT_EQ(env.nextFlashMs(), next);
        EXPECT_EQ(env.flashesRemaining(), remaining);
    }
    // Flashes 0, 5 and 10 end a burst (none left), 2 and 7 are the long ones.
    EXPECT_EQ(thunders, 3);
    EXPECT_EQ(longFlashes, 2);
    // The game RNG and the reference are in step.
    EXPECT_EQ(GameRandom::get().next(), ref.next());
    env.forgetLights();
}

// MA 0x000d6be0 Update: LightFlash off, no flash whatever the time.
TEST_F(EnvironmentTest, LightFlashOffMeansNoLightning) {
    MAEnvironment env;
    moe::PropertyBag bag;
    bag.set("LightFlash", Variant::makeInt32(0));
    bag.set("EnableLightning", Variant::makeInt32(1));
    ASSERT_TRUE(env.loadProperties(bag));
    setMs(100000);
    env.update(33);
    EXPECT_FALSE(env.inFlash());
    EXPECT_EQ(env.nextFlashMs(), 0u);
}

// MA 0x000d4f40, 0x000d4fb0, 0x0018d840: the effect handle observes its node,
// forgets it when it is destroyed, and removes it when deleted.
TEST(EnvironmentEffects, HandleObservesAndRemovesItsNode) {
    auto* parent = new engine::SceneNode();
    auto* effect = new engine::SceneNode();
    parent->addChild(effect);
    {
        EffectWatcher watcher(effect);
        EXPECT_EQ(effect->observers().size(), 1u);
        EXPECT_EQ(watcher.node(), effect);
    }
    EXPECT_EQ(parent->childCount(engine::kAllChildren), 0) << "detached and destroyed";

    auto* doomed = new engine::SceneNode();
    EffectWatcher watcher(doomed);
    doomed->destroyTree();
    EXPECT_EQ(watcher.node(), nullptr);
    parent->destroyTree();
}

// MA 0x000d6be0 Update: a handle whose node is gone is retired and the count
// goes down.
TEST_F(EnvironmentTest, UpdateRetiresHandlesWithoutANode) {
    TestEnvironment env;
    moe::PropertyBag bag;
    bag.set("LightFlash", Variant::makeInt32(0));
    ASSERT_TRUE(env.loadProperties(bag));
    auto* node = new engine::SceneNode();
    env.addWatcher(node);
    EXPECT_EQ(env.effectCount(), 1);
    node->destroyTree();
    env.update(33);
    EXPECT_EQ(env.effectCount(), 0);
    EXPECT_TRUE(env.effects().empty());
}

// MA 0x000d5bd0 (slot 11): no precipitation template, true; a template the
// libraries do not hold, false. MA 0x000d6be0 / 0x000d5dc0: EnableRain with
// nothing to spawn leaves the precipitation off.
TEST_F(EnvironmentTest, PrecipitationTemplate) {
    engine::MoeEntityLibrary templates;
    engine::MoeEntityLibrary lib;
    lib.setTemplateLibrary(&templates);
    MAEnvironment env;
    env.setLibrary(&lib);
    EXPECT_TRUE(env.preActivate());
    moe::PropertyBag bag;
    bag.set("PrecipEffectID", Variant::makeUInt32(0x9999u));
    bag.set("EnableRain", Variant::makeInt32(1));
    bag.set("LightFlash", Variant::makeInt32(0));
    ASSERT_TRUE(env.loadProperties(bag));
    EXPECT_FALSE(env.preActivate());
    env.update(33);
    EXPECT_FALSE(env.precipActive());
    env.setLibrary(nullptr);
}

// MA 0x000d5a60 ApplyShadowSettings: the shadow mode of the type, shadows
// only for modes 2 and 3 and never in a multiplayer game, the colour's alpha
// replaced by ShadowAlpha.
TEST_F(EnvironmentTest, ShadowSettings) {
    MAEnvironment env;
    moe::PropertyBag bag;
    bag.set("EnableShadows", Variant::makeInt32(0));
    bag.set("EnvironmentMaxShadowType", Variant::makeInt32(0));
    bag.set("ShadowAlpha", Variant::makeFloat(0.25f));
    ASSERT_TRUE(env.loadProperties(bag));
    env.applyShadowSettings();
    EXPECT_FALSE(env.shadowsEnabled()) << "type 0 is mode 1";
    EXPECT_EQ(env.shadowColour()[0], 0.25f);
    moe::PropertyBag two;
    two.set("EnvironmentMaxShadowType", Variant::makeInt32(1));
    ASSERT_TRUE(env.loadProperties(two));
    env.applyShadowSettings();
    EXPECT_TRUE(env.shadowsEnabled()) << "type 1 is mode 2";
}
