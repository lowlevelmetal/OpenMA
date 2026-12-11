// OpenMA's additions to GoGui: the mouse's state between game frames (GoGuiPointer), hit-testing a screen's
// components, copies of components (GoGuiClone) and screen classes of OpenMA's own made by the menu stack.
#include "GoGuiTestSupport.h"
#include "engine/gogui/GoGuiClone.h"
#include "engine/gogui/GoGuiDispatch.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiManager.h"
#include "engine/gogui/GoGuiPointer.h"
#include "moe/ClassRegistry.h"

#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::test;

namespace {

// A root, a panel holding two buttons (the second under a hidden parent), and a button on top of the first.
std::vector<CompSpec> panel() {
    std::vector<CompSpec> s(6);
    s[0] = {.name = "root", .id = 1, .child = 2, .root = true, .x = 0, .y = 0, .width = 640, .height = 480};
    s[1] = {.name = "panel",
            .id = 2,
            .parent = 1,
            .child = 3,
            .sibling = 6,
            .x = 100,
            .y = 100,
            .width = 300,
            .height = 200};
    s[2] = {.name = "first",
            .id = 3,
            .parent = 2,
            .sibling = 4,
            .x = 120,
            .y = 120,
            .width = 100,
            .height = 30,
            .button = true,
            .tabId = 1};
    s[3] = {
        .name = "hidden", .id = 4, .parent = 2, .child = 5, .x = 120, .y = 200, .width = 100, .height = 30};
    s[4] = {.name = "second",
            .id = 5,
            .parent = 4,
            .x = 120,
            .y = 200,
            .width = 100,
            .height = 30,
            .button = true,
            .tabId = 2};
    s[5] = {.name = "over",
            .id = 6,
            .parent = 1,
            .x = 150,
            .y = 110,
            .width = 40,
            .height = 50,
            .button = true,
            .tabId = 3};
    return s;
}

std::vector<std::string> names(const std::vector<GoGuiComponent*>& list) {
    std::vector<std::string> out;
    for (const GoGuiComponent* c : list)
        out.push_back(c->description());
    return out;
}

} // namespace

TEST(GoGuiPointer, ClicksAndTurnsWaitForAGameFrame) {
    GoGuiPointer::reset();
    // Two drawn frames before a game frame: a click (down, then up) and a turn of the wheel in halves.
    GoGuiPointer::feed(true, {10.0f, 20.0f}, true, true, false, false, 0.5f, 1, 0.016);
    GoGuiPointer::feed(true, {12.0f, 20.0f}, false, false, false, false, 0.5f, 1, 0.016);
    PointerFrame p = GoGuiPointer::take();
    EXPECT_TRUE(p.available);
    EXPECT_TRUE(p.moved);
    EXPECT_EQ(p.leftPresses, 1);
    EXPECT_EQ(p.leftReleases, 1);
    EXPECT_EQ(p.wheel, 1);
    EXPECT_EQ(p.port, 1);
    EXPECT_FLOAT_EQ(p.position.x, 12.0f);
    // Taken: the next game frame sees nothing new, the position stays.
    p = GoGuiPointer::take();
    EXPECT_FALSE(p.moved);
    EXPECT_EQ(p.leftPresses + p.leftReleases + p.wheel, 0);
    EXPECT_FLOAT_EQ(p.position.x, 12.0f);
    // A press and its release in one drawn frame count as both.
    GoGuiPointer::feed(true, {12.0f, 20.0f}, false, true, false, true, 0.0f, 1, 0.016);
    p = GoGuiPointer::take();
    EXPECT_EQ(p.leftPresses, 1);
    EXPECT_EQ(p.leftReleases, 1);
    EXPECT_EQ(p.rightReleases, 1);
    // No game frame for longer than kMaxWindowSeconds: the clicks of that time are dropped.
    GoGuiPointer::feed(true, {12.0f, 20.0f}, true, true, false, false, 0.0f, 1, 0.016);
    GoGuiPointer::feed(true, {12.0f, 20.0f}, false, false, false, false, 0.0f, 1,
                       GoGuiPointer::kMaxWindowSeconds + 0.01);
    p = GoGuiPointer::take();
    EXPECT_EQ(p.leftPresses, 0);
    // Unavailable (a playback, the window in the background): nothing.
    GoGuiPointer::feed(true, {1.0f, 1.0f}, true, true, false, false, 2.0f, 1, 0.016);
    GoGuiPointer::feed(false, {1.0f, 1.0f}, true, false, false, false, 0.0f, 1, 0.016);
    p = GoGuiPointer::take();
    EXPECT_FALSE(p.available);
    EXPECT_EQ(p.leftPresses + p.wheel, 0);
    GoGuiPointer::reset();
}

