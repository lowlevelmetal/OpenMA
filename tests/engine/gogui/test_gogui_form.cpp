// GoGuiForm (engine/gogui/GoGuiForm.h): the constructor, loading a .ggf
// stream into components, the update and draw walks, hiding, the searches
// by ref id and tab order, and the d-pad's search in a direction.
#include "GoGuiTestSupport.h"
#include "core/Scalar.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiForm.h"
#include "engine/gogui/GoGuiRootComponent.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::test;

namespace {

// Root(1) { A(2) { A1(3) }, B(4) { B1(5) }, C(6) }
std::vector<CompSpec> sampleForm() {
    std::vector<CompSpec> s(6);
    s[0] = {"Root", 1, 0, 2, 0, true};
    s[1] = {"A", 2, 1, 3, 4};
    s[2] = {"A1", 3, 2, 0, 0};
    s[3] = {"B", 4, 1, 5, 6};
    s[4] = {"B1", 5, 4, 0, 0};
    s[5] = {"C", 6, 1, 0, 0};
    return s;
}

} // namespace

// MA 0x000689d0 GoGuiForm::ctor
TEST(GoGuiForm, Defaults) {
    GoGuiForm form;
    EXPECT_EQ(form.formFlags(), GoGuiForm::kVisible | GoGuiForm::kEnabled);
    EXPECT_TRUE(form.isVisible());
    EXPECT_TRUE(form.isEnabled());
    EXPECT_EQ(form.dispatch(), nullptr);
    EXPECT_EQ(form.streamType(), 0u); // the .ggf files' type, not HashName("DB")
    EXPECT_EQ(form.box().center, Vec3(0, 0, 0));
    EXPECT_EQ(form.box().axis[0], Vec3(1, 0, 0));
    EXPECT_EQ(form.box().axis[2], Vec3(0, 0, 1));
    EXPECT_EQ(form.box().extent, Vec3(0.5f, 0.5f, 0.5f));
    EXPECT_EQ(form.root(), nullptr);
    EXPECT_EQ(form.rootComponent(), nullptr);
    EXPECT_EQ(form.findComponentByRefId(0), nullptr);
    EXPECT_EQ(form.findFirstButton(), nullptr);
    EXPECT_EQ(form.update(), 0u);
    form.render();
    form.setVisible(false);
    EXPECT_FALSE(form.isVisible());
    form.setVisible(true);
    EXPECT_TRUE(form.isVisible());
}

// A .ggf stream loads into components made by class id (the registry's
// factories), owned by the form (MA 0x00069b00 SetOwnerForm).
TEST(GoGuiForm, LoadsComponents) {
    GoGuiForm form;
    ASSERT_TRUE(loadForm(form, sampleForm()));
    GoGuiComponent* root = form.rootComponent();
    ASSERT_TRUE(root);
    EXPECT_EQ(root->className(), "GoGuiRootComponent");
    EXPECT_EQ(root->description(), "Root");
    for (DBNode* n = form.firstNode(); n; n = n->nextNode()) {
        GoGuiComponent* c = GoGuiComponent::fromNode(n);
        ASSERT_TRUE(c);
        EXPECT_EQ(c->form(), &form);
        EXPECT_EQ(c->owner(), &form);
    }
    EXPECT_EQ(named(form, "A")->className(), "GoGuiComponent");
    EXPECT_EQ(named(form, "A")->parent(), root);
    EXPECT_EQ(named(form, "B1")->parent(), named(form, "B"));
    EXPECT_EQ(named(form, "C")->viewport().width, 10);
}

// MA 0x00068b30 Update and MA 0x00068b00 Render: pre-order, a disabled
// (hidden) component skipped with its children; each draw followed by the
// form's slot 11.
TEST(GoGuiForm, UpdateAndRenderWalks) {
    RecordingForm form;
    ASSERT_TRUE(loadForm(form, sampleForm()));
    events().clear();
    EXPECT_EQ(form.update(), 0u);
    EXPECT_EQ(events(),
              (std::vector<std::string>{"update A", "update A1", "update B", "update B1", "update C"}));

    named(form, "A")->setComponentFlags(GoGuiComponent::kInitialFlags & ~GoGuiComponent::kEnabled);
    named(form, "B")->setComponentFlags(GoGuiComponent::kInitialFlags & ~GoGuiComponent::kVisible);
    events().clear();
    form.update();
    EXPECT_EQ(events(), (std::vector<std::string>{"update B", "update B1", "update C"}));
    events().clear();
    form.render();
    EXPECT_EQ(events(), (std::vector<std::string>{"drawn Root", "render A", "drawn A", "render A1",
                                                  "drawn A1", "render C", "drawn C"}));
}

