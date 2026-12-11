// Unit G34: the MA GoGui component bases (MAComponent, DebugText, Image,
// ConditionalImage, PowerupIcon, MaskedImage, ColorOverlay, Health, Sprite,
// Movie) and the controller monitor, without game data. Each test names the
// original function whose rule it checks.
#include "GuiTestSupport.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiRootComponent.h"
#include "game/gui/ComponentColor.h"
#include "game/gui/ControllerMonitor.h"
#include "game/gui/MAComponent.h"
#include "game/gui/MAComponentColorOverlay.h"
#include "game/gui/MAComponentConditionalImage.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentHealth.h"
#include "game/gui/MAComponentImage.h"
#include "game/gui/MAComponentMaskedImage.h"
#include "game/gui/MAComponentMovie.h"
#include "game/gui/MAComponentPowerupIcon.h"
#include "game/gui/MAComponentSprite.h"
#include "game/net/CD1Net.h"

#include <gtest/gtest.h>

#include <bit>
#include <string>

using namespace ma;
using namespace ma::game;
using engine::GoGuiComponent;
using engine::GoGuiRect;
using moe::Variant;

namespace {

constexpr float kInv255 = std::bit_cast<float>(0x3b808081u);

// The game time the typing reads (MA 0x00364610), set through Timer::Reset.
void setGameTime(double seconds) {
    engine::gameTimer().reset(seconds);
}

// A masked image whose materials the test supplies.
struct MaskedProbe : MAComponentMaskedImage {
    void setMaterials(engine::mgMaterialBase* image, engine::mgMaterialBase* mask) {
        m_material = image;
        m_maskMaterial = mask;
    }
};

} // namespace

// MA 0x00234780 ... 0x002351c0 (the StaticInit_Register stubs) and the
// classes' Create functions.
TEST(GuiComponents, FactoriesMakeEveryClass) {
    test::registerUnits();
    for (const char* name :
         {"MAComponent", "MAComponentDebugText", "MAComponentImage", "MAComponentConditionalImage",
          "MAComponentPowerupIcon", "MAComponentMaskedImage", "MAComponentColorOverlay", "MAComponentHealth",
          "MAComponentSprite", "MAComponentMovie"}) {
        SCOPED_TRACE(name);
        const engine::RuntimeFactory factory = engine::registry().runtimeFactory(engine::classId(name));
        ASSERT_NE(factory, nullptr);
        const std::unique_ptr<engine::RuntimeObj> object = factory();
        ASSERT_TRUE(object);
        EXPECT_EQ(object->className(), name);
        EXPECT_TRUE(object->isKindOf(MAComponent::staticClassId()));
        EXPECT_TRUE(object->isKindOf(GoGuiComponent::staticClassId()));
    }
    // The powerup icon's descriptor names MAComponentImage as its parent.
    MAComponentPowerupIcon icon;
    EXPECT_TRUE(icon.isKindOf(MAComponentImage::staticClassId()));
    MAComponentConditionalImage conditional;
    EXPECT_TRUE(conditional.isKindOf(MAComponentImage::staticClassId()));
}

// MA 0x000c3930 MAComponent::ctor and the subclasses' DBNode flags.
TEST(GuiComponents, ConstructorsSetTheFlags) {
    test::registerUnits();
    MAComponent base;
    EXPECT_EQ(base.componentFlags(), 0x1fu); // 0x1e | 9
    EXPECT_EQ(base.flags(), 0x10u);
    EXPECT_STREQ(base.typeDescription(), "MA Base Component");
    MAComponentDebugText text;
    EXPECT_EQ(text.flags(), 0x11u);
    MAComponentMaskedImage masked; // MA 0x000c4580 leaves them
    EXPECT_EQ(masked.flags(), 0x10u);
    MAComponentHealth health;
    EXPECT_EQ(health.fillColour(), (Rgba8{0x00, 0x40, 0x80, 0xff}));
    EXPECT_EQ(health.borderColour(), (Rgba8{0xff, 0xff, 0xff, 0xff}));
    MAComponentColorOverlay overlay;
    EXPECT_EQ(overlay.frameInset(), 5);
    EXPECT_EQ(overlay.frameColour(), (Rgba8{0x00, 0x80, 0x80, 0xff}));
    EXPECT_EQ(overlay.blending(), 1);
    MAComponentPowerupIcon icon;
    EXPECT_EQ(icon.icon(), -1);
    EXPECT_EQ(icon.fadeTime(), 2.0f);
    MAComponentSprite sprite;
    EXPECT_EQ(sprite.fixedFrame(), -1);
    EXPECT_TRUE(sprite.autoPlay());
    EXPECT_EQ(text.textId(), 0xffffffffu);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(text.secondsPerChar()), MAComponentDebugText::kInstantBits);
    EXPECT_TRUE(text.textFromId());
    EXPECT_TRUE(text.shadow());
    EXPECT_EQ(text.stateColour(3), (Rgba8{0x80, 0x80, 0x80, 0x80}));
    EXPECT_EQ(text.stateAlpha(5), 1.0f);
}

