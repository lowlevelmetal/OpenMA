#pragma once

// The "Standard Controller Module" (vtables 0x31fb68 and 0x31fb58 at +4, 8
// bytes; local/re/maps/fx.md 3, 6): the factory of the three controllers,
// registered by World::InitFX (unit G02) in the mgFX manager's slot 0. It
// reports two controller types (Sine Wave 0, Linear Fade 1), lists a third
// (Exponential Fade 2) and creates all three.

#include "engine/fx/Module.h"

#include <cstddef>

namespace ma::engine::mgfx {

class StdCtrlModule final : public Module {
public:
    // MA 0x0020e1c0 mgFX::StdCtrlModule::StdCtrlModule
    StdCtrlModule() = default;
    // slot 11 MA 0x0020e190 mgFX::StdCtrlModule::ScalarDtor
    ~StdCtrlModule() override = default;

    // MA 0x0020e140 mgFX::StdCtrlModule::operator_new: from the
    // "mgFX\StdCtrl" heap (0x5253ec), made on first use.
    static void* operator new(std::size_t size);
    // MA 0x0020e180 (operator delete, mgFree)
    static void operator delete(void* p) noexcept;

    // slot 2 MA 0x0020dee0 mgFX::StdCtrlModule::GetName: "Standard
    // Controller Module".
    void name(char* out) const override;
    // slot 3 MA 0x0020df00 mgFX::StdCtrlModule::GetNameLength
    std::int32_t nameLength() const override;
    // slot 4 MA 0x0020df20 mgFX::StdCtrlModule::GetControllerTypeCount: 2.
    std::uint16_t controllerTypeCount() const override { return 2; }
    // slot 6 MA 0x0020df40 mgFX::StdCtrlModule::GetControllerTypeInfo: the
    // table MA 0x31fafc {Sine Wave 0, Linear Fade 1, Exponential Fade 2}.
    void controllerTypeInfo(std::uint16_t index, ModuleTypeInfo* out) const override;
    // slot 8 MA 0x0020df60 mgFX::StdCtrlModule::CreateController: type 0 a
    // SineWaveController, 1 a LinearFadeController, 2 an ExpFadeController,
    // anything else null. The owner is not used.
    void createController(Sequencer* owner, std::int16_t type, Controller** out) override;
};

} // namespace ma::engine::mgfx
