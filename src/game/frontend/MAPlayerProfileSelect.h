#pragma once

// The profile choice screens of unit G33 (frontend map 5), both listing the
// saves on U: in a barrel and showing the selected profile's difficulty
// (image tabs 3-6), thumbstick layout (text tab 10), difficulty name (tab
// 11) and current mission (tab 12):
//   MAPlayerProfileCampaignSelect (vtable 0x2f27d0, 0x7c bytes, descriptor
//     0x34b0cc): menus\PlayerProfile\PlayerProfileSelect.ggf, the campaign's
//     choice; a profile chosen is loaded and the campaign opens; Y makes a
//     new profile (MAKeyboardNameEntry). Without any save a temporary
//     profile is made when U: is full.
//   MAPlayerProfileSelect (vtable 0x2f31c8, 0x7c bytes, descriptor 0x34b638):
//     menus\PlayerProfileSetup\PlayerProfileSetup.ggf, the profiles' setup
//     from the main menu; a profile chosen is edited (MAPlayerSetupEdit); Y
//     makes a new one, X deletes the selected one.
// Both screens' Close (MA 0x00084ac0) is MAGoGuiDispatch's.

#include "game/frontend/MAGoGuiDispatch.h"

#include <array>
#include <memory>
#include <string>

namespace ma::game {

// The components a profile's summary is shown in.
struct ProfileInfoComponents {
    engine::GoGuiComponent* layoutText = nullptr;        // tab 10
    engine::GoGuiComponent* difficultyText = nullptr;    // tab 11
    engine::GoGuiComponent* missionText = nullptr;       // tab 12
    std::array<engine::GoGuiComponent*, 4> difficulty{}; // tabs 3-6
};

class MAPlayerProfileCampaignSelect : public MAGoGuiDispatch {
public:
    // The free bytes below which U: is full (MA 0x00095550: 0xc000).
    static constexpr std::uint64_t kMinimumFreeBytes = 0xc000;

    // MA 0x00095470 MAPlayerProfileCampaignSelect::ctor: no form, no barrel,
    // texts or images, the Y handle bound to channel 0 of device 0, the
    // background shown.
    MAPlayerProfileCampaignSelect();
    // MA 0x000954f0 MAPlayerProfileCampaignSelect::dtor, MA 0x00095740
    // (deleting): the form.
    ~MAPlayerProfileCampaignSelect() override;

    // MA 0x000956e0 MAPlayerProfileCampaignSelect::Create (0x7c bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();

    // slot 0 MA 0x00095460 MAPlayerProfileCampaignSelect::GetRuntimeClass (descriptor 0x34b0cc)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x00095dc0 MAPlayerProfileCampaignSelect::Update: after a
    // briefing was left (0x00383c88) straight back to MACampaignManager;
    // another profile under the focus shown; Y pressed plays FE_Activate, Y
    // let go makes a new profile (MAKeyboardNameEntry) when U: has room and
    // a save can be made; then MAGoGuiDispatch::Update.
    std::uint32_t update() override;
    // slot 8 MA 0x000954e0 MAPlayerProfileCampaignSelect::GetDescription.
    const char* description() const override { return "MechAssault Player Profile Campaign Select"; }
    // slot 13 MA 0x00095ec0 MAPlayerProfileCampaignSelect::Open.
    void open() override;
    // slot 21 MA 0x00095890 MAPlayerProfileCampaignSelect::OnActivate.
    std::uint32_t onActivate(engine::GoGuiComponent* component) override;

    // MA 0x00095550 (named maybe_MAPlayerProfileCampaignSelect::HasProfiles;
    // OpenMA: HasEnoughFreeSpace): true unless U: answers with fewer than
    // 0xc000 free bytes; then a message box offers the dashboard's memory
    // page (OpenMA has none).
    bool hasEnoughFreeSpace();
    // MA 0x00095640 (named maybe_MAPlayerProfileCampaignSelect::CanCreateProfile):
    // a save "SlotAvailTest" made and deleted; when it cannot be made, a
    // message box (0x7e46) and false. MAPlayerProfileSelect calls it on
    // itself (the owner of the box).
    static bool canCreateProfile(MAGoGuiDispatch* owner);
    // MA 0x00095760 (named maybe_MAPlayerProfileCampaignSelect::FillProfileList):
    // the barrel (the root's first exact MAComponentCycle) filled with the
    // saves' names; without any, a message box (0x7e2e).
    void fillProfileList();
    // MA 0x00095a10 MAPlayerProfileCampaignSelect::ShowProfileInfo.
    void showProfileInfo();

