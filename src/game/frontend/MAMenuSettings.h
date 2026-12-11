#pragma once

// The settings menus of unit G33 (frontend map 5 and 7.3):
//   MAMenuVolume (vtable 0x2f4158, 0x80 bytes, descriptor 0x34b878):
//     menus\Volume\Volume.ggf, three sliders (tabs 1-3) for the master
//     volumes of the sound effects (type 0), the music (2) and the speech
//     (1); applied while they move, kept (GlobalSettings) on accept, put back
//     on close.
//   MAMenuInGameVolume (vtable 0x2f2d38, 0x80 bytes, descriptor 0x34b15c):
//     the same over menus\pause\p_volume.ggf.
//   MAMenuControllerConfig (vtable 0x2f4228, 0x78 bytes, descriptor
//     0x34b890): menus\ControllerOptions\ControllerConfig.ggf, the
//     thumbstick (tab 1: Normal, Southpaw) and button (tab 2: Normal,
//     Alternate, Wacky) layouts of player 1's profile with their diagrams.
//   MAMenuControllerOptions (vtable 0x2f43e0, 0x64 bytes, descriptor
//     0x34b8a8): menus\ControllerOptions\ControllerOptions.ggf, invert Y
//     (tab 1) and vibration (tab 2, also the foot vibration) of a profile.
//   MAMenuInGameControllerOptions (vtable 0x2f2c78, 0x64 bytes, descriptor
//     0x34b144): the same over menus\pause\p_controller.ggf, for the player
//     whose pad paused; accepting also tells the player's controller.
// The Close of the controller screens (MA 0x00084ac0) is MAGoGuiDispatch's.

#include "game/frontend/MAGoGuiDispatch.h"

#include <array>
#include <memory>

namespace ma::engine {
class SoundMgr;
} // namespace ma::engine

namespace ma::game {

class MAMenuVolume : public MAGoGuiDispatch {
public:
    // The scale of the sliders (0x002e97f8, 65535.0f) and its inverse
    // (0x002eebb0, 0x37800080).
    static constexpr float kVolumeScale = 65535.0f;
    static constexpr float kInverseScale = 1.5259022e-05f;

    // MA 0x000a2fc0 MAMenuVolume::ctor: no form or sliders, the volumes
    // 0xffff, not in game; the background shown.
    MAMenuVolume();
    // MA 0x000a2e40 MAMenuVolume::dtor, MA 0x000a3000 (deleting).
    ~MAMenuVolume() override;
    // MA 0x000a3080 MAMenuVolume::Create (0x80 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x000a2e30 MAMenuVolume::GetRuntimeClass (descriptor 0x34b878)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x000a2f40 MAMenuVolume::Update (assembly read; also
    // MAMenuInGameVolume's): each slider's position * 65535.0f (_ftol2); a
    // changed volume applied at once (SoundMgr::SetMasterVolume); then
    // MAGoGuiDispatch::Update.
    std::uint32_t update() override;
    // slot 8 MA 0x000a2ea0 MAMenuVolume::GetDescription.
    const char* description() const override { return "MechAssault Volume Menu"; }
    // slot 11 MA 0x000a2ef0 MAMenuVolume::OnAccept: the volumes kept and
    // written (GlobalSettings::SetVolumes).
    void onAccept(engine::GoGuiComponent* component) override;
    // slot 13 MA 0x000a3190 MAMenuVolume::Open: the World's sound manager;
    // the form loaded once (p_volume.ggf in game); the sliders set
    // (InitSliders, unless the form did not load); MAGoGuiDispatch::Open, the
    // first button focused.
    void open() override;
    // slot 14 MA 0x000a2eb0 MAMenuVolume::Close: the kept volumes applied
    // again (types 0, 2, 1), MAGoGuiDispatch::Close.
    void close() override;

    // MA 0x000a3140 MAMenuVolume::InitSliders: the master volumes read and
    // kept, the sliders found and set (MA 0x000a3110 over the root's
    // children, MA 0x000a3020 each).
    void initSliders();
    // MA 0x000a3020 (named maybe_MAMenuVolume::Helper_a3020; OpenMA:
    // BindSlider) (assembly read): an exact MAComponentSlider of tab 1-3
    // becomes that slider and is set to its volume * 1.5259022e-05f.
    void bindSlider(engine::GoGuiComponent* component);
    // MA 0x000a3110 (named maybe_MAMenuVolume::BindSliders).
    void bindSliders(engine::GoGuiComponent* first);

