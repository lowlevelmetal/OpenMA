// GoGuiComponent and GoGuiRootComponent (engine/gogui): the classes, the
// constructors' defaults, the properties they load and save, the shared
// centre, the hit test and resize handles, the states and the listeners.
#include "GoGuiTestSupport.h"
#include "core/Crc32.h"
#include "core/X87.h"
#include "engine/gogui/GoGuiComponent.h"
#include "engine/gogui/GoGuiRootComponent.h"
#include "moe/PropertyBag.h"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::engine;
using namespace ma::engine::test;

namespace {

struct Named : RecordingComponent {
    explicit Named(const char* name) { setDescription(name); }
};

} // namespace

// MA 0x000693a0, MA 0x00069bb0 GoGuiComponent::ctor, MA 0x00069c40, MA 0x00069c50
TEST(GoGuiComponent, ClassAndDefaults) {
    GoGuiComponent c;
    EXPECT_EQ(c.className(), "GoGuiComponent");
    EXPECT_EQ(c.classId(), crc32::hashString("GoGuiComponent"));
    EXPECT_EQ(c.classId(), GoGuiComponent::staticClassId());
    EXPECT_EQ(c.runtimeClass().parentName, "DBNode");
    EXPECT_TRUE(c.isKindOf(DBNode::staticClassId()));
    EXPECT_STREQ(c.typeDescription(), "Generic Component");
    EXPECT_STREQ(c.helpText(), "No description is available");
    EXPECT_EQ(c.state(), GoGuiComponent::kStateNormal);
    EXPECT_EQ(c.position(), Vec3(0, 0, 0));
    const GoGuiRect v = c.viewport();
    EXPECT_EQ(v.x, 0);
    EXPECT_EQ(v.y, 0);
    EXPECT_EQ(v.width, 128);
    EXPECT_EQ(v.height, 128);
    EXPECT_EQ(c.tabId(), 0u);
    EXPECT_EQ(c.refId(), 0u);
    EXPECT_EQ(c.componentFlags(), 0x1eu);
    EXPECT_TRUE(c.isVisible());
    EXPECT_TRUE(c.isEnabled());
    EXPECT_FALSE(c.isButton());
    EXPECT_EQ(c.handleSize(), 4u);
    EXPECT_FALSE(c.isFrozen());
    EXPECT_EQ(c.activateCommand(), 0u);
    EXPECT_EQ(c.form(), nullptr);
    EXPECT_TRUE(c.listeners().empty());
    EXPECT_EQ(c.flags(), GoGuiComponent::kNodeFlag10);
    EXPECT_TRUE(c.hasComponentLinks());
    EXPECT_EQ(GoGuiComponent::fromNode(&c), &c);
    DBNode plain;
    EXPECT_EQ(GoGuiComponent::fromNode(&plain), nullptr);
    EXPECT_EQ(GoGuiComponent::fromNode(nullptr), nullptr);
}

// MA 0x0006af10, MA 0x0006b070 GoGuiRootComponent::ctor, MA 0x0006af40
TEST(GoGuiRootComponent, ClassAndDefaults) {
    GoGuiRootComponent r;
    EXPECT_EQ(r.className(), "GoGuiRootComponent");
    EXPECT_EQ(r.classId(), GoGuiRootComponent::staticClassId());
    EXPECT_TRUE(r.isKindOf(GoGuiComponent::staticClassId()));
    EXPECT_STREQ(r.typeDescription(), "Form");
    EXPECT_STREQ(r.helpText(), "No description is available");
    const GoGuiRect v = r.viewport();
    EXPECT_EQ(v.x, 0);
    EXPECT_EQ(v.y, 0);
    EXPECT_EQ(v.width, 0);
    EXPECT_EQ(v.height, 0);
    EXPECT_EQ(r.componentFlags(), 0x16u); // flag 8 cleared
    EXPECT_EQ(r.flags(), 0u);             // DBNode flag 0x10 cleared
    EXPECT_FALSE(r.demoInterrupt());
    const GoGuiRect f = r.formRect();
    EXPECT_EQ(f.x, 0);
    EXPECT_EQ(f.y, 0);
    EXPECT_EQ(f.width, 640);
    EXPECT_EQ(f.height, 480);
}

