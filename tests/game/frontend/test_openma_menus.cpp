// OpenMA's additions to the front end: the mouse in every GoGui menu (MAGoGuiDispatch::processPointer) on
// synthetic forms, and OpenMA's own option screens (game/frontend/OpenMAMenus.h): their classes, the buttons
// that lead to them in the Options and pause menus, and the screens built from the settings model with the
// original's components, against the retail forms (gated on OPENMA_GAME_DATA).
#include "FrontEndTestSupport.h"
#include "TestData.h"
#include "engine/bootstrap/Registry.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiManager.h"
#include "engine/gogui/GoGuiPointer.h"
#include "game/frontend/MAGoGuiDispatch.h"
#include "game/frontend/MASingleHUDScreen.h"
#include "game/frontend/OpenMAMenus.h"
#include "game/gui/MAComponentCycle.h"
#include "game/gui/MAComponentDebugText.h"
#include "game/gui/MAComponentSlider.h"
#include "input/Pads.h"
#include "moe/ClassRegistry.h"
#include "platform/Input.h"
#include "render/Renderer.h"
#include "ui/SettingsPages.h"
#include "vfs/FileManager.h"
#include "vfs/GameSource.h"

#include <functional>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;
using engine::GoGuiComponent;
using engine::GoGuiForm;
using engine::GoGuiPointer;
using engine::test::CompSpec;

namespace {

// Two buttons one above the other and a label (as the dispatch tests' form).
std::vector<CompSpec> twoButtons() {
    std::vector<CompSpec> s(4);
    s[0] = {.name = "root", .id = 1, .child = 2, .root = true, .x = 0, .y = 0, .width = 640, .height = 480};
    s[1] = {.name = "top",
            .id = 2,
            .parent = 1,
            .sibling = 3,
            .x = 100,
            .y = 100,
            .width = 50,
            .height = 20,
            .button = true,
            .tabId = 1};
    s[2] = {.name = "bottom",
            .id = 3,
            .parent = 1,
            .sibling = 4,
            .x = 100,
            .y = 200,
            .width = 50,
            .height = 20,
            .button = true,
            .tabId = 2};
    s[3] = {.name = "label", .id = 4, .parent = 1, .x = 10, .y = 10, .width = 50, .height = 20};
    return s;
}

class RecordingScreen : public MAGoGuiDispatch {
public:
    std::vector<std::string> log;
    void onAccept(GoGuiComponent* c) override { log.push_back("accept " + c->description()); }
    std::uint32_t onActivate(GoGuiComponent* c) override {
        log.push_back("activate " + c->description());
        return engine::kCommandNone;
    }
};

// One drawn frame of the mouse, then the screen's game frame.
std::uint32_t mouseFrame(MAGoGuiDispatch& d, Vec2 at, bool leftDown, bool leftPressed, float wheel = 0.0f,
                         bool rightPressed = false) {
    GoGuiPointer::feed(true, at, leftDown, leftPressed, false, rightPressed, wheel, 1, 0.033);
    return d.process();
}

class PointerTest : public FrontEndTest {
protected:
    void SetUp() override {
        FrontEndTest::SetUp();
        GoGuiPointer::reset();
        ASSERT_TRUE(loadTestForm(form, twoButtons()));
        MAGoGuiDispatch::setMenuDevice(0);
    }
    void TearDown() override {
        GoGuiPointer::reset();
        FrontEndTest::TearDown();
    }
    GoGuiComponent* named(std::string_view name) { return engine::test::named(form, name); }
    GoGuiForm form;
};

} // namespace

