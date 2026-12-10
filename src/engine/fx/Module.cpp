#include "engine/fx/Module.h"

namespace ma::engine::mgfx {

// MA 0x0020e130 mgFX::Module::CreateNull (ParticleModule's slot 8)
void Module::createController(Sequencer* owner, std::int16_t type, Controller** out) {
    (void)owner;
    (void)type;
    *out = nullptr;
}

// MA 0x0020e130 mgFX::Module::CreateNull (StdCtrlModule's slot 9)
void Module::createEmitter(Sequencer* owner, std::int16_t type, Emitter** out) {
    (void)owner;
    (void)type;
    *out = nullptr;
}

} // namespace ma::engine::mgfx
