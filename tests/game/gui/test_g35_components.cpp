// Unit G35: the barrels (MAComponentCycle, CycleMechs, CycleMission), the
// barrel selection components and arrows, the slider and its arrow, the list
// and the check box, without game data. Each test names the original
// function whose rule it checks.
#include "../frontend/FrontEndTestSupport.h"
#include "GuiTestSupport.h"
#include "TestData.h"
#include "core/File.h"
#include "core/X87.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiRootComponent.h"
#include "game/gui/MAComponentCheck.h"
#include "game/gui/MAComponentCycle.h"
#include "game/gui/MAComponentCycleArrow.h"
#include "game/gui/MAComponentCycleMechs.h"
#include "game/gui/MAComponentCycleSelection.h"
#include "game/gui/MAComponentList.h"
#include "game/gui/MAComponentSlider.h"
#include "game/world/World.h"
#include "input/Channels.h"
#include "vfs/FileManager.h"
#include "vfs/XdvdfsImage.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

using namespace ma;
using namespace ma::game;
using engine::GoGuiComponent;
using moe::Variant;

namespace {

// The game timer's frame time (the double 0x00364600) set to `dt` seconds.
void setFrameTime(double dt) {
    engine::gameTimer().reset(0.0);
    engine::gameTimer().step(dt, 0.0);
}

struct Listener : MAComponentCycle::Listener {
    int selections = 0;
    int states = 0;
    void onCycleSelectionChanged() override { ++selections; }
    void onCycleStateChanged() override { ++states; }
};

void addItems(MAComponentCycle& barrel, int count) {
    for (int i = 0; i < count; ++i) {
        const std::string text = "Item" + std::to_string(i);
        barrel.addItem(std::u16string(text.begin(), text.end()), 100u + static_cast<std::uint32_t>(i), i * 2,
                       i % 2 == 0);
    }
}

} // namespace

// MA 0x00234d80 ... 0x00235080 (the StaticInit_Register stubs) and the
// classes' Create functions.
TEST(G35Components, FactoriesMakeEveryClass) {
    game::test::registerUnits();
    const std::pair<const char*, const char*> classes[] = {
        {"MAComponentCycle", "MAComponent"},
        {"MAComponentCycleMechs", "MAComponentCycle"},
        {"MAComponentCycleMission", "MAComponentCycle"},
        {"MAComponentCycleSelectionText", "MAComponentDebugText"},
        {"MAComponentCycleSelectionMovie", "MAComponentMovie"},
        {"MAComponentCycleSelectionSprite", "MAComponentSprite"},
        {"MAComponentCycleArrow", "MAComponentSprite"},
        {"MAComponentMechSelectionProfile", "MAComponentSprite"},
        {"MAComponentSlider", "MAComponentMaskedImage"},
        {"MAComponentSliderArrow", "MAComponentSprite"},
        {"MAComponentList", "MAComponent"},
        {"MAComponentCheck", "MAComponentDebugText"},
    };
    for (const auto& [name, parent] : classes) {
        SCOPED_TRACE(name);
        const engine::RuntimeFactory factory = engine::registry().runtimeFactory(engine::classId(name));
        ASSERT_NE(factory, nullptr);
        const std::unique_ptr<engine::RuntimeObj> object = factory();
        ASSERT_TRUE(object);
        EXPECT_EQ(object->className(), name);
        EXPECT_TRUE(object->isKindOf(engine::classId(parent)));
        EXPECT_TRUE(object->isKindOf(MAComponent::staticClassId()));
        const auto* c = static_cast<const GoGuiComponent*>(object.get());
        EXPECT_EQ(c->componentFlags(), 0x1fu); // MAComponent's 0x1e | 9
    }
}

// MA 0x000b9b70 MAComponentCycle::ctor, MA 0x000b7eb0 / 0x000b7ec0.
TEST(G35Components, BarrelConstructor) {
    MAComponentCycle barrel;
    EXPECT_EQ(barrel.selectedIndex(), -1);
    EXPECT_EQ(barrel.itemCount(), 0);
    EXPECT_EQ(barrel.port(), -1);
    EXPECT_EQ(barrel.scrollTime(), 0.125f);
    EXPECT_TRUE(barrel.vertical());
    EXPECT_FALSE(barrel.loops());
    EXPECT_EQ(barrel.itemsShown(), 3);
    EXPECT_EQ(barrel.focusedAlpha(), 1.0f);
    EXPECT_EQ(barrel.unfocusedAlpha(), 1.0f);
    for (int i = 0; i < MAComponentCycle::kTypes; ++i) {
        EXPECT_EQ(barrel.framesPerItem(i), 1);
        EXPECT_EQ(barrel.frameOffset(i), 0);
        EXPECT_EQ(barrel.colour(i), (Rgba8{0x80, 0x80, 0x80, 0x80}));
        EXPECT_EQ(barrel.alpha(i), 1.0f);
    }
    EXPECT_STREQ(barrel.typeDescription(), "Barrel (Generic)");
    EXPECT_STREQ(barrel.helpText(), "A 'Barrel' list-box of sprite and text items.");
    EXPECT_EQ(barrel.flags() & 0x11u, 0x11u);
}