// MA 0x0006aa10 GoGuiComponent::LoadProperties: the defaults are the current
// values; "position" is not kept but centres the viewport, with the width
// the component has before "ViewportWidth" is read.
TEST(GoGuiComponent, LoadProperties) {
    {
        GoGuiComponent c;
        moe::DBPropertyBag bag;
        EXPECT_TRUE(c.loadProperties(bag));
        // A missing "position" is (0, 0, 0): the viewport is centred on the
        // origin (128 x 128 at -64, -64).
        EXPECT_EQ(c.viewport().x, -64);
        EXPECT_EQ(c.viewport().y, -64);
        EXPECT_EQ(c.viewport().width, 128);
        EXPECT_FALSE(c.isButton());
        EXPECT_EQ(c.description(), "");
    }
    {
        GoGuiComponent c;
        moe::DBPropertyBag bag;
        bag.set("Description", moe::Variant::makeString("OK"));
        bag.set("activatecommand", moe::Variant::makeUInt32(0xe85c0470u));
        bag.set("position", moe::Variant::makeVec3(Vec3(100.0f, 50.0f, 7.0f)));
        bag.set("tab_id", moe::Variant::makeUInt32(3));
        bag.set("ref_id", moe::Variant::makeUInt32(42));
        bag.set("IsButton", moe::Variant::makeInt32(5));
        bag.set("ViewportWidth", moe::Variant::makeInt32(20));
        bag.set("ViewportHeight", moe::Variant::makeInt32(30));
        bag.set("IsFrozen", moe::Variant::makeInt32(1));
        EXPECT_TRUE(c.loadProperties(bag));
        EXPECT_EQ(c.description(), "OK");
        EXPECT_EQ(c.activateCommand(), 0xe85c0470u);
        EXPECT_EQ(c.tabId(), 3u);
        EXPECT_EQ(c.refId(), 42u);
        EXPECT_TRUE(c.isButton());
        EXPECT_EQ(c.componentFlags(), 0x3eu);
        EXPECT_TRUE(c.isFrozen());
        // Centred with the default 128 x 128: 100 - 64, 50 - 64.
        EXPECT_EQ(c.viewport().x, 36);
        EXPECT_EQ(c.viewport().y, -14);
        EXPECT_EQ(c.viewport().width, 20);
        EXPECT_EQ(c.viewport().height, 30);
        EXPECT_EQ(c.position(), Vec3(0, 0, 0));

        moe::DBPropertyBag off;
        off.set("IsButton", moe::Variant::makeInt32(0));
        off.set("ViewportX", moe::Variant::makeInt32(7));
        off.set("position", moe::Variant::makeVec3(Vec3(0, 0, 0)));
        EXPECT_TRUE(c.loadProperties(off));
        EXPECT_FALSE(c.isButton());
        EXPECT_EQ(c.viewport().x, 7);   // the key overrides the centring
        EXPECT_EQ(c.viewport().y, -15); // 0 - 30 * 0.5
        EXPECT_TRUE(c.isFrozen());      // kept
        EXPECT_EQ(c.activateCommand(), 0xe85c0470u);
    }
}

// MA 0x0006b5b0 GoGuiRootComponent::LoadProperties, then GoGuiComponent's.
TEST(GoGuiRootComponent, LoadProperties) {
    GoGuiRootComponent r;
    moe::DBPropertyBag bag;
    bag.set("FormX", moe::Variant::makeInt32(10));
    bag.set("FormHeight", moe::Variant::makeInt32(200));
    bag.set("Demo Interrupt", moe::Variant::makeInt32(1));
    bag.set("ViewportX", moe::Variant::makeInt32(3));
    EXPECT_TRUE(r.loadProperties(bag));
    EXPECT_TRUE(r.demoInterrupt());
    const GoGuiRect f = r.formRect();
    EXPECT_EQ(f.x, 10);
    EXPECT_EQ(f.y, 0);
    EXPECT_EQ(f.width, 640);
    EXPECT_EQ(f.height, 200);
    EXPECT_EQ(r.viewport().x, 3);
    EXPECT_EQ(r.viewport().y, 0); // centred on 0 with height 0
}