    std::int32_t volume(int slider) const { return m_volumes[static_cast<std::size_t>(slider)]; }
    std::int32_t keptVolume(int slider) const { return m_kept[static_cast<std::size_t>(slider)]; }

protected:
    engine::SoundMgr* m_sound = nullptr;                           // +0x50
    engine::GoGuiForm* m_form = nullptr;                           // +0x54, owned
    std::array<engine::GoGuiComponent*, 3> m_sliders{};            // +0x58..+0x60 tabs 1-3
    std::array<std::int32_t, 3> m_volumes{0xffff, 0xffff, 0xffff}; // +0x64..+0x6c types 0, 2, 1
    std::array<std::int32_t, 3> m_kept{};                          // +0x70..+0x78
    bool m_inGame = false;                                         // +0x7c
};

class MAMenuInGameVolume : public MAMenuVolume {
public:
    // MA 0x00097230 MAMenuInGameVolume::ctor: the menu device kept on Open,
    // no background, the controllers watched, in game.
    MAMenuInGameVolume();
    // MA 0x00097210 MAMenuInGameVolume::dtor, MA 0x00097260 (deleting).
    ~MAMenuInGameVolume() override;
    // MA 0x00097280 MAMenuInGameVolume::Create (0x80 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x00097200 MAMenuInGameVolume::GetRuntimeClass (descriptor 0x34b15c)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 8 MA 0x00097220 MAMenuInGameVolume::GetDescription.
    const char* description() const override { return "MechAssault In-Game Volume Menu"; }
};

class MAMenuControllerConfig : public MAGoGuiDispatch {
public:
    // MA 0x000a32d0 MAMenuControllerConfig::ctor: no forms or barrels, the
    // layouts 0; not kept on the back stack; the background shown.
    MAMenuControllerConfig();
    // MA 0x000a31f0 MAMenuControllerConfig::dtor, MA 0x000a3310 (deleting):
    // the form and the five diagrams deleted.
    ~MAMenuControllerConfig() override;
    // MA 0x000a34e0 MAMenuControllerConfig::Create (0x78 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x000a31e0 MAMenuControllerConfig::GetRuntimeClass (descriptor 0x34b890)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x000a34b0 MAMenuControllerConfig::Update: the barrels'
    // choices kept, the diagrams shown, MAGoGuiDispatch::Update.
    std::uint32_t update() override;
    // slot 8 MA 0x000a32a0 MAMenuControllerConfig::GetDescription.
    const char* description() const override { return "MechAssault Control Configuration Menu"; }
    // slot 11 MA 0x000a32b0 MAMenuControllerConfig::Apply: the layouts are
    // player 1's (+0x120, +0x124).
    void onAccept(engine::GoGuiComponent* component) override;
    // slot 13 MA 0x000a35a0 MAMenuControllerConfig::Open: the form loaded
    // once and its barrels set (MA 0x000a3570, MA 0x000a3330), the five
    // diagram forms loaded once, MAGoGuiDispatch::Open, the first button
    // focused, the diagrams shown.
    void open() override;
    // slot 21 MA 0x00097c90 (MAPlayerSetupEdit::OnActivate): 0.
    std::uint32_t onActivate(engine::GoGuiComponent* /*component*/) override { return engine::kCommandNone; }

    // MA 0x000a3330 MAMenuControllerConfig::InitWidget: an exact
    // MAComponentCycle of tab 1 gets Normal/Southpaw (texts 0x65, 0x66), tab
    // 2 Normal/Alternate/Wacky (0x72-0x74), each set to the profile's layout.
    void initWidget(engine::GoGuiComponent* component);
    // MA 0x000a3570 (named maybe_MAMenuControllerConfig::BindBarrels).
    void bindBarrels(engine::GoGuiComponent* first);
    // MA 0x000a3430 MAMenuControllerConfig::UpdateDiagram: the chosen
    // layout's diagram shown while its barrel has the focus, the others
    // hidden.
    void updateDiagram();