// MA 0x000bc360 AddItem, MA 0x000b8410, 0x000b86f0, 0x000b8730, 0x000b90f0,
// 0x000b9130, 0x000b86a0, 0x000b8630, 0x000b8440, 0x000b8b60, 0x000bc4a0.
TEST(G35Components, BarrelItems) {
    MAComponentCycle barrel;
    EXPECT_EQ(barrel.selectedId(), 0u);
    EXPECT_EQ(barrel.selectedValue(), -1);
    EXPECT_TRUE(barrel.selectedText().empty());
    addItems(barrel, 4);
    EXPECT_EQ(barrel.selectedIndex(), 0); // a negative selection becomes 0
    EXPECT_EQ(barrel.indexOfId(102), 2);
    EXPECT_EQ(barrel.indexOfId(7), -1);
    EXPECT_EQ(barrel.itemId(3), 103u);
    EXPECT_EQ(barrel.itemId(4), 0u);
    EXPECT_EQ(barrel.itemValue(3), 6);
    EXPECT_EQ(barrel.itemValue(-1), -1);
    Listener listener;
    barrel.setListener(&listener);
    EXPECT_TRUE(barrel.setSelected(103, true));
    EXPECT_EQ(listener.selections, 1);
    EXPECT_EQ(barrel.selectedId(), 103u);
    EXPECT_EQ(barrel.selectedValue(), 6);
    EXPECT_EQ(barrel.selectedText(), u"Item3");
    EXPECT_EQ(barrel.selectedTextA(), "Item3");
    EXPECT_FALSE(barrel.setSelected(9, true));
    EXPECT_TRUE(barrel.setSelectedIndex(1, false));
    EXPECT_EQ(listener.selections, 1);
    EXPECT_FALSE(barrel.setSelectedIndex(4, true));
    barrel.addItem(u"Later", 200, 9, true);
    EXPECT_EQ(barrel.selectedIndex(), 1); // a positive selection stays
    barrel.addItemA("Narrow", 201, 10, false);
    EXPECT_EQ(barrel.items().back().text, u"Narrow");
    barrel.clear();
    EXPECT_EQ(barrel.itemCount(), 0);
    EXPECT_EQ(barrel.selectedIndex(), -1);
}

// MA 0x000b8d90 and MA 0x000b8c40 on a horizontal barrel: no scrolling, the
// ends stop it unless it loops.
TEST(G35Components, HorizontalBarrelMoves) {
    MAComponentCycle barrel;
    moe::DBPropertyBag bag;
    bag.set("ListVertically", Variant::makeInt32(0));
    ASSERT_TRUE(barrel.loadProperties(bag));
    addItems(barrel, 2);
    Listener listener;
    barrel.setListener(&listener);
    EXPECT_FALSE(barrel.selectPrevious());
    EXPECT_TRUE(barrel.selectNext());
    EXPECT_EQ(barrel.selectedIndex(), 1);
    EXPECT_FALSE(barrel.scrollingForward());
    EXPECT_FALSE(barrel.selectNext());
    EXPECT_EQ(listener.selections, 1);
    // MA 0x000b8830: the arrows of a barrel that does not loop.
    EXPECT_TRUE(barrel.canMove(true));
    EXPECT_FALSE(barrel.canMove(false));
    bag.set("LoopComponents", Variant::makeInt32(1));
    ASSERT_TRUE(barrel.loadProperties(bag));
    EXPECT_TRUE(barrel.selectNext()); // wraps to the first
    EXPECT_EQ(barrel.selectedIndex(), 0);
    EXPECT_TRUE(barrel.selectPrevious()); // and back to the last
    EXPECT_EQ(barrel.selectedIndex(), 1);
    EXPECT_TRUE(barrel.canMove(true));
    EXPECT_TRUE(barrel.canMove(false));
}

// MA 0x000b8d90 / MA 0x000b8c40 on a vertical barrel, MA 0x000b8960 and MA
// 0x000b89e0 (the scroll), MA 0x000b93d0 (Update).
TEST(G35Components, VerticalBarrelScrolls) {
    MAComponentCycle barrel;
    moe::DBPropertyBag bag;
    bag.set("LoopComponents", Variant::makeInt32(1));
    ASSERT_TRUE(barrel.loadProperties(bag));
    addItems(barrel, 2);
    // Fewer than three items: a vertical barrel does not wrap.
    EXPECT_FALSE(barrel.selectPrevious());
    addItems(barrel, 1);
    EXPECT_TRUE(barrel.selectPrevious()); // wraps with three
    EXPECT_EQ(barrel.selectedIndex(), 2);
    EXPECT_TRUE(barrel.scrollingBack());
    // No layout yet: the item height and gap are 0, so the offset is 0 and
    // the next update ends the scroll.
    EXPECT_EQ(barrel.scrollOffset(), 0);
    setFrameTime(1.0 / 30.0);
    EXPECT_TRUE(barrel.update());
    EXPECT_FALSE(barrel.scrollingBack());
    EXPECT_TRUE(barrel.selectNext());
    EXPECT_TRUE(barrel.scrollingForward());
    EXPECT_FALSE(barrel.selectNext()); // not while scrolling
    EXPECT_TRUE(barrel.update());
    EXPECT_FALSE(barrel.scrollingForward());
    EXPECT_EQ(barrel.selectedIndex(), 0);
}

