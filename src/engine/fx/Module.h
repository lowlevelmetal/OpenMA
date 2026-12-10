#pragma once

// An mgFX module (local/re/maps/fx.md 3): a factory of controllers or
// emitters that the mgFX manager (unit E11) keeps in its 256 slots and asks
// by (slot, type) when a sequencer is loaded or cloned. The game registers
// two: the StdCtrl module in slot 0 (StdCtrlModule) and the ParticleFX module
// in slot 1 (ParticleModule). The primary vtable has 12 slots; the parameter
// interface at +4 (vtable 0x31faa0 / 0x31fb58) has none: its slots are
// /OPT:ICF "return 0" bodies and "return true" for the binding.

#include "engine/fx/ParameterInterface.h"

#include <cstdint>

namespace ma::engine::mgfx {

class Controller;
class Emitter;
class Sequencer;

// What GetControllerTypeInfo and GetEmitterTypeInfo give: the type's name
// and its id.
struct ModuleTypeInfo {
    const char* name = nullptr;
    std::uint32_t id = 0;
};

class Module : public ParameterInterface {
public:
    Module() = default;
    // slot 11: the scalar deleting destructor (each module's).
    virtual ~Module() = default;

    // slot 0 MA 0x00212410 (an /OPT:ICF `return 0`): nothing is written.
    // The +4 interface's slot 0 (MA 0x0020dd70) is a thunk to it.
    std::int32_t queryInterface(const std::uint32_t* id, void** out) override {
        (void)id;
        (void)out;
        return 0;
    }
    // slot 1 MA 0x00105c20 (an /OPT:ICF `return 0`); no caller is known.
    virtual std::int32_t unknownSlot1() { return 0; }
    // slot 2: the module's name copied to `out` (with its NUL).
    virtual void name(char* out) const = 0;
    // slot 3: the length of the name.
    virtual std::int32_t nameLength() const = 0;
    // slots 4, 5: how many controller and emitter types the module reports;
    // MA 0x0020df30 mgFX::Module::ReturnZeroTypeCount for the kind it has
    // none of.
    virtual std::uint16_t controllerTypeCount() const { return 0; }
    virtual std::uint16_t emitterTypeCount() const { return 0; }
    // slots 6, 7: a type's name and id.
    virtual void controllerTypeInfo(std::uint16_t index, ModuleTypeInfo* out) const = 0;
    // StdCtrlModule's slot 7 is MA 0x00011b40 (an /OPT:ICF `ret 8`): it
    // writes nothing.
    virtual void emitterTypeInfo(std::uint16_t index, ModuleTypeInfo* out) const {
        (void)index;
        (void)out;
    }
    // slots 8, 9: a new controller or emitter of `type` for the sequencer
    // `owner` into *out, null for an unknown type; MA 0x0020e130
    // mgFX::Module::CreateNull for the kind the module has none of.
    virtual void createController(Sequencer* owner, std::int16_t type, Controller** out);
    virtual void createEmitter(Sequencer* owner, std::int16_t type, Emitter** out);
    // slot 10 MA 0x00011b30 (an /OPT:ICF `ret`): nothing.
    virtual void unknownSlot10() {}

    // The +4 parameter interface (MA 0x00212410 twice and 0x002134c0).
    std::int32_t getParameter(std::uint32_t id, float* out) override {
        (void)id;
        (void)out;
        return 0;
    }
    std::int32_t setParameter(std::uint32_t id, const float* value) override {
        (void)id;
        (void)value;
        return 0;
    }
    bool bindController(std::uint32_t id, std::int32_t index) override {
        (void)id;
        (void)index;
        return true;
    }
};

} // namespace ma::engine::mgfx
