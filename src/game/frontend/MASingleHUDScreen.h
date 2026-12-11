#pragma once

// MASingleHUDScreen (RuntimeClass, parent MAGoGuiDispatch; vtables 0x2f0778
// (28 slots) and 0x2f0768 at +0x50, 0xb4 bytes, descriptor 0x34adec;
// frontend map 8.1): the in-game HUD as a screen. It loads
// Menus\HUD\singlehud.ggf (multihud.ggf with two or more local players),
// the objectives overlay (Menus\Objectives\Objectives.ggf, whose text shows
// each new objective and the queued mission messages, then fades), a clock
// text, and in a network game the scoreboard popup, the wait list
// (menus\multi\multi_wait.ggf) and the time limit's voice-overs. START on a
// local player's pad answers MAMenuPause. A message form (slot 27) can be
// laid over it, modal or not.
//
// Its secondary interface at +0x50 is the World's HUD hook (HudHook,
// World+0x4c, set while the screen is open).
//
// It is input locked (no menu buttons or navigation) and watches the
// controllers. Frame rate (PLAN 4.11): update in game frames, the underlay
// (the popups, the Live icon) in drawn frames.

#include "game/frontend/MAGoGuiDispatch.h"
#include "game/world/World.h"

#include <cstdint>
#include <list>
#include <memory>
#include <string>
#include <vector>

namespace ma::engine {
class MoeEntity;
class mgTexture;
} // namespace ma::engine

namespace ma::game {

class MASingleHUDScreen : public MAGoGuiDispatch, public HudHook {
public:
    // The clock value of a single-player game (0x0034c3e4, -1.0f): no clock.
    static constexpr float kNoClock = -1.0f;

    // MA 0x00083290 MASingleHUDScreen::ctor: nothing loaded, no objective
    // shown (-1), no message, START and A of any pad bound, input locked,
    // the controllers watched.
    MASingleHUDScreen();
    // MA 0x000833e0 MASingleHUDScreen::dtor, MA 0x00083840 (deleting) and the
    // secondary interface's thunk MA 0x000833d0: MAGoGuiDispatch::Close, the
    // Live icon released, the forms destroyed, the messages dropped.
    ~MASingleHUDScreen() override;

    // MA 0x000837e0 MASingleHUDScreen::Create (0xb4 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    static std::uint32_t staticClassId();

    // slot 0 MA 0x00082c20 MASingleHUDScreen::GetRuntimeClass (descriptor 0x34adec)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 5 MA 0x00084510 MASingleHUDScreen::Update (assembly read).
    std::uint32_t update() override;
    // OpenMA: the HUD takes no pointer (the mouse aims and fires there).
    bool takesPointer() const override { return false; }
    // slot 7 MA 0x00083020 MASingleHUDScreen::RenderUnderlay (assembly
    // read): the forms, then the scoreboard popup (a network game, while the
    // World's frame byte +0x41 is set), the status popup, the message form,
    // the wait form while the start wait is on, and the Live icon at the
    // top right.
    void renderUnderlay() override;
    // slot 8 MA 0x000833c0 MASingleHUDScreen::GetDescription.
    const char* description() const override { return "Mech Assault HUD (Single Player)"; }
    // slot 13 MA 0x000839b0 MASingleHUDScreen::Open.
    void open() override;
    // slot 14 MA 0x000831d0 MASingleHUDScreen::Close: the World's HUD hook
    // cleared and the queued messages dropped (MAGoGuiDispatch::Close is not
    // called).
    void close() override;
    // slot 27 (+0x6c) MA 0x00083140 (named MASingleHUDScreen::Slot27;
    // OpenMA: SetMessageForm): a message form laid over the HUD (the
    // previous one destroyed); a modal one is dismissed by A or START.
    virtual void setMessageForm(engine::GoGuiForm* form, bool modal);

    // HudHook slot 1, MA 0x00082d90: the HUD form shown or hidden
    // (GoGuiForm::SetVisible).
    void setVisible(bool visible) override;
    // HudHook slot 2, MA 0x00083010: whether the HUD form is shown.
    bool isVisible() const override;

