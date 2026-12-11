// OpenMA's settings model (ui/SettingsModel.h) with no window, no renderer and no device: the pages' rows,
// rows that edit the app's settings, display changes deferred to after the frame, a cancelled screen's
// settings put back, the pages' resets, and the capture of a new key binding from the devices.
#include "core/GameSettings.h"
#include "input/Pads.h"
#include "platform/Input.h"
#include "render/DisplaySettings.h"
#include "render/Renderer.h"
#include "ui/BindingCapture.h"
#include "ui/SettingsModel.h"
#include "ui/SettingsPages.h"

#include <SDL3/SDL_events.h>
#include <gtest/gtest.h>

#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>

using namespace ma;
using namespace ma::ui;

namespace {

struct App {
    render::Renderer renderer; // no window, no device
    render::DisplaySettings display;
    settings::Audio audio;
    settings::Game game;
    settings::Advanced advanced;
    bool showFps = false;
    std::vector<std::function<void()>> afterFrame;
    platform::Input input;
    input::Pads pads;
    int saves = 0;
    int setups = 0;

    SettingsContext context() {
        SettingsContext s{.renderer = renderer,
                          .display = display,
                          .audio = audio,
                          .game = game,
                          .advanced = advanced,
                          .showFps = showFps,
                          .afterFrame = afterFrame};
        s.input = &input;
        s.pads = &pads;
        s.save = [this] { ++saves; };
        s.gameData.current = [] { return std::string("MechAssault (folder)"); };
        s.gameData.configured = [] { return std::string("/games/ma"); };
        s.gameData.runSetup = [this] { ++setups; };
        s.audioDevices = [] { return std::vector<std::string>{"Speakers", "Headset"}; };
        return s;
    }
    void runAfterFrame() {
        for (auto& fn : std::exchange(afterFrame, {}))
            fn();
    }
};

const Option& row(const OptionList& list, std::string_view id) {
    const Option* o = list.find(id);
    EXPECT_NE(o, nullptr) << id;
    static const Option none;
    return o != nullptr ? *o : none;
}

void key(platform::Input& in, SDL_Scancode code, bool down) {
    SDL_Event e{};
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.scancode = code;
    e.key.down = down;
    in.handleEvent(e);
}

void mouseButton(platform::Input& in, std::uint8_t button, bool down) {
    SDL_Event e{};
    e.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.button = button;
    e.button.down = down;
    in.handleEvent(e);
}

} // namespace

TEST(SettingsModel, PagesHaveTheirRows) {
    App app;
    SettingsModel model(app.context());
    const OptionList video = model.page(SettingsPage::Video, false);
    for (const char* id :
         {"graphics", "renderer", "windowmode", "monitor", "windowsize", "fullscreenmode", "vsync",
          "framecap", "showfps", "aspect", "renderscale", "msaa", "anisotropy", "gamma", "uiscale", kResetId})
        EXPECT_NE(video.find(id), nullptr) << id;
    const OptionList controls = model.page(SettingsPage::Controls, false);
    // The mouse's and the vibration's rows are ui::addControlsOptions'.
    for (const char* id : {"keyboardport", "mouseaim", "mousesensitivity", "mousescalex", "mousescaley",
                           "mousey", "mouseslowdown", "mousesmoothing", "mouseinverty", "mouseraw",
                           "padvibration", "nogamepad", kKeyBindingsId, kResetId})
        EXPECT_NE(controls.find(id), nullptr) << id;
    const OptionList bindings = model.page(SettingsPage::KeyBindings, false);
    std::size_t bindingRows = 0;
    for (const Option& o : bindings.rows())
        bindingRows += o.kind == Option::Kind::Binding;
    EXPECT_EQ(bindingRows, input::kControlCount);
    EXPECT_NE(bindings.find(kResetId), nullptr);
    // The game data can be changed from the front end only (it ends a game in progress).
    EXPECT_NE(model.page(SettingsPage::Advanced, false).find("changegamedata"), nullptr);
    EXPECT_EQ(model.page(SettingsPage::Advanced, true).find("changegamedata"), nullptr);
    EXPECT_STREQ(settingsPageName(SettingsPage::Controls), "Keyboard & mouse");
}

