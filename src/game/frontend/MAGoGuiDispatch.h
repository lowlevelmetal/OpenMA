#pragma once

// MAGoGuiDispatch (RuntimeClass, parent GoGuiDispatch; vtable 0x2f0bd8, 27
// slots, 0x50 bytes, descriptor 0x34ae38; frontend map 3.1-3.4, vtables map
// 6.3): the base of every MechAssault screen (menus, the HUD, the loading
// and attract screens). It adds the pad model to the engine's screen: the
// Start, Back, A and B buttons of the menu device (0x003838f8) with
// press/release edges, the D-pad's navigation with its auto-repeat, the idle
// timer of the attract mode, the controller-removed overlay, and the
// front-end background form.
//
// Each game frame the front end's loop calls process (slot 4): the
// controllers are checked, update (slot 5) turns the buttons into a command
// and updates the forms. Each drawn frame render (slot 6) draws the forms
// (PLAN 4.11: no call of a screen both updates and draws).
//
// Commands are those of GoGuiDispatch.h (engine::kCommand*) or a screen's
// class id; onActivate (slot 21) may also answer kActivateHandled.

#include "engine/gogui/GoGuiDispatch.h"
#include "engine/gogui/GoGuiPointer.h"
#include "game/frontend/FrontEnd.h"
#include "game/frontend/FrontEndTypes.h"
#include "input/Channels.h"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace ma::engine {
class GoGuiForm;
class GoGuiComponent;
} // namespace ma::engine

namespace ma::game {

class MAGoGuiDispatch : public engine::GoGuiDispatch {
public:
    // onActivate's answer for "handled here, stay on this screen" (-1).
    static constexpr std::uint32_t kActivateHandled = 0xffffffffu;
    // The idle time after which a screen that allows it starts the attract
    // mode (MA 0x00086ba0: 45000 ms).
    static constexpr std::uint32_t kAttractIdleMs = 45000;

    // MA 0x000863c0 MAGoGuiDispatch::ctor: not locked, no attract mode, the
    // face buttons accepted, no controller watch, the menu device reset on
    // Open, the back sound on, no controller-removed overlay; the button
    // handles bound to channel 0 of device 0 (bindMenuButtons rebinds them),
    // active port 0, the repeat timers 0, no overlay form.
    MAGoGuiDispatch();
    // MA 0x00086470 MAGoGuiDispatch::dtor, MA 0x000868b0 (deleting): the
    // base's. OpenMA also destroys a controller-removed form still up (the
    // original leaves it; Close dismisses it first).
    ~MAGoGuiDispatch() override;

    // MA 0x00086850 MAGoGuiDispatch::Create (the class's factory, 0x50 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003838f0).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x00086210 MAGoGuiDispatch::GetRuntimeClass (descriptor 0x34ae38)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 MA 0x00086270 MAGoGuiDispatch::Process: checkControllers (slot
    // 19), then update (slot 5); while the controller-removed overlay is up
    // its form is updated (slot 15) and only Game (4) gets through.
    std::uint32_t process() override;
    // slot 5 MA 0x00086ba0 MAGoGuiDispatch::Update: with the overlay up,
    // handleControllerRemoved; else the attract mode's idle test (the class
    // id of MAGenericLoadingScreen, the idle time cleared), then, unless
    // locked, processButtons (slot 24; a command is returned after the
    // forms' update) and handleNavigation (slot 25). Then the forms
    // (GoGuiDispatch::Update); 0 while the overlay was or is up, and 0 for a
    // Reject that canGoBack (slot 20) refuses.
    std::uint32_t update() override;
    // slot 6 MA 0x00086480 MAGoGuiDispatch::Render: GoGuiDispatch::Render,
    // then the controller-removed form (slot 16) while it is up.
    void render() override;
    // slot 8 MA 0x00086460 MAGoGuiDispatch::GetDescription.
    const char* description() const override { return "Mech Assault Base Dispatch"; }
    // slot 13 MA 0x00086960 MAGoGuiDispatch::Open: the menu device back to
    // any pad (when +0x24), the buttons bound (slot 26), the idle time
    // restarted, the background form loaded once (when this screen shows it)
    // and taken off the list, every form's tree initialised, nothing pressed.
    void open() override;
    // slot 14 MA 0x000864e0 MAGoGuiDispatch::Close: the controller-removed
    // overlay dismissed (when up and there is a monitor), every form's tree
    // released.
    void close() override;
    // slot 15 MA 0x00086550 MAGoGuiDispatch::UpdateForm: an enabled form's
    // update (its slot 9) answer.
    std::uint32_t updateForm(engine::GoGuiForm* form) override;
    // slot 16 MA 0x00086570 MAGoGuiDispatch::RenderForm: a visible form
    // drawn (its slot 10) between preRenderForm and postRenderForm.
    void renderForm(engine::GoGuiForm* form) override;
    // slot 18 (+0x48): OnHighlight(component, on), MA 0x00011b40 (a no-op):
    // a button pressed (on) and let go (off).
    virtual void onHighlight(engine::GoGuiComponent* /*component*/, bool /*on*/) {}
    // slot 19 (+0x4c) MA 0x000862b0 MAGoGuiDispatch::CheckControllers: when
    // watching and the overlay is not up, the overlay goes up (and the
    // monitor checks the local players' pads, 0x0038495d = 0) at the first
    // local player whose pad is gone.
    virtual void checkControllers();
    // slot 20 (+0x50): CanGoBack, MA 0x00011690 `return true`.
    virtual bool canGoBack() { return true; }
    // slot 21 (+0x54): OnActivate(component) -> command, MA 0x001a9f80
    // `return 0` (the button's own command is used).
    virtual std::uint32_t onActivate(engine::GoGuiComponent* /*component*/) { return engine::kCommandNone; }
    // slots 22 and 23 (+0x58, +0x5c): Pre- and PostRenderForm(form), MA
    // 0x00011b30 (no-ops).
    virtual void preRenderForm(engine::GoGuiForm* /*form*/) {}
    virtual void postRenderForm(engine::GoGuiForm* /*form*/) {}
    // slot 24 (+0x60) MA 0x000869f0 MAGoGuiDispatch::ProcessButtons.
    virtual std::uint32_t processButtons();
    // slot 25 (+0x64) MA 0x000865a0 MAGoGui::HandleNavigation.
    virtual void handleNavigation();
    // slot 26 (+0x68) MA 0x00086220 (named MAGoGuiDispatch::ResetInputRepeat;
    // OpenMA: BindMenuButtons): Start, Back, B and A of the menu device bound
    // to the four handles.
    virtual void bindMenuButtons();

