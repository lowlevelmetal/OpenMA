// The settings page (ui/SettingsPage.h) drawn into a Dear ImGui context of its own, with no window, no
// renderer and no device: the tabs and their order, opening and closing with the keyboard and a gamepad,
// the pause flag, saving, display changes deferred to after the frame, and every tab's reset.
#include "core/GameSettings.h"
#include "platform/Input.h"
#include "render/DisplaySettings.h"
#include "render/Renderer.h"
#include "ui/SettingsPage.h"
#include "ui/SettingsTabs.h"

#include <SDL3/SDL_events.h>
#include <gtest/gtest.h>
#include <imgui.h>

#include <functional>
#include <string>
#include <vector>

using namespace ma;
using namespace ma::ui;

namespace {

// An ImGui context with a pretend renderer: textures are taken as made, nothing is drawn.
class HeadlessImGui {
public:
    HeadlessImGui() : m_context(ImGui::CreateContext()) {
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.DisplaySize = {1280.0f, 960.0f};
        io.DeltaTime = 1.0f / 60.0f;
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_NavEnableGamepad;
        io.BackendFlags |= ImGuiBackendFlags_HasGamepad | ImGuiBackendFlags_RendererHasTextures;
    }
    ~HeadlessImGui() {
        for (ImTextureData* tex : ImGui::GetPlatformIO().Textures) {
            tex->SetTexID(ImTextureID_Invalid);
            tex->SetStatus(ImTextureStatus_Destroyed);
        }
        ImGui::DestroyContext(m_context);
    }
    HeadlessImGui(const HeadlessImGui&) = delete;
    HeadlessImGui& operator=(const HeadlessImGui&) = delete;

    void frame(const std::function<void()>& body) {
        ImGui::NewFrame();
        body();
        ImGui::Render();
        for (ImTextureData* tex : ImGui::GetPlatformIO().Textures) {
            if (tex->Status == ImTextureStatus_WantCreate) {
                tex->SetTexID(static_cast<ImTextureID>(1));
                tex->SetStatus(ImTextureStatus_OK);
            } else if (tex->Status == ImTextureStatus_WantUpdates) {
                tex->SetStatus(ImTextureStatus_OK);
            } else if (tex->Status == ImTextureStatus_WantDestroy) {
                tex->SetTexID(ImTextureID_Invalid);
                tex->SetStatus(ImTextureStatus_Destroyed);
            }
        }
    }
    // A key goes down for one frame of `body`, then up for the next.
    void tap(ImGuiKey key, const std::function<void()>& body) {
        ImGui::GetIO().AddKeyEvent(key, true);
        frame(body);
        ImGui::GetIO().AddKeyEvent(key, false);
        frame(body);
    }

private:
    ImGuiContext* m_context;
};

// The app's long-lived state as the page sees it (app::Context in the game).
struct App {
    render::Renderer renderer; // no window, no device
    render::DisplaySettings display;
    settings::Audio audio;
    settings::Game game;
    settings::Advanced advanced;
    bool showFps = false;
    std::vector<std::function<void()>> afterFrame;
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
        s.save = [this] { ++saves; };
        s.gameData.current = [] { return std::string("MechAssault (folder)"); };
        s.gameData.currentPath = [] { return std::string("/games/ma"); };
        s.gameData.configured = [] { return std::string("/games/ma"); };
        s.gameData.check = [](const std::string&) { return GameDataHooks::Check{true, "fine"}; };
        s.gameData.runSetup = [this] { ++setups; };
        s.audioDevices = [] { return std::vector<std::string>{"Speakers", "Headset"}; };
        return s;
    }
    void runAfterFrame() {
        for (auto& fn : std::exchange(afterFrame, {}))
            fn();
    }
};

const std::vector<std::string> kStandardTabs{"Video", "Audio", "Controls", "Game", "Game data", "Advanced"};

} // namespace

TEST(SettingsPage, StandardTabsInOrder) {
    App app;
    SettingsPage page(app.context());
    addStandardTabs(page);
    EXPECT_EQ(page.tabNames(), kStandardTabs);
}

