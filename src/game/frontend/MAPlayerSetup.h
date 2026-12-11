#pragma once

// The profile editing screens of unit G33 (frontend map 5):
//   MAPlayerSetupEdit (vtable 0x2f2f40, 0x58 bytes, descriptor 0x34b1ac):
//     menus\EditProfile\EditProfile.ggf, the profile's hub; tab 5 shows the
//     name, tab 4 saves the profile.
//   MAPlayerDifficultySelect (vtable 0x2f3010, 0x70 bytes, descriptor
//     0x34b1c4): menus\PlayerDiffSelect\PlayerDifficultySelect.ggf, a barrel
//     of GREEN, REGULAR, VETERAN, ELITE (texts 0x28e-0x291) with their
//     pictures (image tabs 3-6) and descriptions (text tab 2, 0x29b + n);
//     accepting sets the profile's difficulty.
//   MAKeyboardNameEntry (vtable 0x2f30f0, 0x74 bytes, descriptor 0x34b600):
//     menus\NameKeyboard\EnterNameKeyboard.ggf, the on-screen keyboard that
//     names a new profile (12 characters at most, "MechWarrior" to start).
// MAPlayerSetupEdit's and MAKeyboardNameEntry's Update (MA 0x00084ad0) and
// MAPlayerSetupEdit's Close (MA 0x00084ac0) are MAGoGuiDispatch's.

#include "game/frontend/MAGoGuiDispatch.h"

#include <array>
#include <cstdint>
#include <memory>
#include <string>

namespace ma::game {

class MAPlayerSetupEdit : public MAGoGuiDispatch {
public:
    // MA 0x00097cb0 MAPlayerSetupEdit::ctor: no form, no name text; the
    // background shown.
    MAPlayerSetupEdit();
    // MA 0x00097c20 MAPlayerSetupEdit::dtor, MA 0x00097cd0 (deleting).
    ~MAPlayerSetupEdit() override;
    // MA 0x00097d70 MAPlayerSetupEdit::Create (0x58 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x00097c10 MAPlayerSetupEdit::GetRuntimeClass (descriptor 0x34b1ac)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 8 MA 0x00097c80 MAPlayerSetupEdit::GetDescription.
    const char* description() const override { return "Mech Assault Player Setup Edit"; }
    // slot 11 MA 0x00097df0 MAPlayerSetupEdit::OnAccept: tab 4 saves player
    // 1's profile and says so (0x7dcf, or 0x7dd3 when it fails) in a modal
    // box; nothing pressed, the button focused again.
    void onAccept(engine::GoGuiComponent* component) override;
    // slot 13 MA 0x00097cf0 MAPlayerSetupEdit::Open: the form loaded once
    // (tab 5 the name text), MAGoGuiDispatch::Open, the first button focused,
    // the name shown.
    void open() override;
    // slot 15 MA 0x00097ca0 MAPlayerSetupEdit::UpdateForm (also
    // MAKeyboardNameEntry's): an enabled form's update (its slot 9), as
    // MAGoGuiDispatch's.
    std::uint32_t updateForm(engine::GoGuiForm* form) override;
    // slot 21 MA 0x00097c90 MAPlayerSetupEdit::OnActivate (also
    // MAMenuMultiGames' and MAMenuControllerConfig's): 0.
    std::uint32_t onActivate(engine::GoGuiComponent* /*component*/) override { return engine::kCommandNone; }

private:
    engine::GoGuiForm* m_form = nullptr;          // +0x50, owned
    engine::GoGuiComponent* m_nameText = nullptr; // +0x54 tab 5
};

class MAPlayerDifficultySelect : public MAGoGuiDispatch {
public:
    // MA 0x00097f30 MAPlayerDifficultySelect::ctor: no form, barrel, text
    // or pictures; REGULAR (1) selected; not kept on the back stack; the
    // background shown.
    MAPlayerDifficultySelect();
    // MA 0x00097eb0 MAPlayerDifficultySelect::dtor, MA 0x00097f70 (deleting).
    ~MAPlayerDifficultySelect() override;
    // MA 0x00098170 MAPlayerDifficultySelect::Create (0x70 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x00097ea0 MAPlayerDifficultySelect::GetRuntimeClass (descriptor 0x34b1c4)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x00098120 MAPlayerDifficultySelect::Update: the barrel's
    // choice kept, its description and picture shown; MAGoGuiDispatch::Update.
    std::uint32_t update() override;
    // slot 8 MA 0x00097f10 MAPlayerDifficultySelect::GetDescription.
    const char* description() const override { return "MechAssault Player Difficulty Menu"; }
    // slot 11 MA 0x00097f20 MAPlayerDifficultySelect::OnAccept: the choice
    // is player 1's difficulty (+0x134).
    void onAccept(engine::GoGuiComponent* component) override;
    // slot 13 MA 0x00098230 MAPlayerDifficultySelect::Open: the form loaded
    // once, the profile's difficulty selected, the components found (MA
    // 0x00098200 over the root's children, MA 0x00097f90 each), the
    // description and picture shown, MAGoGuiDispatch::Open, the first button
    // focused.
    void open() override;

