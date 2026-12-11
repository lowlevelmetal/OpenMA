// Unit G36: the mission and statistic widgets (MAComponentSound, MsnSound,
// MsnMovie, MsnImage, StatSwipe, SpriteStat, RHUD, 3D, FrameRateGraph),
// without game data. Each test names the original function whose rule it
// checks.
#include "GuiTestSupport.h"
#include "core/Timer.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/movie/Movie.h"
#include "game/audio/ChatterBox.h"
#include "game/audio/ChatterObjEvent.h"
#include "game/gui/MAComponent.h"
#include "game/gui/MAComponent3D.h"
#include "game/gui/MAComponentFrameRateGraph.h"
#include "game/gui/MAComponentMsnImage.h"
#include "game/gui/MAComponentMsnMovie.h"
#include "game/gui/MAComponentMsnSound.h"
#include "game/gui/MAComponentRHUD.h"
#include "game/gui/MAComponentSound.h"
#include "game/gui/MAComponentSprite.h"
#include "game/gui/MAComponentSpriteStat.h"
#include "game/gui/MAComponentStatSwipe.h"
#include "game/gui/StatMath.h"
#include "game/player/GameOptions.h"

#include <gtest/gtest.h>

#include <bit>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::GoGuiComponent;
using moe::Variant;

namespace {

// A sprite movie that records what the components ask of it.
struct RecordingMovie : engine::Movie {
    std::int32_t frames = 10;
    std::int32_t w = 64;
    std::int32_t h = 32;
    std::int32_t frame = 0;
    bool paused = false;
    std::vector<std::int32_t> gotos;
    std::vector<std::array<std::int32_t, 4>> sourceRects;

    bool load(const fmt::MovieDesc&) override { return true; }
    bool unload() override { return true; }
    bool play(bool) override { return true; }
    bool pause() override {
        paused = true;
        return true;
    }
    bool resume() override { return true; }
    bool stop() override { return true; }
    bool gotoFrame(std::int32_t f) override {
        frame = f;
        gotos.push_back(f);
        return true;
    }
    std::int32_t currentFrame() const override { return frame; }
    bool isPaused() const override { return paused; }
    bool isLooping() const override { return false; }
    bool isPlaying() const override { return true; }
    bool setRect(std::int32_t, std::int32_t, std::int32_t, std::int32_t) override { return true; }
    bool setSourceRect(std::int32_t u, std::int32_t v, std::int32_t maxW, std::int32_t maxH) override {
        sourceRects.push_back({u, v, maxW, maxH});
        return true;
    }
    void setColor(const std::array<std::uint8_t, 4>&) override {}
    std::int32_t width() const override { return w; }
    std::int32_t height() const override { return h; }
    std::int32_t frameCount() const override { return frames; }
    double duration() const override { return 1.0; }
    bool setVolume(std::int32_t) override { return true; }
    bool update() override { return true; }
    void setBlend(std::int32_t) override {}
    bool draw() override { return true; }
};

// A stat sprite whose sprite the test supplies (and takes back).
struct SpriteStatProbe : MAComponentSpriteStat {
    void setSprite(engine::Movie* movie) { m_sprite = movie; }
};

// The game timer's frame time (MA 0x00364600), set through Timer::Step.
void setFrameDt(double dt) {
    engine::gameTimer().reset(0.0);
    engine::gameTimer().step(dt, 0.0);
}

} // namespace

// MA 0x00234e80 ... 0x002350a0 (the StaticInit_Register stubs) and the
// classes' Create functions: each class is made as itself.
TEST(GuiG36, FactoriesMakeEveryClass) {
    test::registerUnits();
    for (const char* name : {"MAComponentMsnSound", "MAComponentMsnMovie", "MAComponentMsnImage",
                             "MAComponentStatSwipe", "MAComponentSpriteStat", "MAComponentRHUD",
                             "MAComponent3D", "MAComponentFrameRateGraph", "MAComponentSound"}) {
        SCOPED_TRACE(name);
        const engine::RuntimeFactory factory = engine::registry().runtimeFactory(engine::classId(name));
        ASSERT_NE(factory, nullptr);
        const std::unique_ptr<engine::RuntimeObj> object = factory();
        ASSERT_TRUE(object);
        EXPECT_EQ(object->className(), name);
        EXPECT_TRUE(object->isKindOf(MAComponent::staticClassId()));
    }
    MAComponentSpriteStat stat;
    EXPECT_TRUE(stat.isKindOf(MAComponentSprite::staticClassId()));
    MAComponentStatSwipe swipe;
    EXPECT_TRUE(swipe.isKindOf(MAComponentSprite::staticClassId()));
}