    // 0x00383c88: the next Update goes straight to MACampaignManager (the
    // briefing's back button sets it) and Open hides the form.
    static bool returnToCampaign();
    static void setReturnToCampaign(bool on);
    // 0x00383c89: the barrel lists at least one save.
    static bool hasProfiles();
    // OpenMA: the screen's globals as a new process has them (0x00383c88,
    // 0x00383c89 and the name last shown 0x00383c90 zero, the buffer
    // 0x00383b88 empty); the soft relaunch runs it, as the original's
    // XLaunchNewImage started on a zeroed .bss.
    static void resetProcessState();

    engine::GoGuiForm* form() const { return m_form; }

private:
    engine::GoGuiForm* m_form = nullptr;        // +0x50, owned
    engine::GoGuiComponent* m_barrel = nullptr; // +0x54
    ProfileInfoComponents m_info; // +0x58 tab 10, +0x5c tab 11, +0x60 tab 12, +0x68..+0x74 tabs 3-6
    // +0x64: set 0 by the constructor, never read.
    const input::ChannelState* m_y; // +0x78 (channel 11 of any pad after Open)
};

class MAPlayerProfileSelect : public MAGoGuiDispatch {
public:
    // MA 0x00098e30 MAPlayerProfileSelect::ctor: no form, barrel, texts or
    // images, the Y and X handles bound to channel 0 of device 0, the
    // background shown.
    MAPlayerProfileSelect();
    // MA 0x00098ec0 MAPlayerProfileSelect::dtor, MA 0x000991a0 (deleting).
    ~MAPlayerProfileSelect() override;
    // MA 0x00099140 MAPlayerProfileSelect::Create (0x7c bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();

    // slot 0 MA 0x00098d90 MAPlayerProfileSelect::GetRuntimeClass (descriptor 0x34b638)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x00099690 MAPlayerProfileSelect::Update (assembly read):
    // another profile under the focus shown and named player 1's; Y or X
    // pressed plays FE_Activate; Y let go makes a new profile; X let go asks
    // (0x7e0c and the name) and deletes the profile (0x7e0d), refilling the
    // barrel; with nothing left (or nothing to delete) 0x7e2e. Without X
    // let go, MAGoGuiDispatch::Update.
    std::uint32_t update() override;
    // slot 8 MA 0x00098eb0 MAPlayerProfileSelect::GetDescription.
    const char* description() const override { return "Mech Assault Player Profile Select"; }
    // slot 13 MA 0x00099940 MAPlayerProfileSelect::Open.
    void open() override;
    // slot 21 MA 0x00098f20 MAPlayerProfileSelect::OnActivate: without a
    // save 0x7e2e; a profile chosen is loaded and edited
    // (MAPlayerSetupEdit), else 0x7e0e with its name.
    std::uint32_t onActivate(engine::GoGuiComponent* component) override;

    // MA 0x00099050 (named maybe_MAPlayerProfileSelect::Helper_99050;
    // OpenMA: HasEnoughFreeSpace): as MAPlayerProfileCampaignSelect's.
    bool hasEnoughFreeSpace();
    // MA 0x00098da0 (named maybe_MAPlayerProfileSelect::Helper_98da0;
    // OpenMA: RefillProfileList): the barrel refilled; whether any save
    // exists (0x00384100).
    bool refillProfileList();
    // MA 0x000991c0 (named maybe_MAPlayerProfileSelect::Helper_991c0;
    // OpenMA: FillProfileList): the barrel found and filled; without any
    // save a message box (0x7e2e).
    void fillProfileList();
    // MA 0x000992e0 (named maybe_MAPlayerProfileSelect::Helper_992e0;
    // OpenMA: ShowProfileInfo): MAPlayerProfileCampaignSelect's with this
    // screen's components.
    void showProfileInfo();

    engine::GoGuiForm* form() const { return m_form; }

    // 0x0034b650: set -1 by Open (no reader found).
    static std::int32_t field34b650();
    // OpenMA: 0x00384100 false and 0x0034b650 -1 (its static value), as a
    // new process has them (see MAPlayerProfileCampaignSelect's).
    static void resetProcessState();

private:
    engine::GoGuiForm* m_form = nullptr;        // +0x50, owned
    engine::GoGuiComponent* m_barrel = nullptr; // +0x54
    const input::ChannelState* m_y;             // +0x58 (channel 11 after Open)
    const input::ChannelState* m_x;             // +0x5c (channel 10 after Open)
    ProfileInfoComponents m_info; // +0x60 tab 10, +0x64 tab 11, +0x68 tab 12, +0x6c..+0x78 tabs 3-6
};

} // namespace ma::game