    // MA 0x00082e20 (named MASingleHUDScreen::Helper_82e20): the HUD holds
    // the game paused (a modal message or the controller-removed overlay).
    // GameSession's HUD pass (MA 0x00012600) asks it.
    bool holdsPause() const;
    // MA 0x00082da0 MASingleHUDScreen::SetTimerText (assembly read): below 0
    // (ordered) the clock is empty; else "%02d:%02d" of ftol(seconds).
    void setTimerText(float seconds);
    // MA 0x00083860 (unnamed; OpenMA: QueueMessage): a copy of a mission
    // message (to its NUL) queued for the objectives text (App's
    // ForwardToHudScreen, MA 0x000124e0). The original takes a second
    // argument, the message's seconds (RET 8), and does not read it.
    void queueMessage(std::u16string_view message);

    // MA 0x00082c30 MASingleHUDScreen::BuildScoreboard(list, gameType): the
    // scoreboard's columns and headers for the game type.
    static void buildScoreboard(engine::GoGuiComponent* list, int gameType);
    // MA 0x000840e0 MASingleHUDScreen::UpdateScoreboard(list, gameType): in a
    // network game, the rows: the teams (territories), or the players (and
    // team rows in a team game) sorted by the game type's statistics.
    static void updateScoreboard(engine::GoGuiComponent* list, int gameType);
    // MA 0x00082fb0 (named maybe_MASingleHUDScreen::UpdateWaitList): in a
    // network game, the players still joining; none left ends the start
    // wait (pause request 2).
    static void updateWaitList(engine::GoGuiComponent* list);

    // 0x003841a4: the port (0-3) whose START paused the game.
    static int pausingPort();
    // 0x0038385c: GameSession's pause request (1 the start wait, 2 its end),
    // which the HUD sets.
    static int pauseRequest();
    static void setPauseRequest(int request);

    engine::GoGuiForm* hudForm() const { return m_hudForm; }
    engine::GoGuiForm* messageForm() const { return m_messageForm; }
    engine::GoGuiForm* objectivesForm() const { return m_objectivesForm; }
    engine::GoGuiComponent* objectiveText() const { return m_objectiveText; }
    engine::GoGuiComponent* clockText() const { return m_clockText; }
    float objectiveAlpha() const { return m_objectiveAlpha; }
    const std::list<std::u16string>& messages() const { return m_messages; }

private:
    // MA 0x000834e0 (named maybe_MASingleHUDScreen::Helper_834e0; OpenMA:
    // UpdateObjectiveText; assembly read): the objectives text shows the
    // next queued message or the current objective's title, holds it once
    // typed (5 s, less with a long queue), then fades it out.
    void updateObjectiveText();

protected:
    bool m_said5Minutes = false;                       // +0x54
    bool m_said1Minute = false;                        // +0x55
    bool m_said30Seconds = false;                      // +0x56
    engine::GoGuiForm* m_hudForm = nullptr;            // +0x58, owned
    engine::GoGuiForm* m_messageForm = nullptr;        // +0x5c, owned
    engine::GoGuiForm* m_objectivesForm = nullptr;     // +0x60, owned
    engine::GoGuiComponent* m_objectiveText = nullptr; // +0x64
    int m_objectiveShown = -1;                         // +0x68
    float m_objectiveAlpha = 0.0f;                     // +0x6c
    engine::GoGuiForm* m_waitForm = nullptr;           // +0x70, owned
    engine::GoGuiForm* m_scorePopup = nullptr;         // +0x74, owned
    engine::GoGuiComponent* m_scoreboard = nullptr;    // +0x78, in the popup
    engine::GoGuiComponent* m_waitList = nullptr;      // +0x7c, in the wait form
    engine::GoGuiForm* m_statusPopup = nullptr;        // +0x80, owned
    engine::GoGuiComponent* m_statusText = nullptr;    // +0x84, in the status popup
    bool m_statusShown = false;                        // +0x88
    std::uint32_t m_statusHideTick = 0;                // +0x8c (GetTickCount)
    engine::GoGuiComponent* m_clockText = nullptr;     // +0x90, in the HUD form
    engine::mgTexture* m_liveIcon = nullptr;           // +0x94, held
    std::uint32_t m_unknown98 = 0;                     // +0x98, set 0 by the constructor; nothing reads it
    bool m_unknown9c = true;                           // +0x9c, set 1 by the constructor; nothing reads it
    const input::ChannelState* m_startAny;             // +0xa0 (START of any pad)
    const input::ChannelState* m_aAny;                 // +0xa4 (A of any pad)
    bool m_messageAPressed = false;                    // +0xa8
    bool m_messageStartPressed = false;                // +0xa9
    std::list<std::u16string> m_messages;              // +0xac
    bool m_messageModal = false;                       // +0xb0
};

} // namespace ma::game