// Unavailable for a while (a key capture, the window in the background) and back where it was: not a move,
// so the focus the pads or the keyboard gave stays; back somewhere else: a move.
TEST(GoGuiPointer, BackWhereItWasIsNotAMove) {
    GoGuiPointer::reset();
    GoGuiPointer::feed(true, {5.0f, 5.0f}, false, false, false, false, 0.0f, 1, 0.016);
    EXPECT_TRUE(GoGuiPointer::take().moved); // the first sight of it
    GoGuiPointer::feed(false, {5.0f, 5.0f}, false, false, false, false, 0.0f, 1, 0.016);
    EXPECT_FALSE(GoGuiPointer::take().available);
    GoGuiPointer::feed(true, {5.0f, 5.0f}, false, false, false, false, 0.0f, 1, 0.016);
    PointerFrame p = GoGuiPointer::take();
    EXPECT_TRUE(p.available);
    EXPECT_FALSE(p.moved);
    GoGuiPointer::feed(false, {5.0f, 5.0f}, false, false, false, false, 0.0f, 1, 0.016);
    GoGuiPointer::feed(true, {6.0f, 5.0f}, false, false, false, false, 0.0f, 1, 0.016);
    EXPECT_TRUE(GoGuiPointer::take().moved);
    GoGuiPointer::reset();
}

// The game lets the captured mouse go for a menu and puts the cursor in the middle of the window: the pointer
// starts there without a move that would take the menu's focus; the next motion is one. A button held while
// the game had the mouse is no click when it is let go over the menu.
TEST(GoGuiPointer, ACursorPutInPlaceIsNotAMove) {
    GoGuiPointer::reset();
    GoGuiPointer::feed(true, {5.0f, 5.0f}, false, false, false, false, 0.0f, 1, 0.016);
    GoGuiPointer::take();
    GoGuiPointer::feed(false, {200.0f, 90.0f}, true, true, false, false, 0.0f, 1, 0.016); // captured: firing
    GoGuiPointer::place({320.0f, 240.0f});
    GoGuiPointer::feed(true, {320.0f, 240.0f}, false, false, false, false, 0.0f, 1, 0.016);
    PointerFrame p = GoGuiPointer::take();
    EXPECT_TRUE(p.available);
    EXPECT_FALSE(p.moved);
    EXPECT_EQ(p.leftPresses, 0);
    EXPECT_EQ(p.leftReleases, 0); // the fire button let go while captured is no click
    GoGuiPointer::feed(true, {321.0f, 240.0f}, false, false, false, false, 0.0f, 1, 0.016);
    EXPECT_TRUE(GoGuiPointer::take().moved);
    // The right button held in the game (the special) and let go over the menu is not B; the next click is.
    GoGuiPointer::feed(false, {321.0f, 240.0f}, false, false, true, true, 0.0f, 1, 0.016);
    GoGuiPointer::feed(true, {321.0f, 240.0f}, false, false, true, false, 0.0f, 1, 0.016);
    GoGuiPointer::feed(true, {321.0f, 240.0f}, false, false, false, false, 0.0f, 1, 0.016);
    EXPECT_EQ(GoGuiPointer::take().rightReleases, 0);
    GoGuiPointer::feed(true, {321.0f, 240.0f}, false, false, true, true, 0.0f, 1, 0.016);
    GoGuiPointer::feed(true, {321.0f, 240.0f}, false, false, false, false, 0.0f, 1, 0.016);
    EXPECT_EQ(GoGuiPointer::take().rightReleases, 1);
    // A left button held as the pointer comes back, let go and pressed again within one drawn frame: the new
    // press counts.
    GoGuiPointer::feed(false, {321.0f, 240.0f}, true, true, false, false, 0.0f, 1, 0.016);
    GoGuiPointer::feed(true, {321.0f, 240.0f}, true, true, false, false, 0.0f, 1, 0.016);
    p = GoGuiPointer::take();
    EXPECT_EQ(p.leftPresses, 1);
    EXPECT_EQ(p.leftReleases, 0);
    GoGuiPointer::feed(true, {321.0f, 240.0f}, false, false, false, false, 0.0f, 1, 0.016);
    EXPECT_EQ(GoGuiPointer::take().leftReleases, 1);
    // Placed before the pointer was ever seen: not a move either.
    GoGuiPointer::reset();
    GoGuiPointer::place({320.0f, 240.0f});
    GoGuiPointer::feed(true, {320.0f, 240.0f}, false, false, false, false, 0.0f, 1, 0.016);
    EXPECT_FALSE(GoGuiPointer::take().moved);
    GoGuiPointer::reset();
}