// MA 0x00069dd0 and MA 0x0006b260 (SaveProperties): every key with its
// Variant type, then DBNode's.
TEST(GoGuiComponent, SaveProperties) {
    GoGuiRootComponent r;
    r.setDescription("root");
    r.setTabId(9);
    r.setRefId(11);
    r.setButton(true);
    r.setActivateCommand(4);
    r.setViewport({1, 2, 3, 4});
    moe::DBPropertyBag bag;
    EXPECT_TRUE(r.saveProperties(bag));
    const moe::Variant none;
    const auto type = [&](std::string_view key) { return bag.get(key, none).type(); };
    EXPECT_EQ(type("FormX"), moe::VariantType::Int32);
    EXPECT_EQ(type("Demo Interrupt"), moe::VariantType::Int32);
    EXPECT_EQ(type("activatecommand"), moe::VariantType::UInt32);
    EXPECT_EQ(type("position"), moe::VariantType::Vec3);
    EXPECT_EQ(type("tab_id"), moe::VariantType::UInt32);
    EXPECT_EQ(type("ref_id"), moe::VariantType::UInt32);
    EXPECT_EQ(type("ViewportX"), moe::VariantType::Int32);
    EXPECT_EQ(type("IsButton"), moe::VariantType::Int32);
    EXPECT_EQ(type("IsFrozen"), moe::VariantType::Int32);
    EXPECT_EQ(type("Description"), moe::VariantType::String);
    EXPECT_EQ(bag.get("FormWidth", none).asInt32(), 640);
    EXPECT_EQ(bag.get("ViewportHeight", none).asInt32(), 4);
    EXPECT_EQ(bag.get("IsButton", none).asInt32(), 1);
    EXPECT_EQ(bag.get("tab_id", none).asUInt32(), 9u);
    EXPECT_EQ(bag.get("activatecommand", none).asUInt32(), 4u);

    GoGuiRootComponent copy;
    EXPECT_TRUE(copy.loadProperties(bag));
    EXPECT_EQ(copy.description(), "root");
    EXPECT_EQ(copy.viewport().x, 1);
    EXPECT_EQ(copy.viewport().height, 4);
    EXPECT_TRUE(copy.isButton());
    EXPECT_EQ(copy.refId(), 11u);
}

// MA 0x000699f0 GetCenter: x + width * 0.5 rounded to float once, z 0, in
// one vector every component shares.
TEST(GoGuiComponent, CenterIsShared) {
    GoGuiComponent a, b;
    a.setViewport({10, 20, 5, 7});
    b.setViewport({-3, 0, 1, 2});
    const Vec3& ca = a.center();
    EXPECT_EQ(ca, Vec3(12.5f, 23.5f, 0.0f));
    const Vec3& cb = b.center();
    EXPECT_EQ(&ca, &cb);
    EXPECT_EQ(ca, Vec3(-2.5f, 1.0f, 0.0f)); // a's reference now holds b's centre
    // Large values round once: 2^25 + 1 is not a float.
    GoGuiComponent big;
    big.setViewport({(1 << 25) + 1, 0, 2, 0});
    EXPECT_EQ(big.center().x, static_cast<float>(static_cast<double>((1 << 25) + 2)));
}

// MA 0x000694c0 SetCenter: ftol truncates toward zero; only x and y move.
TEST(GoGuiComponent, SetCenter) {
    GoGuiComponent c;
    c.setViewport({0, 0, 3, 5});
    c.setCenter(Vec3(10.7f, -0.5f, 99.0f));
    EXPECT_EQ(c.viewport().x, 9);  // 10.7 - 1.5 = 9.2
    EXPECT_EQ(c.viewport().y, -3); // -0.5 - 2.5 = -3
    EXPECT_EQ(c.viewport().width, 3);
    EXPECT_EQ(c.position(), Vec3(0, 0, 0));
    c.setCenter(Vec3(-1.25f, 0.4f, 0));
    EXPECT_EQ(c.viewport().x, -2); // -2.75
    EXPECT_EQ(c.viewport().y, -2); // -2.1
    c.setCenter(Vec3(std::numeric_limits<float>::quiet_NaN(), 3e9f, 0));
    EXPECT_EQ(c.viewport().x, 0);                 // the indefinite integer's low dword
    EXPECT_EQ(c.viewport().y, ftol32(3e9 - 2.5)); // the low dword of 2999999997
}

