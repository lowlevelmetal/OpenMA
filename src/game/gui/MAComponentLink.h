#pragma once

// MAComponentLink (RuntimeClass, parent MAComponent; vtable 0x2f97c8, 22
// slots, 0x9c bytes, descriptor 0x34bc88; frontend map 8.2): the editor's
// "TESTING: Linked Component", which demonstrates component linking: it
// finds the component of its form whose tab id is its "LinkedID" and draws
// its viewport in a colour that follows that component's state. No retail
// form holds one.
//
// The link search and its class filter are shared: the cycle selection
// components (unit G35) and the directicator call them too.
//
// Slot 7 is MA 0x0006af60, the copy of GoGuiComponent::Release filed as
// GoGuiRootComponent's: inherited.
//
// The secondary interfaces' thunks (+0xc the editor's attributes, MA 0x000c3300;
// +0x10 destructor only, MA 0x000c3310) are not ported (PLAN 4.6).

#include "game/gui/MAComponent.h"

#include <cstdint>
#include <memory>

namespace ma::engine {
class GoGuiForm;
}

namespace ma::game {

class MAComponentLink : public MAComponent {
public:
    // MA 0x000c3320 MAComponentLink::ctor: MAComponent's; no link (id 0, no
    // component); DBNode flags |= 0x11.
    MAComponentLink();
    // MA 0x000c32b0 MAComponentLink::dtor, MA 0x000c3360 (deleting).
    ~MAComponentLink() override;

    // MA 0x000c34b0 MAComponentLink::Create (0x9c bytes; the constructor
    // inlined).
    static std::unique_ptr<engine::RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x0038494c).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x000c32a0 MAComponentLink::GetRuntimeClass (descriptor 0x34bc88)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x000c37c0 MAComponentLink::LoadProperties:
    // "LinkedID" (uint32), then MAComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x000c36c0 MAComponentLink::WriteAttributes.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x000c3540 MAComponentLink::Initialize: the base's;
    // the linked component found (with whatever class filter is set).
    bool initialize() override;
    // slot 8 (+0x20) MA 0x000c32d0 MAComponentLink::GetTypeName.
    const char* typeDescription() const override { return "TESTING: Linked Component"; }
    // slot 13 (+0x34) MA 0x000c33e0 MAComponentLink::Render (drawn frames):
    // with the form's edit handles the viewport filled ff ff ff 80; else,
    // with a linked component pressed (2), filled 00 ff ff ff, focused (3),
    // 00 00 ff ff.
    bool render() override;
    // slot 15 (+0x3c) MA 0x000c32e0 MAComponentLink::GetHelpText.
    const char* helpText() const override { return "For demonstrating component linking."; }

    // MA 0x000c32f0 (named MAComponentLink::Helper_c32f0; OpenMA:
    // SetLinkClassFilter): the class the next searches accept (the global
    // 0x00384950; 0 accepts any).
    static void setLinkClassFilter(std::uint32_t classId);
    static std::uint32_t linkClassFilter();
    // MA 0x000c3380 (named MAComponentLink::Helper_c3380; OpenMA:
    // FindLinked): the first component of `form`'s node list that is not a
    // GoGuiRootComponent, is of the filter's class (any without one) and
    // whose tab id (+0x68) is `id`; null without a form or a match.
    static engine::GoGuiComponent* findLinked(engine::GoGuiForm* form, std::uint32_t id);
    // MA 0x000c3570 (named MAComponentLink::Helper_c3570): the editor's
    // callback listing the linkable components for an attribute (the
    // DeclareAttributes of the linking classes call it): not ported.

    std::uint32_t linkedId() const { return m_linkedId; }
    engine::GoGuiComponent* linked() const { return m_linked; }

private:
    std::uint32_t m_linkedId = 0;               // +0x94 "LinkedID"
    engine::GoGuiComponent* m_linked = nullptr; // +0x98
};

} // namespace ma::game
