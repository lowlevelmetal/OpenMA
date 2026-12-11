// Unit G37: the HUD instruments (MAComponentRadar, Compass, Directicator,
// StatText, TargetingModeIndicator, Wep, HUDArrow, Damage, Link), without
// game data. Each test names the original function whose rule it checks.
#include "GuiTestSupport.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiRootComponent.h"
#include "game/gui/MAComponentCompass.h"
#include "game/gui/MAComponentDamage.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentDirecticator.h"
#include "game/gui/MAComponentHUDArrow.h"
#include "game/gui/MAComponentImage.h"
#include "game/gui/MAComponentLink.h"
#include "game/gui/MAComponentRadar.h"
#include "game/gui/MAComponentStatText.h"
#include "game/gui/MAComponentTargetingModeIndicator.h"
#include "game/gui/MAComponentWep.h"

#include <gtest/gtest.h>

#include <bit>
#include <string>

using namespace ma;
using namespace ma::game;
using engine::GoGuiComponent;
using engine::GoGuiRect;
using moe::Variant;

namespace {

// A game frame of `dt` seconds on the game timer (MA 0x0001f1b0 Timer::Step):
// the frame time 0x00364600 the flashing and the pulse read.
void stepGameTimer(double dt) {
    static double now = 0.0;
    now += dt;
    engine::gameTimer().step(dt, now);
}

// The fallback of the bag reads below (kept alive: get returns a reference).
const Variant kNone;

template <typename T>
T* makeNode(engine::GoGuiForm& form) {
    return static_cast<T*>(form.createNode(T::staticClassId()));
}

} // namespace

// MA 0x00234fa0 ... 0x00235180 (the StaticInit_Register stubs) and the
// classes' Create functions.
TEST(GuiHudInstruments, FactoriesMakeEveryClass) {
    test::registerUnits();
    for (const char* name : {"MAComponentWep", "MAComponentTargetingModeIndicator", "MAComponentStatText",
                             "MAComponentDirecticator", "MAComponentCompass", "MAComponentRadar",
                             "MAComponentHUDArrow", "MAComponentDamage", "MAComponentLink"}) {
        SCOPED_TRACE(name);
        const engine::RuntimeFactory factory = engine::registry().runtimeFactory(engine::classId(name));
        ASSERT_NE(factory, nullptr);
        const std::unique_ptr<engine::RuntimeObj> object = factory();
        ASSERT_TRUE(object);
        EXPECT_EQ(object->className(), name);
        EXPECT_TRUE(object->isKindOf(MAComponent::staticClassId()));
    }
    MAComponentWep wep;
    EXPECT_TRUE(wep.isKindOf(MAComponentDebugText::staticClassId()));
    MAComponentStatText stat;
    EXPECT_TRUE(stat.isKindOf(MAComponentDebugText::staticClassId()));
    MAComponentDirecticator directicator;
    EXPECT_TRUE(directicator.isKindOf(MAComponentCompass::staticClassId()));
    EXPECT_STREQ(wep.typeDescription(), "HUD: Weapon Ammo Count");
    EXPECT_STREQ(stat.typeDescription(), "HUD: Statistic Text");
    EXPECT_STREQ(directicator.typeDescription(), "HUD: 'Directicator'");
    EXPECT_STREQ(MAComponentRadar().typeDescription(), "HUD: Local Object Radar");
    EXPECT_STREQ(MAComponentLink().helpText(), "For demonstrating component linking.");
    // HUDArrow and Damage keep GoGuiComponent's help text (slot 15).
    EXPECT_STREQ(MAComponentDamage().helpText(), "No description is available");
}