// Moving over a button focuses it; a click on it (press and release over it) activates it as A's release
// does: OnActivate, OnAccept, the button's command, the port the keyboard and mouse play as.
TEST_F(PointerTest, HoverFocusesAndAClickActivates) {
    PadRig pad;
    RecordingScreen d;
    d.addForm(&form);
    d.open();
    d.focusFirstComponent();
    ASSERT_EQ(d.focus(), named("top"));
    named("bottom")->setActivateCommand(engine::classId("MAMenuOptions"));

    EXPECT_EQ(mouseFrame(d, {120.0f, 205.0f}, false, false), engine::kCommandNone);
    EXPECT_EQ(d.focus(), named("bottom"));
    EXPECT_EQ(mouseFrame(d, {120.0f, 205.0f}, true, true), engine::kCommandNone);
    EXPECT_EQ(d.pressed(), named("bottom"));
    EXPECT_EQ(named("bottom")->state(), GoGuiComponent::kStatePressed);
    EXPECT_EQ(mouseFrame(d, {121.0f, 205.0f}, false, false), engine::classId("MAMenuOptions"));
    EXPECT_EQ(d.activePort(), 1);
    EXPECT_EQ(d.pressed(), nullptr);
    EXPECT_EQ(d.log, (std::vector<std::string>{"activate bottom", "accept bottom"}));
    d.removeAllForms();
}

// A click let go away from the button it went down on does nothing; a pointer that has not moved leaves the
// focus where the d-pad put it.
TEST_F(PointerTest, AClickLetGoElsewhereDoesNothing) {
    PadRig pad;
    RecordingScreen d;
    d.addForm(&form);
    d.open();
    d.focusFirstComponent();
    named("top")->setActivateCommand(engine::classId("MAMenuOptions"));
    mouseFrame(d, {120.0f, 105.0f}, true, true);
    EXPECT_EQ(d.pressed(), named("top"));
    EXPECT_EQ(mouseFrame(d, {300.0f, 300.0f}, false, false), engine::kCommandNone);
    EXPECT_EQ(d.pressed(), nullptr);
    EXPECT_TRUE(d.log.empty());
    // The d-pad moves the focus down; the pointer, still, does not take it back.
    pad.frame({{input::kChDpadDown, 1.0f}});
    d.process();
    EXPECT_EQ(d.focus(), named("bottom"));
    mouseFrame(d, {300.0f, 300.0f}, false, false);
    EXPECT_EQ(d.focus(), named("bottom"));
    d.removeAllForms();
}

// The right button is B (back, when the back stack has a screen); the wheel moves the focus as the d-pad.
TEST_F(PointerTest, RightClickGoesBackAndTheWheelMovesTheFocus) {
    PadRig pad;
    engine::GoGuiManager manager;
    manager.pushBackStack(engine::classId("MAGoGuiDispatch"));
    RecordingScreen d;
    d.setManager(&manager);
    d.addForm(&form);
    d.open();
    d.focusFirstComponent();
    EXPECT_EQ(mouseFrame(d, {300.0f, 300.0f}, false, false, -1.0f), engine::kCommandNone);
    EXPECT_EQ(d.focus(), named("bottom")); // the wheel towards the player: down
    EXPECT_EQ(mouseFrame(d, {300.0f, 300.0f}, false, false, 1.0f), engine::kCommandNone);
    EXPECT_EQ(d.focus(), named("top"));
    EXPECT_EQ(mouseFrame(d, {300.0f, 300.0f}, false, false, 0.0f, true), engine::kCommandReject);
    d.removeAllForms();
}

// A locked screen takes nothing from the pointer; the HUD never does (the mouse aims and fires there), and
// the current screen tells whether a menu takes the pointer.
TEST_F(PointerTest, LockedScreensAndTheHudTakeNoPointer) {
    PadRig pad;
    RecordingScreen d;
    d.addForm(&form);
    d.open();
    d.focusFirstComponent();
    d.setInputLocked(true);
    mouseFrame(d, {120.0f, 205.0f}, false, false);
    EXPECT_EQ(d.focus(), named("top"));
    EXPECT_TRUE(GoGuiPointer::menuWantsPointer());
    d.removeAllForms();
    MASingleHUDScreen hud;
    EXPECT_FALSE(hud.takesPointer());
}

