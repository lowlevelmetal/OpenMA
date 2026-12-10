#pragma once

// Unit E11's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its
// target, logs "pending: <address> <name>" once (core/Pending.h) and returns
// a neutral value its caller copes with. The unit that ports a target
// replaces the stub's callers with the real call and deletes the stub;
// search for "MA_PENDING(0x<address>".
//
// All of them are unit E12's: the slots of the modules, emitters and
// controllers (vtables 0x31fb68 / 0x31fab0, 0x31fcb0 and its subclasses,
// 0x31fdfc and its subclasses), cited with the implementation the game uses
// and the slot. What the neutral values leave working: without modules no
// controller or emitter is ever made (the sequencer's lists stay empty or
// hold null entries, which the stubs ignore), so a sequencer loads, runs its
// tracks and timed events and finishes as soon as it is stopped (a missing
// emitter counts as empty).

#include "core/X87.h"

#include <cstdint>

namespace ma::engine::mgfx {

class Controller;
class Emitter;
class Module;
class ParameterInterface;
class Sequencer;

namespace e11pending {

// --- E12: the modules (mgFX::StdCtrlModule 0x31fb68, mgFX::ParticleModule 0x31fab0) ----
// slot 8 (+0x20) MA 0x0020df60 mgFX::StdCtrlModule::CreateController (the
// particle module's is MA 0x0020e130, which makes nothing). Neutral: *out
// unchanged.
void Module_CreateController(Module* module, Sequencer* owner, std::uint16_t type, Controller** out);
// slot 9 (+0x24) MA 0x0020d850 mgFX::ParticleModule::CreateEmitter (the
// controller module's is MA 0x0020e130). Neutral: *out unchanged.
void Module_CreateEmitter(Module* module, Sequencer* owner, std::uint16_t type, Emitter** out);

// --- E12: the emitters (mgFX::Emitter 0x31fcb0) --------------------------------------
// slot 0 MA 0x0020eca0 mgFX::Emitter::QueryInterface(&id, &out): the
// parameter interface at +0x04 for 0x300. Neutral: none.
ParameterInterface* Emitter_QueryInterface(Emitter* emitter, std::int32_t id);
// slot 2 MA 0x0020ed00 mgFX::Emitter::Destroy
void Emitter_Destroy(Emitter* emitter);
// slot 3 MA 0x0020ed10 mgFX::Emitter::GetBoundingRadius (+0x134). Neutral: 0.
X87 Emitter_GetBoundingRadius(Emitter* emitter);
// slot 4 MA 0x00210010 mgFX::Emitter::IsEmpty (its particle deque).
// Neutral: true (an emitter not made has no particles).
bool Emitter_IsEmpty(Emitter* emitter);
// slot 7 MA 0x0020ecf0 mgFX::Emitter::Stop (rate = 0)
void Emitter_Stop(Emitter* emitter);
// slot 9 MA 0x002114a0 mgFX::ParticleEmitter::Render (the base's is pure;
// the node and oriented-mesh emitters have their own)
void Emitter_Render(Emitter* emitter);
// slot 10 MA 0x0020ed40 mgFX::Emitter::Update(elapsedMs): UpdateParticles,
// then Emit (MA 0x002109c0 for the particle emitter).
void Emitter_Update(Emitter* emitter, std::uint32_t elapsedMs);

// --- E12: the controllers (mgFX::Controller 0x31fdfc) ----------------------------------
// slot 0 MA 0x002123c0 mgFX::Controller::QueryInterface(&id, &out): the
// controller itself for 0, 0x200 and 0x300. Neutral: none.
ParameterInterface* Controller_QueryInterface(Controller* controller, std::int32_t id);
// slot 4 MA 0x00212400 mgFX::Controller::Destroy
void Controller_Destroy(Controller* controller);
// slot 5 MA 0x00212420 mgFX::Controller::Evaluate(t) (Sine Wave MA
// 0x00212530, Linear Fade MA 0x002126f0, Exponential Fade MA 0x00212890).
// Neutral: 0.
X87 Controller_Evaluate(Controller* controller, float t);

} // namespace e11pending
} // namespace ma::engine::mgfx