namespace {

// A font in the INI form without pages (so that it loads without a
// renderer), 12 high: OpenMA's own test data, as tests/engine/text's.
constexpr std::string_view kTestFont = "[fileinfo]\r\n"
                                       "file_version = 1.20\r\n"
                                       "[mgFont]\r\n"
                                       "FontName  = Test\r\n"
                                       "PointSize = 12\r\n"
                                       "Flags     = 0x00000001\r\n"
                                       "Width     = 10\r\n"
                                       "Height    = 12\r\n"
                                       "Ascent    = 10\r\n"
                                       "FirstChar = 0x001f\r\n"
                                       "LastChar  = 0x0020\r\n"
                                       "BreakChar = 0x0020\r\n"
                                       "DefaultChar = 0x001f\r\n"
                                       "GlobalSpacing = 1\r\n"
                                       "NumCodes  = 2\r\n"
                                       "Ranges    = 1\r\n"
                                       "NumPages  = 0\r\n"
                                       "[GlyphRangeData]\r\n"
                                       "range     = 31, 33, 2\r\n"
                                       "[GlyphData]\r\n"
                                       "glyph     = 0x001f, 0x0002, 0, 8, 0, 8, 0, 0, 8, 12, 0.0, 0.0, 0.1, 0.1, 0\r\n"
                                       "glyph     = 0x0020, 0x0008, 0, 4, 0, 4, 0, 0, 0, 0, 0.0, 0.0, 0.0, 0.0, 0\r\n";

// A file manager with D:\test.mgf holding \Fonts\English\Test.mgFont.
std::unique_ptr<vfs::FileManager> fontFiles() {
    auto manager = std::make_unique<vfs::FileManager>();
    const std::vector<std::byte> mgf =
        ma::test::makeMgfArchive({{"\\Fonts\\English\\Test.mgFont", ma::test::bytesOf(kTestFont)}});
    auto image = vfs::XdvdfsImage::openImage(
        std::make_shared<MemoryFile>(ma::test::makeXdvdfsImage({{"test.mgf", mgf}})), "test");
    EXPECT_TRUE(image);
    manager->mapDrive('D', image);
    EXPECT_TRUE(manager->addPackage("D:\\test.mgf"));
    return manager;
}

// A clean World with a font manager on fontFiles().
class G35BarrelWithFont : public game::test::FrontEndTest {
protected:
    void SetUp() override {
        FrontEndTest::SetUp();
        m_files = fontFiles();
        World::setFileManager(m_files.get());
        ASSERT_TRUE(World::get().mountCoreArchives(m_files.get()));
        ASSERT_TRUE(World::get().initFontManager(1, nullptr)); // English
    }
    void TearDown() override {
        FrontEndTest::TearDown();
        World::setFileManager(nullptr);
    }
    std::unique_ptr<vfs::FileManager> m_files;
};

} // namespace