// The screens' classes: eight of OpenMA's own (four pages, the front end's and the pause menu's), made by the
// menu stack, MAGoGuiDispatch's kind, with ids none of the original's classes has.
TEST_F(FrontEndTest, OpenMAScreenClasses) {
    std::set<std::uint32_t> ids;
    engine::GoGuiManager manager;
    for (int p = 0; p < ui::kSettingsPageCount; ++p) {
        for (bool inGame : {false, true}) {
            const std::uint32_t id = openma_menus::screenClassId(static_cast<ui::SettingsPage>(p), inGame);
            EXPECT_TRUE(ids.insert(id).second);
            for (const moe::ClassInfo& c : moe::classTable())
                EXPECT_NE(c.id, id) << c.name;
            engine::GoGuiDispatch* screen = manager.findOrCreateDispatch(id);
            ASSERT_NE(screen, nullptr);
            EXPECT_TRUE(screen->isKindOf(MAGoGuiDispatch::staticClassId()));
            auto* s = static_cast<OpenMAMenuSettings*>(screen);
            EXPECT_EQ(s->page(), static_cast<ui::SettingsPage>(p));
            EXPECT_EQ(s->inGame(), inGame);
            EXPECT_EQ(s->showsBackground(), !inGame);
            EXPECT_EQ(s->watchControllers(), inGame);
        }
    }
    EXPECT_EQ(manager.findOrCreateDispatch(openma_menus::screenClassId(ui::SettingsPage::Video, false))
                  ->className(),
              "OpenMAMenuVideo");
}

TEST(OpenMAMenus, MenuTexts) {
    EXPECT_EQ(openma_menus::menuText("Keyboard & mouse"), u"KEYBOARD & MOUSE");
    EXPECT_EQ(openma_menus::menuText("Mouse Left", false), u"Mouse Left");
    EXPECT_EQ(openma_menus::menuText("Fran\xc3\xa7"
                                     "ais"),
              u"FRANÇAIS");
}

// --- against the retail forms ---------------------------------------------------------------------

namespace {

struct App {
    render::Renderer renderer;
    render::DisplaySettings display;
    settings::Audio audio;
    settings::Game game;
    settings::Advanced advanced;
    bool showFps = false;
    std::vector<std::function<void()>> afterFrame;
    platform::Input input;
    input::Pads pads;
    int saves = 0;
    ui::SettingsContext context() {
        ui::SettingsContext s{.renderer = renderer,
                              .display = display,
                              .audio = audio,
                              .game = game,
                              .advanced = advanced,
                              .showFps = showFps,
                              .afterFrame = afterFrame};
        s.input = &input;
        s.pads = &pads;
        s.save = [this] { ++saves; };
        return s;
    }
};

std::unique_ptr<vfs::FileManager> bootFiles() {
    vfs::GameSource source = *ma::test::gameSource();
    std::string error;
    auto files = vfs::mountPackages(source, vfs::bootPackagePaths(), false, &error);
    EXPECT_TRUE(files) << error;
    return files;
}

class RetailOpenMAMenus : public FrontEndTest {
protected:
    void SetUp() override {
        FrontEndTest::SetUp();
        GoGuiPointer::reset();
        MAGoGuiDispatch::setMenuDevice(0);
        model = std::make_unique<ui::SettingsModel>(app.context());
        openma_menus::setSettings(model.get());
    }
    void TearDown() override {
        openma_menus::setSettings(nullptr);
        World::setFileManager(nullptr);
        GoGuiPointer::reset();
        FrontEndTest::TearDown();
    }
    bool mount() {
        files = bootFiles();
        if (!files)
            return false;
        World::setFileManager(files.get());
        return true;
    }
    // The form a screen loads, for the tests that add to it.
    std::unique_ptr<GoGuiForm> loadForm(std::string_view path) {
        auto form = std::make_unique<GoGuiForm>();
        engine::SerializeObj* first = form->loadFile(files.get(), path);
        if (first == nullptr)
            return nullptr;
        form->setRoot(static_cast<engine::DBNode*>(first));
        return form;
    }
    int rowIndex(const OpenMAMenuSettings& s, std::string_view id) {
        for (std::size_t i = 0; i < s.rows().rows().size(); ++i)
            if (s.rows().rows()[i].id == id)
                return static_cast<int>(i);
        return -1;
    }
    // Down (or up) on the d-pad until the row has the focus.
    void focusRow(OpenMAMenuSettings& s, PadRig& pad, int row) {
        for (int n = 0; n < 40 && s.focusedRow() != row; ++n) {
            const int channel = s.focusedRow() < row ? input::kChDpadDown : input::kChDpadUp;
            pad.frame({{channel, 1.0f}});
            s.process();
            pad.frame({{channel, 0.0f}});
            s.process();
        }
        ASSERT_EQ(s.focusedRow(), row);
    }