// The constructors: MA 0x000bc9e0, 0x000adca0, 0x000ade80, 0x000ae1f0,
// 0x000aebf0, 0x000af740, 0x000b1f40, 0x000b2bd0, 0x000b3cc0.
TEST(GuiG36, ConstructorsSetTheDefaults) {
    test::registerUnits();
    MAComponentSound sound; // 0x1e | 9 with 0x19 cleared
    EXPECT_EQ(sound.componentFlags(), 0x6u);
    EXPECT_EQ(sound.flags(), 0x11u);
    EXPECT_EQ(sound.playState(), 0);
    MAComponentMsnSound voice;
    EXPECT_EQ(voice.componentFlags(), 0x6u);
    EXPECT_EQ(voice.flags(), 0x11u);
    EXPECT_EQ(voice.index(), -1);
    EXPECT_EQ(voice.handle(), 0u);
    MAComponentMsnMovie movie;
    EXPECT_EQ(movie.componentFlags(), 0x1fu);
    EXPECT_EQ(movie.flags(), 0x11u);
    MAComponentMsnImage image;
    EXPECT_EQ(image.colour(), (Rgba8{0x80, 0x80, 0x80, 0xff}));
    EXPECT_EQ(image.alpha(), 0x80);
    EXPECT_TRUE(image.grayRectForNullTexture());
    EXPECT_EQ(image.imageType(), MAComponentMsnImage::kBriefingImage);
    MAComponentStatSwipe swipe;
    EXPECT_EQ(swipe.flags(), 0x11u);
    EXPECT_EQ(swipe.statType(), 0);
    EXPECT_EQ(swipe.swipeType(), 0);
    MAComponentSpriteStat stat;
    EXPECT_EQ(stat.flashUpperLimit(), 1.0f);
    EXPECT_EQ(stat.flashLowerLimit(), 0.0f);
    EXPECT_EQ(stat.stageTimes(), (std::array<float, 4>{0.5f, 0.25f, 0.0f, 0.25f}));
    EXPECT_EQ(stat.maxAlpha(), 1.0f);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(stat.minAlpha()), 0x3ecccccdu);
    EXPECT_EQ(stat.flashAlpha(), 1.0f);
    EXPECT_EQ(stat.testValue(), 1.0f);
    EXPECT_TRUE(stat.shown());
    MAComponentRHUD hud; // DBNode flags |= 0x10 only
    EXPECT_EQ(hud.flags(), 0x10u);
    EXPECT_EQ(hud.bandAlpha(), 0x80);
    MAComponent3D model;
    EXPECT_EQ(model.cameraDistance(), 20.0f);
    EXPECT_TRUE(model.byteB0());
    MAComponentFrameRateGraph graph;
    EXPECT_EQ(graph.displayTicks(), 50u);
    EXPECT_EQ(graph.sampleInterval(), 5u);
    EXPECT_TRUE(graph.samples().empty());
    EXPECT_STREQ(graph.typeDescription(), "TESTING: Frame Rate Graph");
}

