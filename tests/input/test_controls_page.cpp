// The Controls tab (OpenMA-only) drawn into a Dear ImGui context with no
// window and no renderer: the page lays out, starts and finishes captures
// from keys fed into platform::Input, and reports its changes.
#include "input/ControlsPage.h"
#include "input/Pads.h"
#include "platform/Input.h"

#include <SDL3/SDL_events.h>
#include <gtest/gtest.h>
#include <imgui.h>

#include <functional>

using namespace ma;
using namespace ma::input;
using platform::Key;

namespace {

// A headless ImGui frame loop: the "backend" only marks the font texture
// as uploaded.
class ImGuiRig {
public:
    ImGuiRig() {
        m_context = ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.IniFilename = nullptr;
        io.LogFilename = nullptr;
        io.DisplaySize = {1280.0f, 800.0f};
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    }
    ~ImGuiRig() { ImGui::DestroyContext(m_context); }
    ImGuiRig(const ImGuiRig&) = delete;
    ImGuiRig& operator=(const ImGuiRig&) = delete;

    void frame(const std::function<void()>& body) {
        ImGui::GetIO().DeltaTime = 1.0f / 60.0f;
        ImGui::NewFrame();
        ImGui::SetNextWindowPos({0.0f, 0.0f});
        ImGui::SetNextWindowSize({1200.0f, 760.0f});
        ImGui::Begin("Settings");
        body();
        ImGui::End();
        ImGui::Render();
        if (ImDrawData* dd = ImGui::GetDrawData(); dd && dd->Textures) {
            for (ImTextureData* t : *dd->Textures) {
                if (t->Status == ImTextureStatus_WantCreate) {
                    t->SetTexID(static_cast<ImTextureID>(1));
                    t->SetStatus(ImTextureStatus_OK);
                } else if (t->Status == ImTextureStatus_WantUpdates) {
                    t->SetStatus(ImTextureStatus_OK);
                } else if (t->Status == ImTextureStatus_WantDestroy) {
                    t->SetTexID(ImTextureID_Invalid);
                    t->SetStatus(ImTextureStatus_Destroyed);
                }
            }
        }
    }

private:
    ImGuiContext* m_context = nullptr;
};

void keyDown(platform::Input& in, Key k) {
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.scancode = static_cast<SDL_Scancode>(k);
    in.handleEvent(e);
}

void keyUp(platform::Input& in, Key k) {
    SDL_Event e{};
    e.type = SDL_EVENT_KEY_UP;
    e.key.scancode = static_cast<SDL_Scancode>(k);
    in.handleEvent(e);
}

void startCapture(ControlsPageState& st, BindingSlot slot) {
    st.capturing = true;
    st.duplicate = false;
    st.slot = slot;
    st.captureStart = ImGui::GetTime();
    st.captureFrames = 0;
}

} // namespace

TEST(ControlsPage, DrawsAndRebindsHeadless) {
    ImGuiRig rig;
    Pads pads;
    platform::Input input;
    ControlsPageState st;
    auto draw = [&] { drawControlsPage(st, pads, input); };

    for (int i = 0; i < 3; ++i) {
        input.beginFrame();
        rig.frame(draw);
    }
    EXPECT_EQ(st.viewPort, 0); // the keyboard's port
    EXPECT_FALSE(st.takeChanged());

    // A free key: bound on the frame after the popup opened.
    startCapture(st, {Control::A, 0});
    input.beginFrame();
    rig.frame(draw);
    EXPECT_TRUE(st.capturing);
    input.beginFrame();
    keyDown(input, Key::E);
    rig.frame(draw);
    EXPECT_FALSE(st.capturing);
    EXPECT_EQ(pads.settings().keys[index(Control::A)][0], Source::key(Key::E));
    EXPECT_TRUE(st.takeChanged());
    EXPECT_FALSE(st.changed);
    input.beginFrame();
    keyUp(input, Key::E);
    rig.frame(draw);

    // A key in use: the page asks before moving it.
    startCapture(st, {Control::B, 1});
    input.beginFrame();
    rig.frame(draw);
    input.beginFrame();
    keyDown(input, Key::W);
    rig.frame(draw);
    EXPECT_TRUE(st.capturing);
    EXPECT_TRUE(st.duplicate);
    EXPECT_EQ(st.pending, Source::key(Key::W));
    EXPECT_EQ(st.duplicateOf, (BindingSlot{Control::LeftStickUp, 0}));
    EXPECT_EQ(pads.settings().keys[index(Control::LeftStickUp)][0], Source::key(Key::W));
    EXPECT_FALSE(st.changed);
    st.capturing = false; // the player cancels
    input.beginFrame();
    keyUp(input, Key::W);
    rig.frame(draw);
    input.beginFrame();
    rig.frame(draw);

    // The gamepad column takes no keys; Escape cancels it.
    startCapture(st, {Control::White, kPadColumn});
    input.beginFrame();
    rig.frame(draw);
    input.beginFrame();
    keyDown(input, Key::G);
    rig.frame(draw);
    EXPECT_TRUE(st.capturing);
    input.beginFrame();
    keyDown(input, Key::Escape);
    rig.frame(draw);
    EXPECT_FALSE(st.capturing);
    EXPECT_EQ(pads.settings().pad, defaultPadBindings());
    EXPECT_FALSE(st.changed);

    // Every port can be shown, connected or not.
    for (int p = 0; p < kPortCount; ++p) {
        st.viewPort = p;
        input.beginFrame();
        rig.frame(draw);
    }
}