    App app;
    std::unique_ptr<ui::SettingsModel> model;
    std::unique_ptr<vfs::FileManager> files;
};

} // namespace

// The Options menu (Menus\Options\Options.ggf: VOLUME, CREDITS, GAME DEMOS at 178, 214, 250) gains VIDEO,
// KEYBOARD & MOUSE and ADVANCED, 36 pixels apart as its own, tabs 4-6, each opening its screen.
TEST_F(RetailOpenMAMenus, TheOptionsMenuHasTheNewButtons) {
    MA_REQUIRE_GAME_DATA();
    ASSERT_TRUE(mount());
    auto form = loadForm("menus\\Options\\Options.ggf");
    ASSERT_TRUE(form);
    openma_menus::addOptionsEntries(form.get());
    std::vector<GoGuiComponent*> buttons;
    for (engine::DBNode* n = form->root()->child(); n != nullptr; n = n->sibling())
        if (GoGuiComponent* c = GoGuiComponent::fromNode(n); c != nullptr && c->isButton())
            buttons.push_back(c);
    ASSERT_EQ(buttons.size(), 6u);
    const ui::SettingsPage pages[] = {ui::SettingsPage::Video, ui::SettingsPage::Controls,
                                      ui::SettingsPage::Advanced};
    for (int i = 0; i < 3; ++i) {
        GoGuiComponent* b = buttons[static_cast<std::size_t>(3 + i)];
        EXPECT_EQ(b->tabId(), static_cast<std::uint32_t>(4 + i));
        EXPECT_EQ(b->viewport().y, 286 + 36 * i);
        EXPECT_EQ(b->viewport().x, buttons[0]->viewport().x);
        EXPECT_EQ(b->activateCommand(), openma_menus::screenClassId(pages[i], false));
        EXPECT_TRUE(b->isKindOf(MAComponentDebugText::staticClassId()));
        // Its highlight and sound, copied with it, moved with it.
        ASSERT_NE(b->child(), nullptr);
        EXPECT_EQ(GoGuiComponent::fromNode(b->child())->viewport().y - b->viewport().y,
                  GoGuiComponent::fromNode(buttons[0]->child())->viewport().y - buttons[0]->viewport().y);
    }
    EXPECT_EQ(MAComponentDebugText::from(buttons[4])->wideText(), u"KEYBOARD & MOUSE");
}

