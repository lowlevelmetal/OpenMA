#pragma once

// MAMenuMain (RuntimeClass, parent MAGoGuiDispatch; vtable 0x2f09d8, 27
// slots, 0x54 bytes, descriptor 0x34ae1c; frontend map 5): the main menu,
// menus\main\main.ggf over the front-end background. Its buttons' commands
// come from the form, but for the campaign (tab 1), the profiles (tab 3) and
// the multiplayer games, which it reroutes; before any of them it checks the
// free space of the save drive.
//
// Slots 5 (MA 0x00084ad0) and 14 (MA 0x00084ac0) are jumps to
// MAGoGuiDispatch's Update and Close (shared with other screens' vtables):
// not overridden here.

#include "game/frontend/MAGoGuiDispatch.h"

#include <memory>

namespace ma::game {

class MAMenuMain : public MAGoGuiDispatch {
public:
    // A drive with fewer free bytes than this is full (MA 0x00084ae0:
    // 0x4000, one 16 KiB block).
    static constexpr std::uint64_t kMinimumFreeBytes = 0x4000;

    // MA 0x00084b70 MAMenuMain::ctor: no form yet, the background shown.
    MAMenuMain();
    // MA 0x00084a50 MAMenuMain::dtor, MA 0x00084b90 (deleting): the form.
    ~MAMenuMain() override;

    // MA 0x00084d60 MAMenuMain::Create (0x54 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();

    // slot 0 MA 0x00084a40 MAMenuMain::GetRuntimeClass (descriptor 0x34ae1c)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 8 MA 0x00084ab0 MAMenuMain::GetDescription.
    const char* description() const override { return "Mech Assault Main Menu"; }
    // slot 13 MA 0x00084bb0 MAMenuMain::Open: no back sound, the front-end
    // music's slot 6 with 1, 0x00383a75 set, no network game (options +0x84
    // clear, +0x85 set); the form loaded the first time (then the attract
    // mode allowed and, unless 0x00383878, the components with tab id 5
    // hidden), MAGoGuiDispatch::Open, the first button focused.
    void open() override;
    // slot 21 MA 0x00084c60 MAMenuMain::OnActivate: the multiplayer games'
    // command becomes MAMenuNetSelect, tab 1 MAPlayerProfileCampaignSelect,
    // tab 3 MAPlayerProfileSelect; with too little free space a message box
    // first offers the dashboard's memory page.
    std::uint32_t onActivate(engine::GoGuiComponent* component) override;

    // MA 0x00084ae0 MAMenuMain::HasEnoughFreeSpace: true when a save game
    // exists on U:, or neither U: nor T: reports fewer than 0x4000 free
    // bytes (a drive that does not answer counts as having room).
    static bool hasEnoughFreeSpace();

    // 0x00383878: the main menu shows its tab 5 components. No code of the
    // executable writes it (0 in the image).
    static bool showsTab5();
    static void setShowsTab5(bool on);

    engine::GoGuiForm* form() const { return m_form; }

private:
    engine::GoGuiForm* m_form = nullptr; // +0x50, owned
};

} // namespace ma::game