TEST(SettingsPage, ModulesAddAndReplaceTabs) {
    HeadlessImGui imgui;
    App app;
    SettingsPage page(app.context());
    addStandardTabs(page);
    // The input module's page takes the placeholder's place.
    int controlsDrawn = 0;
    page.addTab("Controls", kControlsTabOrder, [&](TabContext&) { ++controlsDrawn; });
    // Another module's tab goes between the standard ones by its order.
    page.addTab("Network", kAudioTabOrder + 50, [](TabContext&) {});
    EXPECT_EQ(page.tabNames(), (std::vector<std::string>{"Video", "Audio", "Network", "Controls", "Game",
                                                         "Game data", "Advanced"}));
    page.open("controls");
    imgui.frame([&] { page.draw(); });
    imgui.frame([&] { page.draw(); });
    EXPECT_EQ(page.currentTab(), "Controls");
    EXPECT_GT(controlsDrawn, 0);
    EXPECT_TRUE(page.removeTab("Network"));
    EXPECT_FALSE(page.removeTab("Network"));
    EXPECT_EQ(page.tabNames(), kStandardTabs);
}

TEST(SettingsPage, OpensOnATabByNameOrNumber) {
    HeadlessImGui imgui;
    App app;
    SettingsPage page(app.context());
    addStandardTabs(page);
    EXPECT_FALSE(page.isOpen());
    // ImGui's tab bar shows a tab chosen in one frame from the next.
    const auto twoFrames = [&] {
        imgui.frame([&] { page.draw(); });
        imgui.frame([&] { page.draw(); });
    };
    page.open("AUDIO");
    twoFrames();
    EXPECT_TRUE(page.isOpen());
    EXPECT_EQ(page.currentTab(), "Audio");
    page.open("4");
    twoFrames();
    EXPECT_EQ(page.currentTab(), "Game");
    page.open("no such tab"); // stays where it is
    twoFrames();
    EXPECT_EQ(page.currentTab(), "Game");
    page.toggle();
    EXPECT_FALSE(page.isOpen());
}

TEST(SettingsPage, EveryTabDrawsWithoutADevice) {
    HeadlessImGui imgui;
    App app;
    SettingsPage page(app.context());
    addStandardTabs(page);
    for (const std::string& name : kStandardTabs) {
        page.open(name);
        for (int i = 0; i < 3; ++i)
            imgui.frame([&] { page.draw(); });
        EXPECT_EQ(page.currentTab(), name);
    }
    // The debug overlays draw too.
    app.advanced.overlayFrameTimes = app.advanced.overlayRenderer = app.advanced.overlayInput = true;
    page.close();
    imgui.frame([&] { page.draw(); });
    imgui.frame([&] { page.draw(); });
    EXPECT_FALSE(page.isOpen());
}

TEST(SettingsPage, EscapeAndGamepadBClose) {
    HeadlessImGui imgui;
    App app;
    SettingsPage page(app.context());
    addStandardTabs(page);
    for (ImGuiKey key : {ImGuiKey_Escape, ImGuiKey_GamepadFaceRight}) {
        page.open();
        imgui.frame([&] { page.draw(); });
        imgui.frame([&] { page.draw(); });
        ASSERT_TRUE(page.isOpen());
        imgui.tap(key, [&] { page.draw(); });
        EXPECT_FALSE(page.isOpen()) << ImGui::GetKeyName(key);
    }
}