    // --- OpenMA: the mouse (engine/gogui/GoGuiPointer.h) -------------------------------------
    // The original's menus read only the pads; OpenMA's pointer works every
    // screen's buttons as the pads do, through the same paths, so a click
    // does what A does and the screens need nothing of their own:
    //   * moving over a button focuses it (setFocus, FE_MoveHighlight), as
    //     moving over what the screen maps to one (pointerFocusAt) does;
    //   * a left click on a button presses it (setPressed, onHighlight) and
    //     its release over it activates it as A's release does; on a user
    //     slider it sets the value under the pointer (dragging moves it); on
    //     a horizontal barrel it selects the next item; on a barrel's or a
    //     slider's arrow it steps the linked one that way;
    //   * a click on the A legend (the button_a sprite and its text) is A on
    //     the focused button, on the B legend or a right click is B;
    //   * the wheel over the focused barrel or slider steps it; elsewhere it
    //     moves the focus up or down (navigatePointer).
    // Nothing of it runs while the input is locked or the controller-removed
    // overlay is up, nor on a screen that does not take the pointer.

    // Whether this screen takes the pointer (the HUD does not: there the
    // mouse aims and fires).
    virtual bool takesPointer() const { return true; }
    // The pointer's part of a game frame (update calls it after the pads'
    // buttons and navigation, unless they answered a command): a command as
    // processButtons answers one, or 0.
    virtual std::uint32_t processPointer(const engine::PointerFrame& pointer);
    // The wheel away from a barrel or slider: the focus one button up (-1)
    // or down (+1), as the d-pad moves it.
    virtual void navigatePointer(int step);
    // Where no button is under the pointer: the button the screen focuses
    // when the pointer moves or clicks there (OpenMA's option screens: a
    // row's label focuses its barrel, slider or cell), null for none. A
    // click there only focuses it.
    virtual engine::GoGuiComponent* pointerFocusAt(const Vec2& /*point*/) const { return nullptr; }
    // A's release on the pressed button (ProcessButtons' activation, MA
    // 0x000869f0): its command, or 0 when it stays on this screen.
    std::uint32_t activatePressed();
    // The pointer's back (a right click, the B legend), as B's release in
    // ProcessButtons (MA 0x000869f0): Reject when the screen can go back and
    // the back stack has a screen, else 0 (processButtons keeps the
    // original's own, which also stops there when the screen cannot go back).
    std::uint32_t requestBack();
    // What the last game frame took from the pointer.
    const engine::PointerFrame& pointerFrame() const { return m_pointerFrame; }

    // MA 0x000867a0 MAGoGuiDispatch::LoadForm: a form loaded from the file
    // (ObjectDB::LoadFile), its root set, added to this screen and the idle
    // time restarted; null (the form destroyed) when the file gives nothing.
    // The caller owns the form.
    engine::GoGuiForm* loadForm(std::string_view path);
    // MA 0x00086330 (named MAGoGuiDispatch::RenderFEBackground): the
    // background form's UpdateForm (slot 15) when this screen shows it. The
    // modal message box calls it in its update half.
    void updateBackgroundForm();
    // MA 0x00086300 (named maybe_MAGoGuiDispatch::RenderControllerRemoved):
    // the controller-removed form drawn (slot 16) while it is up.
    void renderControllerRemoved();
    // MA 0x00086320: whether the controller-removed overlay is up (+0x26).
    bool controllerRemovedShown() const { return m_controllerRemoved; }
    // MA 0x000868d0 MAGoGuiDispatch::HandleControllerRemoved: with a
    // monitor, the overlay's form loaded (once) and handed to the monitor
    // when it has none; dismissed when the monitor says the pads are back.
    void handleControllerRemoved();
    // MA 0x000864a0 MAGoGuiDispatch::DismissControllerRemoved.
    void dismissControllerRemoved();