// MA 0x000bcc00 / 0x000bcd30, MA 0x000bc820 Initialize, MA 0x000bc840
// Release, MA 0x000bc860 OnParentStateChanged: the button sound plays when
// the parent enters its play state.
TEST(GuiG36, SoundPlaysOnTheParentsState) {
    test::registerUnits();
    ASSERT_TRUE(ChatterBox::createInstance());
    ChatterBox* chatter = ChatterBox::get();
    auto* root = static_cast<ChatterObj*>(chatter->database().createNode(ChatterObj::staticClassId()));
    chatter->database().setRoot(root);
    auto* click =
        static_cast<ChatterObjEvent*>(chatter->database().createNode(ChatterObjEvent::staticClassId()));
    click->setDescription("FE_Click");
    click->attachTo(root, true);
    chatter->buildEventMap();

    engine::GoGuiForm form;
    MAComponent parent;
    MAComponentSound sound;
    moe::DBPropertyBag bag;
    bag.set("SoundEvent", Variant::makeString("FE_Click"));
    bag.set("PlayState", Variant::makeInt32(GoGuiComponent::kStateFocused));
    ASSERT_TRUE(sound.loadProperties(bag)); // before the links: DBNode's resets them
    parent.setOwner(&form);
    sound.setOwner(&form);
    sound.attachTo(&parent, false);
    EXPECT_EQ(sound.soundEvent(), "FE_Click");
    moe::DBPropertyBag saved;
    sound.saveProperties(saved);
    EXPECT_EQ(saved.find(moe::DBPropertyBag::hashKey("PlayState"))->type(), moe::VariantType::Int32);

    ASSERT_TRUE(sound.initialize());
    ASSERT_EQ(parent.listeners().size(), 1u);
    EXPECT_EQ(parent.listeners()[0], &sound);
    parent.setState(GoGuiComponent::kStatePressed); // not the play state
    EXPECT_EQ(chatter->instances().size(), 0u);
    parent.setState(GoGuiComponent::kStateFocused);
    EXPECT_EQ(chatter->instances().size(), 1u);
    // Not while the form shows its edit handles, nor with the editor's +0x3c.
    form.setFormFlags(engine::GoGuiForm::kEditHandles);
    parent.setState(GoGuiComponent::kStateFocused);
    form.setFormFlags(0);
    form.setFlag3c(true);
    parent.setState(GoGuiComponent::kStateFocused);
    form.setFlag3c(false);
    EXPECT_EQ(chatter->instances().size(), 1u);
    sound.release();
    EXPECT_TRUE(parent.listeners().empty());
    sound.detach();
    ChatterBox::destroyInstance();
}

// MA 0x000adbf0 / 0x000adc00 / 0x000add70 / 0x000adc30 / 0x000adc60: the
// briefing voice's slots 22 to 26.
TEST(GuiG36, BriefingVoice) {
    test::registerUnits();
    ASSERT_TRUE(ChatterBox::createInstance());
    ChatterBox* chatter = ChatterBox::get();
    auto* root = static_cast<ChatterObj*>(chatter->database().createNode(ChatterObj::staticClassId()));
    chatter->database().setRoot(root);
    auto* voiceEvent =
        static_cast<ChatterObjEvent*>(chatter->database().createNode(ChatterObjEvent::staticClassId()));
    voiceEvent->setDescription("M01_Brief");
    voiceEvent->attachTo(root, true);
    chatter->buildEventMap();

    MAComponentMsnSound voice;
    EXPECT_EQ(voice.play(), 0u); // index -1
    voice.setIndex(5);
    EXPECT_EQ(voice.play(), 0u); // outside 0-4
    voice.setIndex(1);
    EXPECT_EQ(voice.index(), 1);
    EXPECT_EQ(voice.play(), 0u); // no sound named
    GameOptions::get().setBriefingSound("M01_Brief", 1);
    const std::uint32_t handle = voice.play();
    EXPECT_NE(handle, 0u);
    EXPECT_EQ(voice.handle(), handle);
    EXPECT_TRUE(voice.isPlaying());
    voice.stop();
    EXPECT_EQ(voice.handle(), 0u);
    EXPECT_FALSE(voice.isPlaying());
    GameOptions::get().setBriefingSound("", 1);
    // An unnamed sound keeps the handle there was.
    EXPECT_EQ(voice.play(), 0u);
    ChatterBox::destroyInstance();
}