// A barrel with a font, laid out by Render and scrolled by Update, by hand
// from the listing: MA 0x000b7e30 (the item height: the font's line height,
// 12, with no item sprites), MA 0x000b8570 (60 / 12 = 5 rows fit, at most 3
// are shown, the gap (60 - 3 x 12) / 2 = 12), MA 0x000b8d90 / 0x000b8c40
// with MA 0x000b8360 (a move starts a scroll of one row and a gap, 24
// pixels) and MA 0x000b8960 / 0x000b89e0 (ftol(24 / 0.125f) = 192 pixels a
// second; each frame of 1/30 s moves ftol(6.4 + the fraction of the last
// frame's sum, kept as a float at +0x1c8 across scrolls): 6, 6, 7, 6 down
// to 0, then 7, 6, 6, 7 back up to 0).
TEST_F(G35BarrelWithFont, LaysOutItsFontAndScrollsARow) {
    MAComponentCycle barrel;
    moe::DBPropertyBag bag;
    bag.set("FontPath", Variant::makeString("\\Fonts\\Test.mgFont"));
    ASSERT_TRUE(barrel.loadProperties(bag));
    barrel.setViewport({10, 20, 100, 60});
    ASSERT_TRUE(barrel.initialize());
    ASSERT_NE(barrel.writer(), nullptr);
    addItems(barrel, 3);
    EXPECT_TRUE(barrel.render());
    EXPECT_EQ(barrel.itemHeightLaidOut(), 12);
    EXPECT_EQ(barrel.itemsShown(), 3);
    EXPECT_EQ(barrel.itemGap(), 12);

    setFrameTime(1.0 / 30.0);
    ASSERT_TRUE(barrel.selectNext());
    EXPECT_TRUE(barrel.scrollingForward());
    EXPECT_EQ(barrel.scrollOffset(), 24);
    for (const std::int32_t offset : {18, 12, 5}) {
        ASSERT_TRUE(barrel.update());
        EXPECT_EQ(barrel.scrollOffset(), offset);
        EXPECT_TRUE(barrel.scrollingForward());
    }
    ASSERT_TRUE(barrel.update()); // 5 - 6 stops at 0
    EXPECT_EQ(barrel.scrollOffset(), 0);
    EXPECT_FALSE(barrel.scrollingForward());
    EXPECT_EQ(barrel.selectedIndex(), 1);

    ASSERT_TRUE(barrel.selectPrevious());
    EXPECT_TRUE(barrel.scrollingBack());
    EXPECT_EQ(barrel.scrollOffset(), -24);
    for (const std::int32_t offset : {-17, -11, -5}) {
        ASSERT_TRUE(barrel.update());
        EXPECT_EQ(barrel.scrollOffset(), offset);
        EXPECT_TRUE(barrel.scrollingBack());
    }
    ASSERT_TRUE(barrel.update()); // -5 + 7 stops at 0
    EXPECT_EQ(barrel.scrollOffset(), 0);
    EXPECT_FALSE(barrel.scrollingBack());
    EXPECT_EQ(barrel.selectedIndex(), 0);
    barrel.release();
    EXPECT_EQ(barrel.writer(), nullptr);
}

// OpenMA's frame-rate split (PLAN 4.11): a barrel its form draws is laid out
// by Update (the writes of MA 0x000b9430 that the next game frame reads), so
// a game frame without a drawn frame scrolls as the original; one the form
// does not draw is left to Render, as the original.
TEST_F(G35BarrelWithFont, UpdateDoesRendersLayoutForADrawnBarrel) {
    moe::DBPropertyBag bag;
    bag.set("FontPath", Variant::makeString("\\Fonts\\Test.mgFont"));
    engine::GoGuiForm form;
    MAComponentCycle drawn;
    MAComponentCycle hidden;
    for (MAComponentCycle* barrel : {&drawn, &hidden}) {
        ASSERT_TRUE(barrel->loadProperties(bag));
        barrel->setViewport({10, 20, 100, 60});
        barrel->setOwner(&form);
        ASSERT_TRUE(barrel->initialize());
        addItems(*barrel, 3);
    }
    hidden.setComponentFlags(hidden.componentFlags() & ~GoGuiComponent::kVisible);
    setFrameTime(1.0 / 30.0);
    ASSERT_TRUE(drawn.update());
    ASSERT_TRUE(hidden.update());
    EXPECT_EQ(drawn.itemHeightLaidOut(), 12);
    EXPECT_EQ(drawn.itemsShown(), 3);
    EXPECT_EQ(drawn.itemGap(), 12);
    EXPECT_EQ(hidden.itemHeightLaidOut(), 0); // the constructor's
    ASSERT_TRUE(drawn.selectNext());
    EXPECT_EQ(drawn.scrollOffset(), 24);
    ASSERT_TRUE(hidden.selectNext());
    EXPECT_EQ(hidden.scrollOffset(), 0);
    drawn.release();
    hidden.release();
}

// MA 0x000b8830 with the limits (MAMenuNetNewGame's +0x198, +0x19c, +0x1a0).
TEST(G35Components, BarrelLimits) {
    MAComponentCycle barrel;
    moe::DBPropertyBag bag;
    bag.set("ListVertically", Variant::makeInt32(0));
    ASSERT_TRUE(barrel.loadProperties(bag));
    addItems(barrel, 5); // ids 100-104
    barrel.setLimits(101, 103, true);
    ASSERT_TRUE(barrel.setSelectedIndex(1, false));
    EXPECT_FALSE(barrel.canMove(true)); // at the lower limit
    EXPECT_TRUE(barrel.canMove(false));
    ASSERT_TRUE(barrel.setSelectedIndex(3, false));
    EXPECT_TRUE(barrel.canMove(true));
    EXPECT_FALSE(barrel.canMove(false)); // at the upper limit
}

// MA 0x000b85e0 and MA 0x000b8a70: the input and highlight tests.
TEST(G35Components, BarrelInputStates) {
    MAComponentCycle barrel;
    EXPECT_FALSE(barrel.takesInput());
    EXPECT_FALSE(barrel.isHighlighted());
    barrel.setState(GoGuiComponent::kStateFocused);
    EXPECT_TRUE(barrel.takesInput());
    EXPECT_TRUE(barrel.isHighlighted());
    barrel.setState(4);
    EXPECT_TRUE(barrel.takesInput());
    EXPECT_FALSE(barrel.isHighlighted());
    barrel.setState(GoGuiComponent::kStateNormal);
    barrel.setPort(2);
    EXPECT_TRUE(barrel.takesInput());
    EXPECT_TRUE(barrel.isHighlighted());
}