// MA 0x0008c8c0 ColorF::FromPackedRGBA, MA 0x000d4ef0 ColorF::ToPackedARGB.
TEST(GuiComponents, ColorFPacking) {
    const ColorF c = ColorF::fromPacked(0x80ff0001u);
    EXPECT_EQ(c.v[0], static_cast<float>(128.0 * static_cast<double>(kInv255)));
    EXPECT_EQ(c.v[1], 1.0f); // 255 / 255 is just over 1 at 53 bits, 1 as a float
    EXPECT_EQ(c.v[2], 0.0f);
    EXPECT_EQ(c.v[3], kInv255);
    EXPECT_EQ((ColorF{{1.0f, 0.0f, 0.5f, 1.0f}}.toPacked()), 0xff007fffu);
    // Out of range values spill into the neighbours' bits.
    EXPECT_EQ((ColorF{{2.0f, 0.0f, 0.0f, 0.0f}}.toPacked()), 0xfe000000u);
    EXPECT_EQ((ColorF{{0.0f, 2.0f, 0.0f, 0.0f}}.toPacked()), 0x01fe0000u);
}

// MA 0x00087fd0, MA 0x00088460 Variant::AsColour, MA 0x0008f3e0.
TEST(GuiComponents, VariantColoursAndRects) {
    const Rgba8 c = {1, 2, 3, 4};
    EXPECT_EQ(colourVariant(c).colour(), 0x04030201u);
    EXPECT_EQ(variantColour(colourVariant(c)), c);
    EXPECT_EQ(variantColour(Variant::makeInt32(5)), (Rgba8{0, 0, 0, 0}));
    const GoGuiRect r = variantRect(rectVariant({1, 2, 3, 4}));
    EXPECT_EQ(r.x, 1);
    EXPECT_EQ(r.height, 4);
    EXPECT_EQ(variantRect(Variant::makeInt32(7)).width, 0);
}

// MA 0x00087f50 / 0x0008eff0 / 0x000b0fa0 / 0x000c40f0: the parent state rule.
TEST(GuiComponents, ParentStateRule) {
    test::registerUnits();
    MAComponent parent;
    MAComponentImage image;
    EXPECT_TRUE(image.parentStateAllows(0));
    EXPECT_FALSE(image.parentStateAllows(1)); // no parent
    image.attachTo(&parent, false);
    parent.setState(GoGuiComponent::kStateFocused);
    EXPECT_TRUE(image.parentStateAllows(3));
    EXPECT_TRUE(image.parentStateAllows(4));
    EXPECT_FALSE(image.parentStateAllows(1));
    parent.setState(GoGuiComponent::kStatePressed);
    EXPECT_TRUE(image.parentStateAllows(4));
    parent.setState(GoGuiComponent::kStateNormal);
    EXPECT_FALSE(image.parentStateAllows(4));
    EXPECT_TRUE(image.parentStateAllows(1));
    image.detach();
}

