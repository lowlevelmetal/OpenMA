#pragma once

// Two form-only menus of unit G33 (frontend map 5), their buttons' commands
// from the data:
//   MAMenuOptions (vtable 0x2f44d0, 0x54 bytes, descriptor 0x34b8c0):
//     menus\Options\Options.ggf; tab 3 launched the demo disc's
//     d:\XDemos\Default.xbe.
//   MACampaignMenuMain (vtable 0x2f32d8, 0x54 bytes, descriptor 0x34b654):
//     menus\campaign\campaign.ggf; an activated barrel answers its choice.
// Both share MACampaignMenuMain::OnActivate (slot 21); their Update and
// Close (MA 0x00084ad0, 0x00084ac0) are MAGoGuiDispatch's.

#include "game/frontend/MAGoGuiDispatch.h"

#include <memory>

namespace ma::game {

// MA 0x00099aa0 MACampaignMenuMain::OnActivate (also MAMenuOptions' slot
// 21): a barrel's choice (its value) when it is not 0, else the button's
// command.
std::uint32_t barrelOrButtonCommand(engine::GoGuiComponent* component);

class MAMenuOptions : public MAGoGuiDispatch {
public:
    // MA 0x000a3b30 MAMenuOptions::ctor: no form; the background shown.
    MAMenuOptions();
    // MA 0x000a3a80 MAMenuOptions::dtor, MA 0x000a3b50 (deleting).
    ~MAMenuOptions() override;
    // MA 0x000a3b90 MAMenuOptions::Create (0x54 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x000a3a70 MAMenuOptions::GetRuntimeClass (descriptor 0x34b8c0)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 8 MA 0x000a3ae0 MAMenuOptions::GetDescription.
    const char* description() const override { return "MechAssault Options Menu"; }
    // slot 11 MA 0x000a3b70 MAMenuOptions::OnAccept: tab 3 called
    // XLaunchNewImageA("d:\XDemos\Default.xbe", 0). OpenMA has no demo disc:
    // the launch is logged and nothing happens (deviation).
    void onAccept(engine::GoGuiComponent* component) override;
    // slot 13 MA 0x000a3af0 MAMenuOptions::Open: the form loaded once,
    // MAGoGuiDispatch::Open, the first button focused.
    void open() override;
    // slot 21 MA 0x00099aa0 (MACampaignMenuMain::OnActivate)
    std::uint32_t onActivate(engine::GoGuiComponent* component) override {
        return barrelOrButtonCommand(component);
    }

private:
    engine::GoGuiForm* m_form = nullptr; // +0x50, owned
};

class MACampaignMenuMain : public MAGoGuiDispatch {
public:
    // MA 0x00099ae0 MACampaignMenuMain::ctor: no form; the background shown.
    MACampaignMenuMain();
    // MA 0x00099a30 MACampaignMenuMain::dtor, MA 0x00099b00 (deleting).
    ~MACampaignMenuMain() override;
    // MA 0x00099b20 MACampaignMenuMain::Create (0x54 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x00099a20 MACampaignMenuMain::GetRuntimeClass (descriptor 0x34b654)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 8 MA 0x00099a90 MACampaignMenuMain::GetDescription.
    const char* description() const override { return "Mech Assault Campaign Main Menu"; }
    // slot 13 MA 0x00099b90 MACampaignMenuMain::Open: the form loaded once,
    // MAGoGuiDispatch::Open, the first button focused.
    void open() override;
    // slot 21 MA 0x00099aa0 MACampaignMenuMain::OnActivate
    std::uint32_t onActivate(engine::GoGuiComponent* component) override {
        return barrelOrButtonCommand(component);
    }

private:
    engine::GoGuiForm* m_form = nullptr; // +0x50, owned
};

} // namespace ma::game