    // MA 0x00086350 MAGoGuiDispatch::GetControllerMonitor: the process's
    // monitor (0x00383900), made at the first call.
    static ControllerMonitor* controllerMonitor();
    // MA 0x00086150 MAGoGuiDispatch::ShowPopup(bodyId, headingId, buttons,
    // style, dim): MAFrontEnd::CreatePopupForm with the texts of the ids (0
    // for none).
    static engine::GoGuiForm* showPopup(std::uint32_t bodyId, std::uint32_t headingId, std::uint32_t buttons,
                                        const PopupStyle* style, bool dim);
    // MA 0x000861a0 MAGoGuiDispatch::MessageBox(owner, bodyId, headingId,
    // ...): MAFrontEnd::RunModalMessageBox with the texts of the ids.
    static std::uint32_t messageBox(engine::GoGuiDispatch* owner, std::uint32_t bodyId,
                                    std::uint32_t headingId, std::uint32_t buttons, const PopupStyle* style,
                                    ModalCallback callback, std::uintptr_t callbackArg, bool dim, int port);

    // The menu device (0x003838f8): 0 any pad, 1-4 a port.
    static int menuDevice();
    static void setMenuDevice(int device);
    // The attract mode's last input time (0x003838f4, game ms).
    static std::uint32_t lastInputTime();
    static void setLastInputTime(std::uint32_t ms);
    // 0x0038495d: the controller monitor watches the active ports (true) or
    // the local players' pads (false, set by checkControllers); the flag is
    // the monitor's (ControllerMonitor::networkCheck, unit G34).
    static bool monitorWatchesPorts();
    static void setMonitorWatchesPorts(bool on);

    bool inputLocked() const { return m_inputLocked; }
    void setInputLocked(bool on) { m_inputLocked = on; }
    bool attractEnabled() const { return m_attractEnabled; }
    void setAttractEnabled(bool on) { m_attractEnabled = on; }
    bool faceButtons() const { return m_faceButtons; }
    void setFaceButtons(bool on) { m_faceButtons = on; }
    bool watchControllers() const { return m_watchControllers; }
    void setWatchControllers(bool on) { m_watchControllers = on; }
    bool resetDeviceOnOpen() const { return m_resetDeviceOnOpen; }
    void setResetDeviceOnOpen(bool on) { m_resetDeviceOnOpen = on; }
    bool backSound() const { return m_backSound; }
    void setBackSound(bool on) { m_backSound = on; }
    // The port (1-4) that last activated a button, 0 for none (+0x38).
    int activePort() const { return m_activePort; }
    engine::GoGuiForm* controllerRemovedForm() const { return m_controllerRemovedForm; }

protected:
    bool m_inputLocked = false;                           // +0x20: no buttons or navigation
    bool m_attractEnabled = false;                        // +0x21: the idle timeout starts the attract mode
    bool m_faceButtons = true;                            // +0x22: A and B act as well as Start and Back
    bool m_watchControllers = false;                      // +0x23: checkControllers raises the overlay
    bool m_resetDeviceOnOpen = true;                      // +0x24: Open makes any pad the menu device
    bool m_backSound = true;                              // +0x25: "FE_Back" on B or Back
    bool m_controllerRemoved = false;                     // +0x26: the controller-removed overlay is up
    const input::ChannelState* m_start;                   // +0x28 (channel 4)
    const input::ChannelState* m_back;                    // +0x2c (channel 5)
    const input::ChannelState* m_a;                       // +0x30 (channel 8)
    const input::ChannelState* m_b;                       // +0x34 (channel 9)
    int m_activePort = 0;                                 // +0x38
    input::MenuRepeat m_repeatUp;                         // +0x3c
    input::MenuRepeat m_repeatDown;                       // +0x40
    input::MenuRepeat m_repeatLeft;                       // +0x44
    input::MenuRepeat m_repeatRight;                      // +0x48
    engine::GoGuiForm* m_controllerRemovedForm = nullptr; // +0x4c, owned

    // OpenMA: the pointer (not in the original's object).
    engine::PointerFrame m_pointerFrame;                // taken by this game frame's process
    engine::GoGuiComponent* m_pointerPressed = nullptr; // the button a left click pressed
    engine::GoGuiComponent* m_pointerSlider = nullptr;  // the slider being dragged
    engine::GoGuiComponent* m_pointerLegend = nullptr;  // the legend a left click went down on
};

} // namespace ma::game
