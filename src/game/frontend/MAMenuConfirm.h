#pragma once

// The confirmation screens (unit G33; frontend map 5): each one form whose
// buttons' commands come from the data.
//   MAMenuConfirmRestart (vtable 0x2f2ad8, 0x54 bytes, descriptor 0x34b114):
//     menus\pause\p_restart.ggf; tab 1 restarts the mission (end request 3,
//     restart flag, "mretry"), tab 2 goes back.
//   MAMenuConfirmQuit (vtable 0x2f2b98, 0x54 bytes, descriptor 0x34b12c):
//     menus\pause\p_quit.ggf.
//   MAMenuConfirmMechSelection (vtable 0x2f40a0, 0x54 bytes, descriptor
//     0x34b860): Menus\LoadoutConfirm\LoadoutConfirm.ggf.
// The two pause dialogs watch the controllers (+0x23) and keep the menu
// device (+0x24 clear). Update is MAGoGuiDispatch's; ConfirmMechSelection's
// Close (MA 0x00084ac0) is MAGoGuiDispatch's too.

#include "game/frontend/MAGoGuiDispatch.h"

#include <memory>

namespace ma::game {

class MAMenuConfirmRestart : public MAGoGuiDispatch {
public:
    // MA 0x00096d70 MAMenuConfirmRestart::ctor: no form; the menu device
    // kept on Open (+0x24 clear); the controllers watched (+0x23).
    MAMenuConfirmRestart();
    // MA 0x00096da0 MAMenuConfirmRestart::dtor, MA 0x00096eb0 (deleting).
    ~MAMenuConfirmRestart() override;
    // MA 0x00096e30 MAMenuConfirmRestart::Create (0x54 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x00096d60 MAMenuConfirmRestart::GetRuntimeClass (descriptor 0x34b114)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 8 MA 0x00096d90 MAMenuConfirmRestart::GetDescription.
    const char* description() const override { return "MechAssault Confirm Restart Menu"; }
    // slot 13 MA 0x00096e00 MAMenuConfirmRestart::Open: the form loaded once,
    // MAGoGuiDispatch::Open, the first button focused.
    void open() override;
    // slot 21 MA 0x00096ed0 MAMenuConfirmRestart::OnActivate: tab 2 answers
    // Reject (the tab id itself); tab 1 sets the mission end request to 3;
    // then (any tab but 2) the restart flag (GameOptions +0x86) and "mretry"
    // set, and the button's command.
    std::uint32_t onActivate(engine::GoGuiComponent* component) override;

private:
    engine::GoGuiForm* m_form = nullptr; // +0x50, owned
};

class MAMenuConfirmQuit : public MAGoGuiDispatch {
public:
    // MA 0x00096f40 MAMenuConfirmQuit::ctor: as MAMenuConfirmRestart's.
    MAMenuConfirmQuit();
    // MA 0x00096f70 MAMenuConfirmQuit::dtor, MA 0x00097080 (deleting).
    ~MAMenuConfirmQuit() override;
    // MA 0x00097000 MAMenuConfirmQuit::Create (0x54 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x00096f30 MAMenuConfirmQuit::GetRuntimeClass (descriptor 0x34b12c)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 8 MA 0x00096f60 MAMenuConfirmQuit::GetDescription.
    const char* description() const override { return "MechAssault Confirm Quit Menu"; }
    // slot 13 MA 0x00096fd0 MAMenuConfirmQuit::Open
    void open() override;

private:
    engine::GoGuiForm* m_form = nullptr; // +0x50, owned
};

class MAMenuConfirmMechSelection : public MAGoGuiDispatch {
public:
    // MA 0x000a2ce0 MAMenuConfirmMechSelection::ctor: no form.
    MAMenuConfirmMechSelection();
    // MA 0x000a2d10 MAMenuConfirmMechSelection::dtor, MA 0x000a2e10 (deleting).
    ~MAMenuConfirmMechSelection() override;
    // MA 0x000a2da0 MAMenuConfirmMechSelection::Create (0x54 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x000a2cd0 MAMenuConfirmMechSelection::GetRuntimeClass (descriptor 0x34b860)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 8 MA 0x000a2d00 MAMenuConfirmMechSelection::GetDescription.
    const char* description() const override { return "Confirm 'Mech Selection Menu"; }
    // slot 13 MA 0x000a2d70 MAMenuConfirmMechSelection::Open
    void open() override;

private:
    engine::GoGuiForm* m_form = nullptr; // +0x50, owned
};

} // namespace ma::game
