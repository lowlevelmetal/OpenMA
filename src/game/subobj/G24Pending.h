#pragma once

// Unit G24's calls into original functions other units port and that are not
// ported yet (local/re/port/PLAN.md 4.7). Each stub is named after its
// target, logs "pending: <address> <name>" once (core/Pending.h) and returns
// a neutral value its caller copes with. The unit that ports a target
// replaces the stub's callers with the real call and deletes the stub;
// search for "MA_PENDING(0x<address>".
//
// Writes and reads of another unit's fields are stubbed the same way and
// cited with the constructor of the class that owns the field. The
// ModifierShaderA setters MA 0x001946e0 and MA 0x00213080 are /OPT:ICF
// copies the linker shares with WaveBankStream (unit E02) and mgFX's
// OrientedParticleShader (unit E12); on a ModifierShaderA they are unit
// G23's, so their stubs carry the shader's constructor address too.
//
// What the neutral values leave working: without a ModifierShaderA (unit
// G23) the heat sink and alpha falloff modifiers step their own state but
// bind and set no shader; without an environment (unit G18) the alpha
// falloff's directional colour is the global light colour, as the original
// takes it then; an MAMech (unit G05) is not made by its factory yet, so no
// target answers IsKindOf(MAMech) and its heat is never read.

#include "core/Vector.h"

#include <array>
#include <cstdint>

namespace ma::engine {
class MoeEntity;
class VertexShaderRef;
} // namespace ma::engine

namespace ma::game {

class MAEnvironment; // G18

namespace pendingG24 {

// --- G23: ModifierShaderA (vtable 0x311da8, 0x3c bytes) -------------------------------
// MA 0x00194750 (named ModifierShaderA::Create; the constructor on 0x3c bytes
// from the "GraphRend\VertexShaders" heap): the shader of the heat sink and
// alpha falloff modifiers (the embedded program 0x34de28, FVF 0x1003).
// Neutral: none.
engine::VertexShaderRef* ModifierShaderA_create();
// MA 0x001946d0 (unnamed): +0x30, the scaling factor.
void ModifierShaderA_setScale(engine::VertexShaderRef* shader, float scale);
// MA 0x001946e0 (the /OPT:ICF setter of +0x34): the specular power.
void ModifierShaderA_setSpecularPower(engine::VertexShaderRef* shader, float power);
// MA 0x00213080 (the /OPT:ICF D3DCOLOR setter of +0x2c..+0x2f): the colour.
void ModifierShaderA_setColor(engine::VertexShaderRef* shader, std::uint32_t argb);
// MA 0x001946f0 (unnamed): +0x10, the cone axis.
void ModifierShaderA_setConeAxis(engine::VertexShaderRef* shader, const Vec3& axis);
// ModifierShaderA +0x38 (written directly): the cone is used.
void ModifierShaderA_setConeEnabled(engine::VertexShaderRef* shader, bool enabled);
// MA 0x00194710 (unnamed): +0x1c power, +0x20 factor (the positive dot
// products' falloff).
void ModifierShaderA_setPositiveFalloff(engine::VertexShaderRef* shader, float power, float factor);
// MA 0x00194730 (unnamed): +0x24 power, +0x28 factor (the negative side).
void ModifierShaderA_setNegativeFalloff(engine::VertexShaderRef* shader, float power, float factor);

// --- G05: MAMech --------------------------------------------------------------------
// MAMech +0x598 (Current Heat; MA 0x000f3cd0 MAMech::MAMech sets 0).
// Neutral: 0, the constructor's.
float MAMech_currentHeat(const engine::MoeEntity& mech);
// MAMech +0x590 (the effective maximum heat; the constructor's 20). Neutral:
// 20, the constructor's.
float MAMech_effectiveMaxHeat(const engine::MoeEntity& mech);

// --- G18: MAEnvironment -------------------------------------------------------------
// MA 0x000d4ee0 MAEnvironment::Get (0x387d00). Neutral: none.
MAEnvironment* MAEnvironment_Get();
// MA 0x000d4e00 MAEnvironment::GetDirectionalColor: its four floats (+0xa8).
std::array<float, 4> MAEnvironment_GetDirectionalColor(MAEnvironment* environment);

} // namespace pendingG24
} // namespace ma::game