// MA 0x000bf950, 0x000be530, 0x000bce40, 0x000b5900, 0x000b48d0,
// 0x000c2cb0, 0x000c25f0, 0x000c3320, 0x000b4050: the constructors.
TEST(GuiHudInstruments, ConstructorsKeepTheOriginalDefaults) {
    test::registerUnits();
    MAComponentRadar radar;
    EXPECT_EQ(radar.flags(), 0x11u);
    EXPECT_EQ(radar.radarDistance(), 30.0f);
    EXPECT_EQ(radar.refreshMs(), 5000u);
    EXPECT_TRUE(radar.viewAligned());
    EXPECT_FALSE(radar.showAnimation());
    EXPECT_TRUE(radar.objectiveBlips());
    EXPECT_EQ(radar.style(0).colour, (Rgba8{0x80, 0x80, 0x80, 0xff}));
    EXPECT_EQ(radar.style(1).colour, (Rgba8{0x00, 0x60, 0x68, 0xff}));
    EXPECT_EQ(radar.style(4).colour, (Rgba8{0x00, 0x10, 0x70, 0xff}));
    EXPECT_EQ(radar.style(6).colour, (Rgba8{0x80, 0x80, 0x80, 0xff}));
    EXPECT_EQ(radar.style(3).size, 5);
    EXPECT_TRUE(radar.style(3).useSpriteSize);

    MAComponentCompass compass;
    EXPECT_EQ(compass.textureAlpha(), 0x80);
    EXPECT_EQ(compass.colour(), (Rgba8{0x80, 0x80, 0x80, 0xff}));
    EXPECT_TRUE(compass.drawn());

    MAComponentDirecticator directicator;
    EXPECT_EQ(directicator.previousDirection(), 1.0f);
    EXPECT_EQ(std::bit_cast<std::uint32_t>(directicator.targetDistance()), 0x7e967699u);
    EXPECT_EQ(directicator.radarDistance(), 1.0f);

    MAComponentStatText stat;
    EXPECT_EQ(stat.flags(), 0x11u);
    EXPECT_FALSE(stat.textFromId());
    EXPECT_EQ(stat.flashingColour(), (Rgba8{0x00, 0x00, 0x60, 0x80}));
    EXPECT_EQ(stat.flashAlpha(), 1.0f);

    MAComponentTargetingModeIndicator indicator;
    EXPECT_EQ(indicator.colour(1), (Rgba8{0x80, 0x80, 0x80, 0xff}));
    EXPECT_EQ(indicator.alpha(0), 0x80);
    EXPECT_EQ(indicator.mode(), 0);

    MAComponentDamage damage;
    EXPECT_EQ(damage.flags(), 0x10u); // |= 0x10 only
    EXPECT_EQ(damage.chassis(), 12);
    MAComponentHUDArrow arrow;
    EXPECT_EQ(arrow.flags(), 0x10u);
    MAComponentWep wep;
    EXPECT_FALSE(wep.textFromId());
    EXPECT_EQ(wep.flags(), 0x11u);
}

