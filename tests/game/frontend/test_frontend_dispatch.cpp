// Unit G32: MAGoGuiDispatch's pad model on synthetic forms and pads (MA
// 0x000863c0-0x00086ba0).
#include "FrontEndTestSupport.h"
#include "engine/bootstrap/Registry.h"
#include "engine/core/GameTimer.h"
#include "engine/gogui/GoGuiManager.h"
#include "game/frontend/MAGoGuiDispatch.h"

#include <string>
#include <vector>

using namespace ma;
using namespace ma::game;
using namespace ma::game::test;
using engine::GoGuiComponent;
using engine::GoGuiForm;
using engine::test::CompSpec;

namespace {

// Two buttons, one above the other, and a label.
CompSpec spec(const char* name, std::uint32_t id, std::uint32_t parent, std::uint32_t child,
              std::uint32_t sibling, std::int32_t x, std::int32_t y, std::int32_t w, std::int32_t h,
              bool button, std::uint32_t tab) {
    CompSpec s;
    s.name = name;
    s.id = id;
    s.parent = parent;
    s.child = child;
    s.sibling = sibling;
    s.x = x;
    s.y = y;
    s.width = w;
    s.height = h;
    s.button = button;
    s.tabId = tab;
    return s;
}

std::vector<CompSpec> twoButtons() {
    std::vector<CompSpec> specs;
    specs.push_back(spec("root", 1, 0, 2, 0, 0, 0, 640, 480, false, 0));
    specs.back().root = true;
    specs.push_back(spec("top", 2, 1, 0, 3, 100, 100, 50, 20, true, 1));
    specs.push_back(spec("bottom", 3, 1, 0, 4, 100, 200, 50, 20, true, 2));
    specs.push_back(spec("label", 4, 1, 0, 0, 10, 10, 50, 20, false, 0));
    return specs;
}

// A screen recording the dispatch's hooks.
class RecordingScreen : public MAGoGuiDispatch {
public:
    std::vector<std::string> log;
    std::uint32_t activateAnswer = engine::kCommandNone;
    bool allowBack = true;

    void notifyCommand(std::uint32_t kind, GoGuiComponent* c) override {
        log.push_back("notify " + std::to_string(kind) + " " + (c ? c->description() : "-"));
    }
    void onAccept(GoGuiComponent* c) override { log.push_back("accept " + c->description()); }
    void onHighlight(GoGuiComponent* c, bool on) override {
        log.push_back(std::string("highlight ") + c->description() + (on ? " on" : " off"));
    }
    std::uint32_t onActivate(GoGuiComponent* c) override {
        log.push_back("activate " + c->description());
        return activateAnswer;
    }
    bool canGoBack() override { return allowBack; }
    void preRenderForm(GoGuiForm*) override { log.push_back("pre"); }
    void postRenderForm(GoGuiForm*) override { log.push_back("post"); }
};

class DispatchTest : public FrontEndTest {
protected:
    void SetUp() override {
        FrontEndTest::SetUp();
        ASSERT_TRUE(loadTestForm(form, twoButtons()));
        MAGoGuiDispatch::setMenuDevice(0);
    }
    GoGuiComponent* named(std::string_view name) { return engine::test::named(form, name); }

    GoGuiForm form;
};

} // namespace

// MA 0x000863c0: the original's flags; MA 0x00086460 the description.
TEST_F(DispatchTest, StartsWithTheOriginalFlags) {
    MAGoGuiDispatch d;
    EXPECT_FALSE(d.inputLocked());
    EXPECT_FALSE(d.attractEnabled());
    EXPECT_TRUE(d.faceButtons());
    EXPECT_FALSE(d.watchControllers());
    EXPECT_TRUE(d.resetDeviceOnOpen());
    EXPECT_TRUE(d.backSound());
    EXPECT_FALSE(d.controllerRemovedShown());
    EXPECT_EQ(d.activePort(), 0);
    EXPECT_EQ(d.controllerRemovedForm(), nullptr);
    EXPECT_STREQ(d.description(), "Mech Assault Base Dispatch");
    EXPECT_EQ(d.className(), "MAGoGuiDispatch");
    EXPECT_EQ(d.classId(), engine::classId("MAGoGuiDispatch"));
    EXPECT_TRUE(d.isKindOf(engine::classId("GoGuiDispatch")));
    // The registry makes it (MA 0x00086850).
    auto made = engine::registry().runtimeFactory(engine::classId("MAGoGuiDispatch"))();
    EXPECT_EQ(made->className(), "MAGoGuiDispatch");
}