// MA 0x0008f070 MAComponentImage::Render's source rectangle.
TEST(GuiComponents, ImageSourceRectangle) {
    GoGuiRect r = MAComponentImage::sourceRect({}, 64, 32);
    EXPECT_EQ(r.width, 64);
    EXPECT_EQ(r.height, 32);
    r = MAComponentImage::sourceRect({4, 5, 100, 10}, 64, 32);
    EXPECT_EQ(r.x, 4);
    EXPECT_EQ(r.y, 5);
    EXPECT_EQ(r.width, 64);
    EXPECT_EQ(r.height, 10);
    r = MAComponentImage::sourceRect({0, 0, -3, 10}, 64, 32);
    EXPECT_EQ(r.width, 0);
    r = MAComponentImage::sourceRect({0, 0, 8, 8}, 0, 32);
    EXPECT_EQ(r.width, 0);
    EXPECT_EQ(r.height, 8);
}

// MA 0x0008f990 MAComponentImage::LoadProperties, MA 0x0008fd30 WriteAttributes.
TEST(GuiComponents, ImageProperties) {
    test::registerUnits();
    MAComponentImage image;
    moe::DBPropertyBag bag;
    bag.set("TextureName", Variant::makeString("menus\\a.tif"));
    bag.set("Source Rect", rectVariant({1, 2, 30, 40}));
    bag.set("TextureColor", colourVariant({9, 8, 7, 6}));
    bag.set("TextureAlpha", Variant::makeInt32(200));
    bag.set("AdditiveBlend", Variant::makeInt32(1));
    EXPECT_TRUE(image.loadProperties(bag));
    EXPECT_EQ(image.textureName(), "menus\\a.tif");
    EXPECT_EQ(image.source().width, 30);
    EXPECT_EQ(image.colour(), (Rgba8{9, 8, 7, 6}));
    EXPECT_EQ(image.alpha(), 200);
    EXPECT_EQ(image.blending(), 3); // AdditiveBlend, and no TextureBlending
    bag.set("TextureBlending", Variant::makeInt32(4));
    image.loadProperties(bag);
    EXPECT_EQ(image.blending(), 4);
    moe::DBPropertyBag saved;
    image.saveProperties(saved);
    EXPECT_EQ(saved.find(moe::DBPropertyBag::hashKey("AdditiveBlend")), nullptr);
    MAComponentImage copy;
    copy.loadProperties(saved);
    EXPECT_EQ(copy.blending(), 4);
    EXPECT_EQ(copy.source().y, 2);
}

// MA 0x0008e0a0 MAComponentDebugText::LoadProperties (FontTextID through
// slot 22), MA 0x0008e770 WriteAttributes.
TEST(GuiComponents, DebugTextProperties) {
    test::registerUnits();
    MAComponentDebugText text;
    moe::DBPropertyBag bag;
    bag.set("FontPath", Variant::makeString("fonts\\x.mgfont"));
    bag.set("FontShadow", Variant::makeInt32(0));
    bag.set("AdditiveBlend", Variant::makeInt32(1));
    bag.set("FontTextID", Variant::makeUInt32(42));
    bag.set("FontColor2", colourVariant({1, 2, 3, 4}));
    bag.set("FontAlpha2", Variant::makeFloat(0.5f));
    bag.set("HorizontalJustification", Variant::makeInt32(1));
    bag.set("SecondsPerChar", Variant::makeFloat(0.25f));
    bag.set("TypingSoundEvent", Variant::makeString("FE_Type"));
    EXPECT_TRUE(text.loadProperties(bag));
    EXPECT_EQ(text.fontPath(), "fonts\\x.mgfont");
    EXPECT_FALSE(text.shadow());
    EXPECT_TRUE(text.additive());
    EXPECT_EQ(text.textId(), 42u);
    EXPECT_EQ(text.stateColour(2), (Rgba8{1, 2, 3, 4}));
    EXPECT_EQ(text.stateColour(1), (Rgba8{0x80, 0x80, 0x80, 0x80}));
    EXPECT_EQ(text.stateAlpha(2), 0.5f);
    EXPECT_EQ(text.horizontalJustification(), 1);
    EXPECT_EQ(text.secondsPerChar(), 0.25f);
    EXPECT_EQ(text.typingSoundEvent(), "FE_Type");
    moe::DBPropertyBag saved;
    text.saveProperties(saved);
    MAComponentDebugText copy;
    copy.loadProperties(saved);
    EXPECT_EQ(copy.stateColour(2), (Rgba8{1, 2, 3, 4}));
    EXPECT_EQ(copy.textId(), 42u);
    EXPECT_TRUE(copy.additive());
    EXPECT_FALSE(copy.shadow());
    EXPECT_EQ(*copy.getText(), u'\0'); // MA 0x0008d4f0
}

