// OpenMA's settings live in the game's own Options and pause menus (game/frontend/OpenMAMenus.h): there is no
// settings overlay any more, no key or gamepad button opens one, and F2 is an ordinary key a binding can
// take.
#include "app/Context.h"
#include "input/Bindings.h"
#include "platform/Input.h"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

using namespace ma;

namespace {

std::string readSource(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

} // namespace

TEST(SettingsAccess, F2IsAnOrdinaryKey) {
    EXPECT_FALSE(input::reservedKey(platform::Key::F2));
    input::ControlSettings settings;
    input::Rebinder rebinder(settings);
    EXPECT_EQ(rebinder.capture({input::Control::Back, 1}, input::Source::key(platform::Key::F2)),
              input::CaptureResult::Assigned);
    // F10-F12 stay OpenMA's (frame counter, full screen, screenshot).
    EXPECT_TRUE(input::reservedKey(platform::Key::F10));
    EXPECT_TRUE(input::reservedKey(platform::Key::F11));
    EXPECT_TRUE(input::reservedKey(platform::Key::F12));
}

// The app's frame opens no overlay of settings: it reads neither F2 nor a gamepad's Guide button, and the
// ImGui settings page is gone from the ui module (its model stays, shown by the game's menus).
TEST(SettingsAccess, NoSettingsOverlay) {
#ifndef OPENMA_SOURCE_DIR
    GTEST_SKIP() << "built without OPENMA_SOURCE_DIR";
#else
    const std::filesystem::path root = OPENMA_SOURCE_DIR;
    const std::string app = readSource(root / "src" / "app" / "App.cpp");
    ASSERT_FALSE(app.empty());
    EXPECT_EQ(app.find("Key::F2"), std::string::npos);
    EXPECT_EQ(app.find("GamepadButton::Guide"), std::string::npos);
    EXPECT_EQ(app.find("SettingsPage"), std::string::npos);
    EXPECT_FALSE(std::filesystem::exists(root / "src" / "ui" / "SettingsPage.h"));
    EXPECT_TRUE(std::filesystem::exists(root / "src" / "ui" / "SettingsModel.h"));
    EXPECT_NE(app.find("openma_menus::setSettings"), std::string::npos);
#endif
}