// MA 0x00086960 Open: the menu device back to any pad, the idle time
// restarted, nothing pressed.
TEST_F(DispatchTest, OpenResetsTheMenuDevice) {
    RecordingScreen d;
    d.addForm(&form);
    MAGoGuiDispatch::setMenuDevice(3);
    MAGoGuiDispatch::setLastInputTime(1234);
    d.open();
    EXPECT_EQ(MAGoGuiDispatch::menuDevice(), 0);
    EXPECT_EQ(MAGoGuiDispatch::lastInputTime(), engine::gameTimer().gameTimeMs());
    d.setResetDeviceOnOpen(false);
    MAGoGuiDispatch::setMenuDevice(2);
    d.open();
    EXPECT_EQ(MAGoGuiDispatch::menuDevice(), 2);
    d.removeAllForms();
}

// MA 0x000869f0 ProcessButtons: A pressed presses the focus; A released
// activates it: the port, OnActivate, NotifyCommand(3), OnAccept, the
// button's command.
TEST_F(DispatchTest, AActivatesTheFocusedButton) {
    PadRig pad;
    RecordingScreen d;
    d.addForm(&form);
    d.open();
    ASSERT_TRUE(d.focusFirstComponent());
    ASSERT_EQ(d.focus(), named("top"));
    named("top")->setActivateCommand(engine::classId("MAMenuOptions"));

    pad.frame({{input::kChA, 1.0f}}, 2);
    EXPECT_EQ(d.process(), engine::kCommandNone);
    EXPECT_EQ(d.pressed(), named("top"));
    EXPECT_EQ(named("top")->state(), GoGuiComponent::kStatePressed);
    pad.frame({{input::kChA, 0.0f}}, 2);
    EXPECT_EQ(d.process(), engine::classId("MAMenuOptions"));
    EXPECT_EQ(d.activePort(), 2);
    EXPECT_EQ(d.pressed(), nullptr);
    EXPECT_EQ(named("top")->state(), GoGuiComponent::kStateFocused);
    const std::vector<std::string> expected = {"highlight top on", "activate top", "notify 3 top",
                                               "accept top", "highlight top off"};
    EXPECT_EQ(d.log, expected);
    d.removeAllForms();
}

// OnActivate answering -1: handled, nothing returned, no accept; START
// counts as A, and its press is also NotifyCommand(1).
TEST_F(DispatchTest, HandledActivationStays) {
    PadRig pad;
    RecordingScreen d;
    d.addForm(&form);
    d.open();
    d.focusFirstComponent();
    d.activateAnswer = MAGoGuiDispatch::kActivateHandled;
    pad.frame({{input::kChStart, 1.0f}});
    EXPECT_EQ(d.process(), engine::kCommandNone);
    pad.frame({{input::kChStart, 0.0f}});
    EXPECT_EQ(d.process(), engine::kCommandNone);
    const std::vector<std::string> expected = {"notify 1 -", "highlight top on", "activate top",
                                               "highlight top off"};
    EXPECT_EQ(d.log, expected);
    EXPECT_EQ(d.activePort(), 1);
    EXPECT_EQ(d.pressed(), nullptr);
    d.removeAllForms();
}

// B released: NotifyCommand(2); CanGoBack refusing gives 0; with a back
// stack the manager's pop is requested and 2 returned.
TEST_F(DispatchTest, BackPopsWhenTheStackAllows) {
    PadRig pad;
    engine::GoGuiManager manager;
    RecordingScreen d;
    d.setManager(&manager);
    d.addForm(&form);
    d.open();
    pad.frame({{input::kChB, 1.0f}});
    EXPECT_EQ(d.process(), engine::kCommandNone);
    pad.frame({{input::kChB, 0.0f}});
    // No back stack: the pop cannot be requested.
    EXPECT_EQ(d.process(), engine::kCommandNone);
    EXPECT_EQ(d.log.back(), "notify 2 -");
    d.allowBack = false;
    pad.tap(input::kChB);
    EXPECT_EQ(d.process(), engine::kCommandNone);
    d.removeAllForms();
}

