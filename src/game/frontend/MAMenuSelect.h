#pragma once

// The 'Mech and mission choice screens (unit G33; frontend map 5):
//   MAMenuMechSelect (vtable 0x2f45a0, 0x5c bytes, descriptor 0x34b8d8):
//     Menus\MechSelect\MechSelect.ggf, a barrel of 'Mechs
//     (MAComponentCycleMechs); its choice is player 1's 'Mech; Y shows the
//     choice's statistics (MAMenuMechStats).
//   MAMenuMechStats (vtable 0x2f2a10, 0x54 bytes, descriptor 0x34b0fc):
//     menus\MechStat\MechStat%.2d.ggf for player 1's 'Mech type.
//   MAMenuNewMission (vtable 0x2f4660, 0x54 bytes, descriptor 0x34b8f0):
//     menus\mission\mission.ggf, a barrel of the missions
//     (MAComponentCycleMission); the choice's header is loaded.
// MechSelect's and NewMission's Close (MA 0x00084ac0) are
// MAGoGuiDispatch's; MechStats' and NewMission's Update too.

#include "game/frontend/MAGoGuiDispatch.h"

#include <memory>
#include <string>

namespace ma::game {

class MAMenuMechSelect : public MAGoGuiDispatch {
public:
    // MA 0x000a3c80 MAMenuMechSelect::ctor: no form, Y not pressed, no
    // barrel; the background shown.
    MAMenuMechSelect();
    // MA 0x000a3c10 MAMenuMechSelect::dtor, MA 0x000a3cb0 (deleting).
    ~MAMenuMechSelect() override;
    // MA 0x000a3d30 MAMenuMechSelect::Create (0x5c bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x000a3c00 MAMenuMechSelect::GetRuntimeClass (descriptor 0x34b8d8)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x000a3e00 MAMenuMechSelect::Update: MAGoGuiDispatch::Update;
    // Y pressed (any pad) plays FE_Activate; after that, Y let go with a
    // barrel makes its choice player 1's 'Mech and answers MAMenuMechStats.
    std::uint32_t update() override;
    // slot 8 MA 0x000a3c70 MAMenuMechSelect::GetDescription.
    const char* description() const override { return "Mech Assault Select 'Mech"; }
    // slot 11 MA 0x000a3db0 MAMenuMechSelect::OnAccept: a 'Mech barrel
    // accepted becomes the barrel and its choice player 1's 'Mech.
    void onAccept(engine::GoGuiComponent* component) override;
    // slot 13 MA 0x000a3cd0 MAMenuMechSelect::Open: the form loaded once, Y
    // not pressed, MAGoGuiDispatch::Open, the first button focused; a focused
    // 'Mech barrel becomes the barrel (MA 0x000b8340 on it).
    void open() override;

private:
    engine::GoGuiForm* m_form = nullptr;        // +0x50, owned
    bool m_yPressed = false;                    // +0x54
    engine::GoGuiComponent* m_barrel = nullptr; // +0x58
};

class MAMenuMechStats : public MAGoGuiDispatch {
public:
    // MA 0x00096c30 MAMenuMechStats::ctor: no form; the background shown.
    MAMenuMechStats();
    // MA 0x00096b90 MAMenuMechStats::dtor, MA 0x00096c50 (deleting).
    ~MAMenuMechStats() override;
    // MA 0x00096cf0 MAMenuMechStats::Create (0x54 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x00096b80 MAMenuMechStats::GetRuntimeClass (descriptor 0x34b0fc)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 8 MA 0x00096bf0 MAMenuMechStats::GetDescription.
    const char* description() const override { return "MechAssault 'Mech Statistics Menu"; }
    // slot 13 MA 0x00096c70 MAMenuMechStats::Open: without a form, player
    // 1's 'Mech (the global library's FindByUID through the UID map) gives
    // its type's form (the path kept in 0x00383da0); MAGoGuiDispatch::Open,
    // the first button focused.
    void open() override;
    // slot 14 MA 0x00096c00 MAMenuMechStats::Close: MAGoGuiDispatch::Close,
    // the form taken off and deleted, every form removed.
    void close() override;

    // 0x00383da0: the last form path.
    static const std::string& formPath();
    // OpenMA: 0x00383da0 empty, as a new process has it.
    static void resetProcessState();

private:
    engine::GoGuiForm* m_form = nullptr; // +0x50, owned
};

class MAMenuNewMission : public MAGoGuiDispatch {
public:
    // MA 0x000a3f40 MAMenuNewMission::ctor: no form; the background shown.
    MAMenuNewMission();
    // MA 0x000a3ea0 MAMenuNewMission::dtor, MA 0x000a3f60 (deleting).
    ~MAMenuNewMission() override;
    // MA 0x000a3f80 MAMenuNewMission::Create (0x54 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x000a3e90 MAMenuNewMission::GetRuntimeClass (descriptor 0x34b8f0)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 8 MA 0x000a3f00 MAMenuNewMission::GetDescription.
    const char* description() const override { return "Mech Assault Select Mission"; }
    // slot 11 MA 0x000a3ff0 MAMenuNewMission::OnAccept: a mission barrel's
    // choice as \Missions\<name>.wdf in GameOptions +0x00 and its header
    // loaded.
    void onAccept(engine::GoGuiComponent* component) override;
    // slot 13 MA 0x000a3f10 MAMenuNewMission::Open: the form loaded the first
    // time (the campaign no longer active then), MAGoGuiDispatch::Open, the
    // first button focused.
    void open() override;

private:
    engine::GoGuiForm* m_form = nullptr; // +0x50, owned
};

} // namespace ma::game