// MA 0x000c11e0 / 0x000c1750, 0x000beb00 / 0x000bedb0, 0x000bdc00 /
// 0x000bd780, 0x000b6ac0 / 0x000b62e0, 0x000b5010 / 0x000b5380: the
// attributes and their Variant types.
TEST(GuiHudInstruments, AttributesLoadAndSave) {
    test::registerUnits();
    {
        moe::DBPropertyBag bag;
        bag.set("RadarDist", Variant::makeFloat(120.0f));
        bag.set("RadarRefresh", Variant::makeUInt32(250));
        bag.set("RadarViewAligned", Variant::makeInt32(0));
        bag.set("BlipColor3", colourVariant({1, 2, 3, 4}));
        bag.set("BlipSize3", Variant::makeInt32(9));
        bag.set("BlipSprite3", Variant::makeString("\\sprites\\blip.mgv"));
        bag.set("BlipUseSize3", Variant::makeInt32(0));
        MAComponentRadar radar;
        ASSERT_TRUE(radar.loadProperties(bag));
        EXPECT_EQ(radar.radarDistance(), 120.0f);
        EXPECT_EQ(radar.refreshMs(), 250u);
        EXPECT_FALSE(radar.viewAligned());
        EXPECT_EQ(radar.style(3).colour, (Rgba8{1, 2, 3, 4}));
        EXPECT_EQ(radar.style(3).size, 9);
        EXPECT_EQ(radar.style(3).sprite, "\\sprites\\blip.mgv");
        EXPECT_FALSE(radar.style(3).useSpriteSize);
        moe::DBPropertyBag saved;
        ASSERT_TRUE(radar.saveProperties(saved));
        EXPECT_EQ(saved.get("RadarRefresh", kNone).type(), Variant::makeUInt32(0).type());
        EXPECT_EQ(saved.get("BlipSize6", kNone).asInt32(), 5);
        EXPECT_EQ(saved.get("ShowAnimation", kNone).asInt32(), 0);
    }
    {
        moe::DBPropertyBag bag;
        bag.set("TextureName", Variant::makeString("\\menus\\hud\\compass.mat"));
        bag.set("SourceRect", rectVariant({0, 0, 256, 32}));
        bag.set("TextureAlpha", Variant::makeInt32(100));
        bag.set("LinkedID", Variant::makeUInt32(7));
        bag.set("TimeChanging", Variant::makeFloat(0.5f));
        bag.set("MaxDistanceFactor", Variant::makeFloat(2.0f));
        MAComponentDirecticator directicator;
        ASSERT_TRUE(directicator.loadProperties(bag));
        EXPECT_EQ(directicator.linkedId(), 7u);
        EXPECT_EQ(directicator.materialPath(), "\\menus\\hud\\compass.mat");
        EXPECT_EQ(directicator.sourceRect().width, 256);
        EXPECT_EQ(directicator.textureAlpha(), 100);
        moe::DBPropertyBag saved;
        ASSERT_TRUE(directicator.saveProperties(saved));
        EXPECT_EQ(saved.get("TimeChanging", kNone).asFloat(), 0.5f);
        EXPECT_EQ(saved.get("MaxDistanceFactor", kNone).asFloat(), 2.0f);
        EXPECT_EQ(variantRect(saved.get("SourceRect", kNone)).height, 32);
    }
    {
        moe::DBPropertyBag bag;
        bag.set("StatType", Variant::makeInt32(1));
        bag.set("FlashComponent", Variant::makeInt32(1));
        bag.set("TimeAtFlashStage2", Variant::makeFloat(0.75f));
        bag.set("FlashingFontColor", colourVariant({9, 8, 7, 6}));
        MAComponentStatText stat;
        ASSERT_TRUE(stat.loadProperties(bag));
        EXPECT_EQ(stat.statType(), 1);
        EXPECT_TRUE(stat.flashes());
        EXPECT_EQ(stat.flashingColour(), (Rgba8{9, 8, 7, 6}));
        moe::DBPropertyBag saved;
        ASSERT_TRUE(stat.saveProperties(saved));
        EXPECT_EQ(saved.get("TimeAtFlashStage2", kNone).asFloat(), 0.75f);
        EXPECT_EQ(saved.get("MinOpaqueAlpha", kNone).asFloat(), std::bit_cast<float>(0x3ecccccdu));
    }
    {
        moe::DBPropertyBag bag;
        bag.set("SpriteFile1", Variant::makeString("multi.mgv"));
        bag.set("SpriteAlpha1", Variant::makeInt32(64));
        bag.set("AdditiveBlend", Variant::makeInt32(1));
        MAComponentTargetingModeIndicator indicator;
        ASSERT_TRUE(indicator.loadProperties(bag));
        EXPECT_EQ(indicator.spriteFile(1), "multi.mgv");
        EXPECT_EQ(indicator.alpha(1), 64);
        EXPECT_TRUE(indicator.additive());
    }
}

// MA 0x000b5fc0 MAComponentStatText::Update, MA 0x000b5c60, MA 0x000b5d30:
// without a game the statistics are empty; an unknown one reads "Invalid
// Value".
TEST(GuiHudInstruments, StatTextWithoutAGame) {
    test::registerUnits();
    MAComponentStatText stat;
    EXPECT_TRUE(stat.update()); // ammunition: no vehicle, empty, true
    EXPECT_EQ(stat.narrowText(), "");
    moe::DBPropertyBag bag;
    bag.set("StatType", Variant::makeInt32(1));
    ASSERT_TRUE(stat.loadProperties(bag));
    EXPECT_FALSE(stat.update()); // lives: no game, false
    bag.set("StatType", Variant::makeInt32(5));
    ASSERT_TRUE(stat.loadProperties(bag));
    EXPECT_TRUE(stat.update());
    EXPECT_EQ(stat.narrowText(), "Invalid Value");
}

