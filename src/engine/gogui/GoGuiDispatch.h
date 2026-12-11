#pragma once

// GoGuiDispatch (RuntimeClass, parent RuntimeObj; vtable 0x2ed078, 18 slots,
// 0x20 bytes; frontend map 3.1-3.3, vtables map 6.3): one screen of the
// front end or the HUD. MAGoGuiDispatch (unit G32, 27 slots) and every menu
// screen derive from it; the GoGuiManager (GoGuiManager.h) makes them by
// class id and switches between them.
//
// A dispatch lists the forms it shows (GoGuiForm, not owned), the focused
// component and the pressed one. Each game frame the manager's owner calls
// process (slot 4), which updates the forms and returns a command; each
// drawn frame render (slot 6) draws them. A command is one of the GoGui
// system commands (kCommand*) or the class id of the dispatch to switch to.
//
// A shared form drawn under every screen that asks for it (+0x1c) lives in
// the global 0x003684f0 ("background form"; MAGoGuiDispatch loads it).

#include "core/Vector.h"
#include "engine/core/RuntimeObj.h"

#include <cstdint>
#include <functional>
#include <memory>
#include <string_view>
#include <vector>

namespace ma::engine {

class GoGuiComponent;
class GoGuiForm;
class GoGuiManager;

// The GoGui system commands (MA 0x000693c0 GoGuiDispatch::EnumSystemCommands
// names them); any other command is a dispatch class id.
inline constexpr std::uint32_t kCommandNone = 0;
inline constexpr std::uint32_t kCommandAccept = 1;
inline constexpr std::uint32_t kCommandReject = 2; // back
inline constexpr std::uint32_t kCommandSelect = 3;
inline constexpr std::uint32_t kCommandGame = 4; // leave the front end, start the level
inline constexpr std::uint32_t kCommandFrontEnd = 5;
inline constexpr std::uint32_t kCommandCloseForm = 6;

class GoGuiDispatch : public RuntimeObj {
public:
    // A choice of the editor's command lists: its name and value.
    using ChoiceFn = std::function<void(std::string_view name, std::uint32_t value)>;

    // MA 0x00069240 GoGuiDispatch::ctor (and the inlined copy in
    // MA 0x000692d0): no forms, no focus, nothing pressed, no manager, no
    // background form, kept on the back stack.
    GoGuiDispatch();
    // MA 0x00069280 GoGuiDispatch::dtor and MA 0x00069310 (deleting): the
    // form list emptied (the forms are not destroyed), focus and pressed
    // cleared.
    ~GoGuiDispatch() override;

    // MA 0x000692d0 GoGuiDispatch::Create (the class's factory).
    static std::unique_ptr<RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003684ec).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x00068cb0 GoGuiDispatch::GetRuntimeClass (descriptor 0x346538)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x00068cd0 GoGuiDispatch::Process: a jump to update
    // (slot 5). Game frames.
    virtual std::uint32_t process();
    // slot 5 (+0x14) MA 0x00068e30 GoGuiDispatch::Update: updateForm (slot
    // 15) on the background form when this screen shows it (its answer
    // ignored), then on each form in order; the first non-zero answer is
    // returned, else 0.
    virtual std::uint32_t update();
    // slot 6 (+0x18) MA 0x00068cc0 GoGuiDispatch::Render: a jump to
    // renderUnderlay (slot 7). Drawn frames.
    virtual void render();
    // slot 7 (+0x1c) MA 0x00068df0 GoGuiDispatch::RenderUnderlay: renderForm
    // (slot 16) on the background form when this screen shows it, then on
    // each form in order.
    virtual void renderUnderlay();
    // slot 8 (+0x20) MA 0x00068dc0 GoGuiDispatch::GetDescription.
    virtual const char* description() const { return "Generic Dispatch"; }
    // slot 9 (+0x24): NotifyCommand(kind, component), MA 0x00011b40 (a no-op
    // in every class).
    virtual void notifyCommand(std::uint32_t /*kind*/, GoGuiComponent* /*component*/) {}
    // slot 10 (+0x28): OnNavigate(direction, flag), MA 0x00011b40 (a no-op in
    // every class).
    virtual void onNavigate(const Vec3* /*direction*/, std::uint32_t /*flag*/) {}
    // slot 11 (+0x2c): OnAccept(component), MA 0x00011b30 (a no-op; 13 screens
    // override it).
    virtual void onAccept(GoGuiComponent* /*component*/) {}
    // slot 12 (+0x30): OnFocusChanged(from, to), MA 0x00011b40 (a no-op in
    // every class); setFocus calls it.
    virtual void onFocusChanged(GoGuiComponent* /*from*/, GoGuiComponent* /*to*/) {}
    // slot 13 (+0x34): Open, MA 0x000117e0 (a no-op): the manager switched
    // to this screen.
    virtual void open() {}
    // slot 14 (+0x38): Close, MA 0x000117e0 (a no-op): it switched away.
    virtual void close() {}
    // slot 15 (+0x3c): UpdateForm(form) -> command, MA 0x001a9f80 `return 0`.
    virtual std::uint32_t updateForm(GoGuiForm* /*form*/) { return kCommandNone; }
    // slot 16 (+0x40): RenderForm(form), MA 0x00011b30 (a no-op).
    virtual void renderForm(GoGuiForm* /*form*/) {}
    // slot 17 (+0x44) MA 0x00069270 GoGuiDispatch::KeepOnBackStack (named
    // FreeOnClose before): whether the manager pushes this screen's class id
    // on its back stack when it switches away from it (+0x1d).
    virtual bool keepOnBackStack() const { return m_keepOnBackStack; }