// Every row's ids are unique in its page, and its help (with its note) fits two lines of the menus' help
// (about 140 characters of their font in 512 pixels).
TEST(SettingsModel, RowsHaveUniqueIdsAndShortHelp) {
    App app;
    SettingsModel model(app.context());
    for (int p = 0; p < kSettingsPageCount; ++p) {
        const OptionList list = model.page(static_cast<SettingsPage>(p), false);
        std::set<std::string> ids;
        for (const Option& o : list.rows()) {
            if (o.kind == Option::Kind::Section)
                continue;
            EXPECT_TRUE(ids.insert(o.id).second) << o.id;
            EXPECT_LE(o.help.size(), 140u) << o.id;
            EXPECT_FALSE(o.label.empty()) << o.id;
        }
    }
}

TEST(SettingsModel, RowsEditTheSettings) {
    App app;
    SettingsModel model(app.context());
    OptionList video = model.page(SettingsPage::Video, false);
    EXPECT_TRUE(row(video, "windowmode").assign(1.0f));
    EXPECT_EQ(app.display.windowMode, platform::WindowMode::Borderless);
    EXPECT_TRUE(row(video, "vsync").assign(0.0f));
    EXPECT_EQ(app.display.vsync, render::VsyncMode::Off);
    EXPECT_EQ(app.afterFrame.size(), 1u); // one application for the frame's display changes
    app.runAfterFrame();                  // no device: nothing to apply to
    EXPECT_TRUE(row(video, "gamma").assign(1.5f));
    EXPECT_NEAR(app.display.gamma, 1.5f, 1e-5f);
    // The window size is offered only in a window.
    EXPECT_FALSE(row(video, "windowsize").isEnabled());
    EXPECT_TRUE(model.dirty());

    OptionList controls = model.page(SettingsPage::Controls, false);
    EXPECT_TRUE(row(controls, "keyboardport").assign(3.0f));
    EXPECT_EQ(app.pads.settings().keyboardPort, 2);
    EXPECT_TRUE(row(controls, "mousesensitivity").assign(2.5f));
    EXPECT_FLOAT_EQ(app.pads.settings().mouse.sensitivity, 2.5f);
    // The mouse as the right stick's invert is dimmed under direct aim (the default).
    EXPECT_FALSE(row(controls, "mouseinverty").assign(1.0f));
    EXPECT_TRUE(row(controls, "mouseaim").assign(1.0f));
    EXPECT_EQ(app.pads.settings().mouse.aim, input::MouseAimMode::Stick);
    EXPECT_TRUE(row(controls, "mouseinverty").assign(1.0f));
    EXPECT_TRUE(app.pads.settings().mouse.invertY);

    OptionList advanced = model.page(SettingsPage::Advanced, false);
    const Option& master = row(advanced, "master");
    EXPECT_EQ(master.positions(), 22); // the original's Volume sliders' positions
    EXPECT_TRUE(master.assign(master.positionValue(17)));
    EXPECT_EQ(app.audio.masterVolume, settings::kDefaultSfxVolume); // position 17: the original's 0xcf3c
    EXPECT_TRUE(row(advanced, "outputdevice").assign(2.0f));
    EXPECT_EQ(app.audio.device, "Headset");
    EXPECT_TRUE(row(advanced, "inverty").assign(0.0f));
    EXPECT_FALSE(app.game.invertY);
    EXPECT_TRUE(row(advanced, "language").assign(1.0f));
    EXPECT_EQ(row(advanced, "language").note(), "The language changes at the next start.");
    row(advanced, "changegamedata").activate();
    EXPECT_EQ(app.setups, 1);

    model.saveIfChanged();
    EXPECT_EQ(app.saves, 1);
    model.saveIfChanged(); // nothing new
    EXPECT_EQ(app.saves, 1);
}

// A screen left with B puts back what it found, as the original's Volume menu puts its volumes back; the
// settings are saved.
TEST(SettingsModel, RestorePutsTheSettingsBack) {
    App app;
    SettingsModel model(app.context());
    const SettingsSnapshot before = model.snapshot();
    OptionList video = model.page(SettingsPage::Video, false);
    OptionList controls = model.page(SettingsPage::Controls, false);
    OptionList advanced = model.page(SettingsPage::Advanced, false);
    row(video, "framecap").assign(4.0f);
    row(controls, "padvibration").assign(0.0f);
    row(advanced, "speakers").assign(2.0f);
    row(advanced, "overlaytimes").assign(1.0f);
    app.runAfterFrame();
    EXPECT_EQ(app.display.frameCap, 0);
    EXPECT_FALSE(app.pads.settings().vibration);

    model.restore(before);
    EXPECT_EQ(app.display.frameCap, 30);
    EXPECT_TRUE(app.pads.settings().vibration);
    EXPECT_EQ(app.audio.speakers, settings::SpeakerSetup::Stereo);
    EXPECT_FALSE(app.advanced.overlayFrameTimes);
    EXPECT_EQ(app.afterFrame.size(), 1u); // the display goes back after the frame
    app.runAfterFrame();
    EXPECT_EQ(app.saves, 1);
    // Nothing changed since: restoring again changes and saves nothing.
    model.restore(before);
    EXPECT_TRUE(app.afterFrame.empty());
    EXPECT_EQ(app.saves, 1);
}