// MA 0x0008d2f0 MAComponentDebugText::Update: one character each time the
// game time passes the next-character time.
TEST(GuiComponents, DebugTextTypesOnGameTime) {
    test::registerUnits();
    MAComponentDebugText text;
    moe::DBPropertyBag bag;
    bag.set("SecondsPerChar", Variant::makeFloat(0.5f));
    text.loadProperties(bag);
    setGameTime(100.0);
    text.setTextA("abc"); // MA 0x0008d640: restarts the typing at the game time
    EXPECT_FALSE(text.textFromId());
    EXPECT_EQ(text.nextCharTime(), 100.0f);
    EXPECT_EQ(text.textLength(), 3u);
    EXPECT_TRUE(text.update());
    EXPECT_EQ(text.charsShown(), 0); // not past the time (equal)
    setGameTime(100.25);
    text.update();
    EXPECT_EQ(text.charsShown(), 1);
    EXPECT_EQ(text.nextCharTime(), 100.75f);
    text.update();
    EXPECT_EQ(text.charsShown(), 1);
    setGameTime(101.0);
    text.update();
    EXPECT_EQ(text.charsShown(), 2);
    setGameTime(102.0);
    text.update();
    text.update();
    setGameTime(103.0);
    text.update();
    EXPECT_EQ(text.charsShown(), 3); // the length
    // Without a writer (unit E06 pending) the draw never decides it is done.
    EXPECT_FALSE(text.typingDone());
    EXPECT_FALSE(text.isTypingDone());
    // Hidden components do not type.
    text.setTextA("abcd");
    text.setComponentFlags(text.componentFlags() & ~GoGuiComponent::kVisible);
    setGameTime(110.0);
    text.update();
    EXPECT_EQ(text.charsShown(), 0);
    // Skipping makes it done at once.
    text.setComponentFlags(text.componentFlags() | GoGuiComponent::kVisible);
    text.setTypingSkipped(true);
    text.update();
    EXPECT_TRUE(text.typingDone());
    EXPECT_TRUE(text.isTypingSkippedAndDone());
    setGameTime(0.0);
}

// MA 0x0008ced0 SetTextW, MA 0x0008d640 SetTextA, MA 0x0008d2b0 SetText,
// MA 0x0008d250 (the length): the flags each leaves.
TEST(GuiComponents, DebugTextSources) {
    test::registerUnits();
    MAComponentDebugText text;
    text.setTextW(u"wide text");
    EXPECT_FALSE(text.textFromId());
    EXPECT_TRUE(text.textIsWide());
    EXPECT_EQ(text.textLength(), 9u);
    // SetTextA leaves the wide flag: the length is still the wide text's.
    text.setTextA("ab");
    EXPECT_TRUE(text.textIsWide());
    EXPECT_EQ(text.textLength(), 9u);
    // SetText changes the id only.
    text.setText(7);
    EXPECT_EQ(text.textId(), 7u);
    EXPECT_FALSE(text.textFromId());
    // Typing at once (SecondsPerChar -1, the default) is done on update.
    text.update();
    EXPECT_TRUE(text.typingDone());
}