// MA 0x000b5a10 (the flashing): four stages on game time, a stage of 0 s
// skipped; outside the limits the normal colour and full alpha come back.
TEST(GuiHudInstruments, StatTextFlashesInStages) {
    test::registerUnits();
    MAComponentStatText stat;
    moe::DBPropertyBag bag;
    bag.set("FlashComponent", Variant::makeInt32(1));
    ASSERT_TRUE(stat.loadProperties(bag));
    stat.setStateColour(MAComponentStatText::kFlashState, {1, 2, 3, 4}, 1.0f);
    ASSERT_TRUE(stat.initialize()); // no font: the colour saved
    EXPECT_EQ(stat.savedColour(), (Rgba8{1, 2, 3, 4}));

    engine::gameTimer().reset(0.0);
    stepGameTimer(0.125);
    const float minAlpha = std::bit_cast<float>(0x3ecccccdu);
    const double range = 1.0 - static_cast<double>(minAlpha);
    // Stage 0 (0.5 s): full alpha; the stage ends once the timer is past it.
    for (int i = 0; i < 4; ++i) {
        stat.updateFlash(-1.0f);
        EXPECT_EQ(stat.flashStage(), 0);
        EXPECT_EQ(stat.stateAlpha(MAComponentStatText::kFlashState), 1.0f);
    }
    EXPECT_EQ(stat.stateColour(MAComponentStatText::kFlashState), (Rgba8{0x00, 0x00, 0x60, 0x80}));
    stat.updateFlash(-1.0f); // 0.625 > 0.5
    EXPECT_EQ(stat.flashStage(), 1);
    EXPECT_EQ(stat.flashTimer(), 0.0f);
    // Stage 1 (0.25 s): fading by (max - min) / 0.25 per second.
    stat.updateFlash(-1.0f);
    const auto faded = static_cast<float>(1.0 - range / 0.25 * 0.125);
    EXPECT_EQ(stat.flashAlpha(), faded);
    stat.updateFlash(-1.0f);
    EXPECT_EQ(stat.flashAlpha(), minAlpha); // clamped at the minimum
    stat.updateFlash(-1.0f);                // past 0.25: stage 2 is 0 s long, so 3
    EXPECT_EQ(stat.flashStage(), 3);
    stat.updateFlash(-1.0f);
    EXPECT_EQ(stat.flashAlpha(), static_cast<float>(range / 0.25 * 0.125 + static_cast<double>(minAlpha)));
    // Outside the lower limit: the normal colour and the maximum alpha.
    bag.set("UseLowerLimit", Variant::makeInt32(1));
    bag.set("FlashRangeLowerLimit", Variant::makeFloat(0.5f));
    ASSERT_TRUE(stat.loadProperties(bag));
    stat.updateFlash(0.25f);
    EXPECT_EQ(stat.flashStage(), 0);
    EXPECT_EQ(stat.stateColour(MAComponentStatText::kFlashState), (Rgba8{1, 2, 3, 4}));
    EXPECT_EQ(stat.stateAlpha(MAComponentStatText::kFlashState), 1.0f);
    stat.updateFlash(std::bit_cast<float>(0x7fc00000u)); // NaN is outside
    EXPECT_EQ(stat.stateColour(MAComponentStatText::kFlashState), (Rgba8{1, 2, 3, 4}));
}