// Each page's last row resets its settings to the defaults (the original's where it had one).
TEST(SettingsModel, ResetRestoresTheDefaults) {
    App app;
    app.display.frameCap = 0;
    app.display.fovMode = render::FovMode::HorPlus;
    app.display.anisotropy = 16;
    app.display.gamma = 1.5f;
    app.audio.masterVolume = 100;
    app.audio.speakers = settings::SpeakerSetup::Headphones;
    app.audio.language = settings::Language::French;
    app.game.invertY = false;
    app.game.buttons = settings::ButtonLayout::Wacky;
    app.game.difficulty = settings::Difficulty::Elite;
    app.game.pauseInBackground = true;
    app.advanced.overlayRenderer = true;
    app.pads.settings().mouse.sensitivity = 4.0f;
    // The right stick mode's rows, dimmed once the reset brings direct aim back, are reset too.
    app.pads.settings().mouse.aim = input::MouseAimMode::Stick;
    app.pads.settings().mouse.smoothing = 0.2f;
    app.pads.settings().mouse.invertY = true;
    app.pads.settings().mouse.lookY = input::MouseLookY::Game;
    app.pads.settings().keyboardPort = -1;
    input::setSlotSource(app.pads.settings(), {input::Control::A, 0}, input::Source::key(platform::Key::P));
    SettingsModel model(app.context());
    for (int p = 0; p < kSettingsPageCount; ++p) {
        const OptionList list = model.page(static_cast<SettingsPage>(p), false);
        ASSERT_NE(list.find(kResetId), nullptr);
        list.find(kResetId)->activate();
    }
    app.runAfterFrame();
    EXPECT_EQ(app.display.frameCap, 30);
    EXPECT_EQ(app.display.fovMode, render::FovMode::Original);
    EXPECT_EQ(app.display.anisotropy, 1u);
    EXPECT_FLOAT_EQ(app.display.gamma, 1.0f);
    EXPECT_EQ(app.audio.masterVolume, settings::kMaxVolume);
    EXPECT_EQ(app.audio.speakers, settings::SpeakerSetup::Stereo);
    EXPECT_EQ(app.audio.language, settings::Language::English);
    EXPECT_EQ(app.game, settings::Game());
    EXPECT_EQ(app.advanced, settings::Advanced());
    EXPECT_FLOAT_EQ(app.pads.settings().mouse.sensitivity, 1.0f);
    EXPECT_EQ(app.pads.settings().mouse, input::MouseSettings{});
    EXPECT_EQ(app.pads.settings().keyboardPort, 0);
    EXPECT_EQ(input::slotSource(app.pads.settings(), {input::Control::A, 0}),
              input::defaultKeyBindings()[input::index(input::Control::A)][0]);
}

TEST(SettingsModel, PausesOnlyInTheBackgroundWhenAsked) {
    App app;
    SettingsModel model(app.context());
    EXPECT_FALSE(model.pausesGame(true));
    EXPECT_FALSE(model.pausesGame(false));
    app.game.pauseInBackground = true;
    EXPECT_TRUE(model.pausesGame(false));
    EXPECT_FALSE(model.pausesGame(true));
}

// --- the capture of a new binding ---------------------------------------------------------------

TEST(BindingCapture, TakesTheNextKeyAfterTheStartingPress) {
    input::ControlSettings settings;
    BindingCapture capture(&settings);
    platform::Input in;
    ASSERT_TRUE(capture.begin({input::Control::Y, 1}));
    EXPECT_TRUE(capture.active());
    EXPECT_TRUE(capture.blocksDevices());
    // The press that started it (Return, A's key) is not taken.
    key(in, SDL_SCANCODE_RETURN, true);
    capture.poll(in, 0.0);
    EXPECT_TRUE(capture.active());
    in.beginFrame();
    key(in, SDL_SCANCODE_RETURN, false);
    key(in, SDL_SCANCODE_U, true);
    capture.poll(in, 0.1);
    EXPECT_FALSE(capture.active());
    EXPECT_EQ(capture.takeOutcome(), BindingCapture::Outcome::Assigned);
    EXPECT_EQ(capture.takeOutcome(), BindingCapture::Outcome::None);
    EXPECT_EQ(input::slotSource(settings, {input::Control::Y, 1}), input::Source::key(platform::Key::U));
    // The devices stay with it until U is let go.
    EXPECT_TRUE(capture.blocksDevices());
    in.beginFrame();
    key(in, SDL_SCANCODE_U, false);
    capture.poll(in, 0.2);
    EXPECT_FALSE(capture.blocksDevices());
}