// MA 0x00068c00 SetVisible: hiding makes every focused component normal,
// silently, children's subtrees first and the root last.
TEST(GoGuiForm, HidingClearsFocus) {
    RecordingForm form;
    ASSERT_TRUE(loadForm(form, sampleForm()));
    for (const char* n : {"Root", "A1", "B", "C"})
        named(form, n)->setState(GoGuiComponent::kStateFocused);
    named(form, "A")->setState(GoGuiComponent::kStatePressed);
    events().clear();
    form.setVisible(true);
    EXPECT_EQ(named(form, "A1")->state(), GoGuiComponent::kStateFocused);
    form.setVisible(false);
    EXPECT_FALSE(form.isVisible());
    EXPECT_TRUE(form.isEnabled());
    for (const char* n : {"Root", "A1", "B", "C", "B1"})
        EXPECT_EQ(named(form, n)->state(), GoGuiComponent::kStateNormal) << n;
    EXPECT_EQ(named(form, "A")->state(), GoGuiComponent::kStatePressed);
    EXPECT_TRUE(events().empty());
}

// MA 0x00068c70 FindComponentByRefId (pre-order, the first match) and
// MA 0x000688a0 (the smallest tab id among the buttons, in list order).
TEST(GoGuiForm, Searches) {
    std::vector<CompSpec> s = sampleForm();
    s[1].refId = 7;
    s[4].refId = 7;
    s[5].refId = 9;
    s[3].button = true;
    s[3].tabId = 5;
    s[4].button = true;
    s[4].tabId = 2;
    s[5].button = true;
    s[5].tabId = 2;
    s[2].tabId = 1; // not a button
    GoGuiForm form;
    ASSERT_TRUE(loadForm(form, s));
    EXPECT_EQ(form.findComponentByRefId(7), named(form, "A"));
    EXPECT_EQ(form.findComponentByRefId(9), named(form, "C"));
    EXPECT_EQ(form.findComponentByRefId(0), form.rootComponent());
    EXPECT_EQ(form.findComponentByRefId(1234), nullptr);
    EXPECT_EQ(form.findFirstButton(), named(form, "B1"));
    // Unsigned: a huge tab id is last.
    named(form, "B1")->setTabId(0xffffffffu);
    EXPECT_EQ(form.findFirstButton(), named(form, "C"));
}

namespace {

// A row of buttons for the d-pad: From at x 100, the others placed by
// their viewport, all 10 x 10 (centre = x + 5).
std::vector<CompSpec> navigationForm(const std::vector<std::pair<const char*, int>>& buttons) {
    std::vector<CompSpec> s;
    const auto count = static_cast<std::uint32_t>(buttons.size());
    s.push_back({"Root", 1, 0, 2, 0, true});
    for (std::uint32_t i = 0; i < count; ++i) {
        CompSpec c{buttons[i].first, 2 + i, 1, 0, i + 1 < count ? 3 + i : 0};
        c.x = buttons[i].second;
        c.y = 100;
        c.button = true;
        s.push_back(c);
    }
    return s;
}

} // namespace