// The pause menu (Menus\pause\pause.ggf) gains VIDEO, KEYBOARD & MOUSE and ADVANCED after VOLUME, 34 pixels
// apart as its own; QUIT MISSION and the legends move down and the box grows by as much.
TEST_F(RetailOpenMAMenus, ThePauseMenuHasTheNewButtons) {
    MA_REQUIRE_GAME_DATA();
    ASSERT_TRUE(mount());
    auto form = loadForm("Menus\\pause\\pause.ggf");
    ASSERT_TRUE(form);
    GoGuiComponent* volume = nullptr;
    GoGuiComponent* quit = nullptr;
    GoGuiComponent* box = nullptr;
    for (engine::DBNode* n = form->firstNode(); n != nullptr; n = n->nextNode()) {
        GoGuiComponent* c = GoGuiComponent::fromNode(n);
        if (c == nullptr)
            continue;
        if (c->activateCommand() == engine::classId("MAMenuInGameVolume"))
            volume = c;
        if (c->activateCommand() == engine::classId("MAMenuConfirmQuit"))
            quit = c;
        if (c->description() == "pause box")
            box = c;
    }
    ASSERT_TRUE(volume && quit && box);
    const int quitY = quit->viewport().y;
    const int boxHeight = box->viewport().height;
    openma_menus::addPauseEntries(form.get());
    EXPECT_EQ(quit->viewport().y, quitY + 3 * 34);
    EXPECT_EQ(box->viewport().height, boxHeight + 3 * 34);
    int found = 0;
    for (engine::DBNode* n = form->firstNode(); n != nullptr; n = n->nextNode()) {
        GoGuiComponent* c = GoGuiComponent::fromNode(n);
        for (int i = 0; i < 3; ++i) {
            const ui::SettingsPage page =
                i == 0 ? ui::SettingsPage::Video
                       : (i == 1 ? ui::SettingsPage::Controls : ui::SettingsPage::Advanced);
            if (c != nullptr && c->activateCommand() == openma_menus::screenClassId(page, true)) {
                ++found;
                EXPECT_EQ(c->viewport().y, volume->viewport().y + 34 * (i + 1));
                EXPECT_EQ(c->parent(), volume->parent());
            }
        }
    }
    EXPECT_EQ(found, 3);
}

// Each page's screen, in the front end and in a mission, is built from the model's rows with the original's
// components: a barrel for a choice or a toggle (its choices as items), a slider for a range (its positions),
// a button for an action, a text, a heading, three cells for a binding (two for a stick direction).
TEST_F(RetailOpenMAMenus, ScreensBuildTheirRowsFromTheModel) {
    MA_REQUIRE_GAME_DATA();
    ASSERT_TRUE(mount());
    for (int p = 0; p < ui::kSettingsPageCount; ++p) {
        for (bool inGame : {false, true}) {
            SCOPED_TRACE(std::string(ui::settingsPageName(static_cast<ui::SettingsPage>(p))) +
                         (inGame ? " in game" : ""));
            OpenMAMenuSettings screen(static_cast<ui::SettingsPage>(p), inGame);
            screen.open();
            ASSERT_NE(screen.form(), nullptr);
            const auto& rows = screen.rows().rows();
            ASSERT_EQ(screen.rowCount(), rows.size());
            ASSERT_GT(rows.size(), 0u);
            for (std::size_t i = 0; i < rows.size(); ++i) {
                const ui::Option& o = rows[i];
                SCOPED_TRACE(o.id);
                EXPECT_NE(screen.rowRoot(i), nullptr);
                switch (o.kind) {
                case ui::Option::Kind::Choice:
                case ui::Option::Kind::Toggle: {
                    const MAComponentCycle* barrel = MAComponentCycle::from(screen.rowWidget(i));
                    ASSERT_NE(barrel, nullptr);
                    EXPECT_EQ(barrel->itemCount(), static_cast<std::int32_t>(o.choices.size()));
                    EXPECT_EQ(barrel->selectedIndex(), o.index());
                    EXPECT_EQ(barrel->activateCommand(), engine::kCommandReject);
                    break;
                }
                case ui::Option::Kind::Slider: {
                    const MAComponentSlider* slider = MAComponentSlider::from(screen.rowWidget(i));
                    ASSERT_NE(slider, nullptr);
                    EXPECT_EQ(slider->numValues(), o.positions());
                    EXPECT_EQ(slider->position(), o.position());
                    break;
                }
                case ui::Option::Kind::Action:
                    ASSERT_NE(screen.rowWidget(i), nullptr);
                    EXPECT_TRUE(screen.rowWidget(i)->isKindOf(MAComponentDebugText::staticClassId()));
                    break;
                case ui::Option::Kind::Binding: {
                    const bool stick = input::isStickDirection(o.control);
                    EXPECT_NE(screen.rowWidget(i, 0), nullptr);
                    EXPECT_NE(screen.rowWidget(i, 1), nullptr);
                    EXPECT_EQ(screen.rowWidget(i, 2) == nullptr, stick);
                    break;
                }
                case ui::Option::Kind::Text:
                case ui::Option::Kind::Section:
                    EXPECT_EQ(screen.rowWidget(i), nullptr);
                    break;
                }
            }
            // The first row that takes the focus has it, and only the rows that fit are shown.
            EXPECT_GE(screen.focusedRow(), 0);
            EXPECT_EQ(screen.focus(), screen.rowWidget(static_cast<std::size_t>(screen.focusedRow())));
            EXPECT_EQ(screen.firstShownRow(), 0);
            const auto layout = OpenMAMenuSettings::layoutFor(static_cast<ui::SettingsPage>(p), inGame);
            if (rows.size() > static_cast<std::size_t>(layout.visibleRows)) {
                EXPECT_FALSE(screen.rowRoot(static_cast<std::size_t>(layout.visibleRows))->isVisible());
            }
            screen.close();
            EXPECT_EQ(screen.form(), nullptr);
        }
    }
}

