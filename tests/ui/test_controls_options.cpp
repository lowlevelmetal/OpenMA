// The [Controls] keyboard and mouse settings as option rows (ui/ControlsOptions.h), as an options menu
// lists them: bound to input::ControlSettings, each change reported, the rows of the other mouse mode
// switched off, a reset to the defaults.
#include "input/Bindings.h"
#include "ui/ControlsOptions.h"

#include <gtest/gtest.h>

using namespace ma;
using namespace ma::ui;

TEST(ControlsOptions, RowsChangeTheControlSettings) {
    input::ControlSettings s;
    int changes = 0;
    OptionList list;
    addControlsOptions(list, s, [&changes] { ++changes; });
    for (const char* id : {"mouseaim", "mousesensitivity", "mousescalex", "mousescaley", "mousey",
                           "mouseslowdown", "mousesmoothing", "mouseinverty", "mouseraw", "padvibration"})
        EXPECT_NE(list.find(id), nullptr) << id;
    EXPECT_TRUE(list.allDefault());

    EXPECT_TRUE(list.find("mousesensitivity")->assign(2.5f));
    EXPECT_FLOAT_EQ(s.mouse.sensitivity, 2.5f);
    EXPECT_TRUE(list.find("mousescaley")->assign(0.5f));
    EXPECT_FLOAT_EQ(s.mouse.scaleY, 0.5f);
    EXPECT_TRUE(list.find("mousey")->assign(2.0f));
    EXPECT_EQ(s.mouse.lookY, input::MouseLookY::Game);
    EXPECT_TRUE(list.find("mouseraw")->assign(0.0f));
    EXPECT_FALSE(s.mouse.rawInput);
    EXPECT_EQ(changes, 4);

    // Direct aim (the default): the stick mode's rows are off.
    EXPECT_FALSE(list.find("mousesmoothing")->isEnabled());
    EXPECT_FALSE(list.find("mouseinverty")->assign(1.0f));
    EXPECT_TRUE(list.find("mouseslowdown")->isEnabled());
    EXPECT_TRUE(list.find("mouseaim")->assign(1.0f));
    EXPECT_EQ(s.mouse.aim, input::MouseAimMode::Stick);
    EXPECT_TRUE(list.find("mousesmoothing")->isEnabled());
    EXPECT_FALSE(list.find("mousey")->isEnabled());

    EXPECT_TRUE(list.find("mouseaim")->assign(0.0f));
    EXPECT_TRUE(list.resetAll());
    EXPECT_TRUE(list.allDefault());
    EXPECT_FLOAT_EQ(s.mouse.sensitivity, 1.0f);
    EXPECT_EQ(s.mouse.lookY, input::MouseLookY::Normal);
    EXPECT_TRUE(s.mouse.rawInput);
}