// MA 0x000b8aa0: the listener hears state changes.
TEST(G35Components, BarrelStateListener) {
    MAComponentCycle barrel;
    Listener listener;
    barrel.setListener(&listener);
    barrel.setState(GoGuiComponent::kStateFocused);
    EXPECT_EQ(listener.states, 1);
    barrel.setState(GoGuiComponent::kStateFocused);
    EXPECT_EQ(listener.states, 1);
}

// MA 0x000b8ee0: Right on the port's pad moves a horizontal barrel, a held
// Right repeats after 0.25 s.
TEST(G35Components, BarrelTakesThePad) {
    game::test::registerGame();
    game::test::PadRig pad;
    MAComponentCycle barrel;
    moe::DBPropertyBag bag;
    bag.set("ListVertically", Variant::makeInt32(0));
    ASSERT_TRUE(barrel.loadProperties(bag));
    addItems(barrel, 4);
    barrel.setPort(0); // pad 1
    setFrameTime(1.0 / 30.0);
    pad.frame({{input::kChDpadRight, 1.0f}});
    ASSERT_TRUE(barrel.update());
    EXPECT_EQ(barrel.selectedIndex(), 1);
    // Held: no move until the press is more than 0.25 s old.
    pad.frame({{input::kChDpadRight, 1.0f}});
    ASSERT_TRUE(barrel.update());
    EXPECT_EQ(barrel.selectedIndex(), 1);
    for (int i = 0; i < 8; ++i)
        pad.frame({{input::kChDpadRight, 1.0f}});
    ASSERT_TRUE(barrel.update());
    EXPECT_EQ(barrel.selectedIndex(), 2);
    pad.frame({{input::kChDpadRight, 0.0f}});
    pad.frame({{input::kChDpadLeft, 1.0f}});
    ASSERT_TRUE(barrel.update());
    EXPECT_EQ(barrel.selectedIndex(), 1);
}

// MA 0x000baf40 / MA 0x000bbb40: the attributes, the 0-128 alphas.
TEST(G35Components, BarrelProperties) {
    MAComponentCycle barrel;
    moe::DBPropertyBag bag;
    bag.set("FontPath", Variant::makeString("Fonts\\a.mgFont"));
    bag.set("CycleSound", Variant::makeString("FE_Cycle"));
    bag.set("ScrollTime", Variant::makeFloat(0.25f));
    bag.set("MaxItems", Variant::makeInt32(6));
    bag.set("FocusedAlpha", Variant::makeInt32(64));
    bag.set("UnFocusedAlpha", Variant::makeInt32(200));
    bag.set("FontColor2", colourVariant({1, 2, 3, 4}));
    bag.set("FontAlpha4", Variant::makeFloat(0.5f));
    bag.set("SpriteItemTypePath3", Variant::makeString("Sprites\\x.mgv"));
    ASSERT_TRUE(barrel.loadProperties(bag));
    EXPECT_EQ(barrel.fontPath(), "Fonts\\a.mgFont");
    EXPECT_EQ(barrel.cycleSound(), "FE_Cycle");
    EXPECT_EQ(barrel.scrollTime(), 0.25f);
    EXPECT_EQ(barrel.maxItems(), 6);
    EXPECT_EQ(barrel.focusedAlpha(), 0.5f);
    EXPECT_EQ(barrel.unfocusedAlpha(), 1.0f); // limited to 1
    EXPECT_EQ(barrel.colour(2), (Rgba8{1, 2, 3, 4}));
    EXPECT_EQ(barrel.alpha(4), 0.5f);
    EXPECT_EQ(barrel.spritePath(3), "Sprites\\x.mgv");
    moe::DBPropertyBag saved;
    ASSERT_TRUE(barrel.saveProperties(saved));
    EXPECT_EQ(saved.get("FocusedPercentAlpha", Variant()).asFloat(), 0.5f);
    EXPECT_EQ(saved.find(moe::DBPropertyBag::hashKey("FocusedAlpha")), nullptr);
    MAComponentCycle copy;
    ASSERT_TRUE(copy.loadProperties(saved));
    EXPECT_EQ(copy.focusedAlpha(), 0.5f);
    EXPECT_EQ(copy.spritePath(3), "Sprites\\x.mgv");
    EXPECT_EQ(copy.colour(2), (Rgba8{1, 2, 3, 4}));
}

// MA 0x000bc550 with the editor's form mode: MA 0x000bc4d0's placeholders.
TEST(G35Components, BarrelEditorPlaceholders) {
    engine::GoGuiForm form;
    form.setFlag3c(true);
    MAComponentCycle barrel;
    barrel.setOwner(&form);
    ASSERT_TRUE(barrel.initialize());
    ASSERT_EQ(barrel.itemCount(), 4);
    EXPECT_EQ(barrel.items()[2].text, u"Item 2");
    EXPECT_EQ(barrel.items()[2].value, 2);
    EXPECT_TRUE(barrel.items()[2].active);
    barrel.release();
}