// MA 0x00069530 and MA 0x000696b0: the resize handles' points and squares.
TEST(GoGuiComponent, Handles) {
    GoGuiComponent c;
    c.setViewport({10, 20, 7, 5});
    const auto at = [&](int h) {
        const Vec2 p = c.handlePoint(h);
        return std::make_pair(p.x, p.y);
    };
    using P = std::pair<float, float>;
    EXPECT_EQ(at(2), P(10, 20));
    EXPECT_EQ(at(3), P(13, 20)); // 7 / 2 = 3
    EXPECT_EQ(at(4), P(16, 20));
    EXPECT_EQ(at(5), P(16, 22));
    EXPECT_EQ(at(6), P(16, 24));
    EXPECT_EQ(at(7), P(13, 24));
    EXPECT_EQ(at(8), P(10, 24));
    EXPECT_EQ(at(9), P(10, 22));
    EXPECT_EQ(at(1), P(0, 0));
    EXPECT_EQ(at(10), P(0, 0));
    // Negative halves truncate toward zero.
    c.setViewport({0, 0, -7, -5});
    EXPECT_EQ(at(3), P(-3, 0));
    EXPECT_EQ(at(9), P(0, -2));

    c.setViewport({10, 20, 7, 5});
    const GoGuiRect r = c.handleRect(4);
    EXPECT_EQ(r.x, 12);
    EXPECT_EQ(r.y, 16);
    EXPECT_EQ(r.width, 8);
    EXPECT_EQ(r.height, 8);
    const GoGuiRect none = c.handleRect(0);
    EXPECT_EQ(none.x, -4);
    EXPECT_EQ(none.y, -4);
}

namespace {

// A form showing the edit handles, to hit-test the handles.
struct EditForm : GoGuiForm {
    EditForm() { setFormFlags(formFlags() | GoGuiForm::kEditHandles); }
};

} // namespace

// MA 0x00069720 HitTest: left/top inclusive, right/bottom exclusive, float
// comparisons; the handles only in edit mode on an editing form with a
// component showing them.
TEST(GoGuiComponent, HitTest) {
    GoGuiComponent c;
    c.setViewport({10, 20, 30, 40});
    EXPECT_EQ(c.hitTest(Vec2(10.0f, 20.0f), false), GoGuiComponent::kHitInside);
    EXPECT_EQ(c.hitTest(Vec2(39.99f, 59.99f), false), GoGuiComponent::kHitInside);
    EXPECT_EQ(c.hitTest(Vec2(40.0f, 30.0f), false), GoGuiComponent::kHitNone);
    EXPECT_EQ(c.hitTest(Vec2(20.0f, 60.0f), false), GoGuiComponent::kHitNone);
    EXPECT_EQ(c.hitTest(Vec2(9.99f, 30.0f), false), GoGuiComponent::kHitNone);
    const float nan = std::numeric_limits<float>::quiet_NaN();
    EXPECT_EQ(c.hitTest(Vec2(nan, 30.0f), false), GoGuiComponent::kHitNone);
    c.setComponentFlags(c.componentFlags() & ~GoGuiComponent::kVisible);
    EXPECT_EQ(c.hitTest(Vec2(15.0f, 30.0f), false), GoGuiComponent::kHitNone);
    c.setComponentFlags(GoGuiComponent::kInitialFlags);
    // OpenMA: without a form there are no handles.
    EXPECT_EQ(c.hitTest(Vec2(12.0f, 22.0f), true), GoGuiComponent::kHitInside);

    EditForm form;
    c.setOwner(&form);
    EXPECT_EQ(c.form(), &form);
    EXPECT_EQ(c.owner(), &form);
    // The top-left handle's square is (6, 16) 8 x 8; the point (7, 17) is
    // outside the viewport.
    EXPECT_EQ(c.hitTest(Vec2(7.0f, 17.0f), true), 2);
    EXPECT_EQ(c.hitTest(Vec2(7.0f, 17.0f), false), GoGuiComponent::kHitNone);
    // Inside the viewport and the top-left square: the handle wins.
    EXPECT_EQ(c.hitTest(Vec2(12.0f, 22.0f), true), 2);
    // The bottom-right corner (39, 59): handle 6.
    EXPECT_EQ(c.hitTest(Vec2(42.0f, 62.0f), true), 6);
    c.setComponentFlags(c.componentFlags() & ~GoGuiComponent::kShowHandles);
    EXPECT_EQ(c.hitTest(Vec2(12.0f, 22.0f), true), GoGuiComponent::kHitInside);
    c.setComponentFlags(GoGuiComponent::kInitialFlags);
    form.setFormFlags(GoGuiForm::kInitialFlags);
    EXPECT_EQ(c.hitTest(Vec2(12.0f, 22.0f), true), GoGuiComponent::kHitInside);
}

