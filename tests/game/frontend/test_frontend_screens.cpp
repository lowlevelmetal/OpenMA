// Unit G32: the front end's helpers, the menu stack's start, the title,
// main, briefing and end screens and the HUD screen, with the component
// classes of units G34-G36 still pending.
#include "FrontEndTestSupport.h"
#include "core/LaunchData.h"
#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/text/TextWriter.h"
#include "game/app/Launch.h"
#include "game/frontend/FrontEnd.h"
#include "game/frontend/G32Pending.h"
#include "game/frontend/MAFrontEndManager.h"
#include "game/frontend/MAMenuEndMission.h"
#include "game/frontend/MAMenuMain.h"
#include "game/frontend/MAMenuMissionBriefing.h"
#include "game/frontend/MAMenuTitle.h"
#include "game/frontend/MASingleHUDScreen.h"
#include "game/frontend/WideText.h"

#include <bit>
#include <cstring>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;
using engine::GoGuiComponent;
using engine::GoGuiForm;
using engine::GoGuiRect;
using engine::test::CompSpec;

namespace {

std::uint32_t u32At(const std::vector<std::byte>& bytes, std::size_t index) {
    std::uint32_t v = 0;
    std::memcpy(&v, bytes.data() + 4 * index, 4);
    return v;
}

bool sameRect(const GoGuiRect& r, int x, int y, int w, int h) {
    return r.x == x && r.y == y && r.width == w && r.height == h;
}

} // namespace

// MA 0x00084f00: the popup style's defaults.
TEST(FrontEndStyle, DefaultsAreTheOriginals) {
    const PopupStyle s;
    EXPECT_EQ(s.width, 520);
    EXPECT_EQ(s.height, 340);
    EXPECT_EQ(s.blending, 2);
    EXPECT_TRUE(s.frame);
    EXPECT_TRUE(s.panel);
    EXPECT_EQ(s.inset, 2);
    EXPECT_EQ(s.thickness, 2);
    EXPECT_EQ(s.panelColour, (ColourBytes{0, 0, 0, 0xcc}));
    EXPECT_EQ(s.frameColour, (ColourBytes{0x1c, 0x3c, 0x46, 0xff}));
    EXPECT_EQ(s.bodyColour, (ColourBytes{0x66, 0x66, 0x66, 0xff}));
    EXPECT_EQ(s.headingColour, (ColourBytes{0x66, 0x66, 0x66, 0xff}));
    // FILD, FMUL 1/255 (0x3b808081), FSTP.
    EXPECT_EQ(std::bit_cast<std::uint32_t>(kByteToUnit), 0x3b808081u);
    EXPECT_EQ(alphaOf({0, 0, 0, 0xff}), static_cast<float>(255.0 * static_cast<double>(kByteToUnit)));
    EXPECT_STREQ(frontend::menuFontPath(), "\\Fonts\\English\\EurostileXboxThin16.mgFont");
    EXPECT_STREQ(frontend::listFontPath(), "\\Fonts\\English\\ArialUnicodeMSBold14.mgFont");
}

// MA 0x000854c0: the popup's layout without buttons (the legend's font is
// not needed): centred, halves toward zero.
TEST_F(FrontEndTest, PopupLayoutIsCentred) {
    std::unique_ptr<GoGuiForm> form(frontend::createPopupForm(u"body", u"heading", 0, nullptr, false));
    ASSERT_NE(form, nullptr);
    ASSERT_NE(form->root(), nullptr);
    EXPECT_EQ(form->root()->classId(), engine::classId("GoGuiRootComponent"));
    EXPECT_TRUE(sameRect(frontend::popupRect(0), 60, 70, 520, 340));
    EXPECT_TRUE(sameRect(frontend::popupRect(1), 74, 84, 492, 312));
    EXPECT_TRUE(sameRect(frontend::popupRect(2), 74, 84, 492, 32));
    EXPECT_TRUE(sameRect(frontend::popupRect(3), 74, 116, 492, 248));
    EXPECT_TRUE(sameRect(frontend::popupRect(4), 74, 377, 492, 32));
    // OpenMA: past the five rectangles an empty one, not a throw.
    EXPECT_TRUE(sameRect(frontend::popupRect(5), 0, 0, 0, 0));
    EXPECT_TRUE(sameRect(frontend::popupRect(-1), 0, 0, 0, 0));
    EXPECT_EQ(frontend::legendLeft(), 555);

    PopupStyle odd;
    odd.width = -3; // -3 / 2 is -1 (CDQ, SUB, SAR)
    odd.height = 121;
    odd.inset = 0;
    std::unique_ptr<GoGuiForm> other(frontend::createPopupForm(std::nullopt, std::nullopt, 0, &odd, true));
    EXPECT_TRUE(sameRect(frontend::popupRect(0), 321, 180, -3, 121));
    EXPECT_TRUE(sameRect(frontend::popupRect(1), 331, 190, -23, 101));
    EXPECT_EQ(frontend::popupHeading(), nullptr);
    EXPECT_EQ(frontend::popupBody(), nullptr);
}