// MA 0x0008c400 / 0x0008be40: Health's uint32 colours; MA 0x0008ba20: the
// custom value, divided unsigned.
TEST(GuiComponents, HealthColoursAndCustomFill) {
    test::registerUnits();
    MAComponentHealth health;
    moe::DBPropertyBag bag;
    bag.set("FillColor", Variant::makeUInt32(0x00123456u));
    bag.set("FillAlpha", Variant::makeUInt8(0x40));
    bag.set("Indicator", Variant::makeInt32(MAComponentHealth::kCustom));
    health.loadProperties(bag);
    EXPECT_EQ(health.fillColour(), (Rgba8{0x12, 0x34, 0x56, 0xff}));
    EXPECT_EQ(health.fillAlpha(), 0x40);
    moe::DBPropertyBag saved;
    health.saveProperties(saved);
    EXPECT_EQ(saved.find(moe::DBPropertyBag::hashKey("FillColor"))->asUInt32(), 0x00123456u);
    EXPECT_EQ(saved.find(moe::DBPropertyBag::hashKey("BorderColor"))->asUInt32(), 0x00ffffffu);
    std::int32_t length = 100;
    health.fill(&length); // no custom maximum: unchanged
    EXPECT_EQ(length, 100);
    health.setCustom(3, 4);
    health.fill(&length);
    EXPECT_EQ(length, 75);
    length = 100;
    health.setCustom(-1, 2);
    health.fill(&length);
    EXPECT_EQ(length, static_cast<std::int32_t>(0xffffff9cu / 2u));
    // Another indicator without a vehicle leaves the length.
    MAComponentHealth bar;
    length = 50;
    bar.fill(&length);
    EXPECT_EQ(length, 50);
}

// MA 0x000a5810 MAComponentColorOverlay::Initialize (the alpha byte and the
// material's blend), MA 0x00084eb0 (SetOverlayColor), MA 0x000c3a60.
TEST(GuiComponents, ColorOverlayAlphaAndMaterial) {
    test::registerUnits();
    MAComponentColorOverlay overlay;
    moe::DBPropertyBag bag;
    bag.set("OverlayBlending", Variant::makeInt32(2));
    bag.set("OverlayAlpha", Variant::makeFloat(0.5f));
    bag.set("EnableFrame", Variant::makeInt32(1));
    overlay.loadProperties(bag);
    EXPECT_TRUE(overlay.frameEnabled());
    // The default is a Variant bool, which does not convert to an int32 (the
    // original's conversion table): a form without the key loses the frame.
    moe::DBPropertyBag empty;
    overlay.loadProperties(empty);
    EXPECT_FALSE(overlay.frameEnabled());
    overlay.setOverlayColour({10, 20, 30, 255});
    EXPECT_EQ(overlay.overlayColour(), (Rgba8{10, 20, 30, 255}));
    EXPECT_EQ(overlay.overlayAlpha(), 1.0f);
    overlay.setOverlayColour({10, 20, 30, 51});
    EXPECT_EQ(overlay.overlayAlpha(), static_cast<float>(51.0 * static_cast<double>(kInv255)));
    // Blending 2: the alpha byte from the alpha (ftol(alpha * 128)).
    bag.set("OverlayAlpha", Variant::makeFloat(0.5f));
    overlay.loadProperties(bag);
    EXPECT_TRUE(overlay.initialize());
    EXPECT_EQ(overlay.overlayColour()[3], 64);
    bag.set("OverlayBlending", Variant::makeInt32(3));
    overlay.loadProperties(bag);
    overlay.initialize();
    EXPECT_EQ(overlay.overlayColour()[3], 0x80);
    overlay.release();
}

// MA 0x000c4170 MAComponentMaskedImage::ApplyRenderState.
TEST(GuiComponents, MaskedImageRenderState) {
    test::registerUnits();
    test::RecordingMaterial image;
    test::RecordingMaterial mask;
    image.state.bits = 0x400;
    MaskedProbe masked;
    masked.setMaterials(&image, &mask);
    masked.applyRenderState();
    ASSERT_EQ(image.set.size(), 1u);
    engine::MaterialRenderState s = image.set.back();
    EXPECT_EQ((s.bits & engine::MaterialRenderState::kBlendMask) >> 2, 2u);
    EXPECT_EQ(s.bits & 0x400u, 0u);
    EXPECT_NE(s.bits & 0x100u, 0u);
    EXPECT_EQ(s.bits & 0x3u, 1u);
    EXPECT_NE(s.mask & engine::MaterialRenderState::kAlphaSet, 0u);
    EXPECT_EQ(s.alpha, static_cast<float>(128.0 * static_cast<double>(kInv255)));
    EXPECT_EQ(s.mask & 0x111u, 0x111u);
    // An alpha of 0xff: blending 2 becomes 1, and 255/255 is just over 1
    // before rounding, so no opacity is set.
    moe::DBPropertyBag bag;
    bag.set("TextureAlpha", Variant::makeInt32(0xff));
    masked.loadProperties(bag);
    image.state = {};
    masked.applyRenderState();
    s = image.set.back();
    EXPECT_EQ(masked.blending(), 1);
    EXPECT_EQ((s.bits & engine::MaterialRenderState::kBlendMask) >> 2, 1u);
    EXPECT_EQ(s.mask & engine::MaterialRenderState::kAlphaSet, 0u);
    masked.release();
    EXPECT_EQ(image.released, 1);
    EXPECT_EQ(mask.released, 1);
    EXPECT_EQ(masked.material(), nullptr);
}

