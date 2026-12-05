// GoGuiDispatch (engine/gogui/GoGuiDispatch.h): the class and its defaults,
// the forms it updates and draws, the background form, focus and pressed
// components, the first focus, the d-pad's search over the forms and the
// editor's command lists.
#include "GoGuiTestSupport.h"
#include "core/Crc32.h"
#include "engine/gogui/GoGuiDispatch.h"
#include "engine/gogui/GoGuiForm.h"

#include <gtest/gtest.h>

#include <string>
#include <utility>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::test;

namespace {

// A dispatch that records the form calls and focus changes, and answers
// UpdateForm with each form's description-of-root length when asked to.
struct RecordingDispatch : GoGuiDispatch {
    std::vector<std::pair<GoGuiForm*, std::uint32_t>> answers;
    std::uint32_t updateForm(GoGuiForm* form) override {
        events().push_back("updateForm " + name(form));
        for (const auto& [f, a] : answers)
            if (f == form)
                return a;
        return 0;
    }
    void renderForm(GoGuiForm* form) override { events().push_back("renderForm " + name(form)); }
    void onFocusChanged(GoGuiComponent* from, GoGuiComponent* to) override {
        events().push_back("focusChanged " + (from ? from->description() : std::string("-")) + " " +
                           (to ? to->description() : std::string("-")));
    }
    static std::string name(GoGuiForm* form) {
        return form->rootComponent() ? form->rootComponent()->description() : std::string("?");
    }
};

struct Comp : RecordingComponent {
    explicit Comp(const char* name) { setDescription(name); }
};

std::vector<CompSpec> oneRoot(const char* name) {
    std::vector<CompSpec> s(1);
    s[0] = {name, 1, 0, 0, 0, true};
    return s;
}

} // namespace

// MA 0x00068cb0, MA 0x00069240 GoGuiDispatch::ctor, MA 0x00068dc0, MA 0x00069270
TEST(GoGuiDispatch, ClassAndDefaults) {
    GoGuiDispatch d;
    EXPECT_EQ(d.className(), "GoGuiDispatch");
    EXPECT_EQ(d.classId(), crc32::hashString("GoGuiDispatch"));
    EXPECT_EQ(d.classId(), 0x6f2673ddu);
    EXPECT_EQ(d.runtimeClass().parentName, "RuntimeObj");
    EXPECT_STREQ(d.description(), "Generic Dispatch");
    EXPECT_TRUE(d.keepOnBackStack());
    EXPECT_FALSE(d.showsBackground());
    EXPECT_TRUE(d.forms().empty());
    EXPECT_EQ(d.focus(), nullptr);
    EXPECT_EQ(d.pressed(), nullptr);
    EXPECT_EQ(d.manager(), nullptr);
    // The base answers no command and draws nothing.
    EXPECT_EQ(d.process(), kCommandNone);
    d.render();
    Registry r;
    registerE14(r);
    EXPECT_EQ(r.runtimeFactory(GoGuiDispatch::staticClassId()), &GoGuiDispatch::create);
    EXPECT_EQ(GoGuiDispatch::create()->className(), "GoGuiDispatch");
}

// MA 0x00069330 AddForm, MA 0x00069020 RemoveForm, MA 0x00069070 RemoveAllForms
TEST(GoGuiDispatch, FormList) {
    GoGuiDispatch d;
    GoGuiForm a, b, c;
    EXPECT_EQ(d.addForm(nullptr), nullptr);
    EXPECT_EQ(d.addForm(&a), &a);
    EXPECT_EQ(a.dispatch(), &d);
    d.addForm(&b);
    d.addForm(&c);
    d.removeForm(&b);
    EXPECT_EQ(d.forms(), (std::vector<GoGuiForm*>{&a, &c}));
    EXPECT_EQ(b.dispatch(), &d); // left as it was
    d.removeForm(&b);
    d.removeForm(nullptr);
    EXPECT_EQ(d.forms().size(), 2u);
    Comp x("X");
    d.setPressed(&x);
    d.removeAllForms();
    EXPECT_TRUE(d.forms().empty());
    EXPECT_EQ(d.focus(), nullptr);
    EXPECT_EQ(d.pressed(), nullptr);
}