// The Volume menu's rules: a value changed with the d-pad applies at once; A accepts it (saved, back), B puts
// it back.
TEST_F(RetailOpenMAMenus, AAcceptsAndBPutsBack) {
    MA_REQUIRE_GAME_DATA();
    ASSERT_TRUE(mount());
    PadRig pad;
    engine::GoGuiManager manager;
    manager.pushBackStack(engine::classId("MAMenuOptions"));
    {
        OpenMAMenuSettings screen(ui::SettingsPage::Advanced, false);
        screen.setManager(&manager);
        screen.open();
        focusRow(screen, pad, rowIndex(screen, "skipintro"));
        // Right on the barrel: the next choice, into the model at the next frame.
        pad.frame({{input::kChDpadRight, 1.0f}});
        screen.process();
        pad.frame({{input::kChDpadRight, 0.0f}});
        screen.process();
        screen.process();
        EXPECT_TRUE(app.game.skipIntroMovies);
        // A: accepted, saved, back.
        pad.frame({{input::kChA, 1.0f}});
        screen.process();
        pad.frame({{input::kChA, 0.0f}});
        EXPECT_EQ(screen.process(), engine::kCommandReject);
        screen.close();
        EXPECT_TRUE(app.game.skipIntroMovies);
        EXPECT_EQ(app.saves, 1);
    }
    {
        OpenMAMenuSettings screen(ui::SettingsPage::Advanced, false);
        screen.setManager(&manager);
        screen.open();
        focusRow(screen, pad, rowIndex(screen, "skipintro"));
        pad.frame({{input::kChDpadLeft, 1.0f}});
        screen.process();
        pad.frame({{input::kChDpadLeft, 0.0f}});
        screen.process();
        screen.process();
        EXPECT_FALSE(app.game.skipIntroMovies);
        pad.tap(input::kChB);
        EXPECT_EQ(screen.process(), engine::kCommandReject);
        screen.close(); // as the manager's pop does
        EXPECT_TRUE(app.game.skipIntroMovies);
    }
}

// The mouse on a screen: hovering a row's barrel focuses its row, a click on it takes the next choice, the
// wheel moves through the rows and scrolls them.
TEST_F(RetailOpenMAMenus, TheMouseWorksTheRows) {
    MA_REQUIRE_GAME_DATA();
    ASSERT_TRUE(mount());
    PadRig pad;
    OpenMAMenuSettings screen(ui::SettingsPage::Advanced, false);
    screen.open();
    const int row = rowIndex(screen, "pausebackground");
    GoGuiComponent* barrel = screen.rowWidget(static_cast<std::size_t>(row));
    ASSERT_NE(barrel, nullptr);
    ASSERT_TRUE(barrel->isVisible());
    const engine::GoGuiRect r = barrel->viewport();
    const Vec2 at{static_cast<float>(r.x + r.width / 2), static_cast<float>(r.y + r.height / 2)};
    pad.frame();
    mouseFrame(screen, at, false, false);
    EXPECT_EQ(screen.focusedRow(), row);
    pad.frame();
    mouseFrame(screen, at, true, true);
    pad.frame();
    mouseFrame(screen, at, false, false);
    pad.frame();
    screen.process();
    EXPECT_TRUE(app.game.pauseInBackground);
    // The wheel towards the player moves the focus down through the rows, scrolling them.
    for (int n = 0; n < 12; ++n) {
        pad.frame();
        mouseFrame(screen, {600.0f, 470.0f}, false, false, -1.0f);
    }
    EXPECT_GT(screen.focusedRow(), row);
    EXPECT_GT(screen.firstShownRow(), 0);
    screen.close();
}