// MA 0x00068b60 and MA 0x000688e0: candidates are visible, enabled,
// non-disabled buttons other than `from` whose offset projects on the
// normalized direction at least cos(20 degrees) (in pixels: the offset is not
// normalized). Of those, the nearest by E03's vector length (MA
// 0x00037c20), the first met among equals.
TEST(GoGuiForm, FindComponentInDirection) {
    EXPECT_FLOAT_EQ(kGoGuiNavigationCone, 0.34906584f);
    EXPECT_GT(math::cos(kGoGuiNavigationCone), 0.9396);
    EXPECT_LT(math::cos(kGoGuiNavigationCone), 0.9397);

    GoGuiForm form;
    ASSERT_TRUE(
        loadForm(form, navigationForm({{"From", 100}, {"Right1", 120}, {"Right2", 160}, {"Left", 60}})));
    GoGuiComponent* from = named(form, "From");
    EXPECT_EQ(form.findComponentInDirection(from, Vec3(1, 0, 0)), named(form, "Right1"));
    // The direction is normalized first.
    EXPECT_EQ(form.findComponentInDirection(from, Vec3(5, 0, 0)), named(form, "Right1"));
    EXPECT_EQ(form.findComponentInDirection(from, Vec3(-1, 0, 0)), named(form, "Left"));
    // Nothing below.
    EXPECT_EQ(form.findComponentInDirection(from, Vec3(0, 1, 0)), nullptr);
    // The nearest wins, not the first met in pre-order.
    GoGuiForm reversed;
    ASSERT_TRUE(loadForm(reversed, navigationForm({{"From", 100}, {"Far", 160}, {"Near", 120}})));
    EXPECT_EQ(reversed.findComponentInDirection(named(reversed, "From"), Vec3(1, 0, 0)),
              named(reversed, "Near"));
    // A zero direction normalizes to zero: no projection reaches 0.94.
    EXPECT_EQ(form.findComponentInDirection(from, Vec3(0, 0, 0)), nullptr);

    // Disabled, hidden, inactive or not a button: skipped.
    named(form, "Right1")->setState(GoGuiComponent::kStateDisabled);
    EXPECT_EQ(form.findComponentInDirection(from, Vec3(1, 0, 0)), named(form, "Right2"));
    named(form, "Right1")->setState(GoGuiComponent::kStateNormal);
    for (std::uint32_t off : {GoGuiComponent::kVisible, GoGuiComponent::kEnabled, GoGuiComponent::kButton}) {
        named(form, "Right1")->setComponentFlags(GoGuiComponent::kInitialFlags | GoGuiComponent::kButton);
        named(form, "Right1")->setComponentFlags(named(form, "Right1")->componentFlags() & ~off);
        EXPECT_EQ(form.findComponentInDirection(from, Vec3(1, 0, 0)), named(form, "Right2")) << off;
    }
    named(form, "Right1")->setComponentFlags(GoGuiComponent::kInitialFlags | GoGuiComponent::kButton);

    // The "cone" is a projection of at least cos(20 degrees) pixels: a
    // button far to the side but one pixel ahead counts.
    GoGuiForm side;
    ASSERT_TRUE(loadForm(side, navigationForm({{"From", 100}, {"Ahead", 101}})));
    named(side, "Ahead")->setViewport({101, 400, 10, 10}); // centre (106, 405): 1 px ahead, 300 px down
    EXPECT_EQ(side.findComponentInDirection(named(side, "From"), Vec3(1, 0, 0)), named(side, "Ahead"));
    // Half a pixel ahead (an odd width puts the centre on .5) is not enough.
    named(side, "Ahead")->setViewport({100, 100, 11, 10}); // centre 105.5 against 105
    EXPECT_EQ(side.findComponentInDirection(named(side, "From"), Vec3(1, 0, 0)), nullptr);
    named(side, "Ahead")->setViewport({100, 100, 12, 10}); // centre 106: one pixel
    EXPECT_EQ(side.findComponentInDirection(named(side, "From"), Vec3(1, 0, 0)), named(side, "Ahead"));
    // Backwards, From is Ahead's answer; a lone button is never its own, and
    // nothing comes from nothing.
    EXPECT_EQ(side.findComponentInDirection(named(side, "Ahead"), Vec3(-1, 0, 0)), named(side, "From"));
    GoGuiForm lone;
    ASSERT_TRUE(loadForm(lone, navigationForm({{"Only", 100}})));
    for (const Vec3& dir : {Vec3(1, 0, 0), Vec3(-1, 0, 0), Vec3(0, 1, 0), Vec3(0, -1, 0)})
        EXPECT_EQ(lone.findComponentInDirection(named(lone, "Only"), dir), nullptr);
    EXPECT_EQ(side.findComponentInDirection(nullptr, Vec3(1, 0, 0)), nullptr);
}