// MA 0x00085150 / 0x00085100 and MA 0x00085280: the legend component is
// found by its class (GoGuiComponent itself), its description "legend"
// (any case) and its tab id, and made when missing.
TEST_F(FrontEndTest, LegendsAreFoundAndMade) {
    std::unique_ptr<GoGuiForm> form(frontend::createPopupForm(std::nullopt, std::nullopt, 0, nullptr, false));
    EXPECT_EQ(frontend::findLegend(form.get(), 0), nullptr);
    const GoGuiRect row{74, 377, 492, 32};
    engine::TextWriter writer; // without a font: MA 0x0007ad70 measures 0
    const int next = frontend::createButtonLegend(row, form.get(), &writer, u"OK", 555, 16, nullptr, 7, {});
    // The text is 0 wide: the entry ends 20 pixels left.
    EXPECT_EQ(next, 535);
    GoGuiComponent* legend = frontend::findLegend(form.get(), 7);
    ASSERT_NE(legend, nullptr);
    EXPECT_EQ(legend->description(), "legend");
    EXPECT_EQ(legend->tabId(), 7u);
    EXPECT_EQ(legend->parent(), form->root());
    EXPECT_EQ(frontend::findLegend(form.get(), 6), nullptr);
    legend->setDescription("LEGEND");
    EXPECT_EQ(frontend::findLegend(form.get(), 7), legend);
    // A second entry with the tab id reuses it.
    frontend::createButtonLegend(row, form.get(), &writer, u"Back", next, 16, nullptr, 7, {});
    int legends = 0;
    for (engine::DBNode* n = form->firstNode(); n; n = n->nextNode())
        legends += n->classId() == GoGuiComponent::staticClassId();
    EXPECT_EQ(legends, 1);
}

// MA 0x00081340-0x000813b0: the "menu_queued" blob.
TEST(FrontEndMenuList, CountThenIds) {
    MenuClassList list;
    list.init(2);
    EXPECT_TRUE(list.push(0x11111111u));
    EXPECT_TRUE(list.push(0x22222222u));
    EXPECT_FALSE(list.push(0x33333333u));
    const auto bytes = list.bytes();
    ASSERT_EQ(bytes.size(), 12u);
    EXPECT_EQ(u32At(bytes, 0), 2u);
    EXPECT_EQ(u32At(bytes, 1), 0x11111111u);
    EXPECT_EQ(u32At(bytes, 2), 0x22222222u);
    list.free();
    EXPECT_EQ(list.size(), 0u);
    EXPECT_TRUE(list.bytes().empty());
}

// MA 0x000814b0: the menu to come back to, and the campaign's queue.
TEST_F(FrontEndTest, RelaunchKeepsTheMenus) {
    LaunchData& store = launch::store();
    store.clear();
    frontend::saveMenuStateForRelaunch();
    ASSERT_TRUE(store.has("menu_start"));
    EXPECT_EQ(u32At(*store.get("menu_start"), 0), engine::classId("MAMenuMain"));
    EXPECT_FALSE(store.has("menu_queued"));

    const std::uint32_t campaign = engine::classId("MACampaignManager");
    store.set("menu_start", std::as_bytes(std::span(&campaign, 1)));
    frontend::relaunchXbe("-quick");
    const auto* queued = store.get("menu_queued");
    ASSERT_NE(queued, nullptr);
    ASSERT_EQ(queued->size(), 12u);
    EXPECT_EQ(u32At(*queued, 0), 2u);
    EXPECT_EQ(u32At(*queued, 1), engine::classId("MAPlayerProfileCampaignSelect"));
    EXPECT_EQ(u32At(*queued, 2), engine::classId("MAMenuMain"));
    EXPECT_EQ(store.cmdString(), "-quick");
    // The relaunch is the App's (unit G01), asked for with the serialised store.
    EXPECT_TRUE(launch::relaunchRequested());
    launch::reset();
}

