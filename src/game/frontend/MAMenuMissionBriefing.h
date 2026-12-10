#pragma once

// MAMenuMissionBriefing (RuntimeClass, parent MAGoGuiDispatch; vtable
// 0x2f0db0, 27 slots, 0x94 bytes, descriptor 0x34ae6c; frontend map 5):
// menus\MissionBriefing\MissionBriefing.ggf. It types the mission's
// objectives one after the other (text components with tab ids 2-6 for
// objectives 1-5, the description tab 6), shows each objective's picture
// (the image, tab 7) and plays the briefing voice (the MAComponentMsnSound);
// A skips to the end, then the d-pad picks an objective to look at again; B
// (or Back) goes back to the mission select. The front end's loop stops the
// voice when the game starts (onGameStart).
//
// Its texts are the mission's (text ids from GameOptions +0xa0: the title,
// then each objective's title and description).

#include "game/frontend/MAGoGuiDispatch.h"

#include <array>
#include <cstdint>
#include <memory>

namespace ma::game {

class MAMenuMissionBriefing : public MAGoGuiDispatch {
public:
    // How long the description stays after it is typed (0x002f0dac, 2.0f).
    static constexpr float kDescriptionHold = 2.0f;

    // MA 0x000872f0 MAMenuMissionBriefing::ctor: no form or components (the
    // description's slot, +0x6c, is left unset), one objective, the
    // background shown, the hold time 2 s.
    MAMenuMissionBriefing();
    // MA 0x00087250 MAMenuMissionBriefing::dtor, MA 0x00087350 (deleting):
    // the form.
    ~MAMenuMissionBriefing() override;

    // MA 0x000874d0 MAMenuMissionBriefing::Create (0x94 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();

    // slot 0 MA 0x00087240 MAMenuMissionBriefing::GetRuntimeClass (descriptor 0x34ae6c)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x00087860 MAMenuMissionBriefing::Update (assembly read).
    std::uint32_t update() override;
    // slot 8 MA 0x000872b0 MAMenuMissionBriefing::GetDescription.
    const char* description() const override { return "MechAssault Mission Briefing Menu"; }
    // slot 11 MA 0x00087830 MAMenuMissionBriefing::OnAccept: every
    // remaining objective finished at once; once all are, accepting means
    // leaving to the game (the voice is left playing).
    void onAccept(engine::GoGuiComponent* component) override;
    // slot 13 MA 0x00087710 MAMenuMissionBriefing::Open.
    void open() override;
    // slot 14 MA 0x00087560 MAMenuMissionBriefing::Close: the voice stopped
    // unless the briefing was accepted, then MAGoGuiDispatch::Close.
    void close() override;

    // MA 0x000872c0 (named maybe_MAMenuMissionBriefing::OnGameStart): the
    // briefing voice (0x00383910) stopped. The front end's loop calls it
    // when the game starts.
    static void onGameStart();
    // MA 0x000875f0 MAMenuMissionBriefing::ShowObjective(index): the
    // picture of objective `index` (0: the mission's) in the image.
    void showObjective(int index);

    int current() const { return m_current; }
    int selected() const { return m_selected; }
    int objectiveCount() const { return m_count; }
    float holdTime() const { return m_hold; }
    bool accepted() const { return m_accepted; }

private:
    // MA 0x00087370: the texts of the title, the objectives (hidden) and
    // the description.
    void setTexts();
    // MA 0x000873e0: one component sorted into its slot (by tab id and
    // class).
    void classify(engine::GoGuiComponent* component);
    // MA 0x00087530: classify over a subtree (the sibling's subtree first,
    // then down the children).
    void classifyTree(engine::DBNode* node);
    // MA 0x00087450 (named maybe_MAMenuMissionBriefing::IsVoiceDone;
    // assembly read): whether the current objective and the description are
    // typed and the hold time has run out.
    bool objectiveDone();
    // MA 0x000875a0: the voice played (the previous one stopped).
    void playVoice();
    // MA 0x000876a0: the current objective typed and its description set.
    void showCurrent();
    // MA 0x000877b0 (named maybe_MAMenuMissionBriefing::Finish): the current
    // objective finished and the next one shown; after the last, the title
    // is no longer a button, the description stays and the first button
    // takes the focus.
    void finishCurrent();

    // The text of a tab (1-6). OpenMA: null past tab 6, where the original
    // reads on into the following fields.
    engine::GoGuiComponent* text(int tab) const {
        return tab >= 0 && tab < static_cast<int>(m_texts.size()) ? m_texts[static_cast<std::size_t>(tab)]
                                                                  : nullptr;
    }

    engine::GoGuiForm* m_form = nullptr; // +0x50, owned
    // +0x54: the voice (MAComponentMsnSound); +0x58..+0x6c: the texts of
    // tabs 1-6 (index = tab id; index 0 is the voice's slot).
    engine::GoGuiComponent* m_voice = nullptr;
    std::array<engine::GoGuiComponent*, 7> m_texts{};
    engine::GoGuiComponent* m_image = nullptr; // +0x70 (tab 7)
    bool m_accepted = false;                   // +0x74
    int m_current = 0;                         // +0x78: the objective being typed (0 the title)
    int m_selected = 0;                        // +0x7c: the objective picked afterwards
    int m_count = 1;                           // +0x80
    bool m_voicePlayed = false;                // +0x84
    bool m_backPressed = false;                // +0x8c
    float m_hold = kDescriptionHold;           // +0x90
};

} // namespace ma::game