TEST(SettingsPage, ShouldersAndCtrlPageKeysChangeTabs) {
    HeadlessImGui imgui;
    App app;
    SettingsPage page(app.context());
    addStandardTabs(page);
    page.open("Video");
    imgui.frame([&] { page.draw(); });
    imgui.frame([&] { page.draw(); });
    imgui.tap(ImGuiKey_GamepadR1, [&] { page.draw(); });
    imgui.frame([&] { page.draw(); });
    EXPECT_EQ(page.currentTab(), "Audio");
    imgui.tap(ImGuiKey_GamepadL1, [&] { page.draw(); });
    imgui.frame([&] { page.draw(); });
    EXPECT_EQ(page.currentTab(), "Video");
    imgui.tap(ImGuiKey_GamepadL1, [&] { page.draw(); }); // wraps around
    imgui.frame([&] { page.draw(); });
    EXPECT_EQ(page.currentTab(), "Advanced");
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, true);
    imgui.tap(ImGuiKey_PageDown, [&] { page.draw(); });
    ImGui::GetIO().AddKeyEvent(ImGuiMod_Ctrl, false);
    imgui.frame([&] { page.draw(); });
    EXPECT_EQ(page.currentTab(), "Video");
}

TEST(SettingsPage, KeyboardReachesTheRows) {
    HeadlessImGui imgui;
    App app;
    SettingsPage page(app.context());
    addStandardTabs(page);
    page.open("Game");
    imgui.frame([&] { page.draw(); });
    imgui.frame([&] { page.draw(); });
    for (int i = 0; i < 3; ++i)
        imgui.tap(ImGuiKey_DownArrow, [&] { page.draw(); });
    // The focused row's help shows under the tab.
    EXPECT_FALSE(page.currentHelp().empty());
}

// With the keyboard (or a gamepad's D-pad) a focused slider moves by one shown step, a whole percentage for
// the volumes, without being activated first; the Audio tab lists the volumes as the original's Volume menu
// does (SOUND, MUSIC, SPEECH).
TEST(SettingsPage, ArrowsStepAFocusedVolume) {
    HeadlessImGui imgui;
    App app;
    SettingsPage page(app.context());
    addStandardTabs(page);
    page.open("Audio");
    imgui.frame([&] { page.draw(); });
    imgui.frame([&] { page.draw(); });
    std::vector<std::string> rows;
    for (int i = 0; i < 4; ++i) {
        imgui.tap(ImGuiKey_DownArrow, [&] { page.draw(); });
        rows.push_back(page.currentHelp().substr(0, page.currentHelp().find(' ', 4)));
    }
    EXPECT_EQ(rows, (std::vector<std::string>{"All of", "Weapons,", "The front", "The radio"}));
    ASSERT_EQ(page.currentHelp().rfind("The radio voices", 0), 0u); // Speech holds the focus
    imgui.tap(ImGuiKey_LeftArrow, [&] { page.draw(); });
    EXPECT_EQ(app.audio.channel(settings::VolumeType::Speech), settings::volumeFromPercent(80.0)); // 81% - 1
    imgui.tap(ImGuiKey_GamepadDpadLeft, [&] { page.draw(); });
    EXPECT_EQ(app.audio.channel(settings::VolumeType::Speech), settings::volumeFromPercent(79.0));
    imgui.tap(ImGuiKey_RightArrow, [&] { page.draw(); });
    EXPECT_EQ(app.audio.channel(settings::VolumeType::Speech), settings::volumeFromPercent(80.0));
    EXPECT_EQ(app.audio.channel(settings::VolumeType::Sfx), settings::kDefaultSfxVolume);
    EXPECT_EQ(app.audio.channel(settings::VolumeType::Music), settings::kDefaultMusicVolume);
}

TEST(SettingsPage, F2AndGuideToggleUnlessTheScreenBindsF2) {
    platform::Input input;
    EXPECT_FALSE(SettingsPage::toggleRequested(input, false));
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.scancode = SDL_SCANCODE_F2;
    input.handleEvent(e);
    EXPECT_TRUE(SettingsPage::toggleRequested(input, false));
    EXPECT_FALSE(SettingsPage::toggleRequested(input, true));
    input.beginFrame(); // held, not pressed again
    EXPECT_FALSE(SettingsPage::toggleRequested(input, false));
}

TEST(SettingsPage, PausesTheGameWhileOpen) {
    App app;
    SettingsPage page(app.context());
    EXPECT_FALSE(page.pausesGame(true));
    EXPECT_FALSE(page.pausesGame(false)); // the window lost the focus: only with the OpenMA option
    app.game.pauseInBackground = true;
    EXPECT_TRUE(page.pausesGame(false));
    EXPECT_FALSE(page.pausesGame(true));
    app.game.pauseInBackground = false;
    page.open();
    EXPECT_TRUE(page.pausesGame(true));
    page.close();
    EXPECT_FALSE(page.pausesGame(true));
}