    std::int32_t thumbsticks() const { return m_thumbsticks; }
    std::int32_t buttons() const { return m_buttons; }

private:
    engine::GoGuiForm* m_form = nullptr;                      // +0x50, owned
    std::array<engine::GoGuiForm*, 2> m_thumbstickDiagrams{}; // +0x54, +0x58, owned
    std::array<engine::GoGuiForm*, 3> m_buttonDiagrams{};     // +0x5c..+0x64, owned
    std::int32_t m_thumbsticks = 0;                           // +0x68
    std::int32_t m_buttons = 0;                               // +0x6c
    engine::GoGuiComponent* m_thumbstickBarrel = nullptr;     // +0x70 tab 1
    engine::GoGuiComponent* m_buttonBarrel = nullptr;         // +0x74 tab 2
};

class MAMenuControllerOptions : public MAGoGuiDispatch {
public:
    // MA 0x000a37d0 MAMenuControllerOptions::ctor: no form or barrels, the
    // options off, not in game, player 1; not kept on the back stack; the
    // background shown.
    MAMenuControllerOptions();
    // MA 0x000a3660 MAMenuControllerOptions::dtor, MA 0x000a3810 (deleting).
    ~MAMenuControllerOptions() override;
    // MA 0x000a3920 MAMenuControllerOptions::Create (0x64 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x000a3650 MAMenuControllerOptions::GetRuntimeClass (descriptor 0x34b8a8)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x000a3730 MAMenuControllerOptions::Update (also the in-game
    // menu's): the barrels' choices kept (the second for both vibrations),
    // MAGoGuiDispatch::Update.
    std::uint32_t update() override;
    // slot 8 MA 0x000a36c0 MAMenuControllerOptions::GetDescription.
    const char* description() const override { return "MechAssault Control Options Menu"; }
    // slot 11 MA 0x000a3780 MAMenuControllerOptions::OnAccept: the options
    // into player 1's profile, or player 2's (+0x11c, +0x11d, +0x128).
    void onAccept(engine::GoGuiComponent* component) override;
    // slot 13 MA 0x000a39e0 MAMenuControllerOptions::Open (also the in-game
    // menu's): the profile chosen (IsSecondPlayer) and its options read, the
    // form loaded once (p_controller.ggf in game) and its barrels set,
    // MAGoGuiDispatch::Open, the first button focused.
    void open() override;

    // MA 0x000a36d0 (named maybe_MAMenuControllerOptions::IsSecondPlayer):
    // in game only, whether the menu's pad is the second local player's.
    bool isSecondPlayer() const;
    // MA 0x000a3830 MAMenuControllerOptions::InitWidget: an exact
    // MAComponentCycle of tab 1 (invert Y) or 2 (vibration) gets NO, YES
    // (texts 0xba, 0xb9) and the option.
    void initWidget(engine::GoGuiComponent* component);
    // MA 0x000a39b0 (named maybe_MAMenuControllerOptions::BindBarrels).
    void bindBarrels(engine::GoGuiComponent* first);

    bool invertY() const { return m_invertY; }
    bool vibration() const { return m_vibration; }
    bool footVibration() const { return m_footVibration; }
    bool secondPlayer() const { return m_secondPlayer; }

protected:
    engine::GoGuiForm* m_form = nullptr;                 // +0x50, owned
    engine::GoGuiComponent* m_invertBarrel = nullptr;    // +0x54 tab 1
    engine::GoGuiComponent* m_vibrationBarrel = nullptr; // +0x58 tab 2
    bool m_inGame = false;                               // +0x5c
    bool m_vibration = false;                            // +0x5d profile +0x11d
    bool m_invertY = false;                              // +0x5e profile +0x11c
    bool m_footVibration = false;                        // +0x5f profile +0x128
    bool m_secondPlayer = false;                         // +0x60
};

class MAMenuInGameControllerOptions : public MAMenuControllerOptions {
public:
    // MA 0x00097130 MAMenuInGameControllerOptions::ctor: the menu device kept
    // on Open, no background, the controllers watched, in game.
    MAMenuInGameControllerOptions();
    // MA 0x000970b0 MAMenuInGameControllerOptions::dtor, MA 0x00097160 (deleting).
    ~MAMenuInGameControllerOptions() override;
    // MA 0x00097180 MAMenuInGameControllerOptions::Create (0x64 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x000970a0 MAMenuInGameControllerOptions::GetRuntimeClass (descriptor 0x34b144)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 8 MA 0x000970c0 MAMenuInGameControllerOptions::GetDescription.
    const char* description() const override { return "MechAssault In-Game Controller Options Menu"; }
    // slot 11 MA 0x000970d0 MAMenuInGameControllerOptions::OnAccept: the
    // first local player (the second when there are two and the first's pad
    // is not the menu's) told the invert Y (MAPlayer slot 7 of its
    // controller), then MAMenuControllerOptions::OnAccept.
    void onAccept(engine::GoGuiComponent* component) override;
};

} // namespace ma::game