// MA 0x000b0fa0, MA 0x000b1030 MAComponentSprite::Update, MA 0x000b0f40.
TEST(GuiComponents, SpriteWithoutMovie) {
    test::registerUnits();
    MAComponentSprite sprite;
    EXPECT_TRUE(sprite.showsNow());
    MAComponent parent;
    sprite.attachTo(&parent, false);
    moe::DBPropertyBag bag;
    bag.set("ParentStateRequiredToShow", Variant::makeInt32(3));
    bag.set("PlayWhilePaused", Variant::makeInt32(1));
    bag.set("AdditiveBlend", Variant::makeInt32(1));
    sprite.loadProperties(bag);
    EXPECT_TRUE(sprite.playWhilePaused());
    EXPECT_EQ(sprite.blending(), 3);
    EXPECT_FALSE(sprite.showsNow());
    sprite.setFixedFrame(2);
    EXPECT_TRUE(sprite.showsNow());
    EXPECT_TRUE(sprite.update());
    EXPECT_TRUE(sprite.initialize()); // no file: nothing to load
    bag.set("SpriteFile", Variant::makeString("sprites\\x.mgv"));
    sprite.loadProperties(bag);
    EXPECT_FALSE(sprite.initialize()); // the descriptor does not load (unit E06 pending)
    sprite.release();
    sprite.detach();
}

// MA 0x000886e0 MAComponentMovie::LoadProperties, MA 0x00087f00 Initialize.
TEST(GuiComponents, MovieProperties) {
    test::registerUnits();
    MAComponentMovie movie;
    moe::DBPropertyBag bag;
    bag.set("Movie", Variant::makeString("movie\\fe_bkg\\fe_bkg.mgv"));
    bag.set("MovieAlpha", Variant::makeInt32(100));
    bag.set("Target", Variant::makeString("screen"));
    movie.loadProperties(bag);
    EXPECT_EQ(movie.moviePath(), "movie\\fe_bkg\\fe_bkg.mgv");
    EXPECT_EQ(movie.target(), "screen");
    EXPECT_EQ(movie.alpha(), 100);
    EXPECT_EQ(movie.blending(), 2);
    EXPECT_FALSE(movie.initialize());
    EXPECT_TRUE(movie.update());
    EXPECT_TRUE(movie.render());
    movie.release();
    moe::DBPropertyBag saved;
    movie.saveProperties(saved);
    EXPECT_EQ(saved.find(moe::DBPropertyBag::hashKey("Target"))->asString(), "screen");
}

// The game-frame part of MA 0x000a4330 MAComponentPowerupIcon::Render.
TEST(GuiComponents, PowerupIconAlphaOutsideAGame) {
    test::registerUnits();
    MAComponentPowerupIcon icon;
    moe::DBPropertyBag bag;
    bag.set("ImageAlpha", Variant::makeFloat(0.5f));
    bag.set("ImageFadeTime", Variant::makeFloat(3.0f));
    icon.loadProperties(bag);
    EXPECT_EQ(icon.fadeTime(), 3.0f);
    icon.refreshIcon();
    EXPECT_EQ(icon.drawAlpha(), 0.5f);
    EXPECT_TRUE(icon.initialize()); // not in the editor: no test image
    EXPECT_TRUE(icon.render());
}

