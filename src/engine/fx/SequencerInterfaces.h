#pragma once

// The two abstract interfaces the effect sequencer (engine/fx/Sequencer.h)
// talks to the mgFX objects through (local/re/maps/fx.md 2, 4.4, 4.6). Both
// have only pure slots in the original (no unit's class list names them:
// Class_31fa90 and Class_31fba8 in the analysis); unit E12's classes
// implement them: the emitters at +0x04 and the modules at +0x04 the
// parameter interface (the controllers as their primary base), the effect
// scene node (mgFX::SceneNode +0x164) the listener. The parity record is
// docs/parity/E11-fx-sequencer.md.

#include "engine/fx/ParameterInterface.h"

#include <cstdint>

namespace ma::engine::mgfx {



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