// MA 0x000b7620 ... 0x000b7ac0, MA 0x000b7780 without templates.
TEST(G35Components, MechAndMissionBarrels) {
    MAComponentCycleMechs mechs;
    EXPECT_STREQ(mechs.typeDescription(), "Barrel ('Mech Selection)");
    EXPECT_EQ(MAComponentCycleMechs::mechNameText(5), MAComponentCycleMechs::kMechNameText);
    MAComponentCycleMission missions;
    EXPECT_STREQ(missions.typeDescription(), "Barrel (Mission Selection)");
    EXPECT_TRUE(mechs.isKindOf(MAComponentCycle::staticClassId()));
}

// MA 0x000a7570: the movie of a value.
TEST(G35Components, SelectionMoviePath) {
    MAComponentCycleSelectionMovie movie;
    moe::DBPropertyBag bag;
    bag.set("Movie", Variant::makeString("\\Movie\\MechSel\\Mech00.mgv"));
    bag.set("LinkedID", Variant::makeUInt32(7));
    ASSERT_TRUE(movie.loadProperties(bag));
    EXPECT_EQ(movie.linkedId(), 7u);
    EXPECT_EQ(movie.valueMoviePath(7), "\\Movie\\MechSel\\Mech07.mgv");
    EXPECT_EQ(movie.valueMoviePath(12), "\\Movie\\MechSel\\Mech12.mgv");
    EXPECT_EQ(movie.valueMoviePath(-1), "\\Movie\\MechSel\\Mech-01.mgv");
    bag.set("Movie", Variant::makeString("D:\\ab.mgv"));
    ASSERT_TRUE(movie.loadProperties(bag));
    EXPECT_EQ(movie.valueMoviePath(1), ""); // two characters: nothing
    bag.set("Movie", Variant::makeString("D:Dir\\abc"));
    ASSERT_TRUE(movie.loadProperties(bag));
    EXPECT_EQ(movie.valueMoviePath(3), "D:Dir\\a03.mgv");
    EXPECT_EQ(movie.shownValue(), -1);
}

// MA 0x000a6de0 (slot 22) and MA 0x000a7030: the base text id.
TEST(G35Components, SelectionTextBaseId) {
    MAComponentCycleSelectionText text;
    moe::DBPropertyBag bag;
    bag.set("FontTextID", Variant::makeUInt32(0x7d00));
    bag.set("LinkedID", Variant::makeUInt32(3));
    ASSERT_TRUE(text.loadProperties(bag));
    EXPECT_EQ(text.baseTextId(), 0x7d00u);
    EXPECT_EQ(text.textId(), 0x7d00u);
    text.setTextIdOnly(0x7d05); // what Update writes
    moe::DBPropertyBag saved;
    ASSERT_TRUE(text.saveProperties(saved));
    EXPECT_EQ(saved.get("FontTextID", Variant()).asUInt32(), 0x7d00u);
    EXPECT_EQ(saved.get("LinkedID", Variant()).asUInt32(), 3u);
    // No barrel: Update and Render do nothing.
    EXPECT_TRUE(text.update());
    EXPECT_TRUE(text.render());
}

// MA 0x000ad600: an arrow is pressed while its barrel scrolls its way.
TEST(G35Components, CycleArrowPressed) {
    MAComponentCycle barrel;
    moe::DBPropertyBag bag;
    bag.set("LoopComponents", Variant::makeInt32(1));
    ASSERT_TRUE(barrel.loadProperties(bag));
    addItems(barrel, 4);
    MAComponentCycleArrow up;
    MAComponentCycleArrow down;
    moe::DBPropertyBag downBag;
    downBag.set("UpArrow", Variant::makeInt32(0));
    ASSERT_TRUE(down.loadProperties(downBag));
    EXPECT_TRUE(up.upArrow());
    EXPECT_FALSE(down.upArrow());
    EXPECT_FALSE(up.pressedBy(barrel));
    EXPECT_FALSE(down.pressedBy(barrel));
    ASSERT_TRUE(barrel.selectNext());
    EXPECT_FALSE(up.pressedBy(barrel));
    EXPECT_TRUE(down.pressedBy(barrel));
    // Without a barrel (MAComponentLink, unit G37, pending) an arrow hides.
    EXPECT_TRUE(up.update());
    EXPECT_FALSE(up.isVisible());
}