// MA 0x00068cd0 Process -> MA 0x00068e30 Update, MA 0x00068cc0 Render ->
// MA 0x00068df0 RenderUnderlay: the background form first when shown, then
// the forms in order; the first command answered wins.
TEST(GoGuiDispatch, UpdateAndRenderForms) {
    RecordingDispatch d;
    GoGuiForm a, b, bg;
    ASSERT_TRUE(loadForm(a, oneRoot("a")));
    ASSERT_TRUE(loadForm(b, oneRoot("b")));
    ASSERT_TRUE(loadForm(bg, oneRoot("bg")));
    d.addForm(&a);
    d.addForm(&b);
    events().clear();
    EXPECT_EQ(d.process(), 0u);
    d.render();
    EXPECT_EQ(events(),
              (std::vector<std::string>{"updateForm a", "updateForm b", "renderForm a", "renderForm b"}));

    GoGuiDispatch::setBackgroundForm(&bg);
    d.answers = {{&bg, 9}, {&a, 0x1234}, {&b, 5}};
    events().clear();
    EXPECT_EQ(d.update(), 0x1234u); // the background's answer is ignored
    EXPECT_EQ(events(), (std::vector<std::string>{"updateForm a"}));
    d.setShowsBackground(true);
    events().clear();
    EXPECT_EQ(d.process(), 0x1234u);
    d.render();
    EXPECT_EQ(events(), (std::vector<std::string>{"updateForm bg", "updateForm a", "renderForm bg",
                                                  "renderForm a", "renderForm b"}));
    GoGuiDispatch::setBackgroundForm(nullptr);
}

// MA 0x00068dd0: the background form is destroyed.
TEST(GoGuiDispatch, DestroyBackgroundForm) {
    GoGuiDispatch::destroyBackgroundForm(); // none: nothing
    GoGuiDispatch::setBackgroundForm(new GoGuiForm);
    EXPECT_NE(GoGuiDispatch::backgroundForm(), nullptr);
    GoGuiDispatch::destroyBackgroundForm();
    EXPECT_EQ(GoGuiDispatch::backgroundForm(), nullptr);
}

// MA 0x00068ce0 SetFocus (assembly read): the old focus becomes normal and
// hears OnUnfocus, the new one focused and hears OnFocus, then slot 12.
TEST(GoGuiDispatch, SetFocus) {
    RecordingDispatch d;
    Comp a("A"), b("B");
    events().clear();
    d.setFocus(&a, 1);
    EXPECT_EQ(d.focus(), &a);
    EXPECT_EQ(events(), (std::vector<std::string>{"state A 1->3", "focus A 1", "focusChanged - A"}));
    events().clear();
    d.setFocus(&b, 0);
    EXPECT_EQ(events(), (std::vector<std::string>{"state A 3->1", "unfocus A 0", "state B 1->3", "focus B 0",
                                                  "focusChanged A B"}));
    // The focus itself: focused again only when it is not.
    events().clear();
    d.setFocus(&b, 0);
    EXPECT_TRUE(events().empty());
    b.setState(GoGuiComponent::kStatePressed);
    events().clear();
    d.setFocus(&b, 0);
    EXPECT_EQ(events(), (std::vector<std::string>{"state B 2->3"}));
    // No focus.
    events().clear();
    d.setFocus(nullptr, 4);
    EXPECT_EQ(d.focus(), nullptr);
    EXPECT_EQ(events(), (std::vector<std::string>{"state B 3->1", "unfocus B 4", "focusChanged B -"}));
    events().clear();
    d.setFocus(nullptr, 0);
    EXPECT_TRUE(events().empty());
}

// MA 0x00068d80 SetPressed and MA 0x00068d50 ClearPressed.
TEST(GoGuiDispatch, Pressed) {
    RecordingDispatch d;
    Comp a("A"), b("B");
    events().clear();
    EXPECT_TRUE(d.setPressed(&a));
    EXPECT_EQ(d.pressed(), &a);
    EXPECT_EQ(d.focus(), &a);
    EXPECT_EQ(a.state(), GoGuiComponent::kStatePressed);
    EXPECT_EQ(events(),
              (std::vector<std::string>{"state A 1->3", "focus A 0", "focusChanged - A", "state A 3->2"}));
    EXPECT_FALSE(d.setPressed(&b)); // one at a time
    EXPECT_EQ(b.state(), GoGuiComponent::kStateNormal);
    d.clearPressed();
    EXPECT_EQ(d.pressed(), nullptr);
    EXPECT_EQ(a.state(), GoGuiComponent::kStateFocused); // it has the focus
    EXPECT_TRUE(d.setPressed(&a));
    d.setFocus(&b, 0);
    d.clearPressed();
    EXPECT_EQ(a.state(), GoGuiComponent::kStateNormal); // it lost the focus
    d.clearPressed();                                   // nothing pressed: nothing
    EXPECT_FALSE(d.setPressed(nullptr));
}

