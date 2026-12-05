#pragma once

// GoGuiComponent (RuntimeClass, parent DBNode; vtable 0x2ed330, 22 slots,
// 0x94 bytes; frontend map 3.1, vtables map 6.2, objects map Appendix B): a
// widget of a GoGui form (.ggf). The components of a form are the nodes of
// its database (GoGuiForm, a DBNodeDB) and form one tree under the form's
// root component (GoGuiRootComponent); the MA component classes (unit G34
// and after) derive from it.
//
// A component has a rectangle in the 640x480 screen ("Viewport", integers),
// a state (normal, pressed, focused, disabled) the dispatch's focus and
// buttons drive, a flag word (visible, enabled, button), a tab id (the order
// the first focus follows), a ref id (what the screens look components up
// by), the command its button activates and a list of listeners: other
// components that are told when it gains or loses the focus and when its
// state changes.
//
// The editor's attribute interface (the secondary vtable at +0xc:
// DeclareAttributes MA 0x00069850, SetAttribute MA 0x0006a4a0, GetAttribute
// MA 0x0006a690) is not ported (PLAN 4.6), nor the destructor-only interface
// at +0x10 (its thunks MA 0x00069c60 and MA 0x00069c70).
//
// Frame rate (PLAN 4.11): update (slot 14) runs in game frames and render
// (slot 13) in drawn frames; the base class keeps them apart already.

#include "core/Vector.h"
#include "engine/core/DBNode.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace ma::engine {

class GoGuiForm;

// A rectangle of the 640x480 screen in whole pixels.
struct GoGuiRect {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;
};

class GoGuiComponent : public DBNode {
public:
    // The states (+0x48) the dispatch's focus and buttons set
    // (MA 0x00068ce0, MA 0x00068d50, MA 0x00068d80). 4 is never set here.
    static constexpr std::int32_t kStateNormal = 1;
    static constexpr std::int32_t kStatePressed = 2;
    static constexpr std::int32_t kStateFocused = 3;
    static constexpr std::int32_t kStateDisabled = 5; // the navigation skips it

    // The flag word (+0x70).
    static constexpr std::uint32_t kVisible = 0x2; // drawn; the children are drawn only when set
    static constexpr std::uint32_t kEnabled = 0x4; // updated; the children are updated only when set
    static constexpr std::uint32_t kFlag8 =
        0x8; // set by the constructor, cleared by the root's; meaning unknown
    static constexpr std::uint32_t kShowHandles = 0x10; // the editor's resize handles take hits (hitTest)
    static constexpr std::uint32_t kButton = 0x20;      // "IsButton": takes the focus, activates a command
    // MA 0x00069bb0: the constructor's word.
    static constexpr std::uint32_t kInitialFlags = 0x1e;

    // DBNode flag (+0x34) the constructor sets and GoGuiRootComponent's
    // clears; nothing in this unit reads it.
    static constexpr std::uint32_t kNodeFlag10 = 0x10;

    // The hit test's answers (slot 12): outside, inside, or one of the
    // editor's eight resize handles (2 top left, then clockwise to 9 left).
    static constexpr int kHitNone = 0;
    static constexpr int kHitInside = 1;
    static constexpr int kHandleTopLeft = 2;
    static constexpr int kHandleLeft = 9;

    // MA 0x00069bb0 GoGuiComponent::ctor: state normal, position (0, 0, 0),
    // viewport (0, 0) 128 x 128, tab and ref ids 0, flags 0x1e, handle size
    // 4, not frozen, no command, no listeners; DBNode flag 0x10 set.
    GoGuiComponent();
    // MA 0x00069c80 GoGuiComponent::dtor and MA 0x00069d50 (deleting): the
    // listener list freed, then the DBNode part.
    ~GoGuiComponent() override;