// Pointing at a row's label focuses the row's barrel; a click there only focuses it (the value stays).
TEST_F(RetailOpenMAMenus, PointingAtALabelFocusesItsRow) {
    MA_REQUIRE_GAME_DATA();
    ASSERT_TRUE(mount());
    PadRig pad;
    OpenMAMenuSettings screen(ui::SettingsPage::Advanced, false);
    screen.open();
    const int row = rowIndex(screen, "skipintro");
    ASSERT_GE(row, 0);
    ASSERT_NE(screen.focusedRow(), row);
    GoGuiComponent* label = screen.rowRoot(static_cast<std::size_t>(row));
    ASSERT_NE(label, nullptr);
    ASSERT_TRUE(label->isVisible());
    const engine::GoGuiRect r = label->viewport();
    const Vec2 at{static_cast<float>(r.x + r.width - 20), static_cast<float>(r.y + r.height / 2)};
    EXPECT_EQ(screen.pointerFocusAt(at), screen.rowWidget(static_cast<std::size_t>(row)));
    const bool before = app.game.skipIntroMovies;
    pad.frame();
    mouseFrame(screen, at, false, false);
    EXPECT_EQ(screen.focusedRow(), row);
    EXPECT_EQ(screen.focus(), screen.rowWidget(static_cast<std::size_t>(row)));
    pad.frame();
    mouseFrame(screen, at, true, true);
    pad.frame();
    mouseFrame(screen, at, false, false);
    pad.frame();
    screen.process();
    EXPECT_EQ(screen.focusedRow(), row);
    EXPECT_EQ(app.game.skipIntroMovies, before);
    // A heading's band focuses nothing.
    const int heading = row - 1;
    ASSERT_EQ(screen.rows().rows()[static_cast<std::size_t>(heading)].kind, ui::Option::Kind::Section);
    const engine::GoGuiRect h = screen.rowRoot(static_cast<std::size_t>(heading))->viewport();
    EXPECT_EQ(screen.pointerFocusAt({320.0f, static_cast<float>(h.y + h.height / 2)}), nullptr);
    screen.close();
}

// The Key Bindings screen: A on a cell captures the next key (the menu takes no input meanwhile), X clears
// the focused cell; each change is kept and saved.
TEST_F(RetailOpenMAMenus, KeyBindingCellsCaptureAndClear) {
    MA_REQUIRE_GAME_DATA();
    ASSERT_TRUE(mount());
    PadRig pad;
    OpenMAMenuSettings screen(ui::SettingsPage::KeyBindings, false);
    screen.open();
    ASSERT_EQ(screen.focusedRow(), 0); // A's row, its key cell
    EXPECT_EQ(screen.focusedCell(), 0);
    pad.frame({{input::kChA, 1.0f}});
    screen.process();
    pad.frame({{input::kChA, 0.0f}});
    EXPECT_EQ(screen.process(), engine::kCommandNone);
    EXPECT_TRUE(model->capture().active());
    EXPECT_EQ(model->capture().slot().control, input::Control::A);
    pad.frame();
    screen.process();
    EXPECT_TRUE(screen.inputLocked());
    model->capture().cancel();
    pad.frame();
    screen.process();
    EXPECT_FALSE(screen.inputLocked());
    // X on the cell clears it.
    pad.tap(input::kChX);
    screen.process();
    EXPECT_TRUE(input::slotSource(app.pads.settings(), {input::Control::A, 0}).none());
    pad.frame();
    screen.process();
    EXPECT_EQ(app.saves, 1);
    screen.close();
}