TEST(GoGuiPointer, TheMenuSaysWhetherItTakesThePointer) {
    GoGuiPointer::setMenuWantsPointer(true);
    EXPECT_TRUE(GoGuiPointer::menuWantsPointer());
    GoGuiPointer::setMenuWantsPointer(false);
    EXPECT_FALSE(GoGuiPointer::menuWantsPointer());
}

// The components under a point in drawing order, a component's children only while it is visible; the topmost
// button that is no disabled one.
TEST(GoGuiDispatchHits, ComponentsAndButtonsUnderThePointer) {
    GoGuiForm form;
    ASSERT_TRUE(loadForm(form, panel()));
    GoGuiDispatch d;
    d.addForm(&form);
    EXPECT_EQ(names(d.componentsAt({160.0f, 125.0f})),
              (std::vector<std::string>{"root", "panel", "first", "over"}));
    EXPECT_EQ(d.buttonAt({160.0f, 125.0f}), named(form, "over")); // drawn last, on top
    EXPECT_EQ(d.buttonAt({125.0f, 125.0f}), named(form, "first"));
    EXPECT_EQ(d.buttonAt({20.0f, 20.0f}), nullptr);
    // A disabled button is passed over; a hidden parent hides its children.
    named(form, "over")->setState(GoGuiComponent::kStateDisabled);
    EXPECT_EQ(d.buttonAt({160.0f, 125.0f}), named(form, "first"));
    EXPECT_EQ(d.buttonAt({125.0f, 205.0f}), named(form, "second"));
    GoGuiComponent* hidden = named(form, "hidden");
    hidden->setComponentFlags(hidden->componentFlags() & ~GoGuiComponent::kVisible);
    EXPECT_EQ(d.buttonAt({125.0f, 205.0f}), nullptr);
    // A form switched off takes no clicks.
    form.setFormFlags(form.formFlags() & ~GoGuiForm::kEnabled);
    EXPECT_EQ(d.buttonAt({125.0f, 125.0f}), nullptr);
    d.removeAllForms();
}