TEST(SettingsPage, DisplayChangesWaitForTheEndOfTheFrame) {
    App app;
    SettingsPage page(app.context());
    page.changeDisplay([](render::DisplaySettings& d) { d.msaa = 4; });
    page.changeDisplay([](render::DisplaySettings& d) { d.frameCap = 60; });
    EXPECT_EQ(app.display.msaa, 4u); // the settings in force change at once
    EXPECT_EQ(app.display.frameCap, 60);
    EXPECT_EQ(app.afterFrame.size(), 1u); // one application for the frame's changes
    app.runAfterFrame();                  // no device: nothing to apply to
    page.changeDisplay([](render::DisplaySettings& d) { d.renderScale = 9.0f; });
    EXPECT_EQ(app.afterFrame.size(), 1u);
    EXPECT_FLOAT_EQ(app.display.renderScale, 2.0f); // sanitised
    app.runAfterFrame();
}

TEST(SettingsPage, SavesOnceAfterAChange) {
    HeadlessImGui imgui;
    App app;
    SettingsPage page(app.context());
    addStandardTabs(page);
    imgui.frame([&] { page.draw(); });
    EXPECT_EQ(app.saves, 0);
    page.markChanged();
    imgui.frame([&] { page.draw(); });
    imgui.frame([&] { page.draw(); });
    EXPECT_EQ(app.saves, 1);
    page.open();
    page.markChanged();
    page.close(); // closing saves what is pending
    EXPECT_EQ(app.saves, 2);
}

// "Reset this tab": every row back to its default, the original's where it had one.
TEST(SettingsPage, ResetRestoresTheDefaults) {
    HeadlessImGui imgui;
    App app;
    SettingsPage page(app.context());
    app.audio.volume = {0, 1, 2};
    app.audio.masterVolume = 100;
    app.audio.speakers = settings::SpeakerSetup::Headphones;
    app.audio.language = settings::Language::French;
    app.audio.device = "Headset"; // a choice of device is no setting a reset drops
    app.game.invertY = false;
    app.game.buttons = settings::ButtonLayout::Wacky;
    app.game.difficulty = settings::Difficulty::Elite;
    app.game.pauseInBackground = true;
    app.advanced.overlayRenderer = true;
    app.display.frameCap = 0;
    app.display.fovMode = render::FovMode::HorPlus;
    app.display.anisotropy = 16;
    app.display.gamma = 1.5f;
    imgui.frame([&] {
        ImGui::Begin("tabs");
        Rows rows;
        rows.beginFrame(1.0f);
        SettingsContext& s = page.context();
        TabContext t{page, s, rows, true, true};
        AudioTabState audio;
        VideoTabState video;
        drawAudioTab(t, audio);
        drawGameTab(t);
        drawAdvancedTab(t);
        drawVideoTab(t, video);
        ImGui::End();
    });
    EXPECT_EQ(app.audio.volume, settings::Audio().volume);
    EXPECT_EQ(app.audio.masterVolume, settings::kMaxVolume);
    EXPECT_EQ(app.audio.speakers, settings::SpeakerSetup::Stereo);
    EXPECT_EQ(app.audio.language, settings::Language::English);
    EXPECT_EQ(app.audio.device, "Headset");
    EXPECT_EQ(app.game, settings::Game());
    EXPECT_EQ(app.advanced, settings::Advanced());
    EXPECT_EQ(app.display.frameCap, 30);
    EXPECT_EQ(app.display.fovMode, render::FovMode::Original);
    EXPECT_EQ(app.display.anisotropy, 1u);
    EXPECT_FLOAT_EQ(app.display.gamma, 1.0f);
    EXPECT_EQ(app.afterFrame.size(), 1u); // the display's changes, applied after the frame
    app.runAfterFrame();
}