    // MA 0x00097f90 (named maybe_MAPlayerDifficultySelect::Helper_97f90;
    // OpenMA: Classify): the barrel (an exact MAComponentCycle, tab 1, given
    // the four levels), the description (an exact MAComponentDebugText, tab
    // 2) and the pictures (exact MAComponentImages, tabs 3-6).
    void classify(engine::GoGuiComponent* component);
    // MA 0x00098200 (named maybe_MAPlayerDifficultySelect::Helper_98200;
    // OpenMA: ClassifyTree): classify on each component of the chain, its
    // siblings first, then down the children.
    void classifyTree(engine::GoGuiComponent* first);
    // MA 0x00098090 (named maybe_MAPlayerDifficultySelect::Helper_98090;
    // OpenMA: ShowPicture): the chosen level's picture shown, the others
    // hidden.
    void showPicture();

    std::int32_t selected() const { return m_selected; }

private:
    engine::GoGuiForm* m_form = nullptr;                 // +0x50, owned
    engine::GoGuiComponent* m_barrel = nullptr;          // +0x54 tab 1
    engine::GoGuiComponent* m_description = nullptr;     // +0x58 tab 2
    std::array<engine::GoGuiComponent*, 4> m_pictures{}; // +0x5c..+0x68 tabs 3-6
    std::int32_t m_selected = 1;                         // +0x6c
};

class MAKeyboardNameEntry : public MAGoGuiDispatch {
public:
    // The longest name (0xc characters).
    static constexpr std::size_t kMaxLength = 0xc;
    // The key table (0x0034b1e4, 44 rows of 0x18 bytes): a key's tab id and
    // the text ids of its four labels (lower case, upper case, and the same
    // with the symbols, +0x52); the first character of the label's text is
    // typed. Tabs 2-9 are the editing keys.
    struct Key {
        std::int32_t lower;
        std::int32_t upper;
        std::int32_t symbolLower;
        std::int32_t symbolUpper;
        std::uint32_t tab;
    };
    static const std::array<Key, 44>& keys();

    // MA 0x00098b30 MAKeyboardNameEntry::ctor: an empty name, the cursor 0,
    // no form or components, caps, shift and symbols off; not kept on the
    // back stack; the background shown.
    MAKeyboardNameEntry();
    // MA 0x000986c0 MAKeyboardNameEntry::dtor, MA 0x00098740 (deleting).
    ~MAKeyboardNameEntry() override;
    // MA 0x00098d30 MAKeyboardNameEntry::Create (0x74 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();
    // slot 0 MA 0x000982b0 MAKeyboardNameEntry::GetRuntimeClass (descriptor 0x34b600)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 8 MA 0x00098730 MAKeyboardNameEntry::GetDescription.
    const char* description() const override { return "Mech Assault Keyboard Name Entry"; }
    // slot 13 MA 0x00098bd0 MAKeyboardNameEntry::Open: the first time the
    // name "MechWarrior" (cursor 11), the form loaded (tab 3 the name, 3000
    // the caps lamp, 3001 the symbols lamp, both hidden); later an empty
    // name becomes "MechWarrior" again. MAGoGuiDispatch::Open, the first
    // button focused, the name shown.
    void open() override;
    // slot 14 MA 0x00098cf0 MAKeyboardNameEntry::Close: the name emptied,
    // the cursor 0, MAGoGuiDispatch::Close.
    void close() override;
    // slot 15 MA 0x00097ca0 (MAPlayerSetupEdit::UpdateForm).
    std::uint32_t updateForm(engine::GoGuiForm* form) override;
    // slot 21 MA 0x00098850 MAKeyboardNameEntry::OnActivate: the keys.
    std::uint32_t onActivate(engine::GoGuiComponent* component) override;

    // MA 0x000982c0 (named maybe_MAKeyboardNameEntry::Helper_982c0; OpenMA:
    // KeyText(tab, shifted)): the label's text id of the key, 0 for none.
    std::int32_t keyText(std::uint32_t tab, bool shifted) const;
    // MA 0x00098370 (named maybe_MAKeyboardNameEntry::Helper_98370; OpenMA:
    // RelabelKeys(shifted)): every text with a tab id from 10 gets its key's
    // label (slot 22).
    void relabelKeys(bool shifted);

    const std::u16string& name() const { return m_name; }
    std::uint32_t cursor() const { return m_cursor; }
    bool capsLock() const { return m_caps; }
    bool shift() const { return m_shift; }
    bool symbols() const { return m_symbols; }

private:
    void showName();

    bool m_caps = false;                             // +0x50
    bool m_shift = false;                            // +0x51
    bool m_symbols = false;                          // +0x52
    std::u16string m_name;                           // +0x54..+0x5c
    std::uint32_t m_cursor = 0;                      // +0x60
    engine::GoGuiForm* m_form = nullptr;             // +0x64, owned
    engine::GoGuiComponent* m_nameText = nullptr;    // +0x68 tab 3
    engine::GoGuiComponent* m_capsLamp = nullptr;    // +0x6c tab 3000
    engine::GoGuiComponent* m_symbolsLamp = nullptr; // +0x70 tab 3001
};

} // namespace ma::game