TEST(BindingCapture, ADuplicateMovesWhenPressedAgain) {
    input::ControlSettings settings;
    BindingCapture capture(&settings);
    platform::Input in;
    capture.begin({input::Control::X, 1});
    capture.poll(in, 0.0);
    key(in, SDL_SCANCODE_W, true); // W walks forward by default
    capture.poll(in, 0.1);
    EXPECT_TRUE(capture.active());
    EXPECT_TRUE(capture.duplicate());
    EXPECT_EQ(capture.duplicateOf().control, input::Control::LeftStickUp);
    EXPECT_NE(capture.message().find("Press it again"), std::string::npos);
    in.beginFrame();
    key(in, SDL_SCANCODE_W, false);
    capture.poll(in, 0.2);
    in.beginFrame();
    key(in, SDL_SCANCODE_W, true);
    capture.poll(in, 0.3);
    EXPECT_EQ(capture.takeOutcome(), BindingCapture::Outcome::Moved);
    EXPECT_EQ(input::slotSource(settings, {input::Control::X, 1}), input::Source::key(platform::Key::W));
    EXPECT_TRUE(input::slotSource(settings, {input::Control::LeftStickUp, 0}).none());
}

TEST(BindingCapture, RefusesOpenMAKeysAndTakesTheMouse) {
    input::ControlSettings settings;
    BindingCapture capture(&settings);
    platform::Input in;
    capture.begin({input::Control::White, 1});
    capture.poll(in, 0.0);
    key(in, SDL_SCANCODE_F12, true);
    capture.poll(in, 0.1);
    EXPECT_TRUE(capture.active()); // F12 is OpenMA's screenshot
    EXPECT_NE(capture.message().find("F10, F11 and F12"), std::string::npos);
    in.beginFrame();
    mouseButton(in, 2, true); // the middle button
    capture.poll(in, 0.2);
    EXPECT_EQ(capture.takeOutcome(), BindingCapture::Outcome::Assigned);
    EXPECT_EQ(input::slotSource(settings, {input::Control::White, 1}),
              input::Source::mouse(platform::MouseButton::Middle));
}

TEST(BindingCapture, DeleteClearsEscapeCancelsAndTimeRunsOut) {
    input::ControlSettings settings;
    BindingCapture capture(&settings);
    platform::Input in;
    capture.begin({input::Control::A, 0});
    capture.poll(in, 0.0);
    key(in, SDL_SCANCODE_DELETE, true);
    capture.poll(in, 0.1);
    EXPECT_EQ(capture.takeOutcome(), BindingCapture::Outcome::Cleared);
    EXPECT_TRUE(input::slotSource(settings, {input::Control::A, 0}).none());
    // A gamepad cell: Escape cancels (it is no gamepad control).
    in.beginFrame();
    key(in, SDL_SCANCODE_DELETE, false);
    capture.begin({input::Control::A, input::kPadColumn});
    capture.poll(in, 1.0);
    key(in, SDL_SCANCODE_ESCAPE, true);
    capture.poll(in, 1.1);
    EXPECT_EQ(capture.takeOutcome(), BindingCapture::Outcome::Cancelled);
    EXPECT_FALSE(input::slotSource(settings, {input::Control::A, input::kPadColumn}).none());
    // Nothing pressed for kTimeoutSeconds.
    in.beginFrame();
    key(in, SDL_SCANCODE_ESCAPE, false);
    capture.begin({input::Control::B, 0});
    capture.poll(in, 2.0);
    EXPECT_NEAR(capture.secondsLeft(5.0), BindingCapture::kTimeoutSeconds - 3.0, 1e-9);
    capture.poll(in, 2.0 + BindingCapture::kTimeoutSeconds + 0.1);
    EXPECT_EQ(capture.takeOutcome(), BindingCapture::Outcome::Cancelled);
    // X on a cell clears it without a capture; a stick direction has no gamepad cell.
    EXPECT_TRUE(capture.clear({input::Control::B, 0}));
    EXPECT_EQ(capture.takeOutcome(), BindingCapture::Outcome::Cleared);
    EXPECT_FALSE(capture.begin({input::Control::LeftStickUp, input::kPadColumn}));
}