// MA 0x000ae820 / 0x000ae510: "GrayRectForNullTexture"'s default is a
// Variant bool, read as an int32 (0): a form without the key has no grey
// rectangle; MA 0x000ae270 Render without a texture.
TEST(GuiG36, MissionImageProperties) {
    test::registerUnits();
    MAComponentMsnImage image;
    moe::DBPropertyBag bag;
    bag.set("TextureAlpha", Variant::makeInt32(100));
    bag.set("MAMAImageType", Variant::makeInt32(MAComponentMsnImage::kMapImage));
    ASSERT_TRUE(image.loadProperties(bag));
    EXPECT_EQ(image.alpha(), 100);
    EXPECT_EQ(image.imageType(), MAComponentMsnImage::kMapImage);
    EXPECT_FALSE(image.grayRectForNullTexture());
    bag.set("GrayRectForNullTexture", Variant::makeInt32(1));
    image.loadProperties(bag);
    EXPECT_TRUE(image.grayRectForNullTexture());
    moe::DBPropertyBag saved;
    image.saveProperties(saved);
    EXPECT_EQ(saved.find(moe::DBPropertyBag::hashKey("GrayRectForNullTexture"))->type(),
              moe::VariantType::Int32);
    EXPECT_TRUE(image.initialize()); // no map image named
    EXPECT_EQ(image.texture(), nullptr);
    EXPECT_TRUE(image.render());
    image.release();
}

// MA 0x000ae020 MAComponentMsnMovie::Initialize, MA 0x000aded0 Render, MA
// 0x00087d20 Update (shared).
TEST(GuiG36, MissionMovieWithoutAMovie) {
    test::registerUnits();
    MAComponentMsnMovie movie;
    EXPECT_TRUE(movie.initialize()); // no briefing movie named
    EXPECT_EQ(movie.movie(), nullptr);
    EXPECT_TRUE(movie.update());
    EXPECT_TRUE(movie.render());
    movie.release();
}

// MA 0x000af2b0 / 0x000af040, MA 0x000aec50 MAComponentStatSwipe::Update
// outside a game: nothing set.
TEST(GuiG36, StatSwipePropertiesAndUpdate) {
    test::registerUnits();
    MAComponentStatSwipe swipe;
    moe::DBPropertyBag bag;
    bag.set("StatType", Variant::makeInt32(MAComponentStatSwipe::kHeat));
    bag.set("SwipeType", Variant::makeInt32(MAComponentStatSwipe::kToTheTop));
    bag.set("PlayerID", Variant::makeUInt32(2));
    ASSERT_TRUE(swipe.loadProperties(bag));
    EXPECT_EQ(swipe.statType(), MAComponentStatSwipe::kHeat);
    EXPECT_EQ(swipe.swipeType(), MAComponentStatSwipe::kToTheTop);
    EXPECT_EQ(swipe.playerId(), 2u);
    moe::DBPropertyBag saved;
    swipe.saveProperties(saved);
    EXPECT_EQ(saved.find(moe::DBPropertyBag::hashKey("PlayerID"))->type(), moe::VariantType::UInt32);
    EXPECT_TRUE(swipe.update());
    EXPECT_TRUE(swipe.render());
}

// MA 0x000b0820 / 0x000b00c0: the flash keys, in order and types.
TEST(GuiG36, SpriteStatProperties) {
    test::registerUnits();
    MAComponentSpriteStat stat;
    moe::DBPropertyBag bag;
    bag.set("StatType", Variant::makeInt32(MAComponentSpriteStat::kDefenseType));
    bag.set("FlashComponent", Variant::makeInt32(1));
    bag.set("UseLowerLimit", Variant::makeInt32(1));
    bag.set("FlashRangeLowerLimit", Variant::makeFloat(0.25f));
    bag.set("TimeAtFlashStage2", Variant::makeFloat(0.75f));
    ASSERT_TRUE(stat.loadProperties(bag));
    EXPECT_EQ(stat.statType(), MAComponentSpriteStat::kDefenseType);
    EXPECT_TRUE(stat.flashComponent());
    EXPECT_TRUE(stat.useLowerLimit());
    EXPECT_FALSE(stat.useUpperLimit());
    EXPECT_EQ(stat.flashLowerLimit(), 0.25f);
    EXPECT_EQ(stat.stageTimes()[2], 0.75f);
    moe::DBPropertyBag saved;
    stat.saveProperties(saved);
    for (const char* key :
         {"TimeAtFlashStage0", "TimeAtFlashStage3", "MaxOpaqueAlpha", "FlashRangeUpperLimit"})
        EXPECT_EQ(saved.find(moe::DBPropertyBag::hashKey(key))->type(), moe::VariantType::Float) << key;
    EXPECT_EQ(saved.find(moe::DBPropertyBag::hashKey("UseUpperLimit"))->type(), moe::VariantType::Int32);
}