// MA 0x000a88a0, MA 0x000a8990, MA 0x000a8930, MA 0x000a8980.
TEST(G35Components, SliderSteps) {
    MAComponentSlider slider;
    EXPECT_EQ(slider.numValues(), 10);
    EXPECT_EQ(slider.value(), 0.0f);
    slider.step(3);
    EXPECT_EQ(slider.position(), 3);
    EXPECT_EQ(slider.value(), static_cast<float>(3.0 / 9.0));
    slider.step(20);
    EXPECT_EQ(slider.position(), 9);
    EXPECT_EQ(slider.value(), 1.0f);
    EXPECT_FALSE(slider.canMove(false));
    EXPECT_TRUE(slider.canMove(true));
    slider.step(-30);
    EXPECT_EQ(slider.position(), 0);
    EXPECT_EQ(slider.value(), 0.0f);
    EXPECT_FALSE(slider.canMove(true));
    // The volume menus' 22 positions: 0xcf3c / 65535 is position 17.
    moe::DBPropertyBag bag;
    bag.set("NumValues", Variant::makeInt32(22));
    ASSERT_TRUE(slider.loadProperties(bag));
    slider.setValueSnapped(static_cast<float>(0xcf3c) / 65535.0f);
    EXPECT_EQ(slider.position(), 17);
    EXPECT_EQ(slider.value(), static_cast<float>(17.0 / 21.0));
    // A stat slider takes no arrows.
    bag.set("SliderType", Variant::makeInt32(MAComponentSlider::kHealth));
    ASSERT_TRUE(slider.loadProperties(bag));
    EXPECT_FALSE(slider.canMove(true));
}

// MA 0x000a8b30: the flash's stages and the image alpha.
TEST(G35Components, SliderFlash) {
    MAComponentSlider slider;
    moe::DBPropertyBag bag;
    bag.set("FlashComponent", Variant::makeInt32(1));
    bag.set("UseUpperLimit", Variant::makeInt32(1));
    bag.set("FlashRangeUpperLimit", Variant::makeFloat(0.5f));
    bag.set("TimeAtFlashStage0", Variant::makeFloat(0.1f));
    bag.set("TimeAtFlashStage1", Variant::makeFloat(0.2f));
    bag.set("TimeAtFlashStage2", Variant::makeFloat(0.0f));
    bag.set("TimeAtFlashStage3", Variant::makeFloat(0.2f));
    bag.set("MaxOpaqueAlpha", Variant::makeFloat(1.0f));
    bag.set("MinOpaqueAlpha", Variant::makeFloat(0.5f));
    ASSERT_TRUE(slider.loadProperties(bag));
    setFrameTime(0.1);
    // Outside the range: stage 0, the maximum.
    slider.updateFlash(0.75f);
    EXPECT_EQ(slider.flashStage(), 0);
    EXPECT_EQ(slider.alpha(), 128);
    // Inside: stage 0 holds the maximum for 0.1 s (passed when greater).
    slider.updateFlash(0.25f);
    EXPECT_EQ(slider.flashStage(), 0);
    EXPECT_EQ(slider.flashAlpha(), 1.0f);
    setFrameTime(0.11);
    slider.updateFlash(0.25f);
    EXPECT_EQ(slider.flashStage(), 1);
    EXPECT_EQ(slider.stageTime(), 0.0f);
    // Stage 1 falls by (1 - 0.5) / 0.2 a second.
    slider.updateFlash(0.25f);
    const float dt = static_cast<float>(0.11);
    const float expected =
        static_cast<float>(1.0 - 0.5 / static_cast<double>(0.2f) * static_cast<double>(dt));
    EXPECT_EQ(slider.flashAlpha(), expected);
    EXPECT_EQ(slider.alpha(), ftol32(static_cast<double>(expected) * 128.0));
    slider.updateFlash(0.25f); // 0.22 s > 0.2: the next stage with a time is 3
    EXPECT_EQ(slider.flashStage(), 3);
    EXPECT_EQ(slider.flashAlpha(), 0.5f); // kept at the minimum
}

// MA 0x000a8d60: the user slider's pad.
TEST(G35Components, SliderTakesThePad) {
    game::test::registerGame();
    game::test::PadRig pad;
    MAComponentSlider slider;
    slider.setState(GoGuiComponent::kStateFocused);
    EXPECT_TRUE(slider.takesInput());
    setFrameTime(1.0 / 30.0);
    pad.frame({{input::kChDpadRight, 1.0f}}); // the menu device is any pad
    ASSERT_TRUE(slider.update());
    EXPECT_EQ(slider.position(), 1);
    EXPECT_EQ(slider.heldTime(), 0.0f);
    pad.frame({{input::kChDpadRight, 0.0f}});
    ASSERT_TRUE(slider.update());
    EXPECT_EQ(slider.heldTime(), static_cast<float>(1.0 / 30.0));
}

