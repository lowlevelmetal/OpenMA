#pragma once

// GoGuiRootComponent (RuntimeClass, parent GoGuiComponent; vtable 0x2ed460,
// 22 slots, 0xa8 bytes; frontend map 3.1, objects map Appendix B): the first
// object of every .ggf form, the root of its component tree. It adds the
// form's rectangle ("FormX/Y/Width/Height", 640 x 480 by default) and the
// "Demo Interrupt" switch (whether the attract mode may interrupt the form).
// Its own viewport starts empty.
//
// The editor's attribute interface (DeclareAttributes MA 0x0006af70,
// SetAttribute MA 0x0006b4c0, GetAttribute MA 0x0006b170) and the
// destructor-only thunks (MA 0x0006b050, MA 0x0006b060) are not ported
// (PLAN 4.6).

#include "engine/gogui/GoGuiComponent.h"

#include <cstdint>
#include <memory>

namespace ma::engine {

class GoGuiRootComponent : public GoGuiComponent {
public:
    // MA 0x0006b070 GoGuiRootComponent::ctor: GoGuiComponent's, then no demo
    // interrupt, the form at (0, 0) 640 x 480, the viewport (0, 0) 0 x 0,
    // DBNode flag 0x10 and component flag 8 cleared.
    GoGuiRootComponent();
    // MA 0x0006af20 GoGuiRootComponent::dtor and MA 0x0006b0f0 (deleting).
    ~GoGuiRootComponent() override;

    // MA 0x0006b110 GoGuiRootComponent::Create (the class's factory).
    static std::unique_ptr<RuntimeObj> create();
    // The class id (the RuntimeClass id global 0x003685c4).
    static std::uint32_t staticClassId();

    // slot 0 MA 0x0006af10 GoGuiRootComponent::GetRuntimeClass (descriptor 0x346568)
    const moe::ClassInfo& runtimeClass() const override;
    // slot 4 (+0x10) MA 0x0006b5b0 GoGuiRootComponent::LoadProperties:
    // "FormX", "FormY", "FormWidth", "FormHeight" (int32), "Demo Interrupt"
    // (int32, non-zero is on), each defaulting to the current value, then
    // GoGuiComponent's.
    bool loadProperties(const moe::DBPropertyBag& bag) override;
    // slot 5 (+0x14) MA 0x0006b260 GoGuiRootComponent::SaveProperties: the
    // same keys, then GoGuiComponent's.
    bool saveProperties(moe::DBPropertyBag& bag) override;
    // slot 6 (+0x18) MA 0x0006af50 GoGuiRootComponent::Initialize:
    // GoGuiComponent's, its answer as a bool.
    bool initialize() override;
    // slot 7 (+0x1c) MA 0x0006af60 GoGuiRootComponent::Release: a jump to
    // GoGuiComponent's.
    void release() override;
    // slot 8 (+0x20) MA 0x0006af40 GoGuiRootComponent::GetTypeName.
    const char* typeDescription() const override { return "Form"; }

    bool demoInterrupt() const { return m_demoInterrupt; }
    GoGuiRect formRect() const { return {m_formX, m_formY, m_formWidth, m_formHeight}; }

private:
    bool m_demoInterrupt = false;    // +0x94 "Demo Interrupt"
    std::int32_t m_formX = 0;        // +0x98 "FormX"
    std::int32_t m_formY = 0;        // +0x9c "FormY"
    std::int32_t m_formWidth = 640;  // +0xa0 "FormWidth"
    std::int32_t m_formHeight = 480; // +0xa4 "FormHeight"
};

} // namespace ma::engine