// MA 0x000af810 (the flash): the four stages on the game timer's frame time,
// the clamp to [min, max], a stage time of 0 skipped, the limits.
TEST(GuiG36, SpriteStatFlashStages) {
    test::registerUnits();
    MAComponentSpriteStat stat;
    moe::DBPropertyBag bag;
    bag.set("FlashComponent", Variant::makeInt32(1));
    stat.loadProperties(bag);
    setFrameDt(0.3);
    // Stage 0 (0.5 s at the maximum): 0.3, then 0.3 + float(0.3) > 0.5.
    stat.flash(0.0f);
    EXPECT_EQ(stat.flashStage(), 0);
    EXPECT_EQ(stat.alpha(), 128);
    EXPECT_EQ(stat.flashTimer(), 0.3f);
    stat.flash(0.0f);
    EXPECT_EQ(stat.flashStage(), 1);
    EXPECT_EQ(stat.flashTimer(), 0.0f);
    // Stage 1: 1 - (1 - 0.4f) / 0.25 * 0.3f is below the minimum: 0.4f,
    // alpha ftol(0.4f * 128) = 51; 0.3 > 0.25: stage 2 has no time, so 3.
    stat.flash(0.0f);
    EXPECT_EQ(stat.flashAlpha(), stat.minAlpha());
    EXPECT_EQ(stat.alpha(), 51);
    EXPECT_EQ(stat.flashStage(), 3);
    // Stage 3: rising past the maximum, clamped; then stage 0 again.
    stat.flash(0.0f);
    EXPECT_EQ(stat.flashAlpha(), 1.0f);
    EXPECT_EQ(stat.alpha(), 128);
    EXPECT_EQ(stat.flashStage(), 0);
    // A small step in stage 1 falls by (max - min) / time * dt.
    setFrameDt(0.6);
    stat.flash(0.0f); // stage 0 ends
    ASSERT_EQ(stat.flashStage(), 1);
    setFrameDt(0.05);
    stat.flash(0.0f);
    const float dt = static_cast<float>(0.05);
    const float expected = static_cast<float>(1.0 - (1.0 - static_cast<double>(stat.minAlpha())) / 0.25 *
                                                        static_cast<double>(dt));
    EXPECT_EQ(stat.flashAlpha(), expected);
    EXPECT_EQ(stat.alpha(), ftol32(static_cast<double>(expected) * 128.0));
    // Outside the limits: stage 0 and the maximum's alpha.
    bag.set("UseLowerLimit", Variant::makeInt32(1));
    bag.set("FlashRangeLowerLimit", Variant::makeFloat(0.5f));
    bag.set("MaxOpaqueAlpha", Variant::makeFloat(0.75f));
    stat.loadProperties(bag);
    stat.flash(0.25f);
    EXPECT_EQ(stat.flashStage(), 0);
    EXPECT_EQ(stat.alpha(), 96);
    // Without "FlashComponent" nothing changes.
    MAComponentSpriteStat still;
    still.flash(0.0f);
    EXPECT_EQ(still.alpha(), 0x80);
    EXPECT_EQ(still.flashStage(), 0);
}

// MA 0x000afa80 MAComponentSpriteStat::Update: in the editor the test value
// picks the frame (clamped to the frames), outside a game the sprite is not
// shown; MA 0x000af4a0 Render.
TEST(GuiG36, SpriteStatUpdate) {
    test::registerUnits();
    SpriteStatProbe stat;
    EXPECT_TRUE(stat.update()); // no sprite
    EXPECT_FALSE(stat.shown());
    RecordingMovie movie;
    stat.setSprite(&movie);
    EXPECT_TRUE(stat.update()); // not in a game
    EXPECT_FALSE(stat.shown());
    EXPECT_TRUE(movie.gotos.empty());
    engine::GoGuiForm form;
    form.setFlag3c(true);
    stat.setOwner(&form);
    stat.setTestValue(0.55f);
    EXPECT_TRUE(stat.update());
    EXPECT_TRUE(stat.shown());
    ASSERT_EQ(movie.gotos.size(), 1u);
    EXPECT_EQ(movie.gotos.back(), ftol32(10.0 * static_cast<double>(0.55f))); // 5
    stat.setTestValue(3.0f);
    stat.update();
    EXPECT_EQ(movie.gotos.back(), 9); // frames - 1
    stat.setTestValue(-1.0f);
    stat.update();
    EXPECT_EQ(movie.gotos.back(), 0);
    EXPECT_TRUE(stat.render());
    stat.setSprite(nullptr);
}

