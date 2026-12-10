#pragma once

// The two abstract interfaces the effect sequencer (engine/fx/Sequencer.h)
// talks to the mgFX objects through (local/re/maps/fx.md 2, 4.4, 4.6). Both
// have only pure slots in the original (no unit's class list names them:
// Class_31fa90 and Class_31fba8 in the analysis); unit E12's classes
// implement them: the emitters at +0x04 and the modules at +0x04 the
// parameter interface (the controllers as their primary base), the effect
// scene node (mgFX::SceneNode +0x164) the listener. The parity record is
// docs/parity/E11-fx-sequencer.md.

#include <cstdint>

namespace ma::engine::mgfx {

// The interface id QueryInterface answers with the parameter interface.
inline constexpr std::int32_t kParameterInterfaceId = 0x300;

// The parameter interface, vtable 0x31fa90 (four pure slots). Parameter ids
// are the .cfx file's (fx.md 7.4 for the emitters', 6 for the controllers').
class ParameterInterface {
public:
    // slot 0 (+0x00): the object's QueryInterface (the emitters' slot is a
    // thunk to MA 0x0020eca0 mgFX::Emitter::QueryInterface; the controllers'
    // is MA 0x002123c0 mgFX::Controller::QueryInterface). The id comes by
    // address: MA 0x0005e120 Sequencer::RunTrack stores 0x300 in a local
    // and passes its address, and both implementations read it through the
    // pointer.
    virtual std::int32_t queryInterface(const std::int32_t* id, void** out) = 0;
    // slot 1 (+0x04): the parameter's value into *out.
    virtual std::int32_t getParameter(std::uint32_t id, float* out) = 0;
    // slot 2 (+0x08): sets the parameter (the sequencer's parameter lists,
    // MA 0x0005e060, and its time-driven controllers, MA 0x0005d040).
    virtual std::int32_t setParameter(std::uint32_t id, const float* value) = 0;
    // slot 3 (+0x0c): binds controller `controllerIndex` of the sequencer to
    // the parameter; true asks the sequencer to push the controller's value
    // into the parameter every frame (MA 0x0005df90). The emitters answer
    // true only below 0x10 and keep higher ids as per-particle curves.
    virtual bool bindController(std::uint32_t id, std::uint32_t controllerIndex) = 0;

protected:
    ~ParameterInterface() = default;
};

// The sequencer's listener, vtable 0x31fba8 (one pure slot): told about
// every event the sequencer fires (MA 0x0005e3d0 Sequencer::TriggerEvent)
// and about the clone's event 0 (MA 0x0005f1d0 Sequencer::CloneFrom). The
// effect scene node implements it (MA 0x0020e320
// mgFX::SceneNode::OnSequencerEvent: event 2 marks the node stopped).
class SequencerListener {
public:
    // slot 0 (+0x00): the event id; the sequencer passes 0 for the other
    // three arguments.
    virtual void onSequencerEvent(std::int32_t event, std::int32_t a, std::int32_t b, std::int32_t c) = 0;

protected:
    ~SequencerListener() = default;
};

} // namespace ma::engine::mgfx