    // MA 0x00068ce0 GoGuiDispatch::SetFocus: for the focused component
    // itself, only makes it focused again (state 3) when it is not; for
    // another one, the old focus becomes normal (state 1) and hears
    // onUnfocus(arg), the new one (when any) becomes focused and hears
    // onFocus(arg), then onFocusChanged(old, new) (slot 12) and the focus
    // moves.
    void setFocus(GoGuiComponent* component, int arg);
    // MA 0x00068d50 GoGuiDispatch::ClearPressed: the pressed component (when
    // any) goes back to focused when it has the focus, else to normal; none
    // pressed.
    void clearPressed();
    // MA 0x00068d80 GoGuiDispatch::SetPressed: when nothing is pressed, the
    // component takes the focus (setFocus with 0), becomes pressed (state 2)
    // and true; otherwise false.
    bool setPressed(GoGuiComponent* component);
    // MA 0x00068e70 GoGuiDispatch::FocusFirstComponent: the first form (in
    // order) that is visible and enabled and whose first button in tab order
    // (GoGuiForm::findFirstButton) is visible, a button and not disabled
    // gives the focus to it (setFocus with 0): true; false when none.
    bool focusFirstComponent();
    // MA 0x00068ee0 GoGuiDispatch::FindComponentInDirection (assembly read):
    // each visible, enabled form searched in order
    // (GoGuiForm::findComponentInDirection). The first hit is taken with its
    // distance to `from`; a later form's hit replaces it when nearer to the
    // hit kept. The distances are SqrtClamped(float((dz*dz + dy*dy) +
    // dx*dx)) of two centres (slot 16), read after both calls: the centre is
    // one vector shared by all components (GoGuiComponent::center), so the
    // offsets are 0, every distance is 0, and the first form with a hit wins.
    GoGuiComponent* findComponentInDirection(GoGuiComponent* from, const Vec3& direction);
    // MA 0x00069330 GoGuiDispatch::AddForm (named AttachForm before): the
    // form's dispatch set to this one and the form appended; returns it (null
    // for null).
    GoGuiForm* addForm(GoGuiForm* form);
    // MA 0x00069020 GoGuiDispatch::RemoveForm (named AddForm before): the
    // form off the list (the first entry), the others keeping their order;
    // the focus and the form's dispatch stay.
    void removeForm(GoGuiForm* form);
    // MA 0x00069070 GoGuiDispatch::RemoveAllForms: the list emptied, no
    // focus, nothing pressed.
    void removeAllForms();

    // OpenMA (the mouse, GoGuiPointer.h): every component under `point` (the
    // 640x480 screen) that this screen draws, in drawing order: the
    // background form's when this screen shows it, then each visible form's
    // in order, pre-order, a component only while it and every ancestor are
    // visible (GoGuiComponent::hitTest). The last one is drawn on top.
    std::vector<GoGuiComponent*> componentsAt(const Vec2& point) const;
    // OpenMA: the topmost button under `point` that the d-pad could move to:
    // a button of a visible, enabled listed form, visible and enabled and
    // not disabled; null when none.
    GoGuiComponent* buttonAt(const Vec2& point) const;

    // MA 0x000693c0 GoGuiDispatch::EnumSystemCommands: the command choices
    // of the editor, "(None)" 0, "<Accept>" 1, "<Reject>" 2, "<Select>" 3,
    // "<Game>" 4, "<Front End>" 5, "<Close Form>" 6 (the builder's slot 2).
    static void enumSystemCommands(const ChoiceFn& choice);
    // MA 0x00069440 GoGuiDispatch::EnumDispatchClasses: every RuntimeClass,
    // newest registered first, that derives from GoGuiDispatch (not
    // GoGuiDispatch itself), as (its description (slot 8), its class id).
    // The original makes an object of every class to ask (and frees it
    // without destroying it); OpenMA asks the classes whose factory is
    // ported and destroys the objects.
    static void enumDispatchClasses(const ChoiceFn& choice);

    // The background form (0x003684f0), owned. MAGoGuiDispatch sets it.
    static GoGuiForm* backgroundForm();
    static void setBackgroundForm(GoGuiForm* form);
    // MA 0x00068dd0: the background form destroyed (its deleting
    // destructor), none afterwards.
    static void destroyBackgroundForm();

    const std::vector<GoGuiForm*>& forms() const { return m_forms; }
    GoGuiComponent* focus() const { return m_focus; }
    GoGuiComponent* pressed() const { return m_pressed; }
    GoGuiManager* manager() const { return m_manager; }
    void setManager(GoGuiManager* manager) { m_manager = manager; }
    bool showsBackground() const { return m_showBackground; }
    void setShowsBackground(bool on) { m_showBackground = on; }
    void setKeepOnBackStack(bool on) { m_keepOnBackStack = on; }

protected:
    std::vector<GoGuiForm*> m_forms;     // +0x04..+0x0c
    GoGuiComponent* m_focus = nullptr;   // +0x10
    GoGuiComponent* m_pressed = nullptr; // +0x14
    GoGuiManager* m_manager = nullptr;   // +0x18, set by GoGuiManager::findOrCreateDispatch
    bool m_showBackground = false;       // +0x1c, the background form is updated and drawn first
    bool m_keepOnBackStack = true;       // +0x1d
};

} // namespace ma::engine
