#pragma once

// GoGuiForm (vtable 0x2ed020, 12 slots, 0x94 bytes, constructor MA
// 0x000689d0; frontend map 3.1, vtables map 8.6): one loaded .ggf form, a
// DBNode database (DBNodeDB, unit E01) whose nodes are GoGui components, with
// the form's root component as the database's root. A screen (GoGuiDispatch)
// lists the forms it shows (GoGuiDispatch::addForm); MAGoGuiDispatch::LoadForm
// (MA 0x000867a0, unit G32) makes one, loads the file into it and adds it.
//
// It keeps a flag word: visible (drawn), enabled (updated) and, for the
// editor, whether the components' resize handles take hits. It walks its
// tree to update (game frames) and draw (drawn frames) the components, to
// find a component by ref id, the first button in tab order, and the
// nearest button in a direction for the d-pad.
//
// The walks treat every node of the tree as a component, as the original
// does (it asks RuntimeObj::IsKindOf and ignores the answer); OpenMA skips
// a node that is not one (GoGuiComponent::fromNode), which a loaded form
// never holds.

#include "core/Geometry.h"
#include "core/Vector.h"
#include "engine/core/ObjectDB.h"

#include <bit>
#include <cstdint>

namespace ma::engine {

class GoGuiComponent;
class GoGuiDispatch;

// The half angle of the d-pad's search cone in radians (MA 0x00346534,
// 0.34906584f: 20 degrees). GoGuiForm::findComponentInDirection compares
// its cosine with the offset's projection on the direction.
inline constexpr float kGoGuiNavigationCone = std::bit_cast<float>(0x3eb2b8c3u);

class GoGuiForm : public DBNodeDB {
public:
    // The flag word (+0x40).
    static constexpr std::uint32_t kVisible = 0x1;     // drawn (MA 0x00086570 MAGoGuiDispatch::RenderForm)
    static constexpr std::uint32_t kEnabled = 0x2;     // updated (MA 0x00086550 MAGoGuiDispatch::UpdateForm)
    static constexpr std::uint32_t kEditHandles = 0x4; // the components' resize handles take hits (editor)
    static constexpr std::uint32_t kInitialFlags = kVisible | kEnabled;

    // MA 0x000689d0 GoGuiForm::ctor: DBNodeDB's, then visible and enabled,
    // no dispatch, the box (+0x48) a unit cube about the origin (centre 0,
    // world axes, half extents 0.5, MA 0x001f74e0 OBB::Set), the words at
    // +0x88..+0x90 zero and the stream type 0 (the .ggf files' type; the
    // DBNodeDB constructor's is HashName("DB")). The original also
    // constructs and destroys a GoGuiComponent and a GoGuiRootComponent on
    // the stack in between, which has no effect.
    GoGuiForm();
    // slot 0: MA 0x00068880 (deleting), MA 0x00068760 GoGuiForm::dtor: the
    // DBNodeDB part (its tree destroyed).
    ~GoGuiForm() override;

    // slots 1-8: DBNodeDB's.
    // slot 9 (+0x24) MA 0x00068b30 GoGuiForm::Update: Update (slot 14) on
    // every enabled component, pre-order from the root, the children of a
    // component only while it is enabled. Returns 0 (no command).
    virtual std::uint32_t update();
    // slot 10 (+0x28) MA 0x00068b00 GoGuiForm::Render: Render (slot 13) on
    // every visible component, then onComponentRendered (slot 11) with it,
    // pre-order from the root, the children of a component only while it is
    // visible.
    virtual void render();
    // slot 11 (+0x2c): MA 0x00011b30, a no-op: told after each component is
    // drawn.
    virtual void onComponentRendered(GoGuiComponent* /*component*/) {}

    // MA 0x00068c00 GoGuiForm::SetVisible (named
    // GoGuiDispatch::SetFormsActive before): on sets kVisible; off clears it
    // and makes every focused component normal (no notification): each
    // child subtree of the root post-order, child by child (the next
    // sibling read before the walk), then the root.
    void setVisible(bool visible);
    // MA 0x00068c70 GoGuiForm::FindComponentByRefId (named
    // GoGuiDispatch::FindComponentByTabId before): the first component,
    // pre-order from the root, whose ref id (+0x6c) is `refId`; null when
    // none or without a root.
    GoGuiComponent* findComponentByRefId(std::uint32_t refId);
    // MA 0x000688a0: the button with the smallest tab id (unsigned; the first
    // listed among equals), over the database's list of nodes; null when none.
    GoGuiComponent* findFirstButton() const;
    // MA 0x00068b60: the d-pad's search in this form, from component `from`
    // in `direction` (normalized by MA 0x00037c50 Vector3::Normalize first):
    // among the visible, enabled buttons that are not disabled and not
    // `from`, pre-order from the root, those whose centre's offset from
    // from's centre projects on the direction at least cos(20 degrees) (the
    // offset is not normalized: about one pixel ahead); of these the first
    // with the smallest offset length (MA 0x00037c20, unit E03's vec3Length).
    // Null when none or without a root.
    GoGuiComponent* findComponentInDirection(GoGuiComponent* from, const Vec3& direction);

    std::uint32_t formFlags() const { return m_formFlags; }
    void setFormFlags(std::uint32_t flags) { m_formFlags = flags; }
    bool isVisible() const { return (m_formFlags & kVisible) != 0; }
    bool isEnabled() const { return (m_formFlags & kEnabled) != 0; }
    GoGuiDispatch* dispatch() const { return m_dispatch; }
    void setDispatch(GoGuiDispatch* dispatch) { m_dispatch = dispatch; }
    const Obb& box() const { return m_box; }
    // The root as a component (null when there is none).
    GoGuiComponent* rootComponent() const;

protected:
    std::uint32_t m_formFlags = kInitialFlags; // +0x40
    GoGuiDispatch* m_dispatch = nullptr;       // +0x44, set by GoGuiDispatch::addForm
    Obb m_box;                                 // +0x48 (vtable 0x2eba0c); nothing here reads it
    std::uint32_t m_unknown88 = 0;             // +0x88, set 0 by the constructor; nothing here reads it
    std::uint32_t m_unknown8c = 0;             // +0x8c, likewise
    std::uint32_t m_unknown90 = 0;             // +0x90, likewise
};

} // namespace ma::engine