// MA 0x000813f0: the first start opens the title (or the launch data's
// menu, once); later starts open the main menu.
TEST_F(FrontEndTest, TheMenuStackStartsAtTheTitle) {
    LaunchData& store = launch::store();
    store.clear();
    MAFrontEndManager::setStartedOnce(false);
    {
        MAFrontEndManager manager;
        manager.start();
        ASSERT_NE(manager.current(), nullptr);
        EXPECT_EQ(manager.current()->classId(), engine::classId("MAMenuTitle"));
        EXPECT_TRUE(MAFrontEndManager::startedOnce());
        manager.start();
        EXPECT_EQ(manager.current()->classId(), engine::classId("MAMenuMain"));
    }
    MAFrontEndManager::setStartedOnce(false);
    const std::uint32_t briefing = engine::classId("MAMenuMissionBriefing");
    store.set("menu_start", std::as_bytes(std::span(&briefing, 1)));
    {
        MAFrontEndManager manager;
        manager.start();
        EXPECT_EQ(manager.current()->classId(), briefing);
        EXPECT_FALSE(store.has("menu_start"));
        EXPECT_TRUE(manager.openHud());
        EXPECT_EQ(manager.current()->classId(), engine::classId("MASingleHUDScreen"));
    }
    MAFrontEndManager::setStartedOnce(false);
    store.clear();
}

// MA 0x000818e0: every GoGui class whose factory exists is made and
// destroyed.
TEST_F(FrontEndTest, EveryGuiClassIsMadeOnce) {
    EXPECT_TRUE(frontend::constructAllGuiClasses());
}

// The seven screens' factories, classes and descriptions.
TEST_F(FrontEndTest, ScreensAreRegistered) {
    const std::pair<const char*, const char*> screens[] = {
        {"MASingleHUDScreen", "Mech Assault HUD (Single Player)"},
        {"MAMenuMain", "Mech Assault Main Menu"},
        {"MAGoGuiDispatch", "Mech Assault Base Dispatch"},
        {"MAMenuEndMission", "End Mission Screen"},
        {"MAMenuMissionBriefing", "MechAssault Mission Briefing Menu"},
        {"MAMenuTitle2", "Title 'Press START' Screen"},
        {"MAMenuTitle", "Title/Legal Screen"},
    };
    for (const auto& [name, description] : screens) {
        SCOPED_TRACE(name);
        const engine::RuntimeFactory factory = engine::registry().runtimeFactory(engine::classId(name));
        ASSERT_NE(factory, nullptr);
        auto object = factory();
        EXPECT_EQ(object->className(), name);
        auto* screen = static_cast<engine::GoGuiDispatch*>(object.get());
        EXPECT_STREQ(screen->description(), description);
        EXPECT_TRUE(object->isKindOf(MAGoGuiDispatch::staticClassId()));
    }
}

// MA 0x0008ffe0 / 0x000879b0 / 0x00084b70 / 0x000872f0 / 0x00086c50 /
// 0x00083290: the screens' constructors.
TEST_F(FrontEndTest, ScreensStartWithTheOriginalFields) {
    MAMenuTitle title;
    EXPECT_FALSE(title.keepOnBackStack());
    EXPECT_EQ(title.movie(), nullptr);
    MAMenuTitle2 title2;
    EXPECT_FALSE(title2.keepOnBackStack());
    EXPECT_TRUE(title2.inputLocked());
    EXPECT_FALSE(title2.attractEnabled());
    EXPECT_EQ(std::bit_cast<std::uint32_t>(title2.timeout()), 0x3c23d70au);
    MAMenuMain main;
    EXPECT_TRUE(main.showsBackground());
    MAMenuMissionBriefing briefing;
    EXPECT_TRUE(briefing.showsBackground());
    EXPECT_EQ(briefing.objectiveCount(), 1);
    EXPECT_EQ(briefing.holdTime(), 2.0f);
    MAMenuEndMission end;
    EXPECT_TRUE(end.watchControllers());
    MASingleHUDScreen hud;
    EXPECT_TRUE(hud.inputLocked());
    EXPECT_TRUE(hud.watchControllers());
    EXPECT_FALSE(hud.holdsPause());
}

// MA 0x00090010 / 0x000900b0: without the intro movie the title goes on to
// MAMenuTitle2 at once.
TEST_F(FrontEndTest, TitleWithoutAMovieMovesOn) {
    MAMenuTitle title;
    title.open();
    EXPECT_EQ(title.update(), engine::classId("MAMenuTitle2"));
    title.close();
}

// MA 0x00087c10: while Common.mgf is not cached (no file cache here) the
// start time follows the clock and the timeout never runs out.
TEST_F(FrontEndTest, Title2WaitsForCommon) {
    MAMenuTitle2 title2;
    title2.open();
    EXPECT_FALSE(title2.commonCached());
    EXPECT_EQ(title2.update(), engine::kCommandNone);
    EXPECT_EQ(kCommandEnterFrontEnd, 0x1570a642u);
}

