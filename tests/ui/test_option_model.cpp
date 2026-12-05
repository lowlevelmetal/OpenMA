// The settings page's option rows (ui/OptionModel.h): values clamped and snapped as shown, defaults, reset,
// rows that are switched off, rows bound to fields.
#include "ui/OptionModel.h"

#include <gtest/gtest.h>

#include <cmath>
#include <limits>

using namespace ma::ui;

namespace {
enum class Colour { Red, Green, Blue };
}

TEST(OptionModel, ChoiceClampsToItsChoices) {
    int stored = 7;
    OptionList list;
    Option& o = list.choice(
        "colour", "Colour", {"Red", "Green", "Blue"}, [&] { return stored; }, [&](int v) { stored = v; }, 1);
    EXPECT_EQ(o.kind, Option::Kind::Choice);
    EXPECT_EQ(o.index(), 2); // 7 is shown as the last choice
    EXPECT_FALSE(o.isDefault());
    EXPECT_TRUE(o.assign(0.4f)); // rounded to a whole choice
    EXPECT_EQ(stored, 0);
    EXPECT_FALSE(o.assign(-3.0f)); // clamped to 0: no change
    EXPECT_TRUE(o.assign(1.0f));
    EXPECT_TRUE(o.isDefault());
    EXPECT_FALSE(o.assign(std::numeric_limits<float>::quiet_NaN())); // NaN reads as the default, as it is
}

TEST(OptionModel, ChoiceWithoutChoicesNeverSets) {
    int stored = 0;
    bool called = false;
    OptionList list;
    Option& o = list.choice("empty", "Empty", {}, [&] { return stored; }, [&](int) { called = true; }, 0);
    EXPECT_EQ(o.index(), -1);
    EXPECT_FALSE(o.assign(1.0f));
    EXPECT_FALSE(called);
}

TEST(OptionModel, ToggleIsZeroOrOne) {
    bool on = false;
    OptionList list;
    Option& o = list.toggleOf("fps", "Frame rate", on, false, "help", "No", "Yes");
    EXPECT_EQ(o.kind, Option::Kind::Toggle);
    ASSERT_EQ(o.choices.size(), 2u);
    EXPECT_EQ(o.choices[1], "Yes");
    EXPECT_EQ(o.help, "help");
    EXPECT_TRUE(o.assign(5.0f)); // anything but 0 is on
    EXPECT_TRUE(on);
    EXPECT_FLOAT_EQ(o.value(), 1.0f);
    EXPECT_FALSE(o.isDefault());
}

TEST(OptionModel, SliderClampsAndSnapsToItsStep) {
    float v = 0.0f;
    OptionList list;
    Option& o = list.slider(
        "gamma", "Gamma", 0.5f, 2.0f, 0.25f, "%.2f", [&] { return v; }, [&](float x) { v = x; }, 1.0f);
    EXPECT_FLOAT_EQ(o.value(), 0.5f); // 0 shown clamped
    EXPECT_TRUE(o.assign(1.3f));
    EXPECT_FLOAT_EQ(v, 1.25f);
    EXPECT_TRUE(o.assign(9.0f));
    EXPECT_FLOAT_EQ(v, 2.0f);
    EXPECT_FALSE(o.assign(2.1f)); // clamped to the value it has
    EXPECT_FLOAT_EQ(o.clamp(1.1f), 1.0f);
}

TEST(OptionModel, SliderWithoutStepKeepsAnyValue) {
    float v = 50.0f;
    OptionList list;
    Option& o = list.slider(
        "volume", "Volume", 0.0f, 100.0f, 0.0f, "%.0f%%", [&] { return v; }, [&](float x) { v = x; }, 80.95f);
    EXPECT_TRUE(o.assign(80.95f));
    EXPECT_FLOAT_EQ(v, 80.95f);
    EXPECT_TRUE(o.isDefault());
}

TEST(OptionModel, DisabledRowsAreLeftAlone) {
    bool master = false;
    float level = 1.0f;
    OptionList list;
    list.toggleOf("master", "Master", master, false);
    Option& o = list.slider(
        "level", "Level", 0.0f, 2.0f, 0.0f, "%.1f", [&] { return level; }, [&](float x) { level = x; }, 1.0f);
    o.enabled = [&] { return master; };
    EXPECT_FALSE(o.isEnabled());
    EXPECT_FALSE(o.assign(0.5f));
    EXPECT_FLOAT_EQ(level, 1.0f);
    master = true;
    EXPECT_TRUE(o.assign(0.5f));
    EXPECT_FLOAT_EQ(level, 0.5f);
}

TEST(OptionModel, ListFindsResetsAndReportsDefaults) {
    Colour colour = Colour::Blue;
    bool flag = true;
    float scale = 1.5f;
    OptionList list;
    list.section("A section");
    list.choiceOf("colour", "Colour", {"Red", "Green", "Blue"}, colour, Colour::Green);
    list.toggleOf("flag", "Flag", flag, false);
    list.slider(
        "scale", "Scale", 0.5f, 2.0f, 0.0f, "%.2f", [&] { return scale; }, [&](float x) { scale = x; }, 1.0f);
    bool customDrawn = false;
    list.custom([&](Rows&) {
        customDrawn = true;
        return false;
    });

    EXPECT_EQ(list.options().size(), 3u); // sections and custom rows are no options
    ASSERT_NE(list.find("flag"), nullptr);
    EXPECT_EQ(list.find("flag")->label, "Flag");
    EXPECT_EQ(list.find("missing"), nullptr);
    EXPECT_FALSE(list.allDefault());

    EXPECT_TRUE(list.resetAll());
    EXPECT_EQ(colour, Colour::Green);
    EXPECT_FALSE(flag);
    EXPECT_FLOAT_EQ(scale, 1.0f);
    EXPECT_TRUE(list.allDefault());
    EXPECT_FALSE(list.resetAll()); // nothing left to change
    EXPECT_FALSE(customDrawn);     // reset never draws
}

TEST(OptionModel, ReturnedRowsStayValidAsRowsAreAdded) {
    bool a = false;
    OptionList list;
    Option& first = list.toggleOf("a", "A", a, true);
    for (int i = 0; i < 100; ++i)
        list.section("more");
    first.nextStart = true;
    ASSERT_NE(list.find("a"), nullptr);
    EXPECT_TRUE(list.find("a")->nextStart);
}