// MA 0x000c32f0 / 0x000c3380 (the link search) and MA 0x000c3540.
TEST(GuiHudInstruments, LinkFindsByTabAndClass) {
    test::registerUnits();
    engine::GoGuiForm form;
    auto* root = static_cast<engine::GoGuiRootComponent*>(
        form.createNode(engine::GoGuiRootComponent::staticClassId()));
    auto* image = makeNode<MAComponentImage>(form);
    auto* radar = makeNode<MAComponentRadar>(form);
    auto* link = makeNode<MAComponentLink>(form);
    ASSERT_TRUE(root && image && radar && link);
    root->setTabId(5);
    image->setTabId(5);
    radar->setTabId(5);
    MAComponentLink::setLinkClassFilter(0);
    EXPECT_EQ(MAComponentLink::findLinked(&form, 5), image); // the root is skipped
    MAComponentLink::setLinkClassFilter(MAComponentRadar::staticClassId());
    EXPECT_EQ(MAComponentLink::findLinked(&form, 5), radar);
    EXPECT_EQ(MAComponentLink::findLinked(&form, 6), nullptr);
    EXPECT_EQ(MAComponentLink::findLinked(nullptr, 5), nullptr);
    moe::DBPropertyBag bag;
    bag.set("LinkedID", Variant::makeUInt32(5));
    ASSERT_TRUE(link->loadProperties(bag));
    ASSERT_TRUE(link->initialize());
    EXPECT_EQ(link->linked(), radar);
    MAComponentLink::setLinkClassFilter(0);
}

// MA 0x000bcee0 (Initialize: the radar and its range) and MA 0x000bd010
// (Update: shown with a radar, the alpha's ramps and holds).
TEST(GuiHudInstruments, DirecticatorPulses) {
    test::registerUnits();
    engine::GoGuiForm form;
    auto* radar = makeNode<MAComponentRadar>(form);
    auto* directicator = makeNode<MAComponentDirecticator>(form);
    auto* orphan = makeNode<MAComponentDirecticator>(form);
    ASSERT_TRUE(radar && directicator && orphan);
    radar->setTabId(3);
    moe::DBPropertyBag bag;
    bag.set("LinkedID", Variant::makeUInt32(3));
    ASSERT_TRUE(directicator->loadProperties(bag));
    ASSERT_TRUE(directicator->initialize());
    EXPECT_EQ(directicator->radar(), radar);
    EXPECT_EQ(directicator->radarDistance(), 30.0f);
    ASSERT_TRUE(orphan->initialize());
    EXPECT_EQ(orphan->radar(), nullptr);
    EXPECT_TRUE(orphan->update());
    EXPECT_FALSE(orphan->isVisible()); // hidden without a radar

    engine::gameTimer().reset(0.0);
    stepGameTimer(0.125);
    directicator->setComponentFlags(directicator->componentFlags() & ~GoGuiComponent::kVisible);
    // Holding after a rise: the maximum. No target (1e38 away) makes the
    // hold 0 s, so the fall starts.
    EXPECT_TRUE(directicator->update());
    EXPECT_TRUE(directicator->isVisible());
    EXPECT_EQ(directicator->textureAlpha(), 0x80);
    EXPECT_EQ(directicator->direction(), -1.0f);
    EXPECT_EQ(directicator->previousDirection(), 0.0f);
    EXPECT_EQ(directicator->timer(), 0.0f);
    EXPECT_TRUE(directicator->update()); // falling: 1 - 0 / 0.25
    EXPECT_EQ(directicator->textureAlpha(), 0x80);
    EXPECT_TRUE(directicator->update()); // 1 - 0.125 / 0.25
    EXPECT_EQ(directicator->textureAlpha(), 0x40);
    EXPECT_TRUE(directicator->update()); // 1 - 0.25 / 0.25; then past 0.25 s
    EXPECT_EQ(directicator->textureAlpha(), 0);
    EXPECT_EQ(directicator->direction(), 0.0f); // -(0) after the fall: holding
    EXPECT_EQ(directicator->previousDirection(), -1.0f);
    EXPECT_TRUE(directicator->update()); // holding at the minimum
    EXPECT_EQ(directicator->textureAlpha(), 0);
    EXPECT_EQ(directicator->timer(), 0.125f); // the hold is clamped to MaxDistanceFactor (1 s)
}

// MA 0x000be3c0 (the compass's angle) and MA 0x000bd3d0 (the
// directicator's): without a game, -pi/2 and pi/2 - pi/2, not drawn.
TEST(GuiHudInstruments, HeadingWithoutAVehicle) {
    test::registerUnits();
    MAComponentCompass compass;
    EXPECT_EQ(std::bit_cast<std::uint32_t>(static_cast<float>(compass.headingAngle())), 0xbfc90fdbu);
    MAComponentDirecticator directicator;
    EXPECT_EQ(static_cast<float>(directicator.headingAngle()), 0.0f);
    EXPECT_FALSE(directicator.drawn());
    EXPECT_EQ(directicator.findObjectiveTarget(Vec3{1.0f, 2.0f, 3.0f}), (Vec3{0.0f, 0.0f, 0.0f}));
}