    // MA 0x00069cf0 GoGuiComponent::Create (the class's factory).
    static std::unique_ptr<RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003684f8).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000693a0 GoGuiComponent::GetRuntimeClass (descriptor 0x346550)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x0006aa10 GoGuiComponent::LoadProperties.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x00069dd0 GoGuiComponent::SaveProperties.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000693b0 GoGuiComponent::Initialize: the state
    // back to normal (directly, no notification); true.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x00069b70 GoGuiComponent::Release: the listener
    // list emptied.
    void release() override;
    // slot 8 (+0x20) MA 0x00069c40 GoGuiComponent::GetTypeName.
    const char* typeDescription() const override { return "Generic Component"; }
    // slot 9 (+0x24) MA 0x00069b00 GoGuiComponent::SetOwnerForm: the owner
    // (+0x44, DBNode's) and the form (+0x80) are the same database; a GoGui
    // component's database is always a GoGuiForm.
    void setOwner(DBNodeDB* owner) override;
    // slots 10 and 11 (+0x28, +0x2c): DBNode's (MA 0x00071750, true).
    // slot 12 (+0x30) MA 0x00069720 GoGuiComponent::HitTest: kHitNone when
    // not visible; with `editMode` on a form showing its edit handles and a
    // component showing them, the first handle (2 to 9) whose rectangle
    // holds the point; then kHitInside when the viewport holds it. A
    // rectangle holds (x, y) when left <= x < left + width and top <= y <
    // top + height, compared with the float point (NaN holds nothing).
    virtual int hitTest(const Vec2& point, bool editMode) const;
    // slot 13 (+0x34): Render, MA 0x00011690 `return true` (the MA
    // components draw here; drawn frames only).
    virtual bool render() { return true; }
    // slot 14 (+0x38): Update, MA 0x00011690 `return true` (game frames).
    virtual bool update() { return true; }
    // slot 15 (+0x3c) MA 0x00069c50 GoGuiComponent::GetHelpText.
    virtual const char* helpText() const { return "No description is available"; }
    // slot 16 (+0x40) MA 0x000699f0 GoGuiComponent::GetCenter: the
    // viewport's centre (x + width * 0.5, y + height * 0.5, 0) written into
    // ONE vector shared by every component (the function's static at
    // 0x00368500), which is returned. Two calls in a row therefore give the
    // same vector, holding the second component's centre; the dispatch's
    // direction search depends on that (GoGuiDispatch.h).
    virtual const Vec3& center() const;
    // slot 17 (+0x44) MA 0x000694c0 GoGuiComponent::SetCenter (named
    // ResetPosition before): the viewport moved so that `c` is its centre,
    // x = ftol(c.x - width * 0.5), y = ftol(c.y - height * 0.5); the size
    // and the stored position (+0x4c) stay.
    virtual void setCenter(const Vec3& c);
    // slot 18 (+0x48): MA 0x00011b30, a no-op with one argument in every
    // class; never overridden, not declared.
    // slot 19 (+0x4c) MA 0x00069a40 GoGuiComponent::OnFocus: the component
    // gained the focus (GoGuiDispatch::setFocus); the base passes it on to
    // every listener's slot 19.
    virtual void onFocus(int arg);
    // slot 20 (+0x50) MA 0x00069a80 GoGuiComponent::OnUnfocus: it lost the
    // focus; passed on to every listener's slot 20.
    virtual void onUnfocus(int arg);
    // slot 21 (+0x54) MA 0x00069ac0 GoGuiComponent::OnStateChanged: its
    // state changed (setState); passed on to every listener's slot 21.
    virtual void onStateChanged(std::int32_t oldState, std::int32_t newState);

    // MA 0x00069380: kButton on or off.
    void setButton(bool on);
    // MA 0x00069500: a focused component becomes normal (directly, no
    // notification); other states stay.
    void clearFocused();
    // MA 0x00069510: the new state, then onStateChanged(old, new) (slot 21).
    void setState(std::int32_t state);
    // MA 0x00069530: the point of resize handle `handle` (2 to 9) on the
    // viewport's edge: corners and edge middles, clockwise from the top left,
    // right and bottom edges at x + width - 1 and y + height - 1, middles at
    // x + width / 2 and y + height / 2 (integer halves toward zero), each
    // coordinate converted to float; (0, 0) for any other number.
    Vec2 handlePoint(int handle) const;
    // MA 0x000696b0: the square around handle `handle`'s point: left and top
    // ftol(point - size) with the handle size (+0x74) read as unsigned,
    // width and height twice the size.
    GoGuiRect handleRect(int handle) const;
    // MA 0x00069d70: appends a listener not already listed.
    void addListener(GoGuiComponent* listener);
    // MA 0x00069b10: removes a listener (the first entry), keeping the
    // others' order.
    void removeListener(GoGuiComponent* listener);

    std::int32_t state() const { return m_state; }
    const Vec3& position() const { return m_position; }
    GoGuiRect viewport() const { return {m_viewportX, m_viewportY, m_viewportWidth, m_viewportHeight}; }
    void setViewport(const GoGuiRect& r) {
        m_viewportX = r.x;
        m_viewportY = r.y;
        m_viewportWidth = r.width;
        m_viewportHeight = r.height;
    }
    std::uint32_t tabId() const { return m_tabId; }
    void setTabId(std::uint32_t id) { m_tabId = id; }
    std::uint32_t refId() const { return m_refId; }
    void setRefId(std::uint32_t id) { m_refId = id; }
    std::uint32_t componentFlags() const { return m_componentFlags; }
    void setComponentFlags(std::uint32_t flags) { m_componentFlags = flags; }
    bool isVisible() const { return (m_componentFlags & kVisible) != 0; }
    bool isEnabled() const { return (m_componentFlags & kEnabled) != 0; }
    bool isButton() const { return (m_componentFlags & kButton) != 0; }
    std::uint32_t handleSize() const { return m_handleSize; }
    bool isFrozen() const { return m_frozen; }
    GoGuiForm* form() const { return m_form; }
    const std::vector<GoGuiComponent*>& listeners() const { return m_listeners; }
    std::uint32_t activateCommand() const { return m_activateCommand; }
    void setActivateCommand(std::uint32_t command) { m_activateCommand = command; }

    // OpenMA: the node as a component, or null when it is another kind of
    // DBNode (the original reads every node of a form as a component; the
    // loaded forms hold only components).
    static GoGuiComponent* fromNode(DBNode* node);

