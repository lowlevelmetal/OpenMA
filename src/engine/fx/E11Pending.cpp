// Unit E11's calls into functions other units port, as MA_PENDING stubs
// (core/Pending.h, local/re/port/PLAN.md 4.7).
#include "engine/fx/E11Pending.h"

#include "core/Pending.h"

namespace ma::engine::mgfx::e11pending {

void Module_CreateController(Module* module, Sequencer* owner, std::uint16_t type, Controller** out) {
    (void)module;
    (void)owner;
    (void)type;
    (void)out;
    MA_PENDING(0x0020df60, "mgFX::StdCtrlModule::CreateController (module slot 8)");
}

void Module_CreateEmitter(Module* module, Sequencer* owner, std::uint16_t type, Emitter** out) {
    (void)module;
    (void)owner;
    (void)type;
    (void)out;
    MA_PENDING(0x0020d850, "mgFX::ParticleModule::CreateEmitter (module slot 9)");
}

ParameterInterface* Emitter_QueryInterface(Emitter* emitter, std::int32_t id) {
    (void)emitter;
    (void)id;
    MA_PENDING(0x0020eca0, "mgFX::Emitter::QueryInterface");
    return nullptr;
}

void Emitter_Destroy(Emitter* emitter) {
    (void)emitter;
    MA_PENDING(0x0020ed00, "mgFX::Emitter::Destroy");
}

X87 Emitter_GetBoundingRadius(Emitter* emitter) {
    (void)emitter;
    MA_PENDING(0x0020ed10, "mgFX::Emitter::GetBoundingRadius");
    return 0.0;
}

bool Emitter_IsEmpty(Emitter* emitter) {
    (void)emitter;
    MA_PENDING(0x00210010, "mgFX::Emitter::IsEmpty");
    return true;
}

void Emitter_Stop(Emitter* emitter) {
    (void)emitter;
    MA_PENDING(0x0020ecf0, "mgFX::Emitter::Stop");
}

void Emitter_Render(Emitter* emitter) {
    (void)emitter;
    MA_PENDING(0x002114a0, "mgFX::ParticleEmitter::Render (emitter slot 9)");
}

void Emitter_Update(Emitter* emitter, std::uint32_t elapsedMs) {
    (void)emitter;
    (void)elapsedMs;
    MA_PENDING(0x0020ed40, "mgFX::Emitter::Update");
}

ParameterInterface* Controller_QueryInterface(Controller* controller, std::int32_t id) {
    (void)controller;
    (void)id;
    MA_PENDING(0x002123c0, "mgFX::Controller::QueryInterface");
    return nullptr;
}

void Controller_Destroy(Controller* controller) {
    (void)controller;
    MA_PENDING(0x00212400, "mgFX::Controller::Destroy");
}

X87 Controller_Evaluate(Controller* controller, float t) {
    (void)controller;
    (void)t;
    MA_PENDING(0x00212420, "mgFX::Controller::Evaluate");
    return 0.0;
}

} // namespace ma::engine::mgfx::e11pending