// MA 0x000aea80 (shared Initialize) pauses the sprite; MA 0x000aec50 sets
// the swipe's source rectangle only in a game.
TEST(GuiG36, StatMath) {
    EXPECT_EQ(stat_math::mul32(0x10000, 0x10000), 0);
    EXPECT_EQ(stat_math::div32(-7, 2), -3);
    EXPECT_EQ(stat_math::div32(INT32_MIN, -1), INT32_MIN);
    EXPECT_EQ(stat_math::sub32(INT32_MIN, 1), INT32_MAX);
    EXPECT_EQ(stat_math::add32(INT32_MAX, 1), INT32_MIN);
}

// MA 0x000b25c0 / 0x000b23a0, MA 0x000b1fc0 (FindMech), MA 0x000b2170: the
// bands drawn without a 'Mech.
TEST(GuiG36, RightHudWithoutAMech) {
    test::registerUnits();
    MAComponentRHUD hud;
    moe::DBPropertyBag bag;
    bag.set("PlayerID", Variant::makeUInt32(1));
    bag.set("BandAlpha", Variant::makeInt32(0x40));
    ASSERT_TRUE(hud.loadProperties(bag));
    EXPECT_EQ(hud.playerId(), 1u);
    EXPECT_EQ(hud.bandAlpha(), 0x40);
    hud.findMech();
    EXPECT_EQ(hud.mech(), nullptr);
    EXPECT_EQ(hud.heatLevel(), MAComponentRHUD::kNoMechHeat);
    EXPECT_EQ(hud.armorLevel(), MAComponentRHUD::kNoMechArmor);
    EXPECT_TRUE(hud.render());
    hud.release();
}

// MA 0x000b3100 / 0x000b32d0, MA 0x000b2a90 Render without a scene.
TEST(GuiG36, ModelComponentProperties) {
    test::registerUnits();
    MAComponent3D model;
    moe::DBPropertyBag bag;
    bag.set("sModelName", Variant::makeString("models\\mech.node"));
    bag.set("CamRotation", Variant::makeVec3({0.0f, 1.0f, 0.5f}));
    bag.set("CamDist", Variant::makeFloat(35.0f));
    ASSERT_TRUE(model.loadProperties(bag));
    EXPECT_EQ(model.modelName(), "models\\mech.node");
    EXPECT_EQ(model.cameraRotation().z, 0.5f);
    EXPECT_EQ(model.cameraDistance(), 35.0f);
    moe::DBPropertyBag saved;
    model.saveProperties(saved);
    EXPECT_EQ(saved.find(moe::DBPropertyBag::hashKey("CamRotation"))->type(), moe::VariantType::Vec3);
    EXPECT_FALSE(model.render()); // no camera, no scene
    model.release();
}

// MA 0x000b3c10 MAComponentFrameRateGraph::Update: a sample (30 until the
// timer has samples) in front when the frame count is a multiple of 5, the
// oldest dropped at DisplayTicks; MA 0x000b3530 Render; MA 0x000b3960.
TEST(GuiG36, FrameRateGraphSamples) {
    test::registerUnits();
    MAComponentFrameRateGraph graph;
    moe::DBPropertyBag bag;
    bag.set("DisplayTicks", Variant::makeUInt32(4));
    ASSERT_TRUE(graph.loadProperties(bag));
    EXPECT_EQ(graph.displayTicks(), 4u);
    engine::gameTimer().reset(0.0); // frame count 0
    for (int i = 0; i < 6; ++i)
        EXPECT_TRUE(graph.update());
    ASSERT_EQ(graph.samples().size(), 3u); // pushed to 4, the oldest dropped
    EXPECT_EQ(graph.samples().front(), Timer::kDefaultFps);
    engine::gameTimer().step(0.1, 0.1); // frame count 1: no sample
    graph.update();
    EXPECT_EQ(graph.samples().size(), 3u);
    EXPECT_TRUE(graph.render());
    graph.release();
    EXPECT_TRUE(graph.samples().empty());
}