// MA 0x00084c60: the main menu's reroutes.
TEST_F(FrontEndTest, MainMenuReroutesItsButtons) {
    MAMenuMain main;
    GoGuiComponent button;
    button.setActivateCommand(engine::classId("MAMenuMultiGames"));
    EXPECT_EQ(main.onActivate(&button), engine::classId("MAMenuNetSelect"));
    button.setActivateCommand(0);
    button.setTabId(1);
    EXPECT_EQ(main.onActivate(&button), engine::classId("MAPlayerProfileCampaignSelect"));
    button.setTabId(3);
    EXPECT_EQ(main.onActivate(&button), engine::classId("MAPlayerProfileSelect"));
    button.setTabId(2);
    EXPECT_EQ(main.onActivate(&button), engine::kCommandNone);
    EXPECT_EQ(main.onActivate(nullptr), engine::kCommandNone);
    EXPECT_TRUE(MAMenuMain::hasEnoughFreeSpace());
    main.open();
    EXPECT_FALSE(main.backSound());
}

// MA 0x00087830: accepting finishes every objective at once; once all are
// finished it marks the briefing accepted (MA 0x000877b0 each).
TEST_F(FrontEndTest, BriefingAcceptFinishesTheObjectives) {
    MAMenuMissionBriefing briefing;
    briefing.open(); // no form; the objective count is pending (0)
    EXPECT_EQ(briefing.objectiveCount(), 0);
    EXPECT_EQ(briefing.current(), 0);
    briefing.onAccept(nullptr);
    EXPECT_EQ(briefing.current(), 1);
    EXPECT_FALSE(briefing.accepted());
    briefing.onAccept(nullptr);
    EXPECT_TRUE(briefing.accepted());
    briefing.close();
    MAMenuMissionBriefing::onGameStart();
}

// MA 0x000839b0 / 0x000831d0: the HUD is the World's hook while open; MA
// 0x00083140 lays a message form over it; MA 0x00082e20 a modal one holds
// the pause.
TEST_F(FrontEndTest, HudHooksIntoTheWorld) {
    MASingleHUDScreen hud;
    hud.open();
    EXPECT_EQ(World::get().hudHook(), &hud);
    EXPECT_EQ(MASingleHUDScreen::pauseRequest(), 0);
    auto* message = new GoGuiForm();
    hud.setMessageForm(message, true);
    EXPECT_EQ(hud.messageForm(), message);
    EXPECT_TRUE(hud.holdsPause());
    hud.setMessageForm(nullptr, false); // ignored
    EXPECT_EQ(hud.messageForm(), message);
    hud.queueMessage(u"one");
    hud.queueMessage(u"two");
    EXPECT_EQ(hud.messages().size(), 2u);
    EXPECT_FALSE(hud.isVisible());
    hud.close();
    EXPECT_EQ(World::get().hudHook(), nullptr);
    EXPECT_TRUE(hud.messages().empty());
}

// The scoreboard functions do nothing outside a network game.
TEST_F(FrontEndTest, ScoreboardsNeedANetworkGame) {
    MASingleHUDScreen::updateScoreboard(nullptr, 0);
    MASingleHUDScreen::updateWaitList(nullptr);
    EXPECT_EQ(MASingleHUDScreen::pauseRequest(), 0);
}

// MA 0x001d10ba swprintf (the formats the front end uses) and _wtoi.
TEST(FrontEndWide, FormatsLikeTheRuntime) {
    const wide::Arg clock[] = {125 / 60, 125 % 60};
    EXPECT_EQ(wide::format(u"%02d:%02d", clock), u"02:05");
    const wide::Arg name[] = {std::u16string_view(u"Raven")};
    EXPECT_EQ(wide::format(u"%s wins!", name), u"Raven wins!");
    const wide::Arg negative[] = {-7};
    EXPECT_EQ(wide::format(u"%d%%", negative), u"-7%");
    EXPECT_EQ(wide::format(u"%03d", negative), u"-07");
    EXPECT_EQ(wide::format(u"[%x]", {}), u"[%x]");
    EXPECT_EQ(wide::format(u"abcdef", {}, 4), u"abc");
    EXPECT_EQ(wide::toInt(u"  42 kills"), 42);
    EXPECT_EQ(wide::toInt(u"-13"), -13);
    EXPECT_EQ(wide::toInt(u"x"), 0);
}