// The swprintf the controller message uses.
TEST(GuiComponents, ControllerMessageFormat) {
    EXPECT_EQ(formatWithInt(u"Port %d", 3), u"Port 3");
    EXPECT_EQ(formatWithInt(u"%02d%%", 5), u"05%");
    EXPECT_EQ(formatWithInt(u"%-3d|", 7), u"7  |");
    EXPECT_EQ(formatWithInt(u"%s %d", 5), u"%s 5");
    EXPECT_EQ(formatWithInt(u"%d %d", 5), u"5 %d");
    EXPECT_EQ(formatWithInt(u"%x", 255), u"ff");
}

// MA 0x000c3d20 (Attach), MA 0x000c3c00 (the visitor), MA 0x000c3cf0 (the
// walk), MA 0x000c3cb0 (Update).
TEST(GuiComponents, ControllerMonitorWalksTheForm) {
    test::registerUnits();
    engine::GoGuiForm form;
    engine::GoGuiRootComponent root;
    MAComponentDebugText prompt;     // tab 1
    MAComponentDebugText message;    // tab 2, the root's second child
    MAComponentDebugText nested;     // tab 2, under the first child
    MAComponentImage localOnly;      // tab 3
    MAComponentColorOverlay overlay; // tab 4
    prompt.setTabId(1);
    message.setTabId(2);
    nested.setTabId(2);
    localOnly.setTabId(3);
    overlay.setTabId(4);
    overlay.setOverlayColour({10, 20, 30, 40});
    form.setRoot(&root);
    // root: localOnly(child: nested), prompt, message, overlay
    overlay.attachTo(&root, false);
    message.attachTo(&root, false);
    prompt.attachTo(&root, false);
    localOnly.attachTo(&root, false);
    nested.attachTo(&localOnly, false);
    localOnly.setComponentFlags(localOnly.componentFlags() & ~GoGuiComponent::kVisible);

    ControllerMonitor::setNetworkCheck(false);
    ControllerMonitor monitor;
    EXPECT_EQ(ControllerMonitor::instance(), &monitor);
    EXPECT_FALSE(monitor.hasForm());
    monitor.attach(&form);
    EXPECT_TRUE(monitor.hasForm());
    EXPECT_EQ(monitor.prompt(), &prompt);
    // The walk visits the first child, the walk of its siblings, then its
    // child chain: the nested text comes last and is the message.
    EXPECT_EQ(monitor.message(), &nested);
    EXPECT_TRUE(nested.textIsWide()); // the message was written
    EXPECT_TRUE(localOnly.isVisible());
    EXPECT_EQ(overlay.overlayColour()[3], 40);
    EXPECT_EQ(monitor.port(), 0u);
    EXPECT_TRUE(monitor.update()); // no local players (unit G03 pending)

    ControllerMonitor::setNetworkCheck(true);
    monitor.attach(&form);
    EXPECT_FALSE(localOnly.isVisible());
    EXPECT_EQ(overlay.overlayColour(), (Rgba8{10, 20, 30, 0xff}));
    EXPECT_EQ(overlay.overlayAlpha(), 1.0f);
    // MA 0x000c3ab0 CheckActivePorts over the play mask (0x0034e19c, port 0
    // alone as the image has it): no input layer, so port 0's pad is missing
    // and its port (1) is the one reported; the others are not checked.
    EXPECT_EQ(CD1Net::playMask(), 1u);
    EXPECT_FALSE(monitor.portConnected(0));
    for (int i = 1; i < 4; ++i)
        EXPECT_TRUE(monitor.portConnected(i));
    EXPECT_FALSE(monitor.update());
    EXPECT_EQ(monitor.port(), 1u);
    // No active port: nothing is checked.
    CD1Net::setPlayMask(0);
    EXPECT_TRUE(monitor.update());
    CD1Net::destroy(); // the play mask back to the image's
    ControllerMonitor::setNetworkCheck(false);

    nested.detach();
    for (GoGuiComponent* c : {static_cast<GoGuiComponent*>(&localOnly), static_cast<GoGuiComponent*>(&prompt),
                              static_cast<GoGuiComponent*>(&message), static_cast<GoGuiComponent*>(&overlay)})
        c->detach();
    form.setRoot(nullptr);
}
