#pragma once

// The in-game menus of unit G33 (frontend map 5):
//   MAMenuPause (vtable 0x2f3d68, 0x6c bytes, descriptor 0x34b800): the
//     pause menu, Menus\pause\pause.ggf (pause_localxbox.ggf in a network
//     game, pause_xboxlive.ggf on Xbox Live with the voice line, its toggle
//     and the Live icon), with the current objective from
//     Menus\Objectives\Objectives.ggf; its friends button opens the Xbox
//     Live friends for the pausing pad.
//   MAMenuObjectives (vtable 0x2f3e58, 0xb4 bytes, descriptor 0x34b818):
//     menus\Objectives\Objectives.ggf, the mission's objectives (tabs 10-15
//     their titles, 0x14-0x19 their texts, 0x28-0x2d their pictures, 0x1e
//     the focused one's description, 3 "COMPLETED" / "NO IMAGE AVAILABLE"),
//     each one's voice played as it takes the focus; White let go goes back.

#include "game/frontend/MAGoGuiDispatch.h"

#include <array>
#include <memory>

namespace ma::game {

class MAMenuPause : public MAGoGuiDispatch {
public:
    // MA 0x000a17c0 MAMenuPause::ctor: no forms or components; the menu
    // device kept on Open, the Live icon shown, the controllers watched.
    MAMenuPause();
    // MA 0x000a1810 MAMenuPause::dtor, MA 0x000a1980 (deleting): both forms.
    ~MAMenuPause() override;
    // MA 0x000a18f0 MAMenuPause::Create (0x6c bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x000a17b0 MAMenuPause::GetRuntimeClass (descriptor 0x34b800)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x000a1df0 MAMenuPause::Update: in a network game the Live
    // icon (xlive05 or xlive02) and, unless the pausing pad's player is
    // barred, Black toggles its voice; then MAGoGuiDispatch::Update.
    std::uint32_t update() override;
    // slot 8 MA 0x000a1800 MAMenuPause::GetDescription.
    const char* description() const override { return "Pause Menu"; }
    // slot 13 MA 0x000a1bc0 MAMenuPause::Open.
    void open() override;
    // slot 14 MA 0x000a1890 MAMenuPause::Close: MAGoGuiDispatch::Close, both
    // forms taken off and deleted, every form removed, the input locked.
    void close() override;
    // slot 21 MA 0x000a19e0 MAMenuPause::OnActivate: the friends button
    // (MAMenuOnlineFriends) is refused (-1) for a pad not playing or barred,
    // else the friends screen is asked for that pad.
    std::uint32_t onActivate(engine::GoGuiComponent* component) override;

    // MA 0x000a1a50 (named maybe_MAMenuPause::ToggleVoice; OpenMA:
    // ShowVoice): on Xbox Live, the pausing pad's player's name and its
    // voice state ("<0x7dc6>: <0xc3 off / 0xc4 on>").
    void showVoice();
    // MA 0x000a19a0 (unnamed; OpenMA: FindFriendsButton): the visitor of
    // Open's walk, the first component whose command is MAMenuOnlineFriends.
    static bool findFriendsButton(engine::DBNode* node, std::uintptr_t self);

private:
    engine::GoGuiForm* m_form = nullptr;            // +0x50, owned
    engine::GoGuiForm* m_objectives = nullptr;      // +0x54, owned
    engine::GoGuiComponent* m_friends = nullptr;    // +0x58
    engine::GoGuiComponent* m_voiceName = nullptr;  // +0x5c ref 200
    engine::GoGuiComponent* m_voiceState = nullptr; // +0x60 ref 0xc9
    engine::GoGuiComponent* m_liveIcon = nullptr;   // +0x64 ref 0x4e
    bool m_liveIconOn = true;                       // +0x68
};

class MAMenuObjectives : public MAGoGuiDispatch {
public:
    static constexpr int kShown = 6;

    // MA 0x000a1ff0 MAMenuObjectives::ctor: no form, components or voice;
    // the White handle bound; the controllers watched.
    MAMenuObjectives();
    // MA 0x000a20b0 MAMenuObjectives::dtor, MA 0x000a2910 (deleting).
    ~MAMenuObjectives() override;
    // MA 0x000a28b0 MAMenuObjectives::Create (0xb4 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x000a1f80 MAMenuObjectives::GetRuntimeClass (descriptor 0x34b818)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x000a2870 MAMenuObjectives::Update: MAGoGuiDispatch::Update;
    // White pressed is remembered, its release answers Reject.
    std::uint32_t update() override;
    // slot 8 MA 0x000a20a0 MAMenuObjectives::GetDescription.
    const char* description() const override { return "MechAssault Menu Objectives"; }
    // slot 13 MA 0x000a2110 MAMenuObjectives::Open (assembly read).
    void open() override;
    // slot 14 MA 0x000a1fc0 MAMenuObjectives::Close: the voice stopped,
    // MAGoGuiDispatch::Close.
    void close() override;
    // slot 15 MA 0x000a2450 MAMenuObjectives::UpdateForm: the focused
    // objective (tabs 10-15) shown, its voice played when the focus came to
    // it; then MAGoGuiDispatch::UpdateForm.
    std::uint32_t updateForm(engine::GoGuiForm* form) override;

    // MA 0x000a1f90 (named maybe_MAMenuObjectives::Helper_a1f90; OpenMA:
    // StopVoice).
    void stopVoice();

    // 0x003841b4: the tab that had the focus at the last UpdateForm.
    static std::uint32_t lastFocusTab();
    // OpenMA: 0x003841b4 zero, as a new process has it: after the relaunch
    // that follows every mission the first objective focused counts as a
    // change, so its voice plays.
    static void resetProcessState();

    std::int32_t selected() const { return m_selected; }

private:
    engine::GoGuiForm* m_form = nullptr;                      // +0x50, owned
    std::int32_t m_selected = 0;                              // +0x54
    std::array<engine::GoGuiComponent*, kShown> m_titles{};   // +0x58..+0x6c tabs 10-15
    engine::GoGuiComponent* m_description = nullptr;          // +0x70 tab 0x1e
    std::array<engine::GoGuiComponent*, kShown> m_texts{};    // +0x74..+0x88 tabs 0x14-0x19
    std::array<engine::GoGuiComponent*, kShown> m_pictures{}; // +0x8c..+0xa0 tabs 0x28-0x2d
    engine::GoGuiComponent* m_notice = nullptr;               // +0xa4 tab 3
    std::uint32_t m_voice = 0;                                // +0xa8 the voice's event handle
    const input::ChannelState* m_white;                       // +0xac (channel 13 of any pad)
    bool m_whitePressed = false;                              // +0xb0
};

} // namespace ma::game