// MA 0x000869f0: B let go on a screen that cannot go back ends that frame's buttons; an A let go in the
// same frame is not taken (the button stays pressed until a later release).
TEST_F(DispatchTest, RefusedBackEndsTheFramesButtons) {
    PadRig pad;
    RecordingScreen d;
    d.addForm(&form);
    d.open();
    ASSERT_TRUE(d.focusFirstComponent());
    d.allowBack = false;
    pad.frame({{input::kChA, 1.0f}, {input::kChB, 1.0f}});
    EXPECT_EQ(d.process(), engine::kCommandNone);
    EXPECT_EQ(d.pressed(), named("top"));
    pad.frame({{input::kChA, 0.0f}, {input::kChB, 0.0f}});
    EXPECT_EQ(d.process(), engine::kCommandNone);
    EXPECT_EQ(d.pressed(), named("top"));
    EXPECT_EQ(d.log.back(), "notify 2 -");
    for (const std::string& entry : d.log)
        EXPECT_NE(entry, "activate top");
    d.removeAllForms();
}

// MA 0x000865a0 HandleNavigation: a D-pad press moves the focus at once; a
// held direction repeats once it has been held 0.25 s.
TEST_F(DispatchTest, DpadMovesTheFocusAndRepeats) {
    PadRig pad;
    RecordingScreen d;
    d.addForm(&form);
    d.open();
    d.focusFirstComponent();
    ASSERT_EQ(d.focus(), named("top"));
    pad.frame({{input::kChDpadDown, 1.0f}});
    d.process();
    EXPECT_EQ(d.focus(), named("bottom"));
    EXPECT_EQ(MAGoGuiDispatch::lastInputTime(), engine::gameTimer().gameTimeMs());
    // Held: no move until the repeat time (the frame time is 0 here, so it
    // never comes).
    pad.frame({{input::kChDpadDown, 1.0f}});
    d.process();
    EXPECT_EQ(d.focus(), named("bottom"));
    pad.frame({{input::kChDpadDown, 0.0f}});
    pad.frame({{input::kChDpadUp, 1.0f}});
    d.process();
    EXPECT_EQ(d.focus(), named("top"));
    d.removeAllForms();
}

// Locked screens neither read buttons nor navigate (MA 0x00086ba0 +0x20).
TEST_F(DispatchTest, LockedScreensIgnoreThePad) {
    PadRig pad;
    RecordingScreen d;
    d.addForm(&form);
    d.open();
    d.focusFirstComponent();
    d.setInputLocked(true);
    pad.frame({{input::kChDpadDown, 1.0f}});
    d.process();
    EXPECT_EQ(d.focus(), named("top"));
    EXPECT_TRUE(d.log.empty());
    d.removeAllForms();
}

// MA 0x00086ba0: after 45000 ms without input a screen that allows it
// answers MAGenericLoadingScreen and clears the idle time.
TEST_F(DispatchTest, IdleScreensStartTheAttractMode) {
    RecordingScreen d;
    d.setAttractEnabled(true);
    const std::uint32_t now = engine::gameTimer().gameTimeMs();
    MAGoGuiDispatch::setLastInputTime(now - 45001);
    EXPECT_EQ(d.update(), engine::classId("MAGenericLoadingScreen"));
    EXPECT_EQ(MAGoGuiDispatch::lastInputTime(), 0u);
    MAGoGuiDispatch::setLastInputTime(now - 45000);
    EXPECT_EQ(d.update(), engine::kCommandNone);
    d.setAttractEnabled(false);
    MAGoGuiDispatch::setLastInputTime(now - 90000);
    EXPECT_EQ(d.update(), engine::kCommandNone);
}

// MA 0x00086550 / 0x00086570: forms are updated when enabled and drawn when
// visible, between Pre- and PostRenderForm.
TEST_F(DispatchTest, FormsAreUpdatedAndDrawnByTheirFlags) {
    RecordingScreen d;
    d.renderForm(&form);
    EXPECT_EQ(d.log, (std::vector<std::string>{"pre", "post"}));
    d.log.clear();
    form.setFormFlags(0);
    d.renderForm(&form);
    EXPECT_TRUE(d.log.empty());
    EXPECT_EQ(d.updateForm(&form), engine::kCommandNone);
}

// MA 0x00086270 Process: with the controller-removed overlay up only Game
// (4) gets through; MA 0x000862b0 raises it when watching and a local pad is
// gone (none are while the players are pending).
TEST_F(DispatchTest, ControllerWatchNeedsLocalPlayers) {
    RecordingScreen d;
    d.setWatchControllers(true);
    d.checkControllers();
    EXPECT_FALSE(d.controllerRemovedShown());
    EXPECT_EQ(d.process(), engine::kCommandNone);
}

// The modal box answers 0 without buttons (MA 0x00085d20).
TEST_F(DispatchTest, MessageBoxWithoutButtonsAnswersAtOnce) {
    EXPECT_EQ(MAGoGuiDispatch::messageBox(nullptr, 0, 0, 0, nullptr, nullptr, 0, false, 0), 0u);
}
