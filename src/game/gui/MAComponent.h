#pragma once

// MAComponent (RuntimeClass, parent GoGuiComponent; vtable 0x2f9898, 22
// slots, 0x94 bytes, descriptor 0x34bca0; frontend map 3, 8.2; vtables map
// 6.2): the base of every MechAssault GoGui component (units G34-G37). It
// adds no field: its constructor sets two more flag bits, and it answers its
// own type name; its LoadProperties and SaveProperties are jumps to
// GoGuiComponent's, and its Render a `return true` of its own (0x001433e0).
//
// The helpers below are what several component classes repeat in the
// original (each has its own copy, cited at the caller).
//
// The editor's attribute interface (+0xc) and the destructor-only interface
// (+0x10, its thunks MA 0x000c3910 and MA 0x000c3920) are not ported (PLAN
// 4.6), nor are the subclasses' thunks of the same two interfaces.
//
// Frame rate (PLAN 4.11): Update (slot 14) runs in game frames and Render
// (slot 13) in drawn frames. Where a component's Render changes state that a
// game frame reads, the subclass moves that part into its update (see
// MAComponentDebugText and MAComponentPowerupIcon).

#include "engine/gogui/GoGuiComponent.h"
#include "game/gui/ComponentColor.h"

#include <cstdint>
#include <memory>

namespace ma::game {

class MAComponent : public engine::GoGuiComponent {
public:
    // The component flag bit the MA constructor sets with kFlag8 (+0x70 |=
    // 9); nothing in this unit reads it.
    static constexpr std::uint32_t kFlag1 = 0x1;
    // The DBNode flag (+0x34) most MA component constructors set with 0x10
    // (|= 0x11); nothing in this unit reads it.
    static constexpr std::uint32_t kNodeFlag1 = 0x1;

    // The ParentStateRequiredToShow values ("Visible Only When Parent
    // Component State"): 0 any state, 1-5 that state of the parent, 4
    // focused or pressed (objects map Appendix B; 4 is never a state).
    static constexpr std::int32_t kShowAnyState = 0;
    static constexpr std::int32_t kShowFocusedOrPressed = 4;

    // The editor outline the movie, sprite and powerup icon components draw
    // around their viewport when the form shows its edit handles.
    static constexpr Rgba8 kOutlineColour = {0x00, 0xff, 0xff, 0xff};

    // MA 0x000c3930 MAComponent::ctor: GoGuiComponent's, then component
    // flags |= kFlag1 | kFlag8.
    MAComponent();
    // MA 0x000c3890 MAComponent::dtor, MA 0x000c3960 (deleting).
    ~MAComponent() override;

    // MA 0x000c3980 MAComponent::Create (0x94 bytes).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x00384958).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000c3880 MAComponent::GetRuntimeClass (descriptor 0x34bca0)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000c38f0 MAComponent::ReadAttributes: a jump to
    // GoGuiComponent::LoadProperties.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000c3900 MAComponent::WriteAttributes: a jump to
    // GoGuiComponent::SaveProperties.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 8 (+0x20) MA 0x000c38b0 MAComponent::GetTypeName.
    const char* typeDescription() const override { return "MA Base Component"; }
    // slot 13 (+0x34) MA 0x001433e0 MAComponent::Render: `return true` (a
    // stub the MA classes share with other families).
    bool render() override { return true; }

    // The test the components' "Visible Only When Parent Component State"
    // makes (each class has a copy: MA 0x00087f50, MA 0x0008eff0, MA
    // 0x000b0fa0, MA 0x000c40f0): any state when `required` is 0; else the
    // parent must be a GoGui component (RuntimeObj::IsKindOf), whose state
    // (+0x48) is 2 or 3 for 4, or equals `required` otherwise.
    bool parentStateAllows(std::int32_t required) const;

    // Whether the component's form shows its edit handles (GoGuiForm flag 4),
    // which makes some components outline their viewport. OpenMA: false
    // without a form (the original reads through it).
    bool formShowsOutlines() const;
    // Whether the component's form flag +0x3c (DBNodeDB's, set by the
    // editor only) is set. OpenMA: false without a form.
    bool formFlag3c() const;

    // OpenMA: whether the form's draw walk reaches this component: the
    // component and every ancestor visible (kVisible) and the form visible.
    // The game-frame part of a Render that the frame-rate split moves into
    // update runs only then, as the original's Render would.
    bool isDrawnByForm() const;
};

} // namespace ma::game
