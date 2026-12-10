#pragma once

// MAMenuEndMission (RuntimeClass, parent MAGoGuiDispatch; vtable 0x2f0cd0,
// 27 slots, 0x5c bytes, descriptor 0x34ae54; frontend map 5): the end of a
// mission, chosen by the mission end reason (GameOptions +0x11c): 1
// Menus\MissionFailed\failed.ggf, 2 Menus\MissionSuccessful\success.ggf, 3
// (a network game) a popup with the final scoreboard and the winner's line.
//
// Slots 5 (MA 0x00084ad0) and 14 (MA 0x00084ac0) are MAGoGuiDispatch's
// Update and Close: not overridden.

#include "game/frontend/MAGoGuiDispatch.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAMenuEndMission : public MAGoGuiDispatch {
public:
    // MA 0x00086c50 MAMenuEndMission::ctor: no form, result text or list;
    // the controllers watched.
    MAMenuEndMission();
    // MA 0x00086c90 MAMenuEndMission::dtor, MA 0x00086d90 (deleting): the
    // form (with the components made in it).
    ~MAMenuEndMission() override;

    // MA 0x00086d10 MAMenuEndMission::Create (0x5c bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();

    // slot 0 MA 0x00086c40 MAMenuEndMission::GetRuntimeClass (descriptor 0x34ae54)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 8 MA 0x00086c80 MAMenuEndMission::GetDescription.
    const char* description() const override { return "End Mission Screen"; }
    // slot 11 MA 0x00086db0 MAMenuEndMission::OnAccept: GameOptions +0x86
    // set.
    void onAccept(engine::GoGuiComponent* component) override;
    // slot 13 MA 0x00087160 MAMenuEndMission::Open: the form for the end
    // reason (once; a Live session ended first), MAGoGuiDispatch::Open, the
    // scoreboard updated, the winner's line for a network game, the first
    // button focused, GameOptions +0x86 cleared.
    void open() override;

    engine::GoGuiForm* form() const { return m_form; }
    engine::GoGuiComponent* resultText() const { return m_resultText; }
    engine::GoGuiComponent* scoreboard() const { return m_scoreboard; }

private:
    // MA 0x00086dc0 MAMenuEndMission::BuildResultText: the winner's line
    // (text 0x7db7 with the player's name, or 0x7dc0 with the team's).
    void buildResultText();
    // MA 0x00086f60 (named maybe_MAMenuEndMission::Helper_86f60): in a
    // network game, the scoreboard list in the popup's body and the result
    // text (a button that answers Reject) above it.
    void buildScoreboard();
    // MA 0x00087100 (named maybe_MAMenuEndMission::Helper_87100): the
    // network game's popup (text 0x7d84, an OK legend, 400 high) with its
    // scoreboard, added to the screen.
    void buildNetworkPopup();

    engine::GoGuiForm* m_form = nullptr;             // +0x50, owned
    engine::GoGuiComponent* m_resultText = nullptr;  // +0x54, in the form
    engine::GoGuiComponent* m_scoreboard = nullptr;  // +0x58, in the form
};

} // namespace ma::game