protected:
    std::int32_t m_state = kStateNormal;            // +0x48
    Vec3 m_position;                                // +0x4c "position"; nothing in this unit sets it
    std::int32_t m_viewportX = 0;                   // +0x58 "ViewportX"
    std::int32_t m_viewportY = 0;                   // +0x5c "ViewportY"
    std::int32_t m_viewportWidth = 128;             // +0x60 "ViewportWidth"
    std::int32_t m_viewportHeight = 128;            // +0x64 "ViewportHeight"
    std::uint32_t m_tabId = 0;                      // +0x68 "tab_id"
    std::uint32_t m_refId = 0;                      // +0x6c "ref_id"
    std::uint32_t m_componentFlags = kInitialFlags; // +0x70
    std::uint32_t m_handleSize = 4;                 // +0x74, half the side of a resize handle
    bool m_frozen = false;                          // +0x78 "IsFrozen"
    std::uint32_t m_unknown7c = 0;                  // +0x7c, set 0 by the constructor; nothing here reads it
    // +0x80, the form (SetOwnerForm). OpenMA: null until then (the
    // original's constructor leaves it unset).
    GoGuiForm* m_form = nullptr;
    std::vector<GoGuiComponent*> m_listeners; // +0x84..+0x8c
    std::uint32_t m_activateCommand =
        0; // +0x90 "activatecommand": a GoGui command (0-6) or a dispatch class id
};

} // namespace ma::engine