// MA 0x000bf6a0 (the blip's rectangle) and MA 0x000c2410 (the refresh).
TEST(GuiHudInstruments, RadarPlacesBlipsAndRefreshes) {
    test::registerUnits();
    MAComponentRadar radar;
    MAComponentRadar::Blip blip;
    blip.x = 10.0f;
    blip.y = -5.0f;
    GoGuiRect out;
    ASSERT_TRUE(radar.placeBlip(blip, 100.0f, 100.0f, 0.0f, &out));
    EXPECT_EQ(out.x, 107); // 10 - 2.5 + 100, truncated
    EXPECT_EQ(out.y, 92);  // -5 - 2.5 + 100
    EXPECT_EQ(out.width, 5);
    EXPECT_EQ(out.height, 5);
    // View aligned, turned by -pi/2: (x, y) becomes (-y... ) as (x cos - y
    // sin, x sin + y cos) with the sine -1.
    ASSERT_TRUE(radar.placeBlip(blip, 100.0f, 100.0f, std::bit_cast<float>(0x3fc90fdbu), &out));
    EXPECT_EQ(out.x, 92); // -5 - 2.5 + 100
    EXPECT_EQ(out.y, 87); // -10 - 2.5 + 100
    moe::DBPropertyBag bag;
    bag.set("RadarViewAligned", Variant::makeInt32(0));
    ASSERT_TRUE(radar.loadProperties(bag));
    ASSERT_TRUE(radar.placeBlip(blip, 100.0f, 100.0f, std::bit_cast<float>(0x3fc90fdbu), &out));
    EXPECT_EQ(out.x, 107);

    engine::gameTimer().reset(10.0);
    ASSERT_TRUE(radar.initialize());
    EXPECT_EQ(radar.lastRefreshMs(), 10000u);
    engine::gameTimer().reset(15.0); // 5000 ms: not more than RadarRefresh
    EXPECT_TRUE(radar.update());
    EXPECT_EQ(radar.lastRefreshMs(), 10000u);
    engine::gameTimer().reset(16.0);
    EXPECT_TRUE(radar.update());
    EXPECT_EQ(radar.lastRefreshMs(), 16000u);
    EXPECT_FALSE(radar.objectiveBlips()); // no vehicle
    EXPECT_TRUE(radar.blips().empty());
    radar.release();
}

// MA 0x000c2bd0 (the paper doll's armour locations), MA 0x000b4110 (the
// weapon text without a vehicle), MA 0x000b4520 / 0x000b4760 (the indicator
// without sprites).
TEST(GuiHudInstruments, SmallInstruments) {
    test::registerUnits();
    EXPECT_EQ(MAComponentDamage::partLocation(1), 0);
    EXPECT_EQ(MAComponentDamage::partLocation(2), 2);
    EXPECT_EQ(MAComponentDamage::partLocation(5), 5);
    EXPECT_EQ(MAComponentDamage::partLocation(0), -1);
    EXPECT_EQ(MAComponentDamage::partLocation(6), -1);
    MAComponentDamage damage;
    EXPECT_TRUE(damage.update());
    EXPECT_TRUE(damage.render());
    EXPECT_EQ(damage.mech(), nullptr);

    MAComponentWep wep;
    EXPECT_TRUE(wep.update());
    EXPECT_EQ(wep.narrowText(), "0");

    MAComponentTargetingModeIndicator indicator;
    EXPECT_TRUE(indicator.initialize()); // no files
    EXPECT_TRUE(indicator.update());
    EXPECT_TRUE(indicator.render());
    indicator.release();

    MAComponentHUDArrow arrow;
    EXPECT_TRUE(arrow.initialize()); // no model
    EXPECT_EQ(arrow.node(), nullptr);
    arrow.release();
}