TEST(GoGuiClone, CopiesKeepPropertiesAndTakeTheirOwnLinks) {
    GoGuiForm source;
    ASSERT_TRUE(loadForm(source, panel()));
    GoGuiForm target;
    ASSERT_TRUE(loadForm(target, {{.name = "root", .id = 1, .root = true, .width = 640, .height = 480}}));
    GoGuiComponent* proto = named(source, "panel");
    GoGuiComponent* copy = cloneComponent(target, *proto, nullptr, true, {},
                                          [](GoGuiComponent& c) { return c.description() == "hidden"; });
    ASSERT_NE(copy, nullptr);
    EXPECT_EQ(copy->description(), "panel");
    EXPECT_EQ(copy->viewport().x, 100);
    EXPECT_EQ(copy->viewport().height, 200);
    EXPECT_EQ(copy->parent(), target.root());
    EXPECT_EQ(copy->owner(), &target);
    // Its children copied, the skipped one (and its subtree) not.
    GoGuiComponent* first = findComponentNamed(copy, "first");
    ASSERT_NE(first, nullptr);
    EXPECT_EQ(first->parent(), copy);
    EXPECT_TRUE(first->isButton());
    EXPECT_EQ(first->tabId(), 1u);
    EXPECT_EQ(findComponentNamed(copy, "hidden"), nullptr);
    EXPECT_EQ(findComponentNamed(copy, "second"), nullptr);
    // An edit of the bag before it is loaded.
    GoGuiComponent* moved = cloneComponent(
        target, *named(source, "over"), copy, false,
        [](GoGuiComponent&, moe::DBPropertyBag& bag) { bag.set("ViewportX", moe::Variant::makeInt32(7)); });
    ASSERT_NE(moved, nullptr);
    EXPECT_EQ(moved->viewport().x, 7);
    EXPECT_EQ(moved->parent(), copy);
    // The whole tree moves together.
    offsetComponentTree(*copy, 5, -10);
    EXPECT_EQ(copy->viewport().x, 105);
    EXPECT_EQ(first->viewport().y, 110);
    EXPECT_EQ(moved->viewport().x, 12);
    // Names are exact and may ask for a class.
    EXPECT_EQ(findComponentNamed(copy, "FIRST"), nullptr);
    EXPECT_EQ(findComponentNamed(copy, "first", GoGuiDispatch::staticClassId()), nullptr);
    EXPECT_EQ(findComponentNamed(copy, "first", GoGuiComponent::staticClassId()), first);
}

namespace {

struct OpenMAScreen : GoGuiDispatch {
    static const moe::ClassInfo& info() {
        static const moe::ClassInfo i{moe::ClassFamily::Runtime,
                                      "OpenMATestScreen",
                                      "GoGuiDispatch",
                                      engine::classId("OpenMATestScreen"),
                                      engine::classId("GoGuiDispatch"),
                                      0,
                                      0};
        return i;
    }
    const moe::ClassInfo& runtimeClass() const override { return info(); }
    static std::unique_ptr<RuntimeObj> create() { return std::make_unique<OpenMAScreen>(); }
};

} // namespace

// A screen class of OpenMA's own: the menu stack makes it by its class id, and it is a GoGuiDispatch to the
// class registry; an id the original's classes have cannot be taken.
TEST(GoGuiManagerOpenMA, MakesOpenMAScreens) {
    registerGoGui();
    ASSERT_TRUE(GoGuiManager::registerOpenMADispatch(OpenMAScreen::info(), &OpenMAScreen::create));
    EXPECT_TRUE(GoGuiManager::registerOpenMADispatch(OpenMAScreen::info(), &OpenMAScreen::create)); // again
    GoGuiManager manager;
    GoGuiDispatch* screen = manager.findOrCreateDispatch(OpenMAScreen::info().id);
    ASSERT_NE(screen, nullptr);
    EXPECT_EQ(screen->className(), "OpenMATestScreen");
    EXPECT_TRUE(screen->isKindOf(GoGuiDispatch::staticClassId()));
    EXPECT_EQ(screen->manager(), &manager);
    EXPECT_TRUE(manager.switchTo(OpenMAScreen::info().id));
    EXPECT_EQ(manager.current(), screen);
    // The original's class table is left as it is.
    for (const moe::ClassInfo& c : moe::classTable())
        EXPECT_NE(c.name, "OpenMATestScreen");
    static const moe::ClassInfo taken{moe::ClassFamily::Runtime,
                                      "MAMenuMain",
                                      "GoGuiDispatch",
                                      classId("MAMenuMain"),
                                      classId("GoGuiDispatch"),
                                      0,
                                      0};
    EXPECT_FALSE(GoGuiManager::registerOpenMADispatch(taken, &OpenMAScreen::create));
}