// MA 0x00068e70 FocusFirstComponent: the first visible, enabled form whose
// first button (tab order) is visible, a button and not disabled.
TEST(GoGuiDispatch, FocusFirstComponent) {
    std::vector<CompSpec> s(3);
    s[0] = {"Root", 1, 0, 2, 0, true};
    s[1] = {"Second", 2, 1, 0, 3};
    s[1].button = true;
    s[1].tabId = 2;
    s[2] = {"First", 3, 1, 0, 0};
    s[2].button = true;
    s[2].tabId = 1;
    GoGuiForm hidden, a, b;
    ASSERT_TRUE(loadForm(hidden, s));
    ASSERT_TRUE(loadForm(a, s));
    ASSERT_TRUE(loadForm(b, s));
    hidden.setFormFlags(GoGuiForm::kEnabled);
    GoGuiDispatch d;
    EXPECT_FALSE(d.focusFirstComponent());
    d.addForm(&hidden);
    d.addForm(&a);
    d.addForm(&b);
    EXPECT_TRUE(d.focusFirstComponent());
    EXPECT_EQ(d.focus(), named(a, "First"));
    EXPECT_EQ(named(a, "First")->state(), GoGuiComponent::kStateFocused);
    // A disabled first button stops the form: the next form's is taken.
    named(a, "First")->setState(GoGuiComponent::kStateDisabled);
    EXPECT_TRUE(d.focusFirstComponent());
    EXPECT_EQ(d.focus(), named(b, "First"));
    a.setFormFlags(GoGuiForm::kVisible);
    b.setFormFlags(0);
    EXPECT_FALSE(d.focusFirstComponent());
}

// MA 0x00068ee0 FindComponentInDirection (assembly read): the forms in
// order; the distances compare two GetCenter results that are one shared
// vector, so every distance is 0 and the first form with a hit wins even
// when a later form's hit is nearer.
TEST(GoGuiDispatch, FindComponentInDirectionFirstFormWins) {
    std::vector<CompSpec> far(2), near(2), off(2);
    far[0] = {"RootFar", 1, 0, 2, 0, true};
    far[1] = {"Far", 2, 1, 0, 0};
    far[1].x = 300;
    far[1].y = 100;
    far[1].button = true;
    near[0] = {"RootNear", 1, 0, 2, 0, true};
    near[1] = {"Near", 2, 1, 0, 0};
    near[1].x = 120;
    near[1].y = 100;
    near[1].button = true;
    off = near;
    GoGuiForm fromForm, farForm, nearForm, hiddenForm;
    std::vector<CompSpec> f(2);
    f[0] = {"RootFrom", 1, 0, 2, 0, true};
    f[1] = {"From", 2, 1, 0, 0};
    f[1].x = 100;
    f[1].y = 100;
    f[1].button = true;
    ASSERT_TRUE(loadForm(fromForm, f));
    ASSERT_TRUE(loadForm(farForm, far));
    ASSERT_TRUE(loadForm(nearForm, near));
    ASSERT_TRUE(loadForm(hiddenForm, off));
    hiddenForm.setFormFlags(GoGuiForm::kEnabled);
    GoGuiComponent* from = named(fromForm, "From");

    GoGuiDispatch d;
    EXPECT_EQ(d.findComponentInDirection(from, Vec3(1, 0, 0)), nullptr);
    d.addForm(&hiddenForm);
    d.addForm(&fromForm);
    d.addForm(&farForm);
    d.addForm(&nearForm);
    EXPECT_EQ(d.findComponentInDirection(from, Vec3(1, 0, 0)), named(farForm, "Far"));
    d.removeForm(&farForm);
    EXPECT_EQ(d.findComponentInDirection(from, Vec3(1, 0, 0)), named(nearForm, "Near"));
    EXPECT_EQ(d.findComponentInDirection(from, Vec3(-1, 0, 0)), nullptr);
}

// MA 0x000693c0 EnumSystemCommands
TEST(GoGuiDispatch, EnumSystemCommands) {
    std::vector<std::pair<std::string, std::uint32_t>> got;
    GoGuiDispatch::enumSystemCommands([&](std::string_view n, std::uint32_t v) { got.emplace_back(n, v); });
    EXPECT_EQ(got, (std::vector<std::pair<std::string, std::uint32_t>>{{"(None)", 0},
                                                                       {"<Accept>", 1},
                                                                       {"<Reject>", 2},
                                                                       {"<Select>", 3},
                                                                       {"<Game>", 4},
                                                                       {"<Front End>", 5},
                                                                       {"<Close Form>", 6}}));
}

// MA 0x00069440 EnumDispatchClasses: the classes that derive from
// GoGuiDispatch (not GoGuiDispatch itself) with their descriptions, newest
// registered first (the slot order of the static-initialiser table). Here
// the test screens stand in for the game's.
TEST(GoGuiDispatch, EnumDispatchClasses) {
    registerTestScreens();
    std::vector<std::pair<std::string, std::uint32_t>> got;
    GoGuiDispatch::enumDispatchClasses(
        [&](std::string_view n, std::uint32_t id) { got.emplace_back(n, id); });
    std::vector<std::pair<std::string, std::uint32_t>> want;
    for (const RegisteredClass& cls : registry().newestFirst(moe::ClassFamily::Runtime)) {
        for (const char* name : kTestScreens)
            if (cls.info->name == name)
                want.emplace_back(name, cls.info->id);
    }
    ASSERT_EQ(want.size(), 3u);
    EXPECT_EQ(got, want);
    // Registered last of the three (slot order), MAMenuOptions comes first.
    EXPECT_EQ(want[0].first, "MAMenuOptions");
    events().clear();
}