// MA 0x00069510 SetState, MA 0x00069ac0 (listeners), MA 0x000693b0
// Initialize, MA 0x00069500, MA 0x00069b70 Release, MA 0x00069d70, MA 0x00069b10.
TEST(GoGuiComponent, StatesAndListeners) {
    events().clear();
    Named a("A"), b("B"), c("C");
    a.addListener(&b);
    a.addListener(&b); // once only
    a.addListener(&c);
    b.addListener(&c);
    EXPECT_EQ(a.listeners().size(), 2u);
    a.setState(GoGuiComponent::kStateFocused);
    EXPECT_EQ(a.state(), GoGuiComponent::kStateFocused);
    EXPECT_EQ(b.state(), GoGuiComponent::kStateNormal); // listeners hear, their state stays
    EXPECT_EQ(events(),
              (std::vector<std::string>{"state A 1->3", "state B 1->3", "state C 1->3", "state C 1->3"}));
    events().clear();
    a.onFocus(7);
    a.onUnfocus(8);
    EXPECT_EQ(events(),
              (std::vector<std::string>{"focus A 7", "focus B 7", "focus C 7", "focus C 7", "unfocus A 8",
                                        "unfocus B 8", "unfocus C 8", "unfocus C 8"}));
    events().clear();
    a.clearFocused();
    EXPECT_EQ(a.state(), GoGuiComponent::kStateNormal);
    a.setState(GoGuiComponent::kStatePressed);
    events().clear();
    a.clearFocused();
    EXPECT_EQ(a.state(), GoGuiComponent::kStatePressed); // only focused becomes normal
    EXPECT_TRUE(a.initialize());
    EXPECT_EQ(a.state(), GoGuiComponent::kStateNormal);
    EXPECT_TRUE(events().empty()); // neither notifies
    a.removeListener(&b);
    ASSERT_EQ(a.listeners().size(), 1u);
    EXPECT_EQ(a.listeners()[0], &c);
    a.removeListener(&b); // not listed: nothing
    a.release();
    EXPECT_TRUE(a.listeners().empty());

    GoGuiRootComponent root;
    root.addListener(&b);
    root.setState(5);
    EXPECT_TRUE(root.initialize());
    EXPECT_EQ(root.state(), GoGuiComponent::kStateNormal);
    root.release();
    EXPECT_TRUE(root.listeners().empty());
}

// MA 0x00069380: the button flag.
TEST(GoGuiComponent, SetButton) {
    GoGuiComponent c;
    c.setButton(true);
    EXPECT_EQ(c.componentFlags(), 0x3eu);
    c.setButton(false);
    EXPECT_EQ(c.componentFlags(), 0x1eu);
}

// MA 0x00069cf0 and MA 0x0006b110: the factories E14 registers
// (MA 0x002345c0, MA 0x002345e0, MA 0x00234600).
TEST(GoGuiComponent, Factories) {
    Registry r;
    registerE14(r);
    EXPECT_EQ(r.runtimeFactory(GoGuiComponent::staticClassId()), &GoGuiComponent::create);
    EXPECT_EQ(r.runtimeFactory(GoGuiRootComponent::staticClassId()), &GoGuiRootComponent::create);
    const auto made = GoGuiRootComponent::create();
    EXPECT_EQ(made->className(), "GoGuiRootComponent");
    EXPECT_EQ(GoGuiComponent::create()->className(), "GoGuiComponent");
}