// MA 0x000ac070 MAComponentList::ctor and its rows and columns.
TEST(G35Components, ListRows) {
    MAComponentList list;
    EXPECT_EQ(list.rowHeight(), 0x20);
    EXPECT_EQ(list.selectedRow(), -1);
    EXPECT_EQ(list.colour(MAComponentList::kSelectedColour)[1], 0.30078125f);
    EXPECT_EQ(list.colour(0)[1], 0.3984375f);
    EXPECT_EQ(list.highlightColour(), (Rgba8{0x2e, 0x41, 0x80, 0x15}));
    EXPECT_EQ(list.addRow(u"First", nullptr, 7), 0);
    EXPECT_EQ(list.addRow(u"Second", nullptr, 8), 1);
    EXPECT_EQ(list.rowCount(), 2);
    EXPECT_EQ(list.rowData(1), 8u);
    EXPECT_EQ(list.rowData(2), 0u);
    EXPECT_TRUE(list.setRowData(1, 0xffffffffu));
    EXPECT_EQ(list.rowData(1), 0xffffffffu);
    EXPECT_FALSE(list.setRowData(5, 1));
    EXPECT_TRUE(list.setCellText(0, 3, u"Far"));
    EXPECT_EQ(list.rows()[0].cells.size(), 4u);
    EXPECT_EQ(list.cellText(0, 3), u"Far");
    EXPECT_EQ(list.cellText(0, 1), u"");
    EXPECT_EQ(list.cellText(0, 9), u"");
    EXPECT_EQ(list.cellText(1, 0), u"Second");
    list.setCellHighlight(0, 3, true);
    EXPECT_EQ(list.rows()[0].cells[3].flags, MAComponentList::kCellHighlight);
    list.setCellHighlight(0, 3, false);
    EXPECT_EQ(list.rows()[0].cells[3].flags, 0u);
    // MA 0x000aab40: missing columns take the width too.
    list.setColumnWidth(2, 50);
    EXPECT_EQ(list.columnWidths(), (std::vector<std::int32_t>{50, 50, 50}));
    list.setColumnWidth(0, 20);
    EXPECT_EQ(list.columnWidths(), (std::vector<std::int32_t>{20, 50, 50}));
    list.setHeaderText(1, u"Kills");
    EXPECT_EQ(list.header().size(), 2u);
    list.clearRows();
    EXPECT_EQ(list.rowCount(), 0);
}

// MA 0x000aa4f0, MA 0x000aa580 and the clamps of MA 0x000aa680.
TEST(G35Components, ListScrolling) {
    engine::GoGuiForm form;
    MAComponentList list;
    list.setOwner(&form);
    list.setViewport({0, 0, 200, 0x20 * 4}); // the header and three rows
    EXPECT_EQ(list.rowsShown(), 3);
    for (int i = 0; i < 6; ++i)
        list.addRow(u"Row", nullptr, 0);
    list.selectRow(4);
    EXPECT_EQ(list.selectedRow(), 4);
    EXPECT_EQ(list.firstShownRow(), 2);
    list.selectRow(1);
    EXPECT_EQ(list.firstShownRow(), 1);
    list.selectRow(9); // no row: the scroll stays
    EXPECT_EQ(list.firstShownRow(), 1);
    // Drawn, a selection past the last row is dropped (in update, OpenMA's
    // frame-rate split of Render).
    EXPECT_TRUE(list.update());
    EXPECT_EQ(list.selectedRow(), -1);
    list.clearRows();
    list.addRow(u"Only", nullptr, 0);
    EXPECT_EQ(list.firstShownRow(), 0);
}

// MA 0x000acb10, MA 0x000ad040 / 0x000ad330, MA 0x000a8d40, the frame of
// MA 0x000aca00.
TEST(G35Components, CheckBox) {
    MAComponentCheck check;
    EXPECT_FALSE(check.checked());
    EXPECT_EQ(check.spriteAlpha(), 0x80);
    EXPECT_EQ(check.spriteColour(), (Rgba8{0x80, 0x80, 0x80, 0xff}));
    moe::DBPropertyBag bag;
    bag.set("CheckedBox", Variant::makeBool(true));
    bag.set("CheckIDTag", Variant::makeString("vibration"));
    ASSERT_TRUE(check.loadProperties(bag));
    EXPECT_TRUE(check.checked());
    EXPECT_EQ(check.checkIdTag(), "vibration");
    EXPECT_EQ(check.spriteFrame(), 2);
    check.setState(GoGuiComponent::kStateFocused);
    EXPECT_EQ(check.spriteFrame(), 3);
    EXPECT_TRUE(check.takesInput());
    moe::DBPropertyBag saved;
    ASSERT_TRUE(check.saveProperties(saved));
    EXPECT_TRUE(saved.get("CheckedBox", Variant()).asBool());
}

// MA 0x000ac860: any pad's Left ticks, Right clears.
TEST(G35Components, CheckBoxToggles) {
    game::test::registerGame();
    game::test::PadRig pad;
    MAComponentCheck check;
    check.setState(GoGuiComponent::kStateFocused);
    pad.frame({{input::kChDpadLeft, 1.0f}}, 2);
    ASSERT_TRUE(check.update());
    EXPECT_TRUE(check.checked());
    pad.frame({{input::kChDpadLeft, 0.0f}}, 2);
    pad.frame({{input::kChDpadRight, 1.0f}}, 3);
    ASSERT_TRUE(check.update());
    EXPECT_FALSE(check.checked());
}
